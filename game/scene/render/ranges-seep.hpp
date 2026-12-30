#pragma once
// Included by terrain.hpp in namespace peri::geo after brook.hpp and before ranges-beach.hpp. Where water comes out of a wall cut by ice it runs down
// and leaves a dark track: every track begins at a point of the wall, is widest there and thins out downward. Widths and lengths differ widely.
// A function of the place alone (coordinates on the planet, height over the sea, direction of the slope), so near and far and every player agree.
namespace newland {
struct Seep {F dark=F(0.f),beside=F(0.f);};      // the track itself; the damp strip along it
inline F between(F a,F b,F t){return ease(sat((t-a)/(b-a)));}
inline F chance(F a,F b,float salt){      // 0..1 for a pair of whole numbers
    F x=frac(a*.1031f+salt*.0713f),y=frac(b*.1030f+salt*.0937f),z=frac((a+b)*.0973f+salt*.0519f);
    const F d=x*(y+33.33f)+y*(z+33.33f)+z*(x+33.33f);x=x+d;y=y+d;z=z+d;
    return frac((x+y)*z);
}
// u,v,h: metres in the land and over the sea; gu,gv: the slope there; wide: spacing of the tracks, tall: how far apart they begin one under the other.
inline Seep seep(F u,F v,F h,F gu,F gv,F footprint,float wide,float tall,float salt,F ragged){
    Seep o;F sum(1.e-5f);
    const F g=1.f/hi(1.e-4f,sqrtF(gu*gu+gv*gv)),cu=(0.f-gv)*g,cv=gu*g;
    for(int k=0;k<8;k++){      // tracks are laid out along eight fixed directions; a face takes the nearest two
        const float t=float(k)*.39269908f,a=std::cos(t),b=std::sin(t);
        const F w=smooth(.9238f,.985f,absF(cu*a+cv*b));if(!any(w>0.f))continue;
        const F x=(u*a+v*b)*(1.f/wide),i=floorF(x);F dark(0.f),beside(0.f);const float own=salt+float(k)*7.f;
        for(int n=-1;n<=1;n++){
            const F c=i+float(n),y=h*(1.f/tall)+chance(c,F(3.f),own),row=floorF(y);
            for(int m=0;m<2;m++){
                const F j=row+float(m),s=chance(c,j,own+51.f),off=absF(x-c-.5f-.7f*(s-.5f)-.10f*ragged),soft=footprint*(.6f/wide);
                if(!any(off+.07f*ragged<2.3f*(.0851f+.3001f*s*s*s)+soft+.0501f))continue;
                const F q=chance(c,j,own+23.f),r=chance(c,j,own+37.f);
                const F bunch=floorF(c*.2f+.9f*chance(j,F(5.f),own)),wet=chance(bunch,j,own+71.f),p=.93f*chance(bunch,j,own+11.f)+.07f*s;      // neighbours come out of one ledge
                const F top=j+.85f*p,length=.22f+.78f*q*q,down=(top-y)/length;
                const auto runs=(down>0.f)&(down<1.f)&(r<sel(wet<.42f,F(.88f),F(.07f)));if(!any(runs))continue;
                const F half=(.035f+.30f*s*s*s+.05f*q)*(1.f-.62f*down)*(.45f+.55f*smooth(0.f,.10f,down));
                const F fade=smooth(0.f,.10f,down)*sq(1.f-down)*(1.35f-.35f*sq(1.f-down));
                dark=hi(dark,mask(fade*between(half+soft+.012f,half*.55f-soft,off+.05f*ragged),runs));
                beside=hi(beside,mask(fade*between(half*2.3f+soft+.05f,half*.8f,off+.07f*ragged),runs));
            }
        }
        o.dark=o.dark+w*dark;o.beside=o.beside+w*beside;sum=sum+w;
    }
    o.dark=o.dark/sum;o.beside=o.beside/sum;return o;
}
// The same three sizes for the rock (a packet of rays) and for the tree (one place): dark tracks broad and narrow, and rust.
struct Tracks {F dark=F(0.f),beside=F(0.f),rust=F(0.f);};
inline Tracks tracks(F u,F v,F h,F gu,F gv,F footprint,F ragged){
    const Seep a=seep(u,v,h,gu,gv,footprint,170.f,520.f,1.f,ragged),b=seep(u,v,h,gu,gv,footprint,46.f,230.f,2.f,ragged),c=seep(u,v,h,gu,gv,footprint,74.f,170.f,3.f,ragged);
    Tracks o;o.dark=hi(a.dark,.5f*b.dark);o.beside=hi(a.beside,.6f*b.beside);o.rust=c.dark*(1.f-.6f*o.dark);return o;
}
// Anywhere on the planet, without a list of lands: coordinates on the six faces of a cube around it, in metres. p: from the foot of the frame's eye.
// The way from the eye's own coordinate is exact, so the tracks stay where they are when the eye moves.
inline Tracks tracks(const Frame& f,V p,V slope,F height,F footprint,F ragged){
    Tracks best;
    const auto& x=f.crust.xyz;constexpr double R=1.e7;
    const F at[3]={F(float(x[0]))+p.x,F(float(x[1]))+p.y,F(float(x[2]))+p.z},step[3]={p.x,p.y,p.z},lean[3]={slope.x,slope.y,slope.z};
    for(int a=0;a<3;a++){
        const int b=(a+1)%3,c=(a+2)%3;const F deep=absF(at[a]);
        const auto mine=(deep*1.000001f>absF(at[b]))&(deep*1.000001f>absF(at[c]));
        if(std::abs(x[a])<.3*R||!any(mine))continue;
        const double p0=x[b]/x[a],q0=x[c]/x[a];const F over=float(R)/at[a];
        const F U=F(float(p0*R))+(step[b]-float(p0)*step[a])*over,W=F(float(q0*R))+(step[c]-float(q0)*step[a])*over;
        const F gu=lean[b]-float(p0)*lean[a],gv=lean[c]-float(q0)*lean[a];
        const Tracks t=tracks(U,W,height,gu,gv,footprint,ragged);
        best.dark=sel(mine,t.dark,best.dark);best.beside=sel(mine,t.beside,best.beside);best.rust=sel(mine,t.rust,best.rust);
    }
    return best;
}
}
