#pragma once
// How a lava lake (lakes.hpp) looks. New crust forms where melt wells up on one side, drifts across as dark plates and sinks at the other side. The plates pull apart along narrow seams:
// there the melt shows. Fresh crust is thin and broken small, old crust hangs together in large plates. Gas breaks through near the sinking edge. The melt lights the walls round it,
// and a dark glazed band with lines shows how high it has stood. Inside peri::geo.
namespace lakes {
// Plates: cells round scattered points, large ones beside small ones. Returns the distance to the nearest joint in cells, a number for the plate and one for the joint.
inline F plates(F x,F y,double moved,uint32_t salt,F& one,F& joint){
    const double whole=std::floor(moved);const F u=x-float(moved-whole),i=floorF(u),j=floorF(y),fu=u-i,fv=y-j;const I bi=addi(toI(i),ivec(-int32_t(int64_t(whole)))),bj=toI(j);
    F first(9.f),second(9.f),other(0.f);one=F(0.f);
    for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++){
        const I h=hash(addi(addi(muli(addi(bi,ivec(a)),0x1f123bb5),muli(addi(bj,ivec(b)),0x5a3b9c71)),ivec(int(salt))));
        const F s=sqrtF(sq(float(a)+.12f+.76f*igneous::flows::piece(h,0)-fu)+sq(float(b)+.12f+.76f*igneous::flows::piece(h,8)-fv))-.34f*igneous::flows::piece(h,20);
        const F own=igneous::flows::piece(h,16);const Mask near=s<first,next=s<second;other=sel(near,one,sel(next,own,other));second=sel(near,first,lo(second,s));one=sel(near,own,one);first=lo(first,s);
    }
    joint=(one+other)*7.31f;joint=joint-floorF(joint);
    return (second-first)*.55f;
}
IN_ROCKS void crust(const Frame& frame,const Intersection& hit,V d,V ng,F footprint,F h,F visibility,F terminator,V& c)
#ifdef PART_ROCKS
{
    for(unsigned todo=frame.melt.touched(hit.dp);todo;todo&=todo-1){
        const Near& q=frame.melt.list[__builtin_ctz(todo)];const Pit& p=q.pit;const V away=hit.dp-V(q.to);if(!any(dot(away,away)<q.far*q.far))continue;
        F east,north,a,b;const F out=Field::shore(q,away,east,north,a,b);
        const F over=h-float(p.level);const Mask close=(out<p.wall)&(over<4.f*p.wall);if(!any(close))continue;
        const float R=p.radius;const V hot=igneous::incandescent(F(1388.f))*3.05f,melt=hot*hot;
        const F width=footprint*(1.f/hi(.12f,-dot(d,hit.up)));      // along the surface, on the far side of a lake seen flat
        const F on=mask(smooth(.6f,-.6f,out/hi(F(.7f),footprint)),close);
        if(any(on>0.f)){
            const F x=east*p.way[0]+north*p.way[1],y=north*p.way[0]-east*p.way[1],age=sat(.5f+.5f*x*(1.f/R));
            const float size=2.7f*std::sqrt(R),speed=.12f+.016f*std::sqrt(R),small=size*.27f,gap=std::min(1.f,size*(1.f/55.f));      // in a small pit seams are narrow too
            // Joints of torn crust are not straight.
            const F bx=x+size*(.085f*sine(y*(5.3f/size)+1.3f)+.035f*sine(y*(17.f/size)+x*(3.f/size))+.016f*sine(y*(41.f/size)-x*(23.f/size))),by=y+size*(.085f*sine(x*(4.7f/size)-float(std::fmod(frame.exposure*speed*4.7/size,6.283185307)))+.035f*sine(y*(13.f/size))+.016f*sine(y*(37.f/size)+1.1f));
            F tone,bit,wide,thin;const double way=frame.exposure*speed;
            const F big=plates(bx/size,by/size,way/size,p.key,tone,wide)*size,part=plates(bx/small,by/small,way/small,p.key+0x35u,bit,thin)*small;
            const auto line=[&](F away,F w){w=w*gap;const F s=w+.45f*width;return sq(bell(away*(.75f/s)))*(w/s);};
            const F young=smooth(.48f,.03f,age);
            // Most joints of old crust have frozen shut; a few tear on. Where it is young nearly all stand open.
            const F torn=ease(sat((wide-.86f+.75f*young)/(.14f+.40f*young))),faint=ease(sat((thin-.75f+.70f*young)/(.25f+.70f*young)));
            F open=line(big,.22f+.75f*young+.75f*torn)*(.05f+.95f*torn)*(.55f+.45f*bit);
            open=hi(open,line(part,.08f+.50f*young)*young*faint*.9f);
            // Where it wells up the crust is gone in wide lanes; where it sinks it bends down along the wall and the melt boils up beside it.
            open=hi(open,smooth(.07f,.0f,age+.05f*(tone-.5f)+.07f*(bit-.5f))*(.16f+.50f*smooth(.36f,.04f,part/small)));
            const F rim=smooth(.50f,.95f,age);open=hi(open,line(out+1.2f,.35f+2.1f*rim+1.1f*rim*bit)*(.35f+.65f*rim));
            // Bubbles: a dome of a few metres swells, tears and falls back within a second.
            const float cell=26.f;const F gx=x*(1.f/cell),gy=y*(1.f/cell),ci=floorF(gx),cj=floorF(gy);const I at=hash(addi(addi(muli(toI(ci),0x1f123bb5),muli(toI(cj),0x5a3b9c71)),ivec(int(p.key^0x77u))));
            const F beat=F(4.f)+7.f*igneous::flows::piece(at,0);const F turn=F(float(std::fmod(frame.exposure,46200.)))/beat+igneous::flows::piece(at,8),n=floorF(turn),since=(turn-n)*beat;const I shot=hash(addi(at,toI(n)));
            const F often=smooth(.60f,.97f,age),there=mask(smooth(1.05f,.0f,since)*smooth(0.f,.12f,since),igneous::flows::piece(shot,0)<often*.24f);
            if(any(there>0.f)){const F r=(1.2f+4.6f*igneous::flows::piece(shot,8))*(.45f+.75f*sat(since*2.2f)),s=sqrtF(sq((gx-ci-.3f-.4f*igneous::flows::piece(shot,16))*cell)+sq((gy-cj-.3f-.4f*igneous::flows::piece(shot,4))*cell));const F disc=smooth(1.f,-1.f,(s-r)/(.8f+.5f*width))*smooth(1.4f,.5f,width/r);open=hi(open,disc*there*(.55f+.45f*smooth(.5f,1.f,s/r)));}
            open=sat(open);
            const V skin=igneous::incandescent(F(985.f)-F(190.f)*sqrtF(age)+60.f*(tone-.5f))*3.05f;
            const F mu=dot(hit.up,key());const auto gas=spectral::Vesper::mixture(volcanism::Sheet{});const F high=hi(0.f,h*1.e-6f-spectral::Vesper::datum);
            const V beam=spectral::Vesper::sunlight(gas,high,mu)*(sat(mu)*visibility*terminator),air=spectral::Vesper::ambient().light(high,mu)*.781f+V(.035f,.023f,.019f);
            // Black glass with a grey, wrinkled skin. Flat, so it mirrors the bright air near the horizon.
            // The skin is dragged into folds, each piece its own way, and pushed up in ridges along the joints.
            const F u=x*(bit-.5f)+y*(tone-.5f),v=y*(bit-.5f)-x*(tone-.5f),long1=1.f/hi(.2f,sqrtF(sq(bit-.5f)+sq(tone-.5f)));
            const F ropes=smooth(3.f,.6f,width)*.30f*smooth(.13f,.02f,part/small)*sine(part*(54.f/small)+3.f*bit)
                +(smooth(1.6f,.4f,width)*.10f*sine(u*long1*1.5f+1.3f*sine(v*long1*.31f+5.f*bit)+4.f*tone)+smooth(.42f,.1f,width)*.08f*sine(u*long1*6.3f+1.7f*sine(v*long1*.83f+9.f*tone)+2.f*sine(u*long1*1.9f)))*(.2f+1.1f*sat(sine(u*long1*.23f+3.f*bit)+sine(v*long1*.19f+7.f*tone))),flat=sat(-dot(d,hit.up)),sheen=(.035f+.32f*pow4(1.f-flat)*(1.f-flat))*(1.f+1.6f*ropes);
            const V stone=V(.034f,.032f,.034f)*(.72f+.55f*tone+.25f*bit+ropes);
            const V day=((beam+air)*stone+air*(sheen*(.6f+.4f*tone)))*shadeworld::watts();
            const V all=day*(1.f-open)+skin*skin*(1.f-open)+melt*(V(1.f,.55f,.34f)*(1.f-open)+V(1.f)*open)*open;      // thinner melt is cooler and redder
            c=sel(on>.999f,V(sqrtF(all.x),sqrtF(all.y),sqrtF(all.z)),[&]{const V m=mix(c*c,all,on);return V(sqrtF(m.x),sqrtF(m.y),sqrtF(m.z));}());
        }
        const F wall=mask(sat(1.f-on),close&(out>-1.f));
        if(any(wall>0.f)){
            // Glaze and lines up to where it has stood.
            const float stood=.34f*p.wall;const F u=over*(1.f/stood),lines=.5f+.5f*sine(u*37.f+2.f*sine(u*9.f)),seen=smooth(.12f*stood,.03f*stood,footprint);
            // One flow is darker than the next.
            F tall,bend;const F layer=Field::firm(p,Field::pile(p,over,east,north,false,tall,bend))-.5f;c=c*(1.f+.42f*wall*layer*smooth(.35f,.1f,footprint/tall)*smooth(1.f,.96f,out*(1.f/p.wall)));
            const F band=smooth(1.03f,.97f,u)*smooth(1.f,.96f,out*(1.f/p.wall));c=c*(1.f-wall*band*(.42f-.20f*lines*seen));
            // Light of the melt: about a tenth of it lies open.
            const V in=V(q.east)*(a*-1.f)+V(q.north)*(b*-1.f);const F face=sat(.75f*dot(ng,in)+.10f),near=R/(R+1.6f*hi(0.f,over)+.8f*hi(0.f,out));
            const V red=melt*V(.075f,.050f,.040f)*(.105f*face*near)*wall;const V sum=c*c+red;c=V(sqrtF(sum.x),sqrtF(sum.y),sqrtF(sum.z));
        }
    }
}
#else
;
#endif
}
