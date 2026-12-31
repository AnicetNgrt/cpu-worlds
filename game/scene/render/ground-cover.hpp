#pragma once
// The living ground beyond the blades: what covers the land from some ten metres to the horizon. Inside peri::geo::forestFloor, which gives the heaps.
// One state for each spot: how close the plants stand, how tall, how fresh. It follows from causes that lie there: the share of plants and the drought of the map,
// the hollows and rises of the ground, its slope, and colonies, in which one kind of one age has spread over some metres or tens of metres.
// What a pixel can show of it are tufts and shrubs as bodies: domes at fixed places of the planet that hide each other and the soil between them, lit by the sun and
// with a shadow. What it cannot show goes into the mean colour, which is the same at every distance. No colour is drawn by lot: only the state changes it.
namespace groundCover {
// The ground in a plane of the planet's axes, whichever lies flattest. Lengths along the ground are true: ku, kv give the third axis.
struct Chart {
    const Frame& f;V p;Mask onX,onY;F ku,kv;I side;
    Chart(const Frame& frame,V at,V up):f(frame),p(at){
        const F ax=absF(up.x),ay=absF(up.y),az=absF(up.z);onX=(ax>ay)&(ax>az);onY=ay>az;
        const F over=third(up);ku=0.f-first(up)/over;kv=0.f-second(up)/over;side=toI(sel(onX,F(1.f),sel(onY,F(2.f),F(3.f))));
    }
    F first(V q)const{return sel(onX,q.y,sel(onY,q.z,q.x));}
    F second(V q)const{return sel(onX,q.z,sel(onY,q.x,q.y));}
    F third(V q)const{return sel(onX,q.x,sel(onY,q.y,q.z));}
    // A direction along the ground as two numbers: the product with a way (x, y) in the plane is the true product along the ground.
    void flat(V q,F& a,F& b)const{const F w=third(q);a=first(q)+ku*w;b=second(q)+kv*w;}
    struct Place {F x,y;I i,j;};      // part and number of the cell
    Place cell(float metres,F du=F(0.f),F dv=F(0.f))const{
        const float inv=1.f/metres;F part[3];I whole[3];const F at[3]={p.x,p.y,p.z};
        for(int k=0;k<3;k++){const double q=f.crust.xyz[k]/double(metres),w=std::floor(q);part[k]=at[k]*inv+F(float(q-w));whole[k]=ivec(int(int64_t(w)&0xfffffff));}
        const auto pick=[&](const I (&a)[3],int x,int y,int z){return _mm512_mask_blend_epi32(onX,_mm512_mask_blend_epi32(onY,a[z],a[y]),a[x]);};
        const F u=first(V(part[0],part[1],part[2]))+du*inv,v=second(V(part[0],part[1],part[2]))+dv*inv,a=floorF(u),b=floorF(v);
        return {u-a,v-b,addi(pick(whole,1,2,0),toI(a)),addi(pick(whole,2,0,1),toI(b))};
    }
    I name(I i,I j,int salt)const{return hash(addi(addi(muli(i,0x1f123bb5),muli(j,0x5a3b9c71)),addi(muli(side,0x3d4d51cb),ivec(int(unsigned(salt)*0x2545f491u)))));}
};
inline F lot(I h,int bit){return toF(_mm512_and_si512(shr(h,bit),ivec(255)))*(1.f/255.f);}
// Colonies: each spreads from its own middle until it meets the next; the border is as wide as plants of two kinds mix. Two numbers of the colony here, -1 to 1.
struct Colony {F age=F(0.f),tall=F(0.f);};
inline Colony colony(const Chart& c,float metres,int salt,F width,F du,F dv){
    Colony o;const F seen=smooth(metres*.7f,metres*.22f,width);if(!any(seen>0.f))return o;
    const auto q=c.cell(metres,du,dv);F sum(0.f);
    for(int n=0;n<9;n++){
        const int a=n%3-1,b=n/3-1;const I h=c.name(addi(q.i,ivec(a)),addi(q.j,ivec(b)),salt);
        const F x=q.x-float(a)-.12f-.76f*lot(h,0),y=q.y-float(b)-.12f-.76f*lot(h,8),z=c.ku*x+c.kv*y;
        F w=1.f/(x*x+y*y+z*z+.035f);w=w*w;w=w*w;sum=sum+w;o.age=o.age+w*(2.f*lot(h,16)-1.f);o.tall=o.tall+w*(2.f*lot(h,24)-1.f);
    }
    sum=seen/sum;o.age=o.age*sum;o.tall=o.tall*sum;return o;
}
struct State {
    F share;        // of the ground under plants
    F fresh;        // -1 cured, 0 as the map has it here on average, 1 lush
    F height;       // times the usual one
    F shrubs;       // share of the plants that is woody
    V plant,soil;   // light they send back, linear, as a mean over whole stands and over open soil
};
inline State state(const Frame& f,const Intersection& hit,const terrestrial::Column& c,const Chart& chart,F grade,F width){
    State o;
    // The land drains from its rises into its hollows.
    const F rise=hit.field.foldRise,high=rise*(1.f/sqrtF(.03f+sq(rise)));
    const Heaps bend=heapGrid(f,hit.dp+V(f.up)*f.clearance,1./9.7,51217);
    F du,dv;chart.flat(bend.slope*30.f,du,dv);du=du*smooth(4.f,1.f,width);dv=dv*smooth(4.f,1.f,width);
    const Colony wide=colony(chart,31.f,711,width,du,dv),small=colony(chart,7.3f,712,width,du*.35f,dv*.35f);
    const F steep=smooth(.25f,.9f,grade);
    o.fresh=hi(-1.f,lo(1.f,.55f*wide.age+.35f*small.age-.42f*high-.30f*steep));
    o.height=1.f+.26f*wide.tall+.22f*small.tall-.30f*high-.35f*steep;
    // Where water is short the plants leave ground open, first on the rises.
    const F mean=sat(c.sward),free=mean*(1.f-mean);
    o.share=sat(mean+free*(.55f*o.fresh+.25f*small.tall));
    const F low=c.guilds.grass+c.guilds.sedges+c.guilds.tundra+c.guilds.scrub;o.shrubs=sat(c.guilds.scrub/hi(.02f,low));
    const V herb=c.herb*c.herb;
    // Lush plants are green and deep, cured ones pale and yellow. The mean of the two stays the colour of the map.
    o.plant=V(herb.x*(1.f-.32f*o.fresh),herb.y*(1.f-.10f*o.fresh),herb.z*(1.f-.22f*o.fresh));
    o.soil=c.soil*c.soil*(1.f+.10f*high);
    return o;
}
// Light sent back from the bodies on this ground, as a factor on that of `state` as a whole. 1 where a pixel is wider than they are.
inline V bodies(const Chart& chart,V up,V bed,V d,const State& s,F pixel,F footprint,F apart,V sun,F day){
    V ahead=d-up*dot(d,up);const F flat=sqrtF(hi(1.e-6f,dot(ahead,ahead)));ahead=ahead*(1.f/flat);
    const F mu=dot(sun,up),down=hi(.02f,dot(bed,ahead)-dot(d,up)/flat);      // how far the eye sinks toward the ground, level or sloping, for each metre along it
    F la,lb,sa,sb;chart.flat(ahead,la,lb);chart.flat(sun,sa,sb);
    // Cells are walked along the axis that the view follows more closely.
    const F ra=chart.first(ahead),rb=chart.second(ahead);const Mask turned=absF(rb)>absF(ra);
    const F major=sel(turned,rb,ra),minor=sel(turned,ra,rb),sign=sel(major<0.f,F(-1.f),F(1.f)),lean=minor/sel(absF(major)<.01f,sign*.01f,major);
    static constexpr struct{float cell,tall;int salt;} size[4]={{.23f,.10f,724},{.55f,.21f,721},{1.31f,.36f,722},{3.4f,.95f,723}};
    // Between the plants lies soil. In a closed sward it is the shaded lower part of the same plants.
    const F closed=smooth(.35f,.90f,s.share);const V low=mix(s.soil,s.plant*.62f,closed),mean=mix(s.soil,s.plant,s.share);
    const F far=1.f/hi(.05f,sqrtF(hi(1.e-4f,1.f-mu*mu)));
    V all(1.f);
    for(int k=0;k<4;k++){
        const float m=size[k].cell,inv=1.f/m;const bool shrub=k==3;
        const F keep=smooth(m*.55f,m*.16f,sqrtF(pixel*footprint))*smooth(m*1.6f,m*.55f,footprint)*apart*(shrub?F(1.f):mix(F(.95f),F(.62f),closed));
        const F chance=shrub?sat(1.5f*s.shrubs*s.share*(1.f-.4f*closed)):sat(.25f+1.05f*s.share)*smooth(.01f,.08f,s.share);
        if(!any((keep>0.f)&(chance>0.f)))continue;
        const F H=size[k].tall*inv*hi(.35f,s.height),back=lo(1.f/down,2.6f/H);
        const auto q=chart.cell(m);
        const F x=sel(turned,q.y,q.x),y=sel(turned,q.x,q.y);const I iu=_mm512_mask_blend_epi32(turned,q.i,q.j),iv=_mm512_mask_blend_epi32(turned,q.j,q.i);
        const F start=sel(sign>0.f,F(1.f),F(0.f)),fp=footprint*inv+.02f,px=pixel*inv+.02f;
        F cover(0.f),tone(0.f),fresh(0.f),top(-1.f),dark(0.f);
        for(int n=0;n<5;n++){
            if(n>1&&!any((keep>0.f)&(back*H>float(n)-1.45f)))break;
            const F i=start-sign*float(n),line=y+(i-x)*lean,j0=floorF(line);
            for(int e=0;e<2;e++){
                const F j=j0+float(e);const I a=addi(iu,toI(i)),b=addi(iv,toI(j));
                const I h=chart.name(_mm512_mask_blend_epi32(turned,a,b),_mm512_mask_blend_epi32(turned,b,a),size[k].salt),g=hash(addi(h,ivec(0x6412b95f)));
                const F alive=sat((chance-lot(h,24))*6.f);if(!any(alive>0.f))continue;
                const F u=x-i-.32f*(2.f*lot(h,0)-1.f),v=y-j-.32f*(2.f*lot(h,8)-1.f),cu=sel(turned,v,u),cv=sel(turned,u,v),z=chart.ku*cu+chart.kv*cv;
                const F big=lot(h,16),R=(.25f+.20f*big)*(.55f+.45f*alive)*(.75f+.25f*s.share),tall=H*(.55f+.75f*big)*alive;
                const F ql=cu*la+cv*lb,q2=cu*cu+cv*cv+z*z,side2=hi(0.f,q2-ql*ql),R2=R*R;
                // An outline of its own: two and three waves round the body.
                const F r=sqrtF(q2+1.e-6f),co=cu/r,si=cv/r,waves=1.f+.16f*((2.f*lot(g,0)-1.f)*(co*co-si*si)+(4.f*lot(g,8)-2.f)*co*si)+.12f*(2.f*lot(g,16)-1.f)*co*(4.f*co*co-3.f)
                    ,c2=co*co-si*si,s2=2.f*co*si,c4=c2*c2-s2*s2,s4=2.f*c2*s2,c8=c4*c4-s4*s4,s8=2.f*c4*s4,c3=c2*co-s2*si,s3=c2*si+s2*co,
                    // Its blades spread from the middle: eleven bundles, as far as a pixel shows them.
                    blade=((c8*c3-s8*s3)*(2.f*lot(h,2)-1.f)+(c8*s3+s8*c3)*(2.f*lot(g,2)-1.f))*smooth(1.f,.35f,px/hi(.02f,.57f*R));
                const F rag=waves+.20f*blade,across=hi(0.f,1.f-side2/hi(1.e-5f,R2*rag*rag));
                // The ray meets the dome z = tall (1 - r^2/R^2) between its near foot and the ground that its top hides.
                const F near=R*sqrtF(across),steep=2.f*back*tall,hidden=sel(steep*near>R2,.5f*steep*across+R2/hi(1.e-4f,2.f*steep),near);
                const F in=sat(.5f+(hidden-ql)/fp)*sat(.5f+(ql+near)/fp)*sat(.5f+(R*rag-sqrtF(side2))/px)*sat(alive*3.f);
                // Its shadow on the ground, soft with its length.
                const F reach=lo(.60f,tall/(hi(.12f,mu)*far)),t=lo(reach,hi(0.f,0.f-(cu*sa+cv*sb)*far));
                const F off=sqrtF(hi(0.f,q2+2.f*t*(cu*sa+cv*sb)*far+t*t)+1.e-6f);dark=hi(dark,sat(.5f+(R*(1.f-.4f*t/hi(.01f,reach))-off)/(fp+.18f))*alive);
                if(!any(in>0.f))continue;
                // Height at which the ray enters: the larger root.
                const F q1=R2/hi(1.e-3f,tall)-2.f*back*ql,q0=q2-R2,aa=back*back,root=sqrtF(hi(0.f,q1*q1-4.f*aa*q0)),zz=hi(0.f,lo(tall,(root-q1)/(2.f*aa)));
                const F hu=cu-la*(zz*back),hv=cv-lb*(zz*back),bend=2.f*tall/R2,gu=hu*bend,gv=hv*bend,nn=1.f/sqrtF(1.f+lo(6.f,gu*gu+gv*gv));
                const F lit=mix(F(1.f),lo(1.7f,hi(0.f,(mu+gu*sa+gv*sb)*nn)/hi(.12f,mu)),.46f*day);
                const F own=lit*(.70f+.42f*zz/hi(1.e-3f,tall))*(.90f+.20f*lot(g,24))*(1.f+.38f*blade*sat(1.6f*r/R)),age=2.f*lot(h,20)-1.f;
                const Mask before=zz>top;
                tone=sel(before,own*in+tone*(1.f-in),tone+own*in*(1.f-cover));fresh=sel(before,age*in+fresh*(1.f-in),fresh+age*in*(1.f-cover));cover=cover+in-cover*in;top=sel(in>.5f,hi(top,zz),top);
            }
        }
        // Means over many such bodies, measured for all heights of the sun, all views and densities (within 3 %): how much of the ground they hide,
        // how bright they are and how much of the rest lies in their shade. So the land is as bright where a pixel shows them as where it does not.
        const F T=back*H,S=H/(hi(.12f,mu)*far),many=hi(0.f,chance-.138f)*sq(.75f+.25f*s.share)*(.473f+.60f*hi(0.f,T-.316f));
        const F whole=1.f-1.f/(1.f+many*(1.f+many*(.5f+many*(1.f/6.f)))),light=.924f+.038f*T/(1.f+T)-(.095f+.223f*H)*mu*day,shaded=chance*sqrtF(chance)*.761f*S/(1.f+2.73f*S);
        const F deep=.52f*day+.10f,shade=deep*dark;
        const V body=shrub?s.plant*V(.52f,.62f,.62f):s.plant,under=shrub?mean:low;
        // Each plant has an age of its own.
        const V drawn=under*((1.f-shade)*(1.f-cover))+V(body.x*(1.f-.20f*fresh),body.y*(1.f-.05f*fresh),body.z*(1.f-.14f*fresh))*tone,usual=under*((1.f-deep*shaded)*(1.f-whole))+body*(whole*light);
        const V part(lo(2.f,drawn.x/hi(1.e-4f,usual.x)),lo(2.f,drawn.y/hi(1.e-4f,usual.y)),lo(2.f,drawn.z/hi(1.e-4f,usual.z)));
        all=all*mix(V(1.f),part,keep);
    }
    return all;
}
// The cover as a factor on the root of the light that the map's own mean of plants and soil sends back here.
inline V tone(const Frame& f,const Intersection& hit,V d,const terrestrial::Column& c,F pixel,F footprint,F metres){
    const V up=hit.up,bed=hit.field.bedGradient;const F grade=sqrtF(hi(0.f,dot(bed,bed)-sq(dot(bed,up)))),width=sqrtF(hi(1.e-8f,pixel*footprint));
    const Chart chart(f,hit.dp,up);const State s=state(f,hit,c,chart,grade,width);
    // Nearer the drawn tufts stand, but few of them where the eye looks down between them.
    const F over=smooth(.20f,.42f,0.f-dot(d,up)),apart=mix(smooth(18.f,45.f,metres),smooth(7.f,14.f,metres),over);
    const V sun=key(),usual=mix(c.soil*c.soil,c.herb*c.herb,sat(c.sward)),seen=mix(s.soil,s.plant,s.share)*bodies(chart,up,bed,d,s,pixel,footprint,apart,sun,smooth(-.01f,.05f,dot(sun,up)));
    const auto root=[](F a,F b){return sqrtF(lo(3.f,a/hi(1.e-4f,b)));};
    return V(root(seen.x,usual.x),root(seen.y,usual.y),root(seen.z,usual.z));
}
} // namespace groundCover
