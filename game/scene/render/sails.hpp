// The local views of the pressure solver are sampled at the roost,
    // never at a viewing pilot. Both snapshots already belong to channel 0.
    static Vec wingVec(rookery::P p){return {p.x,p.y,p.z};}
    #include "roost-sites.hpp"
    static rookery::Flock flight(int id,double time){
        const auto& site=occupiedSite(id);
        const auto& field=atmosphere::fields[0];
        auto weather=[&](float t){
            auto gust=airflow::sample(0,wingVec(site.up),t);
            return rookery::localWind(site,gust.u,gust.v,gust.w,gust.q);
        };
        bool pair=airflow::valid()&&field.past.size()>=atmosphere::gusted&&field.inverse>0.f;
        if(!pair){
            auto w=weather(time);
            return rookery::House::sample(id,time,w,w,1.f,0.f,site);
        }
        float f=float(std::clamp((time-field.start)*double(field.inverse),0.,1.));
        auto a=weather(field.start);
        auto b=weather(field.start+1.f/field.inverse+1.f);
        return rookery::House::sample(id,time,a,b,f,field.inverse,site);
    }
    struct KiteShadow {
        struct Span { Vec from,along;float inv,width; } span[5];
        float offset;
    };
    std::vector<KiteShadow> birds;
    inline bool movingShade(const Blade& b,V receiver,V& color)const{
        V relative=receiver-V(b.center);
        F z=dot(relative,V(sun));
        V q=relative-V(sun)*z;
        const auto& past=birds[int(b.seed)];
        F travel=past.offset-z;
        F margin=smooth(1.f,.263f,sq(z/b.length));
        F opening=sat(1.f-dot(q,q)/(b.radius*b.radius));
        auto hit=(opening>0.f)&(margin>0.f)&(travel>.075f);
        if(!any(hit))return false;
        F penumbra=.018f+.0047f*travel;
        F area=0;
        for(auto& side:past.span){
            V offset=q-V(side.from);
            V proj=offset-V(side.along)*sat(dot(offset,V(side.along))*side.inv);
            F r=penumbra+side.width;
            F x=dot(proj,proj)/(r*r);
            F amt=smooth(1.f,.12f,x)*side.width/r;
            area=hi(area,amt);
        }
        F density=mask(area*margin*b.fade*smooth(0.f,.21f,opening),hit);
        color=color*(V(1)-V(.683f,.573f,.492f)*density);
        return true;
    }
    // March down the parallel beam against the same static river/soil
    // elevations used for foot contact. The final depth test uses the
    // rendered receiver and the actual projection of the two wing joints.
    void castKite(const rookery::Site& site,rookery::P bodyPoint,Vec center,Vec forward,
                  Vec* wrists,Vec* tips,float fade,float unfold){
        float cosine=dot3(sun,wingVec(site.up));
        if(cosine<.091f||fade<.001f)return;
        auto absolute=site.world(bodyPoint);
        auto clearance=[&](float t){
            Frame s;
            s.init(0,(site.origin[0]+absolute.x-t*sun.x)*1.e-6,
                     (site.origin[1]+absolute.y-t*sun.y)*1.e-6,
                     (site.origin[2]+absolute.z-t*sun.z)*1.e-6);
            return s.clearance;
        };
        float t=0.f,gap=clearance(0.f);
        for(int i=0;i<10&&gap>.32f&&t<126.f;i++){
            float prev=gap,ds=std::clamp(.839f*gap/(cosine+.116f),.7f,25.f);
            t+=ds;gap=clearance(t);
            if(gap<0.f)t-=ds*(-gap)/(prev-gap);
        }
        float length=std::min(12.f,.24f*t+4.8f);
        float radius=1.42f+.0053f*t;
        float coverage=smooth1((132.f-t)/31.f)*smooth1((13.f-gap)/10.f);
        fade*=coverage*smooth1((cosine-.091f)*4.8f)*(.95f-.54f*air.cloud);
        Vec pos=step(center,sun,-t);
        if(fade<.001f||outside(pos,length+radius))return;
        int n=int(birds.size());
        addBlade(view,pos,sun,radius,length,fade,float(n),-6);
        KiteShadow shadow{};
        auto flat=[&](Vec p){return step(p,sun,-dot3(p,sun));};
        auto line=[&](int i,Vec from,Vec to,float width){
            Vec p=flat(from),v=flat(diff(to,from));
            shadow.span[i]={p,v,1.f/std::max(1.e-7f,dot3(v,v)),width};
        };
        line(0,scale(forward,-.49f),scale(forward,.276f),.121f);
        for(int s=0;s<2;s++){
            line(1+s,{},wrists[s],.181f*unfold+.031f);
            line(3+s,wrists[s],tips[s],.105f*unfold+.033f);
        }
        shadow.offset=t;
        birds.push_back(shadow);
    }
    struct KiteFrame {
        Vec forward,side,roof,neck,head,gaze;
        float hue,tuck,breath;
    };
    std::vector<KiteFrame> plumage;
    // Elliptic distance bounds have unit slope on the minor axis. The
    // polynomial blend between chest, throat and skull stays conservative
    // and carries its derivatives through to the continuous feather normal.
    struct KiteField {
        struct Part {Vec origin,axis;float radius,stretch;};
        Part chest,neck,head;
        static Part ellipsoid(Vec origin,Vec axis,float radius,float length){
            return {origin,axis,radius,1.f-(radius*radius)/(length*length)};
        }
        explicit KiteField(const KiteFrame& bird){
            chest=ellipsoid(scale(bird.forward,-.016f),bird.forward,.096f+bird.breath,.267f);
            Vec ctr=step(scale(bird.forward,.132f),bird.roof,.014f+.039f*bird.tuck);
            neck=ellipsoid(ctr,bird.neck,.077f,.131f);
            head=ellipsoid(bird.head,bird.gaze,.069f,.086f);
        }
        struct Pose {F distance,neck,head;V normal;};
        template<bool normal>
        static inline F part(Part s,V point,V& n){
            V dp=point-V(s.origin);
            F axial=dot(dp,V(s.axis));
            F radius=sqrtF(hi(1.e-12f,dot(dp,dp)-sq(axial)*s.stretch));
            if constexpr(normal)n=(dp-V(s.axis)*(axial*s.stretch))*(1.f/radius);
            return radius-s.radius;
        }
        template<bool normal> inline Pose sample(V p)const{
            V a(0),b(0),c(0);
            F body=part<normal>(chest,p,a),throat=part<normal>(neck,p,b);
            F crown=part<normal>(head,p,c);
            F t=sat(.5f+(body-throat)*(1.f/.096f));
            F k=mix(body,throat,t)-.048f*t*(1.f-t);
            F u=sat(.5f+(k-crown)*(1.f/.063f));
            F skin=mix(k,crown,u)-.0315f*u*(1.f-u);
            if constexpr(normal){
                V n=mix(mix(a,b,t),c,u);
                return {skin,t,u,n*(1.f/sqrtF(hi(1.e-10f,dot(n,n))))};
            }
            return {skin,t,u,V(0)};
        }
    };
    inline void kiteSkin(const Blade& b,V center,V d,F pixel,V& color,F& depth,
                         F tc,F miss,F elongation)const{
        auto& frame=plumage[int(b.seed)];
        KiteField field(frame);
        F width=hi(.00016f,pixel*tc);
        F r=sqrtF(hi(.0000001f,b.radius*width-miss)*elongation);
        F t=hi(.001f,tc-r),end=lo(depth*1.e6f,tc+r);
        F minimum=1,nearest=t,first=t;
        auto work=(t<end)&(miss<width*b.radius);
        auto crossed=t<0;
        for(int i=0;i<21;i++){
            F bound=field.sample<false>(d*t-center).distance;
            auto improve=work&(bound<minimum);
            nearest=sel(improve,t,nearest);
            minimum=sel(improve,bound,minimum);
            auto hit=work&(bound<.037f*width);
            first=sel(crossed,first,sel(hit,t,first));
            crossed=crossed|hit;
            t=t+hi(bound,width*.496f);
            work=improve&(bound>-.497f*width)&(t<end);
            if(!any(work))break;
        }
        F distance=sel(crossed,first,nearest);
        F cover=sat(.5f-minimum/width)*b.fade;
        auto hit=(distance<depth*1.e6f)&(cover>.001f);
        if(!any(hit))return;
        V dp=d*distance-center;
        auto f=field.sample<true>(dp);
        V n=f.normal;
        F vertical=dot(n,V(frame.roof)),side=absF(dot(n,V(frame.side)));
        F detail=smooth(.0081f,.0019f,width);
        F x=dot(dp,V(frame.side)),z=dot(dp,V(frame.forward)),y=dot(dp,V(frame.roof));
        F p=noise(V(x*63.f,y*63.f,z*39.f+frame.hue));
        F u=noise(V(x*166.f,y*169.f,z*68.f)+V(p,p,p));
        F locus=sine(163.f*z+1.79f*sine(173.f*x+91.f*y)+2.49f*p);
        F rows=sine(85.f*z+3.2f*sine(93.f*x-29.f*y)+1.4f*u);
        F vane=pow4(sat(.48f+.52f*locus));
        F breakUp=.078f*p+.073f*detail*u;
        F upper=smooth(-.11f,.371f,vertical+breakUp);
        F gorget=smooth(-.079f,.022f,z+breakUp*.23f)*smooth(.21f,.09f,z+breakUp*.30f);
        V cream(.779f,.671f,.508f),amber(.792f,.249f,.041f);
        V pearl(.094f,.295f,.282f),blue(.017f,.074f,.092f);
        V mantle=mix(blue,pearl,sat(.38f*frame.hue+.21f*p+.136f*rows));
        V breast=mix(cream,amber,gorget);
        V body=mix(breast,mantle,upper);
        V throat=mix(cream,amber,sat(.36f+gorget-.42f*upper));
        body=mix(body,throat,f.neck*.61f*(1.f-upper));
        F bill=dot(n,V(frame.gaze));
        F crest=smooth(.41f,.763f,vertical+.097f*p);
        F mask=smooth(.381f,.77f,side)*smooth(.281f,.106f,absF(vertical-.12f-.121f*bill));
        F brow=smooth(.36f,.84f,side)*smooth(.142f,.038f,absF(vertical-.374f));
        V skull=mix(mix(cream,blue,crest),V(.019f,.017f,.026f),mask);
        skull=mix(skull,V(.921f,.511f,.08f),brow);
        V pigment=mix(body,skull,f.head);
        pigment=pigment*(1.f+detail*(.19f*p+.131f*u-.128f*vane+.084f*rows));
        const metropolis::LampWanted lampsFor_(hit&(cover>0.f),14);V power=foliage::flux.shade<0>(pigment,n,-d,d*distance,.96f,.31f);
        color=foliage::flux.composite(color,power,sel(hit,cover,F(0)),distance);
        depth=sel(hit&(cover>.48f),distance*1.e-6f,depth);
    }
    V plumeColor(const Blade& b,V n,F tip,V p,F footprint)const{
        if(b.kind==31){
            F furrow=noise(p*94.f)*smooth(.023f,.001f,footprint);
            V tint=mix(V(.093f,.043f,.022f),V(.436f,.27f,.119f),b.seed);
            return tint*(1.f+.51f*furrow);
        }
        V color;
        if(b.kind==27){
            F vertical=dot(n,V(plumage[int(b.seed)].roof));
            F split=bell(12.f*(vertical+.21f));
            color=mix(V(.659f,.328f,.051f),V(.093f,.049f,.026f),tip*tip)*(1.f-.62f*split);
        }else if(b.kind==28)color=V(.003f,.006f,.009f);
        else if(b.kind==29)color=V(1.113f,.456f,.058f);
        else color=V(.041f,.029f,.017f);
        return color;
    }
    void reedbed(Vec root,Vec seat,Vec axis,Vec side,Vec above,float seed,float fade,
                 Vec grip,const Vec* ties,bool visible){
        float half=.252f;
        Vec bowl=step(seat,above,-.236f);
        auto stick=[&](Vec a,Vec b,float width,float tint,float weight=1.f){
            Vec along=diff(b,a);
            float length=std::sqrt(dot3(along,along));
            if(length<.0005f)return;
            addBlade(view,blend(a,b,.5f),scale(along,1.f/length),width,.569f*length,
                     fade*weight,tint,31);
        };
        float phase=seed*6.283185307f;
        Vec lean=step(scale(side,std::cos(phase)),axis,std::sin(phase));
        Vec brace=step(blend(root,bowl,.51f),lean,.177f);
        Vec elbow=step(blend(root,brace,.588f),cross3(above,lean),-.147f);
        const float range=std::sqrt(dot3(seat,seat));
        const float close=smooth1((45.f-range)/17.f);
        // A fork under the narrow bottom course bears the occupied
        // basket without reaching into the opening wing on departure.
        const float tie=ties?.46f*half:.16f;
        Vec tips[2]={step(bowl,side,-tie),step(bowl,side,tie)};
        Vec lower=brace,head=brace;
        if(ties){
            // A surviving bank alder has a flared collar, two buttress
            // roots and an asymmetric old fork. Its three bed contacts
            // are the survey anchors even where the shore is tilted.
            // Branch radii taper by the same law along the projected
            // stem and along the beam sent to the ground.
            dapple.tree(range);
            auto timber=[&](Vec from,Vec to,float radius,float tone){
                Vec span=diff(to,from);
                const float length=std::sqrt(dot3(span,span));
                if(length<.0005f)return;
                dapple.limb(from,to,radius);
                if(visible)addBlade(view,blend(from,to,.5f),scale(span,1.f/length),
                                    radius,.5f*length,fade,tone,9);
            };
            const Vec across=cross3(above,lean);
            Vec foot=step(root,above,.19f);
            Vec collar=step(step(foot,above,.214f),across,-.043f);
            Vec ankle=step(blend(root,collar,.49f),lean,.038f);
            Vec knot=step(blend(elbow,brace,.39f),lean,.056f);
            timber(root,ankle,.168f,.17f);
            timber(ankle,collar,.151f,.13f);
            timber(collar,elbow,.116f,.37f);
            timber(elbow,knot,.096f,.28f);
            timber(knot,brace,.079f,.39f);
            if(visible)addBlade(view,foot,above,.412f,.412f,fade*.92f,.27f,-1);
            for(int j=0;j<2;j++){
                Vec base=step(ties[j],above,.19f);
                Vec shoulder=step(blend(base,foot,.35f),above,.125f-.039f*j);
                Vec join=blend(ankle,collar,.31f+.38f*j);
                timber(join,shoulder,.093f-.014f*j,.233f);
                timber(shoulder,base,.072f-.009f*j,.191f);
                timber(base,ties[j],.056f,.164f);
                if(visible)addBlade(view,base,above,.238f,.238f,fade*.77f,.31f,-1);
            }
            // The dominant leader reaches above the bank before dividing.
            // One side takes a shorter path up to a second bearing. Both
            // woody tips touch the crossing twig under the woven bowl.
            Vec offset=step(scale(axis,.084f),side,-.043f);
            lower=step(step(blend(brace,bowl,.262f),lean,.077f),across,-.061f);
            head=step(step(blend(brace,bowl,.463f),lean,.019f),across,-.126f);
            Vec spur=blend(lower,head,.438f);
            Vec forks[2]{step(step(blend(head,tips[0],.414f),side,-.064f),offset,1.f),
                         step(step(blend(spur,tips[1],.586f),side,.107f),axis,-.084f)};
            timber(brace,lower,.069f,.31f);
            timber(lower,head,.057f,.274f);
            timber(head,forks[0],.046f,.298f);
            timber(forks[0],tips[0],.036f,.457f);
            timber(spur,forks[1],.035f,.43f);
            timber(forks[1],tips[1],.027f,.369f);
            // The new growth shares its skeleton, tissue and internal
            // optical mass with the larger trees. A clipped worker still
            // receives the same projected lobe on its solar planes.
            float flush=fade*smooth1((87.f-range)/31.f);
            if(flush>.001f){
                for(int j=0;j<2;j++){
                    float hand=j?1.f:-1.f;
                    float a=phase+.561f+j*3.732f;
                    Vec ray=unit(step(scale(side,hand),axis,.671f*std::cos(a)));
                    Vec wing=cross3(above,ray);
                    Vec origin=blend(forks[j],tips[j],j?.158f:.363f);
                    Vec elbow=step(step(origin,ray,j?.223f:.144f),above,-.054f);
                    Vec bed=step(step(elbow,wing,.128f),ray,.112f);
                    Vec air=currentWind.grass(elbow,ray,wing);
                    bed=step(step(bed,air,.098f),above,j?-.117f:.022f);
                    bed=step(bed,above,-std::max(0.f,dot3(diff(bed,bowl),above)+.284f));
                    Vec incline=unit(step(above,ray,.35f+.27f*std::sin(a)));
                    float radius=j?.297f:.217f;
                    float rise=j?.172f:.189f;
                    uint32_t key=mixBits(uint32_t(seed*1.e6f)+uint32_t(j)*pitchY);
                    if(visible){
                        stick(origin,elbow,.018f,.337f,flush);
                        stick(elbow,bed,.011f,.381f,flush);
                        crown(bed,incline,radius,rise,flush,.317f+.263f*seed,j?1:5,key);
                    }else dapple.lobe(bed,incline,radius,rise,flush,key);
                }
            }
            if(!visible)return;
            // Last year's terminal growth was broken. Suckers sprout in
            // several directions below those scars. Keep all foliage away
            // from the claws, even in a strong gust during approach.
            if(close>0.f){
                auto below=[&](Vec p){
                    float up=dot3(diff(p,bowl),above);
                    return step(p,above,-std::max(0.f,up+.125f));
                };
                for(int j=0;j<7;j++){
                    int sideIndex=j&1;
                    float a=phase+1.238f+2.39996323f*j;
                    Vec ray=step(scale(side,std::cos(a)),axis,std::sin(a));
                    Vec wing=cross3(above,ray);
                    Vec origin=sideIndex?spur:head;
                    Vec node=blend(origin,forks[sideIndex],.211f*(1+j/2));
                    Vec shoulder=below(step(step(node,ray,.161f+.091f*std::cos(a*1.83f)),above,.095f));
                    Vec joint=step(shoulder,wing,-.111f);
                    stick(node,joint,.021f,.228f,close);
                    if(j==3||j==6)continue;
                    Vec air=currentWind.grass(joint,ray,wing);
                    Vec bud=below(step(step(shoulder,ray,.163f),air,.121f));
                    Vec end=below(step(step(step(bud,wing,.102f),above,.057f*std::cos(a)),air,.132f));
                    stick(joint,bud,.014f,.244f,close);
                    stick(bud,end,.009f,.395f,close);
                    for(int k=0;k<11;k++){
                        float sign=k&1?1.f:-1.f;
                        float t=(k+1.f)/12.f;
                        Vec from=k<6?blend(joint,bud,2.f*t):blend(bud,end,2.f*t-1.f);
                        Vec off=step(scale(ray,.071f+.096f*t),wing,sign*(.116f-.061f*t));
                        Vec tip=below(step(step(add(from,off),above,.073f*std::sin(a+k)),air,.126f));
                        float width=.051f+.021f*std::sin(2.32f*(k+j));
                        Vec chord=unit(step(step(ray,wing,-sign*.71f),above,.47f));
                        patch(from,tip,chord,width*.41f,width,{.067f,.144f,.038f},{.219f,.395f,.123f},
                              close*fade,a+k,3,0.f,1.f,{},{},j%2?1:5);
                    }
                }
            }
            // Small broken laterals and young suckers grow out of the
            // buried collar. Only their tips flex in the wind.
            if(close>0.f){
                for(int j=0;j<9;j++){
                    float a=phase+2.39996323f*j;
                    Vec ray=step(scale(side,std::cos(a)),axis,std::sin(a));
                    Vec wing=cross3(above,ray);
                    Vec origin=blend(ankle,collar,.08f+.37f*(j%3));
                    Vec spur=step(step(origin,ray,.193f+.096f*std::cos(a*1.38f)),above,.14f);
                    Vec air=currentWind.grass(spur,ray,wing);
                    Vec tip=step(step(spur,above,.173f+.114f*std::sin(a*1.68f)),ray,.134f);
                    tip=step(tip,air,.207f);
                    stick(origin,spur,.018f,.269f,close);
                    stick(spur,tip,.011f,.317f,close);
                    for(int i=0;i<7;i++){
                        float t=(i+1.f)/8.f,sideward=i&1?1.f:-1.f;
                        Vec from=blend(spur,tip,t);
                        Vec end=step(step(from,ray,.064f+.045f*t),wing,sideward*(.107f-.056f*t));
                        end=step(step(end,above,.013f+.049f*t),air,.089f);
                        patch(from,end,ray,.028f,.037f,{.043f,.106f,.033f},{.192f,.331f,.094f},
                              close*fade,a+i,3,0.f,1.f,{},{},j%2?1:5);
                    }
                }
            }
        }else{
            stick(root,elbow,.048f,.27f);
            stick(elbow,brace,.039f,.361f);
            stick(brace,tips[0],.032f,.17f);
            stick(brace,tips[1],.027f,.41f);
        }
        stick(step(bowl,side,-.22f),step(bowl,side,.24f),.023f,.39f);
        // Closed feet are 186 mm below the mass centre. The crossing
        // stick meets both claws and rests on the basket's crosspiece.
        Vec branch=step(seat,above,-.2095f);
        stick(step(branch,grip,-.182f),step(branch,grip,.182f),.0165f,.327f);
        float near=smooth1((40.f-std::sqrt(dot3(seat,seat)))/14.f);
        // The basket is woven in tilted courses, each twig slightly
        // sprung where its two neighbours cross. A softer lining and
        // live shoots near the fork break up the repeating outer edge.
        for(int k=0;k<57;k++){
            float angle=seed+k*2.39996323f;
            Vec dir=step(scale(side,std::cos(angle)),axis,std::sin(angle));
            Vec tangent=cross3(above,dir);
            float level=float(k%8)/7;
            float deep=level*(.854f+.079f*std::sin(k*3.713f));
            float r=half*(.46f+.58f*deep);
            Vec point=step(step(bowl,dir,r),above,.084f*level+.037f);
            float length=.128f+.066f*std::cos(k*2.71f);
            float tint=.485f+.421f*std::cos(k*3.831f);
            float width=.007f+.004f*tint;
            Vec a=step(step(point,tangent,-length),above,.029f*std::sin(k*2.167f));
            Vec b=step(step(point,tangent,length),above,.043f*std::cos(k*2.17f));
            Vec middle=step(point,dir,.009f+.012f*level);
            stick(a,middle,width,tint);stick(middle,b,width,tint*.94f);
            if(k<11)stick(step(bowl,side,-.11f),point,.012f,.483f);
            if(near>.001f){
                Vec fiber=step(b,dir,.064f);
                patch(a,fiber,step(scale(above,.8f),dir,.6f),.007f,.001f,
                      {.26f,.13f,.051f},{.16f,.091f,.041f},near*fade,tint,10);
            }
        }
        if(near>.001f){
            for(int k=0;k<11;k++){
                float angle=seed+k*2.39996323f;
                Vec dir=step(scale(side,std::cos(angle)),axis,std::sin(angle));
                Vec wing=cross3(above,dir);
                Vec p=k<6?blend(elbow,brace,.13f+k*.117f):blend(brace,tips[k&1],.113f*(k-5));
                if(ties){
                    Vec knot=step(blend(elbow,brace,.39f),lean,.056f);
                    if(k<6)p=k<3?blend(elbow,knot,.18f+.27f*k):blend(knot,brace,.17f+.29f*(k-3));
                    else p=k<9?blend(brace,lower,.21f+.283f*(k-6)):blend(lower,head,.286f+.391f*(k-9));
                }
                Vec q=step(step(p,dir,.25f+.147f*std::sin(angle*1.711f)),above,.113f);
                Vec end=step(step(q,above,.16f+.081f*std::cos(k*1.316f)),dir,.129f);
                if(ties){
                    Vec wind=currentWind.grass(p,dir,wing);
                    q=step(q,wind,.064f);
                    end=step(end,wind,.196f);
                }
                stick(p,q,.019f,.433f,near);stick(q,end,.011f,.306f,near);
                for(int j=0;j<12;j++){
                    float a=float(j)/12;
                    auto from=blend(q,end,a);
                    Vec edge=step(step(from,dir,.097f),wing,(j&1?.117f:-.117f)*(1.08f-.36f*a));
                    edge=step(edge,above,.094f*a-.046f+.033f*std::sin(angle*3.11f+j));
                    if(ties){
                        float scale=.93f+.27f*std::sin(1.773f*(j+k));
                        edge=blend(from,edge,1.f+.31f*scale);
                        patch(from,edge,dir,.021f*scale,.041f*scale,{.052f,.122f,.037f},{.221f,.385f,.118f},
                              near*fade,angle+j,3,0.f,1.f,{},{},k%2?1:5);
                    }else patch(from,edge,dir,.019f,.022f,{.043f,.088f,.024f},{.133f,.229f,.081f},
                          near*fade,angle+j,3);
                }
            }
        }
    }
    void kite(const rookery::Site& site,const rookery::State& q,int i,Vec offset){
        auto world=[&](rookery::P p){return wingVec(site.world(p));};
        Vec above=wingVec(site.up);
        Vec center=add(offset,world(q.p));
        float distance=std::sqrt(dot3(center,center));
        float opacity=smooth1((188.f-distance)/57.f);
        float seed=float((i+site.offset)%7)/7.f;
        Vec x=world({1,0,0}),z=world({0,0,1});
        auto& roost=site.bough[i];
        Vec perch=add(offset,world(roost.nest));
        Vec root=add(offset,world(roost.stem));
        Vec east=unit(cross3(Vec{0,1,0},above));
        double a=.96*view.preciseTime();
        root=step(root,east,roost.cross*std::sin(a)+roost.sway*(std::cos(a)-1.f));
        float range=std::sqrt(dot3(perch,perch));
        Vec rest=unit(world({-roost.nest.z*site.hand,0,roost.nest.x*site.hand}));
        // Keep the entire support at least as visible as a resting
        // bird. A long bank fork can cross a worker boundary alone.
        Vec stalk=diff(root,perch);
        float reach=std::max(5.64f,.87f+std::sqrt(dot3(stalk,stalk)));
        if(range<188.f){
            Vec ties[2];
            bool ledge=roost.cross==0.f&&roost.sway==0.f;
            if(ledge)for(int j=0;j<2;j++){
                ties[j]=add(offset,world(roost.ties[j]));
                Vec delta=diff(ties[j],perch);
                reach=std::max(reach,.87f+std::sqrt(dot3(delta,delta)));
            }
            bool visible=!outside(perch,reach);
            // A bank tree outside the worker can still shade a receiver
            // inside it. All workers build the same solar branch list.
            if(visible||(ledge&&range<127.f&&dapple.light>0.f)){
                // This worker may have finished on a different tree.
                // Neither the last crown projection nor its moisture
                // belongs to the branch carrying this particular nest.
                float saved=stress;
                bool cast=projecting;
                stress=roost.aridity;projecting=false;
                reedbed(root,perch,z,x,above,seed,smooth1((188.f-range)/57.f),
                        unit(cross3(above,rest)),ledge?ties:nullptr,visible);
                stress=saved;projecting=cast;
            }
        }
        if(opacity<.001f)return;
        float speed=rookery::length(q.v);
        Vec path=world(q.v);
        float ext=q.spread,fold=1-ext;
        Vec motion=step(path,rest,std::max(0.f,2.38f-speed));
        Vec forward=unit(step(motion,above,.51f*fold));
        Vec flat=unit(cross3(above,forward)),base=cross3(forward,flat);
        float cs=std::cos(q.bank),sn=std::sin(q.bank);
        Vec side=step(scale(flat,cs),base,-sn),roof=step(scale(base,cs),flat,sn);
        auto local=[&](float a,float b,float c){
            return step(step(scale(side,a),roof,b),forward,c);
        };
        auto point=[&](float a,float b,float c){return add(center,local(a,b,c));};
        int skin=int(plumage.size());

        auto bodyPart=[&](Vec p,Vec axis,float radius,float length,int kind){
            addBlade(view,p,axis,radius,length,opacity,float(skin),kind);
        };
        bool visible=!outside(center,1.671f);
        float power=q.power,phase=q.phase;
        // A delayed wrist, flexing outer primaries and the dynamic bank
        // angle tilt the actual lifting surfaces about the spine.
        float flex=std::sin(phase);
        float dihedral=.184f+.873f*power*flex+.044f*std::sin(phase*.5f);
        float outer=.071f+.978f*power*std::sin(phase-.612f);
        float finger=.158f+1.173f*power*std::sin(phase-1.08f);
        Vec wrist[2],tips[2];
        constexpr Vec midnight{.027f,.069f,.103f},glacier{.119f,.582f,.67f};
        constexpr Vec warm{.927f,.421f,.097f},bone{.881f,.818f,.659f};
        Vec back=blend(midnight,glacier,.21f+.191f*seed);
        Vec cover=blend(warm,bone,seed);
        for(int s=0;s<2;s++){
            float hand=s?1.f:-1.f;
            Vec tipAxis=local(hand*std::cos(finger),std::sin(finger),0);
            Vec shoulder=local(hand*.048f,.031f,.033f);
            Vec elbow=step(shoulder,local(hand*(.314f*std::cos(dihedral)*ext+.053f*fold),
                           .314f*std::sin(dihedral)*ext+.028f*fold,-.064f-.089f*fold),1.f);
            wrist[s]=add(elbow,local(hand*(.302f*std::cos(outer)*ext+.008f*fold),
                             .302f*std::sin(outer)*ext-.071f*fold,.152f-.027f*fold));
            Vec tip=step(step(wrist[s],tipAxis,.437f),forward,-.083f);
            tips[s]=blend(local(hand*.047f,-.044f,-.377f),tip,ext);
            if(!visible)continue;
            Vec arm=add(center,shoulder),bend=add(center,elbow),joint=add(center,wrist[s]);
            Vec chord=unit(step(forward,roof,.087f*seed));
            Vec armSide=unit(step(scale(chord,ext),roof,fold));
            auto curve=[&](float t){
                Vec a=blend(arm,bend,t),b=blend(bend,joint,t);
                Vec v=step(blend(a,b,t),roof,.137f*ext*t*(1-t));
                return step(v,forward,.053f*t*(t-.5f));
            };
            auto width=[&](float t){
                return (.048f+.024f*t)*fold+(.118f+.021f*std::sin(t*3.14f)-.022f*t)*ext;
            };
            Vec edge=curve(0);
            constexpr int panels=9;
            auto edging=[&](float t){
                return blend(back,blend(glacier,cover,.339f+.27f*seed),
                         .53f*std::sin(t*2.83f)+.14f*seed);
            };
            for(int j=0;j<panels;j++){
                float h=float(j)/panels,t=float(j+1)/panels;
                Vec next=curve(t);
                patch(edge,next,armSide,width(h),width(t),edging(h),edging(t),opacity,seed,9,h,1.f/panels);
                edge=next;
            }
            // The broad lifting surface sits under overlapping rows of
            // graded coverts. The longest secondaries close behind the wrist.
            float near=smooth1((34.f-distance)/16.f);
            for(int j=0;j<15;j++){
                float h=(j+.37f)/15.1f;
                Vec base=curve(h);
                Vec aim=unit(diff(curve(h+.02f),curve(h-.02f)));
                Vec edgeSide=unit(blend(roof,aim,ext));
                float curl=.044f*std::sin(h*4.79f)*ext;
                Vec end=step(step(step(base,forward,-(.232f+.089f*h)*ext-.151f*fold),roof,
                       -.036f-.021f*h-.027f*power*flex+curl),side,hand*.094f*ext);
                Vec from=step(base,armSide,-.051f*ext);
                Vec tipColor=blend(back,bone,.419f+.203f*std::sin(3.43f*h));
                patch(from,end,edgeSide,.029f,.038f,cover,tipColor,opacity,seed+.34f*h,10);
                if(near>.001f){
                    float spread=.024f+.012f*ext;
                    for(float face:{-1.f,1.f}){
                        Vec top=step(base,roof,face*.013f);
                        Vec low=step(end,roof,face*.009f);
                        float k=.074f+.91f*ext;
                        Vec nape=step(top,armSide,width(h)*.71f);
                        Vec tip=blend(top,low,.51f+.141f*h+.112f*std::sin(j*3.41f+seed));
                        Vec barred=blend(edging(h),cover,.288f+.091f*std::sin(j*3.79f));
                        float rich=opacity*near*k;
                        patch(nape,tip,edgeSide,spread,.041f,edging(h),barred,rich,seed-j*.17f,10);
                        Vec tip2=step(blend(top,low,.238f+.046f*std::sin(h*21.81f)),roof,face*.017f);
                        patch(nape,tip2,edgeSide,spread,.034f,back,edging(h),rich,seed+j*.15f,10);
                    }
                }
            }
            // Distal vanes fan apart in a crescent. At rest the wrist
            // hinges upward and the fan lies flat against the flanks.
            for(int j=0;j<11;j++){
                float h=float(j)/10;
                Vec start=step(joint,armSide,(.104f-.208f*h)*(.51f+.49f*ext));
                float span=.494f+.069f*std::sin(4.371f*h)-.193f*h*h;
                Vec end=step(start,tipAxis,span);
                end=step(end,forward,.037f-.303f*h);
                end=step(end,roof,.084f-.175f*h+.047f*power*std::sin(phase-1.48f+1.002f*h));
                end=step(end,side,hand*.041f*std::sin(h*4.391f));
                Vec folded=point(hand*(.081f-.022f*h),.021f-.094f*h,-.382f+.148f*h);
                end=blend(folded,end,ext);
                Vec light=blend(cover,bone,.44f-.266f*h);
                Vec dark=blend(back,midnight,.87f-.49f*h);
                float vane=.046f+.013f*h;
                // The outer webs arch under load and twist on the
                // upstroke. Match the tip taper across the shared edge.
                Vec t=step(blend(start,end,.56f),roof,ext*(.043f+.059f*power*std::sin(phase-.73f)));
                t=step(t,forward,.023f*ext);
                Vec bridge=blend(light,dark,.536f);
                patch(start,t,armSide,.031f,vane,light,bridge,opacity,1.38f+seed+.136f*j,10,0.f,.56f);
                patch(t,end,armSide,vane,vane*.91f,bridge,dark,opacity,1.38f+seed+.136f*j,10,.56f,.44f);
                if(near>.001f){
                    Vec shortTip=blend(start,t,.435f+.184f*h);
                    Vec leading=step(start,roof,.019f);
                    patch(leading,step(shortTip,roof,.014f),armSide,.027f,.0361f,back,
                          blend(cover,bone,.618f),opacity*near*ext,seed+j*.58f,10);
                }
            }
        }
        castKite(site,q.p,center,forward,wrist,tips,opacity,ext);
        if(!visible)return;
        float look=.216f*fold*float(std::sin(view.preciseTime()*2.39+i+seed))+.111f*q.bank;
        Vec gaze=unit(step(step(forward,side,look),roof,-.089f-.137f*fold));
        Vec face=unit(cross3(roof,gaze));
        Vec headPoint=local(0,.039f+.065f*fold,.219f-.038f*fold);
        Vec head=add(center,headPoint);
        Vec neck=unit(step(forward,roof,.153f+.53f*fold));
        float breath=.0017f*float(std::sin(view.preciseTime()*6.173+seed*3.1+.237*std::sin(phase)));
        plumage.push_back({forward,side,roof,neck,headPoint,gaze,seed,fold,breath});
        bodyPart(center,forward,.233f,.374f,25);
        Vec bill=unit(step(gaze,roof,-.264f));
        bodyPart(step(head,gaze,.076f),bill,.023f,.057f,27);
        bodyPart(step(step(head,gaze,.106f),roof,-.01f),bill,.014f,.042f,27);
        bodyPart(step(step(head,gaze,.136f),roof,-.024f),unit(step(bill,roof,-.56f)),.006f,.014f,30);
        for(float hand:{-1.f,1.f}){
            Vec eye=step(step(step(head,face,hand*.059f),gaze,.035f),roof,.011f);
            Vec iris=unit(step(scale(face,hand),gaze,.49f));
            bodyPart(eye,iris,.013f,.009f,28);
            bodyPart(step(eye,iris,.006f),iris,.0097f,.0041f,29);
            bodyPart(step(eye,iris,.009f),iris,.0066f,.0033f,28);
            Vec crest=step(step(head,roof,.057f),side,hand*.019f);
            for(int j=0;j<4;j++){
                Vec a=step(crest,roof,.002f*j);
                Vec b=step(step(step(a,gaze,-.148f+.023f*j),side,hand*(.039f-.003f*j)),roof,.018f+.002f*j);
                patch(a,b,side,.014f,.012f,back,j?back:warm,opacity,seed,10);
            }
            Vec foot=point(hand*.038f,-.044f-.092f*fold,-.143f+.104f*fold);
            Vec leg=unit(step(scale(roof,-1.f),forward,-2.61f*ext));
            bodyPart(foot,leg,.009f,.052f,30);
            Vec claw=step(foot,leg,.046f);
            bodyPart(claw,forward,.009f,.035f,30);
            for(int toe=-1;toe<=1;++toe){
                Vec finger=unit(step(forward,side,.34f*toe));
                bodyPart(step(claw,finger,.024f),finger,.0039f,.026f,30);
            }
        }
        // Split tail spreads under load and opposes the roll of the wings.
        Vec rudder=unit(step(side,roof,-.33f*q.bank));
        float f=.037f+.081f*power*std::sin(phase-.256f);
        for(int j=-5;j<=5;j++){
            float h=float(j)*.2f;
            float radius=.286f+.142f*std::pow(h,4.f);
            Vec a=point(.034f*h,.009f,-.149f);
            Vec b=point(h*(.044f+ext*(.139f+.078f*power)),f+.04f*h*h,-radius-.148f);
            patch(a,b,rudder,.027f,.034f,back,j==-5||j==5?warm:bone,opacity,seed+h,11);
        }
    }
    void gliders(const Camera& c){
        birds.clear();plumage.clear();
        for(size_t id=0;id<std::size(rookery::sites);id++){
            const auto& site=rookery::sites[id];
            Vec off{float(site.origin[0]-c.nearEye[0]*1.e6),
                    float(site.origin[1]-c.nearEye[1]*1.e6),
                    float(site.origin[2]-c.nearEye[2]*1.e6)};
            if(dot3(off,off)>251.f*251.f)continue;
            auto group=flight(int(id),c.preciseTime());
            const auto& current=occupiedSite(int(id));
            for(int i=0;i<rookery::brood;i++)kite(current,group[i],i,off);
        }
    }
