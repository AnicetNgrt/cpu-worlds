// Two-pair gliders visit mature stems on low slopes. The colony and
// flower anchors are members of the same scattered root field as the
// foliage. All lengths are metres and all velocities are in m/s.
struct Pilgrim {
    Vec p{},v{},a{},heading{};
    float phase=0,rate=1,span=.116f,morph=0,camber=0,feed=0;
    uint32_t key=0;
};
struct Brood {
    const Verge* wall=nullptr;
    Vec home,up,east,north;
    float height;
    float bulk=1.f,hue=-1.f;   // of a flower of the grass field, and the colour of its patch
    int count=1;
    Pilgrim insects[3]{};
    // Each group owns three blossom heads. Heights and orientations are
    // fixed by the root key. Both the stem renderer and the insect
    // dynamics call tip() with the same body-fixed gust field.
    struct Bloom {
        Vec rest,ray;
        float phase,size,style;
    };
    Bloom blooms[3]{};
    void plant(uint32_t key){
        Dice dice{mixBits(key^0x7d31815u)};
        float color=dice(),phase=dice()*6.283185307f;
        for(int i=0;i<3;i++){
            float a=phase+2.39996323f*i+(dice()-.5f)*.571f;
            Vec ray=step(scale(east,std::cos(a)),north,std::sin(a));
            float heightM=height*(.831f+.226f*dice());
            Vec rest=step(scale(up,heightM),ray,(.162f+.293f*dice())*(bulk<1.f?.45f:1.f));
            blooms[i]={rest,ray,a,(.078f+.054f*dice())*bulk,hue>=0.f?limit(hue+.24f*(color-.5f)):color};
        }
    }
    Vec tip(int i,Vec forcing)const{
        auto& bloom=blooms[i];
        Vec tip=Wind::bendTo({},bloom.rest,scale(forcing,.549f*height));
        return wall?wall->free(tip,.192f):tip;
    }
    float nectarDistance(Vec p,Vec forcing)const{
        float d2=1.e7f;
        for(int i=0;i<3;i++){
            Vec q=diff(p,tip(i,forcing));
            d2=std::min(d2,dot3(q,q));
        }
        return std::sqrt(d2);
    }
    // A private, indexable sequence of nursery targets. Enter a feeding
    // hold at one end and travel between bloom clusters on the next beat.
    struct Route {
        int64_t first;
        Vec point[8];
        int flower[8];
        float azimuth[7];
        int slot(int64_t index)const{return int(std::clamp<int64_t>(index-first,0,7));}
    };
    void plan(Route& path,const Pilgrim& visitor,double start)const{
        path.first=int64_t(std::floor(start*visitor.rate+visitor.phase))-2;
        float px=0,py=0;
        for(int i=0;i<8;i++){
            int64_t j=path.first+i;
            Dice roll{mixBits(visitor.key^(uint32_t(j)*0x4ab11d3u))};
            float a=roll()*6.283185307f;
            float radius=1.08f+1.11f*roll();
            float above=1.471f+.903f*roll();
            float x=std::cos(a)*radius,y=std::sin(a)*radius;
            int k=(j&1)?int(roll()*3.f):-1;
            path.flower[i]=k;
            if(k>=0){
                path.point[i]=step(blooms[k].rest,up,.071f);
                x=dot3(east,path.point[i]);
                y=dot3(north,path.point[i]);
            }else path.point[i]=step(step(scale(up,above),east,x),north,y);
            if(wall){
                path.point[i]=wall->free(path.point[i],.296f);
                x=dot3(east,path.point[i]);
                y=dot3(north,path.point[i]);
            }
            if(i)path.azimuth[i-1]=std::atan2(y-py,x-px);
            px=x;py=y;
        }
    }
    Vec target(const Route& path,const Pilgrim& visitor,double time,Vec forcing)const{
        double cycle=time*visitor.rate+visitor.phase;
        int64_t index=int64_t(std::floor(cycle));
        float age=float(cycle-index);
        int i=path.slot(index),j=path.slot(index+1);
        auto endpoint=[&](int slot){
            int flower=path.flower[slot];
            return flower<0?path.point[slot]:step(tip(flower,forcing),up,.046f);
        };
        Vec first=endpoint(i),next=endpoint(j);
        float fraction=smooth1((age-.224f)*1.442f);
        Vec p=blend(first,next,fraction);
        float range=path.flower[i]<0?1.f-fraction:fraction;
        float lift=4.f*fraction*(1.f-fraction)*(.243f+visitor.phase*.043f);
        float turn=float(std::remainder(time*3.718+visitor.phase*4.131,6.283185307179586));
        p=step(step(p,east,(.013f+.161f*range)*std::cos(turn)),north,(.013f+.161f*range)*std::sin(turn));
        p=step(p,up,lift+(.008f+.087f*range)*std::sin(turn*2.f));
        return wall?wall->free(p,.28f):p;
    }
    void integrate(const Wind& wind,SurfaceAir local,double time){
        // Replay a bounded flight history on every worker, including a
        // new worker's very first frame. The response has exponential
        // damping, so no client state or packet ordering enters the pose.
        constexpr int steps=32;
        constexpr float dt=.078125f;
        double start=double(time)-steps*dt;
        Vec force=wind.grass(home,east,north);
        Route paths[3]{};
        for(int i=0;i<count;i++){
            plan(paths[i],insects[i],start);
            insects[i].p=target(paths[i],insects[i],start,force);
        }
        for(int k=0;k<steps;k++){
            double t=start+(k+1)*dt;
            float lag=(k+1-steps)*dt;
            Wind recent=wind;
            recent.a+=lag*1.033f;recent.backA-=lag*1.033f;
            recent.b+=lag*3.376f;recent.backB-=lag*3.376f;
            recent.c+=lag*8.883f;recent.backC-=lag*8.883f;
            recent.d+=lag*2.218f;recent.backD-=lag*2.218f;
            Vec forcing=recent.grass(home,east,north);
            for(int i=0;i<count;i++){
                auto& agent=insects[i];
                Vec goal=target(paths[i],agent,t,forcing);
                Vec ambient=recent.grass(add(home,agent.p),east,north);
                float close=smooth1((.921f-nectarDistance(goal,forcing))*1.791f);
                Vec pull=step(scale(diff(goal,agent.p),31.1f+32.31f*close),agent.v,-8.84f-3.617f*close);
                pull=step(step(pull,ambient,12.f-10.4f*close),up,local.flow.w*2.63f);
                for(int j=0;j<count;j++)if(i!=j){
                    auto& other=insects[j];
                    Vec offset=diff(agent.p,other.p);
                    float radius=dot3(offset,offset);
                    float proximity=std::max(0.f,1.f-1.719f*radius);
                    pull=step(pull,offset,5.74f*proximity*proximity/(radius+.044f));
                    pull=step(pull,diff(other.v,agent.v),.437f*proximity);
                }
                agent.a=scale(pull,1.f/std::sqrt(1.f+dot3(pull,pull)*.001749f));
            }
            for(int i=0;i<count;i++){
                auto& member=insects[i];
                member.v=step(member.v,member.a,dt);
                member.p=step(member.p,member.v,dt);
            }
        }
        // Steer continuously on the shorter arc between waypoints,
        // with a bounded crab angle in response to the integrated drift.
        // This remains defined while hovering or flying backwards.
        for(int i=0;i<count;i++){
            auto& member=insects[i];
            const auto& route=paths[i];
            double clock=double(time)*member.rate+member.phase+.18;
            int k=int(std::clamp<int64_t>(int64_t(std::floor(clock))-route.first,1,6));
            float a=route.azimuth[k-1],b=route.azimuth[k];
            float u=smooth1(float(clock-std::floor(clock))*1.7361f);
            float yaw=a+u*std::remainder(b-a,6.283185307f);
            Vec heading=step(scale(east,std::cos(yaw)),north,std::sin(yaw));
            Vec side=cross3(up,heading);
            float angle=std::clamp(.268f*dot3(member.v,side),-.447f,.447f);
            member.heading=unit(step(heading,side,angle));
            member.feed=smooth1((.318f-nectarDistance(member.p,force))*4.671f);
        }
    }
};
static inline float flightPhase(double time,float rate,float offset){
    return float(std::remainder(double(time)*rate+offset,6.283185307179586));
}
// A flower's support, nectar and rendered disk share the same changing
// frame. The feeding target sits inside the pollen column.
struct HeadPose {
    Vec head,rim,knee,joint,axis;
    Vec nectar(float radius)const{return step(head,axis,.179f*radius);}
};
HeadPose flowerPose(const Brood& group,int i,Vec breeze)const{
    const auto& bloom=group.blooms[i];
    Vec root=step(group.home,group.up,-.083f);
    Vec head=add(group.home,group.tip(i,breeze));
    Vec rim=unit(cross3(group.up,bloom.ray));
    Vec knee=step(blend(root,head,.614f),bloom.ray,-.118f*group.height);
    knee=step(knee,rim,.033f*group.height*currentWind.flutter(knee,bloom.phase));
    Vec joint=step(blend(knee,head,.54f),bloom.ray,-.031f*group.height);
    if(group.wall){
        knee=add(group.home,group.wall->free(diff(knee,group.home),.015f));
        joint=add(group.home,group.wall->free(diff(joint,group.home),.015f));
    }
    Vec axis=unit(blend(unit(diff(head,knee)),group.up,.361f));
    return {head,rim,knee,joint,axis};
}
struct Nectar {
    Vec at;
    float reach;
};
Nectar visit(const Brood& group,Vec mouth)const{
    Vec gust=currentWind.grass(group.home,group.east,group.north);
    float best=1.e7f,next=1.e7f;
    Vec target{};
    for(int i=0;i<3;i++){
        Vec p=flowerPose(group,i,gust).nectar(group.blooms[i].size);
        Vec d=diff(p,mouth);
        float q=dot3(d,d);
        if(q<best){next=best;best=q;target=p;}
        else next=std::min(next,q);
    }
    // At a tie retract, then uncoil toward the next real head. A
    // weighted average of two flowers can put the tip in empty air.
    float gap=std::sqrt(best);
    float reach=smooth1((.207f-gap)/.112f)*smooth1((std::sqrt(next)-gap)/.043f);
    return {target,reach};
}
struct VisitorPose {Vec body,up,left;float pulse,beat,stroke,bank;};
VisitorPose arrive(const Brood& group,Pilgrim& visitor,double time)const{
    Vec root=add(group.home,visitor.p);
    // A compact, continuously differentiable stop at the ground. Above
    // the transition there is no soft lift to dislodge a feeding insect.
    Frame below;
    below.init(0,view.nearEye[0]+root.x*1.e-6,view.nearEye[1]+root.y*1.e-6,view.nearEye[2]+root.z*1.e-6);
    float missing=(group.bulk<1.f?.25f:.494f)-below.clearance;
    const float half=group.bulk<1.f?.11f:.205f;
    if(missing>-half){
        const float h=missing+half;
        float lift=missing>=half?missing:h*h/(4.f*half);
        visitor.p=step(visitor.p,group.up,lift);
        Vec gust=currentWind.grass(group.home,group.east,group.north);
        visitor.feed=smooth1((.318f-group.nectarDistance(visitor.p,gust))*4.671f);
    }
    float wing=visitor.span;
    float beat=flightPhase(time,19.87f+visitor.rate*8.83f,visitor.phase*9.3f);
    float pulse=flightPhase(time,2.117f+visitor.camber,visitor.phase);
    float stroke=(.639f+.341f*std::sin(pulse))*(1.f-.692f*visitor.feed);
    beat+=.41f*std::sin(pulse);
    Vec up=group.up;
    Vec heading=visitor.heading;
    Vec left=unit(cross3(up,heading));
    float bank=std::clamp(.073f*dot3(visitor.a,left),-.597f,.597f);
    left=unit(step(left,up,-bank));
    up=unit(cross3(heading,left));
    float pitch=std::clamp(.226f*dot3(visitor.v,up)+.087f*std::sin(beat)-.304f*visitor.feed,-.416f,.364f);
    Vec body=unit(step(heading,up,pitch));
    up=unit(cross3(body,left));
    // Bob and terrain lift precede both the petal shadow and the body.
    visitor.p=step(visitor.p,up,-.061f*wing*std::sin(beat));
    if(group.wall)visitor.p=group.wall->free(visitor.p,1.31f*wing);
    return {body,up,left,pulse,beat,stroke,bank};
}
void insect(const Brood& group,const Pilgrim& visitor,float fade,const VisitorPose& pose){
    Vec root=add(group.home,visitor.p);
    const float real=std::sqrt(dot3(root,root)),distance=real*footLens(view);
    fade*=smooth1((real-.164f)/.531f)*smooth1((29.f-distance)/12.f);
    if(fade<.003f)return;
    if(outside(root,.48f))return;
    float wing=visitor.span;
    const auto& [body,up,left,pulse,beat,stroke,bank]=pose;
    float kind=visitor.morph;
    float size=wing*(.59f+.323f*visitor.camber);
    addBlade(view,step(root,body,-.112f*size),body,size*.078f,size*.391f,fade,kind,21);
    addBlade(view,step(root,body,.199f*size),body,size*.109f,size*.172f,fade,kind,22);
    Vec rear=step(root,body,-.437f*size);
    Vec head=step(root,body,.348f*size);
    Vec shell=kind<.334f?Vec{1.43f,.481f,.042f}:kind<.632f?Vec{.095f,.938f,1.28f}:Vec{1.408f,1.031f,.643f};
    Vec base=kind<.334f?Vec{.341f,.073f,.043f}:kind<.632f?Vec{.054f,.167f,.244f}:Vec{.354f,.159f,.117f};
    Vec dark{.047f,.038f,.053f};
    // The tongue uncoils towards the nearest flower while the body
    // brakes. Measure from the final moving mouth in camera metres.
    float close=fade*smooth1((8.5f-distance)*.357f);
    if(close>.001f){
        Vec mouth=step(step(head,body,.055f*size),up,-.061f*size);
        auto contact=visit(group,mouth);
        Vec coiled=step(step(mouth,body,-.107f*size),up,-.087f*size);
        Vec end=blend(coiled,contact.at,contact.reach);
        Vec mid=step(step(blend(mouth,end,.493f),body,.12f*size),up,-.073f*size);
        patch(mouth,mid,left,.012f*size,.009f*size,dark,base,close,kind,2);
        patch(mid,end,left,.009f*size,.0056f*size,base,dark,close,kind,2);
    }
    for(float side:{-1.f,1.f}){
        Vec lateral=scale(left,side);
        if(close>.001f){
            for(int j=0;j<3;j++){
                float sign=.192f-.177f*j;
                Vec baseLeg=step(step(root,lateral,.039f*size),body,sign*size);
                float pace=.043f*std::sin(pulse*2.f+j*1.833f+side);
                Vec knee=step(step(step(baseLeg,lateral,.143f*size),body,sign*.77f*size),up,(-.142f+pace)*size);
                Vec ankle=step(step(step(knee,lateral,.037f*size),body,(-.19f+.168f*visitor.feed)*size),up,-.147f*size);
                Vec foot=step(step(ankle,lateral,.028f*size),body,-.071f*size);
                patch(baseLeg,knee,body,.014f*size,.009f*size,base,dark,close,kind,2);
                patch(knee,ankle,lateral,.009f*size,.006f*size,dark,base,close,kind,2);
                patch(ankle,foot,up,.006f*size,.003f*size,base,dark,close,kind,2);
            }
            Vec eye=step(head,lateral,.062f*size);
            addBlade(view,eye,body,.043f*size,.063f*size,close,kind,23);
            Vec feeler=step(step(step(eye,body,.307f*size),up,.207f*size),lateral,.17f*size);
            patch(eye,feeler,lateral,size*.013f,size*.006f,dark,shell,close,kind,2);
            Vec tail=step(step(step(rear,body,-.421f*size),up,.131f*size),lateral,.146f*size);
            patch(rear,tail,lateral,size*.039f,size*.006f,base,shell,close,kind,2);
        }
        for(int hind=0;hind<2;hind++){
            float phase=beat-(hind?.783f:0.f)+.132f*bank*side;
            // Bank the leading edge upwards when braking over a corolla.
            float dihedral=.159f+.337f*visitor.feed+stroke*std::sin(phase);
            float sweep=(hind?-.619f:.163f)+.173f*stroke*std::cos(phase);
            float length=wing*(hind?.771f:1.f);
            Vec pivot=step(step(root,body,(hind?-.095f:.095f)*size),lateral,.023f*size);
            Vec start=pivot;
            int pieces=8;
            const float outline[9]={.049f,.103f,.177f,.226f,.251f,.246f,.207f,.157f,.004f};
            const float aft[9]={.041f,.171f,.222f,.261f,.254f,.223f,.194f,.118f,.009f};
            auto broadening=hind?aft:outline;
            Vec chord=unit(step(body,up,.297f*std::cos(phase)));
            for(int j=0;j<pieces;j++){
                float age=(j+.5f)*.125f;
                float angle=dihedral-.374f*age*std::cos(phase)-.269f*age*age;
                Vec normal=step(scale(lateral,std::cos(angle)),up,std::sin(angle));
                Vec direction=unit(step(normal,body,sweep+.181f-.309f*age));
                Vec end=step(start,direction,length*.125f);
                float tone=age*.69f+.18f;
                Vec bottom=blend(base,shell,tone-.043f);
                Vec tip=blend(base,shell,tone+.043f);
                patch(start,end,chord,broadening[j]*length,broadening[j+1]*length,
                      bottom,tip,fade,kind+hind,7,j*.125f,.125f);
                start=end;
            }
        }
    }
}
// A head opens into two overlapping rings around the pollen column.
// The exact same pressure-deflected endpoint attracts its visitors.
void corolla(const Brood& group,float distance,float fade,float activity){
    if(fade<.003f)return;
    Vec breeze=currentWind.grass(group.home,group.east,group.north);
    float close=smooth1((14.f-distance)*.14285714f);
    Vec root=step(group.home,group.up,-.083f);
    auto shaft=[&](Vec start,Vec end,float radius,float hue){
        Vec arm=diff(end,start);
        float length=std::sqrt(dot3(arm,arm));
        if(length<.0001f)return;
        addBlade(view,blend(start,end,.5f),scale(arm,1.f/length),radius,.5f*length,fade,hue,6);
    };
    float cup=limit(.23f+.82f*daylight-.37f*air.shade);
    for(int i=0;i<3;i++){
        const auto& bloom=group.blooms[i];
        const auto [head,rim,knee,joint,axis]=flowerPose(group,i,breeze);
        float r=bloom.size;
        const float stem=group.bulk<1.f?.42f:1.f;
        shaft(root,knee,.0083f*stem,.276f);shaft(knee,joint,.0061f*stem,.344f);shaft(joint,head,.0052f*stem,.421f);
        Vec east=unit(cross3(rim,axis)),north=cross3(axis,east);
        float tone=bloom.style;
        bool scarlet=tone<.377f,gold=tone>.788f;
        Vec core=scarlet?Vec{.487f,.028f,.068f}:gold?Vec{.71f,.243f,.043f}:Vec{.352f,.073f,.284f};
        Vec edge=scarlet?Vec{1.294f,.321f,.164f}:gold?Vec{1.241f,.913f,.33f}:Vec{1.043f,.661f,.973f};
        Vec pollen{1.343f,.676f,.079f};
        int count=gold?11:scarlet?8:7;
        for(int j=0;j<count+5;j++){
            bool inner=j>=count;
            float weight=inner?fade*close:fade;
            if(weight<.003f)continue;
            float a=bloom.phase+j*(6.283185307f/(inner?5:count));
            Vec ray=step(scale(east,std::cos(a)),north,std::sin(a));
            Vec side=cross3(axis,ray);
            float flicker=currentWind.flutter(head,a);
            float height=(inner?.601f:.219f)+.43f*(1.f-cup)+.103f*flicker+.147f*std::sin(a*1.47f+r*13.f);
            float length=r*(inner?.564f:1.f)*(.776f+.229f*cup);
            Vec pivot=step(head,axis,(inner?-.061f:-.179f)*r);
            Vec end=step(step(pivot,ray,length),axis,height*r);
            Vec mid=step(blend(pivot,end,.521f),axis,-.187f*r);
            Vec normal=unit(step(side,axis,.192f*flicker));
            Vec tissue=blend(core,edge,.441f+.116f*std::sin(a*1.71f));
            float tint=.814f+.17f*std::sin(a*2.39f);
            Vec tip=scale(edge,tint);
            float width=r*(inner?.286f:scarlet?.321f:gold?.271f:.377f);
            // The profile and bend share a parameter, so collapse to
            // two segments without changing the open outline at distance.
            float round=smooth1((6.3f-distance)*.287f);
            int steps=round>0.f?6:2;
            Vec start=pivot,low=core;
            auto at=[&](float t){return blend(blend(pivot,mid,t),blend(mid,end,t),t);};
            auto shape=[&](float t){
                float p=4.f*t*(1.f-t);
                return width*(.061f+std::sqrt(std::max(.0f,p))*(.691f+.451f*t));
            };
            auto fadeColor=[&](float t){return blend(blend(core,tissue,t),blend(tissue,tip,t),t);};
            float r0=shape(0);
            Vec tangent=diff(mid,pivot);
            float shade=1.f;
            for(int q=0;q<group.count;q++){
                const auto& member=group.insects[q];
                Vec toBody=diff(add(group.home,member.p),at(.531f));
                float a=dot3(sun,toBody);
                Vec sep=step(toBody,sun,-a);
                float support=member.span*member.span;
                float alignment=limit((1.f-dot3(sep,sep)/(support+.0001f))*1.13f);
                shade*=1.f-activity*.487f*alignment*smooth1((a+.031f)*13.f)*smooth1((.71f-a)*2.f);
            }
            low=scale(low,shade);
            for(int s=1;s<=steps;s++){
                float t=float(s)/steps;
                Vec point=at(t);
                float r1=shape(t);
                if(round<1.f&&steps==6&&s%3){
                    float t0=(s/3)*.5f,u=(t-t0)*2.f;
                    point=blend(blend(at(t0),at(t0+.5f),u),point,round);
                    r1=round*r1+(1.f-round)*((1.f-u)*shape(t0)+u*shape(t0+.5f));
                }
                Vec pigment=scale(fadeColor(t),shade);
                Vec next=blend(diff(mid,pivot),diff(end,mid),t);
                patch(start,point,normal,r0,r1,low,pigment,weight,a,8,
                      (s-1.f)/steps,1.f/steps,tangent,next);
                start=point;r0=r1;low=pigment;tangent=next;
            }
            if(!inner)continue;
            Vec anther=step(step(head,axis,(.309f+.046f*std::sin(a))*r),ray,.162f*r);
            patch(head,anther,side,.028f*r,.017f*r,core,pollen,weight,a,2);
            patch(anther,step(anther,axis,.147f*r),side,.031f*r,.056f*r,pollen,{1.371f,1.169f,.498f},weight,a,2);
        }
        addBlade(view,head,axis,r*.194f,r*.122f,fade,tone,24);
        if(close>.001f){
            for(int q=0;q<11;q++){
                float a=q*2.39996323f;
                Vec ray=step(scale(east,std::cos(a)),north,std::sin(a));
                float reach=.177f*std::sqrt(q/11.f);
                Vec center=step(step(head,axis,(.153f-.39f*reach)*r),ray,reach*r);
                addBlade(view,center,axis,r*.059f,r*.094f,fade*close,float(q)/11.f,24);
            }
        }
        for(int j=0;j<5;j++){
            float a=bloom.phase+2.39996323f*j;
            Vec ray=step(scale(group.east,std::cos(a)),group.north,std::sin(a));
            Vec side=cross3(group.up,ray);
            float age=(j+.37f)/5.f;
            float part=(age-.614f)/.386f;
            Vec origin=part<0?blend(root,knee,age/.614f):part<.54f?blend(knee,joint,part/.54f):blend(joint,head,(part-.54f)/.46f);
            float size=r*(2.371f-age);
            Vec tip=step(step(origin,ray,size),group.up,size*(.612f-.241f*age));
            tip=Wind::bendTo(origin,tip,scale(breeze,size*.614f));
            Vec joint=step(blend(origin,tip,.511f),group.up,.119f*size);
            Vec bottom{.033f,.141f,.071f},green{.216f,.437f,.157f};
            Vec top=scale({.374f,.616f,.238f},.771f+.261f*age);
            float width=size*.139f;
            patch(origin,joint,side,width,width,bottom,green,fade,a,3,0,.511f);
            patch(joint,tip,side,width,width,green,top,fade,a,3,.511f,.489f);
        }
    }
}
void pollinate(const Root& site,Vec base,float distance,uint32_t key,double time,const Verge* edge){
    // Separate stream, independent of geometry culling and the number
    // of random draws consumed by the neighbouring stalks.
    Dice dice{mixBits(key^0x617b215u)};
    float density=(.063f+.133f*site.zone+.078f*site.marsh)*(1.f-.72f*site.aridity);
    if(dice()>density||distance>=30.98f)return;
    float steep=dot3(site.slope,site.slope);
    float seedling=smooth1((1.054f-steep)*1.15f);
    if(seedling<.005f)return;
    float active=seedling*smooth1((daylight-.159f)*2.71f);
    Brood group;
    group.wall=edge;
    group.home=base;group.up=site.up;
    group.east=unit(cross3(std::abs(site.up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},site.up));
    group.north=cross3(site.up,group.east);
    const bool small=herbField;      // knee high, with heads and wings to match
    group.height=1.061f+.716f*dice();
    if(small){group.height*=.38f;group.bulk=.42f;group.hue=limit(.58f+1.1f*fieldInk.part);}
    group.count=dice()>.773f?2:1;
    float family=dice();
    for(int i=0;i<group.count;i++){
        auto& member=group.insects[i];
        member.key=mixBits(dice.h^uint32_t(i*89993+393208));
        member.phase=dice()*6.283185307f;
        member.rate=.393f+.365f*dice();
        member.morph=family;
        member.span=(.112f+.101f*dice())*(small?.46f:1.f);
        member.camber=dice();
    }
    group.plant(key);
    // Where it is moist a flower stands among others of its kind, not alone.
    if(small){
        const float shown=seedling*smooth1((30.98f-distance)*.157f);
        Dice more{mixBits(key^0x2c9f3b71u)};
        const int others=int(7.f*fieldInk.company*more());
        for(int k=0;k<others;k++){
            const float turn=6.283185307f*more(),far=.16f+.74f*std::sqrt(more());
            Vec go=step(scale(group.east,far*std::cos(turn)),group.north,far*std::sin(turn));
            Brood other=group;
            other.home=step(add(base,go),site.up,dot3(site.slope,go));
            other.height=group.height*(.66f+.42f*more());other.bulk=.42f*(.74f+.36f*more());
            other.plant(mixBits(key+uint32_t(k)*7919u+17u));
            corolla(other,distance,shown,active);
        }
    }
    if(active<.005f){
        corolla(group,distance,seedling*smooth1((30.98f-distance)*.157f),0.f);
        return;
    }
    group.integrate(currentWind,air,time);
    VisitorPose pose[3];
    for(int i=0;i<group.count;i++)pose[i]=arrive(group,group.insects[i],time);
    corolla(group,distance,seedling*smooth1((30.98f-distance)*.157f),active);
    for(int i=0;i<group.count;i++)
        insect(group,group.insects[i],active*smooth1((30.98f-distance)*.226f),pose[i]);
}
