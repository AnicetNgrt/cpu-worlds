#pragma once
// The ground of Glacia in the live game. Rules: planets/rules/glacia.md. Included inside peri::geo after paleo.hpp.
// The simulated shell gives its height, where hot water broke it (PERI_GLACIA_LAND, planets/live/glacia_map.cpp) and the cracks that worked (PERI_GLACIA_LINES, planets/live/glacia_lines.cpp).
// Here stand the shapes that are finer than its cells of 8 km: ridges and bands along the cracks, belts of ridges where the shell is pressed together, broken fields, and what the wind heaps up.
// Round the places the older land stays, to the last bit, and under the towns of the menu the ground that they were built on. Without the files nothing changes.
#include "lineae.hpp"
namespace glacia {
#include "ice-reserve.hpp"
inline const paleo::Archive atlas(4,8502,11000000,"PERI_GLACIA_LAND","maps/glacia-land.pga");
constexpr double MEAN=planets[4][1],R=11000000.;
constexpr double EDGE=30000.;      // metres over which the new land takes over, from the border of a place
// One more way to cut space into cells: where the frame's own point lies in them. Every ray counts from there, so a millimetre stays a millimetre.
struct Cells {
    Vec at;uint32_t key;float metres;
    void init(double x,double y,double z,float size,uint32_t salt){
        const uint32_t pitch[]={uint32_t(pitchX),uint32_t(pitchY),uint32_t(pitchZ)};const double from[]={x,y,z};float part[3];key=salt;metres=size;
        for(int a=0;a<3;a++){const double q=from[a]/size,whole=std::floor(q);part[a]=float(q-whole);key+=uint32_t(int64_t(whole))*pitch[a];}
        at={part[0],part[1],part[2]};
    }
    I home(V x,V& cell)const{cell=V(floorF(x.x),floorF(x.y),floorF(x.z));return addi(addi(muli(toI(cell.x),pitchX),muli(toI(cell.y),pitchY)),addi(muli(toI(cell.z),pitchZ),ivec(int32_t(key))));}
    static int step(int x,int y,int z){return int(uint32_t(x)*uint32_t(pitchX)+uint32_t(y)*uint32_t(pitchY)+uint32_t(z)*uint32_t(pitchZ));}
    // A smooth swell, -1 to 1.
    template<bool grad> F swell(V p,V& slope)const{
        const V x=V(at)+p*(1.f/metres);V cell;const I h=home(x,cell);const V f=x-cell,e(ease(f.x),ease(f.y),ease(f.z));
        auto c=[&](int k){return toF(shr(hash(addi(h,ivec(step(k&1,k>>1&1,k>>2)))),8))*(2.f/16777215.f)-1.f;};
        const F a=c(0),b=c(1),d=c(2),g=c(3),i=c(4),j=c(5),k=c(6),l=c(7);
        const F r=mix(a,b,e.x),s=mix(d,g,e.x),t=mix(i,j,e.x),u=mix(k,l,e.x),low=mix(r,s,e.y),high=mix(t,u,e.y);
        if constexpr(grad)slope=V(mix(mix(b-a,g-d,e.y),mix(j-i,l-k,e.y),e.z)*(6.f*f.x*(1.f-f.x)),mix(s-r,u-t,e.z)*(6.f*f.y*(1.f-f.y)),(high-low)*(6.f*f.z*(1.f-f.z)))*(1.f/metres);
        return mix(low,high,e.z);
    }
    // The block that p is in: the points nearest to one of the seeds strewn through space.
    struct Block {F edge;V in,from;I key;};      // metres to its edge, the way in from there, metres from its seed, its number
    // The block at p. Each has a weight, so large ones stand beside small ones, as ice breaks.
    Block block(V p)const{
        const V x=V(at)+p*(1.f/metres);V cell;const I h=home(x,cell);const V f=x-cell;
        V way[27],first(0.f);F far[27],least(1.e9f),name(0.f);
        for(int k=0;k<27;k++){
            const int dx=k%3-1,dy=k/3%3-1,dz=k/9-1;const I q=hash(addi(h,ivec(step(dx,dy,dz))));
            auto part=[&](int from){return toF(addi(shr(q,from),muli(shr(q,from+10),-1024)))*(.8f/1023.f)+.1f;};
            way[k]=V(part(0)+float(dx),part(10)+float(dy),toF(shr(q,22))*(.8f/1023.f)+.1f+float(dz))-f;far[k]=dot(way[k],way[k])-.40f*sq(toF(shr(muli(q,0x2545f491),24))*(1.f/255.f));
            const Mask nearer=far[k]<least;least=sel(nearer,far[k],least);first=sel(nearer,way[k],first);name=sel(nearer,toF(shr(q,8)),name);
        }
        Block out{F(1.e9f),V(0.f),first*-metres,hash(toI(name))};
        for(int k=0;k<27;k++){
            const V across=first-way[k];const F wide=dot(across,across),one=1.f/sqrtF(hi(1.e-6f,wide)),edge=sel(wide>1.e-5f,.5f*(far[k]-least)*one,F(1.e9f));
            const Mask nearer=edge<out.edge;out.edge=sel(nearer,edge,out.edge);out.in=sel(nearer,across*one,out.in);
        }
        out.edge=out.edge*metres;return out;
    }
};
// Hot water melts a pocket into the shell from below. The lid over it cracks into blocks some km wide, which drift, tilt, sink or float; between them crushed ice freezes into hills of smaller blocks, and so on down.
struct Size {float metres,gone,gap,cliff,high,tilt;};      // of a block; share of blocks that are lost; half the gap to the next; half the width of its cliff; height over the ice between; slope of its top
constexpr Size BLOCKS[]={{7000.f,.75f,420.f,70.f,95.f,.018f},{1050.f,.42f,70.f,42.f,72.f,.16f}};
// What broke off them lies between them and at their feet: floes of every shape and size, frozen in as they came, more of them the closer a wall stands.
constexpr float RUBBLE[][2]={{170.f,15.f},{61.f,8.f},{22.f,3.4f},{7.9f,1.2f}};      // from one to the next and height, metres
constexpr float FLANK=.17f;            // half the way up its side, as a share of the swell that cuts it out
constexpr float CRACKS[]={170.f,43.f,9.5f};      // metres between the cracks of cold nights
constexpr float SINKS=55.f;            // metres that the crushed ice lies below the shell
// Water freezes to the shell from below, more in one place than in the next, so it floats up to some tens of metres higher there. The wind heaps snow into long swells along its way, and packs drifts on them.
constexpr float WAVES[][2]={{15000.f,110.f},{5200.f,60.f},{1900.f,56.f},{430.f,21.f},{80.f,4.6f},{19.f,.8f}};      // length and height, metres
// Ice that is pressed together buckles and breaks into long ridges, a few km apart, across the way it is pressed.
constexpr float FOLDS[][2]={{6100.f,390.f},{2050.f,165.f},{680.f,60.f},{225.f,30.f},{71.f,8.f}};      // from ridge to ridge and height, metres
// Cracks that worked in earlier ages left ridges over the whole shell, now half buried by snow. Each age pulled another way, so their run turns from region to region, and later ice drowned some regions more.
constexpr float OLDER[]={.2f,.26f,.62f,.8f,.8f},AGES=70000.f;      // their height beside fresh ones, for each size of FOLDS: snow buries the wide dales between large ones, small ones are renewed; metres from one region to the next
struct Shape {F height=F(0.f),cliff=F(0.f),crushed=F(0.f),ridge=F(0.f),rough=F(0.f);V slope=V(0.f);};
// The ground that the towns of the menu were built on: metres over the older land, every 2 m in a square of 2 km round each. planets/live/town_ground.mjs makes the file (PERI_GLACIA_TOWNS).
struct Town {double at[3],spare;};
struct Towns {
    const uint32_t* words=nullptr;unsigned count=0,n=0;float step=1.f;
    Towns(){
#ifndef PERI_EROSION_BAKE
        const char* path=std::getenv("PERI_GLACIA_TOWNS");
        if(!path||!*path)return;
        const int fd=open(path,O_RDONLY|O_CLOEXEC);struct stat s{};
        if(fd<0||fstat(fd,&s)||s.st_size<128)throw std::runtime_error("cannot read the ground of Glacia's towns");
        const size_t bytes=size_t(s.st_size);void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("cannot read the ground of Glacia's towns");
        const auto* h=static_cast<const uint32_t*>(p);count=h[2];n=h[3];step=float(h[4]);
        if(h[0]!=0x54414c47u||h[1]!=1||size_t(h[5])*4!=bytes||h[5]!=32+size_t(count)*(8+size_t(n)*n)||plates::check(h+32,bytes/4-32)!=h[6])throw std::runtime_error("not the ground of Glacia's towns");
        words=h+32;
#endif
    }
    const uint32_t* town(unsigned k)const{return words+size_t(k)*(8+size_t(n)*n);}
};
inline const Towns towns;
struct Land {
    const uint32_t* built=nullptr;Vec middle{},east{},north{};      // the town near the eye, from the point under the eye, and its two directions
    paleo::Front map;lineae::Eye eye;Cells blocks[2],rubble[4],cracks[3],waves[6],folds[5],ages[2];
    static constexpr int MOST=24;Vec to[MOST];float keep[MOST];
    float base=0.f,clear2=0.f;int near=0;
    static bool on(){return atlas.geometry!=nullptr;}
    static float first(F v){return _mm512_cvtss_f32(v.v);}
    // x,y,z: the point under the eye, metres from the middle. before: height of the older land. Returns the height of the ground.
    double init(double x,double y,double z,double before){
        clear2=0.f;near=0;built=nullptr;if(!on())return before;
        for(unsigned k=0;k<towns.count;k++){
            Town t;__builtin_memcpy(&t,towns.town(k),sizeof t);const double a=t.at[0]*R-x,b=t.at[1]*R-y,c=t.at[2]*R-z;if(a*a+b*b+c*c>1.e10)continue;
            built=towns.town(k)+8;const double e=1./std::hypot(t.at[0],t.at[2]),ex=t.at[2]*e,ez=-t.at[0]*e;
            middle={float(a),float(b),float(c)};east={float(ex),0.f,float(ez)};north={float(t.at[1]*ez),float(t.at[2]*ex-t.at[0]*ez),float(-t.at[1]*ex)};
        }
        V lean;before+=double(first(raised<false>(V(0.f),F(0.f),lean)));
        double clear=3.e6;      // farther places do not count: from there the older land round them is a few pixels
        for(const Reserve& q:reserves){
            const double a=q.x*R-x,b=q.y*R-y,c=q.z*R-z,d=std::sqrt(a*a+b*b+c*c);if(d>3.e6||near==MOST)continue;
            to[near]={float(a),float(b),float(c)};keep[near++]=float(q.radius);clear=std::min(clear,d-q.radius-EDGE-1.);
        }
        clear2=clear>0.?float(clear*clear):0.f;
        for(int k=0;k<3;k++)cracks[k].init(x,y,z,CRACKS[k],0x1f83d9abu*uint32_t(k+1));
        for(int k=0;k<2;k++)blocks[k].init(x,y,z,BLOCKS[k].metres,0x5b2f91c3u*uint32_t(k+1));
        for(int k=0;k<4;k++)rubble[k].init(x,y,z,RUBBLE[k][0],0x6a09e667u*uint32_t(k+1));
        for(int k=0;k<6;k++)waves[k].init(x,y,z,WAVES[k][0],0x2d61a7f5u*uint32_t(k+1));
        for(int k=0;k<5;k++)folds[k].init(x,y,z,FOLDS[k][0],0x71c93ad1u*uint32_t(k+1));
        for(int k=0;k<2;k++)ages[k].init(x,y,z,AGES,0x3c6ef372u*uint32_t(k+1));
        eye.init(x,y,z);map.init(4,x,y,z,MEAN,&atlas);
        const double r=1./std::sqrt(x*x+y*y+z*z);const V axis(Vec{float(x*r),float(y*r),float(z*r)});
        const double land=MEAN+map.tall+double(first(fine<false>(V(0.f),axis,F(0.f),F(map.startRatio)).height));
        V turn;const double w=first(share<false>(V(0.f),turn)),own=w>=1.?land:w<=0.?before:before+(land-before)*w;
        base=float(MEAN+map.tall-own);return own;
    }
    // How much higher than the older land the ground of a town is. A quadratic spline.
    template<bool grad> F raised(V p,F pixel,V& slope)const{
        slope=V(0.f);if(!built)return F(0.f);
        const V d=p-V(middle);const float inv=1.f/towns.step,half=.5f*float(towns.n);const F x=dot(d,V(east))*inv+half,y=dot(d,V(north))*inv+half;
        const F inside=sel(hi(absF(x-half),absF(y-half))<half-2.f,smooth(60.f,15.f,pixel),F(0.f));if(!any(inside>0.f))return F(0.f);
        const F i=floorF(hi(1.f,lo(x,float(towns.n)-3.f))+.5f),j=floorF(hi(1.f,lo(y,float(towns.n)-3.f))+.5f),u=x-i,v=y-j;const I at=addi(toI(i),muli(toI(j),int(towns.n)));
        const F wide[3]={.5f*sq(.5f-u),.75f-u*u,.5f*sq(.5f+u)},tall[3]={.5f*sq(.5f-v),.75f-v*v,.5f*sq(.5f+v)},right[3]={u-.5f,-2.f*u,u+.5f},down[3]={v-.5f,-2.f*v,v+.5f};
        F h(0.f),hx(0.f),hy(0.f);
        for(int b=0;b<3;b++){
            F row(0.f),bend(0.f);for(int a=0;a<3;a++){const F q(_mm512_castsi512_ps(paleo::fetch(addi(at,ivec(a-1+(b-1)*int(towns.n))),built)));row=row+wide[a]*q;if constexpr(grad)bend=bend+right[a]*q;}
            h=h+tall[b]*row;if constexpr(grad){hx=hx+tall[b]*bend;hy=hy+down[b]*row;}
        }
        if constexpr(grad)slope=(V(east)*hx+V(north)*hy)*(inside*inv);
        return h*inside;
    }
    // On new land: its slope under a block that rests on a foot of this radius.
    bool under(float foot,Vec& slope)const{
        if(!only(V(0.f)))return false;
        Shape o;const V axis=norm(V(Vec{map.origin.x,map.origin.y,map.origin.z}));(void)height<true>(V(0.f),axis,F(foot),o);slope={first(o.slope.x),first(o.slope.y),first(o.slope.z)};return true;
    }
    // Every ray of the packet is on new land.
    bool only(V p)const{return clear2>0.f&&all(dot(p,p)<clear2);}
    // 0 on the older land round the places, 1 on the new land.
    template<bool grad> F share(V p,V& turn)const{
        F w(on()?1.f:0.f);turn=V(0.f);if(!on()||only(p))return w;
        for(int k=0;k<near;k++){
            const V d=p-V(to[k]);const F far=sqrtF(dot(d,d)),t=sat((far-keep[k])*float(1./EDGE)),e=ease(t);
            if constexpr(grad)turn=turn*e+d*(w*(6.f*t*(1.f-t))/(float(EDGE)*hi(1.f,far)));
            w=w*e;
        }
        return w;
    }
    // One byte says how the shell was treated: up to 0.4 how much it is pressed together, from 0.5 to 1 how much of it hot water broke. paleo::Front makes a spline of it.
    static F treated(F ratio){return ((ratio-.0515520f)*(1.f/.952f)-.185f)*(1.f/1.062f);}
    static F broken(F ratio){return sat(2.f*treated(ratio)-1.f);}
    static F pressed(F ratio){const F t=treated(ratio);return sat(2.5f*t)*sat(3.f-4.f*t);}
    F brokenAt(V p)const{F a,b,c,d,e,f;V g,h;map.reach<false>(p,a,b,g,h,c,d,e,f);return broken(b+map.startRatio);}
    // The way that the ridges run here, from the law's squeezing of the shell: twice its angle to the circle of latitude lies in the last byte of the map, so that both ends of a line are the same way.
    static V strike(V n,V along){
        const F fold=1.f/(absF(n.x)+absF(n.y)+absF(n.z)),pad=hi(0.f,-n.y),half=.5f*float(atlas.n);
        const F x=((n.x+sel(n.x<0.f,-pad,pad))*fold+1.f)*half+.5f,y=((n.z+sel(n.z<0.f,-pad,pad))*fold+1.f)*half+.5f,i=floorF(x),j=floorF(y),u=x-i,v=y-j;
        const I at=addi(toI(i),muli(toI(j),int(atlas.stride)));F a(0.f),b(0.f);
        for(int k=0;k<4;k++){const I word=paleo::fetch(addi(at,ivec((k&1)+(k>>1)*int(atlas.stride))),atlas.geometry);const F w=(k&1?u:1.f-u)*(k>>1?v:1.f-v);a=a+w*(lineae::bits(word,24,4)-7.5f);b=b+w*(lineae::bits(word,28,4)-7.5f);}
        const F one=1.f/sqrtF(a*a+b*b+1.e-6f),c=sqrtF(hi(0.f,.5f+.5f*a*one)),s=sqrtF(hi(0.f,.5f-.5f*a*one));return along*c-cross(n,along)*sel(b<0.f,-s,s);
    }
    // The way that old ice was drawn out here, long as strong as its bands still are: each age pulled another way, as for its ridges.
    V drawn(V p,V n)const{
        V none,along=strike(n,norm(V(n.z,F(0.f),0.f-n.x)));along=along+cross(n,along)*(2.f*ages[0].swell<false>(p,none));
        return norm(along)*smooth(-.6f,.5f,ages[1].swell<false>(p,none));
    }
    // In a cold night the skin of the ice shrinks until it tears. Water rises in the tear and freezes without a bubble, night after night. Returns the share of the pixel that is such clear ice.
    F veins(V p,F pixel)const{
        F vein(0.f);if(!any(pixel<.06f*CRACKS[0]))return vein;
        V none;const F sways=waves[4].swell<false>(p,none),turns=folds[3].swell<false>(p,none);
        for(int k=0;k<3;k++){
            const F seen=smooth(.06f*CRACKS[k],.015f*CRACKS[k],pixel);if(!any(seen>0.f))break;
            const F grown=smooth(.05f,.40f,k==2?sways:waves[3].swell<false>(p,none));if(!any(grown>0.f))continue;      // they die out where the ice gave way elsewhere
            const auto b=cracks[k].block(p+V(turns,sways,turns-sways)*(.3f*CRACKS[k]));
            const float half=.0035f*CRACKS[k];const F wide=half+.5f*pixel,q=b.edge/wide;vein=hi(vein,grown*seen*(half/wide)/sq(1.f+q*q));
        }
        return vein;
    }
    // What stands on the simulated shell. pixel: its width on the ground, metres.
    template<bool grad> Shape fine(V p,V n,F pixel,F ratio)const{
        Shape out;const F share=broken(ratio);
        const auto line=lineae::rise<grad>(eye,p,pixel);out.height=line.height;out.slope=line.slope;out.ridge=line.crest;
        const F field=smooth(.03f,.35f,share),whole=1.f-field;
        V along(n.z,F(0.f),0.f-n.x);along=along*(1.f/sqrtF(hi(1.e-6f,dot(along,along))));      // the winds of Glacia blow along its circles of latitude
        for(int k=0;k<6;k++){
            const float m=WAVES[k][0],high=WAVES[k][1];const F seen=smooth(.5f*m,.2f*m,pixel);if(!any(seen>0.f))break;
            F sum(0.f);V lean(0.f),one(0.f);
            if(k<3)for(float at:{-.8f,0.f,.8f}){sum=sum+waves[k].swell<grad>(p+along*(at*m),one);if constexpr(grad)lean=lean+one;}
            else{sum=waves[k].swell<grad>(p,one)*1.7f;if constexpr(grad)lean=one*1.7f;}
            const F much=seen*(.5f*high)*(1.f-.7f*field);out.height=out.height+much*sum;if constexpr(grad)out.slope=out.slope+lean*much;
        }
        if(any(pixel<.45f*FOLDS[0][0])){
            V none;const F turn=ages[0].swell<false>(p,none),stands=.45f+.55f*smooth(-.45f,.35f,ages[1].swell<false>(p,none)),now=pressed(ratio),press=hi(now,OLDER[0]*stands);
            along=strike(n,along);along=along+cross(n,along)*(.9f*turn*(1.f-press));along=along*(1.f/sqrtF(dot(along,along)));
            F calm(1.f);V at=p;
            for(int k=0;k<5;k++){
                const float m=FOLDS[k][0],high=FOLDS[k][1];const F seen=smooth(.45f*m,.18f*m,pixel)*hi(now,OLDER[k]*stands)*whole;if(!any(seen>0.f))break;
                F sum(0.f);V lean(0.f),one(0.f);const int taps=k<2?5:k<4?3:2;for(int way=0;way<taps;way++){sum=sum+folds[k].swell<true>(at+along*(.95f*(float(way)-.5f*float(taps-1))*m),one);lean=lean+one;}      // some five times as long as wide, small ones two or three times
                const float even=k<2?.48f:k<4?.62f:.76f;sum=sum*even;const F q=1.f/sqrtF(sum*sum+.012f),bend=1.f-sum*sum*q,sharp=hi(0.f,bend),much=seen*high*calm;      // a crest where the swell crosses 0
                out.height=out.height+much*(sharp*sharp-.42f);if constexpr(grad)out.slope=out.slope+lean*(-2.f*even*much*sharp*sum*q*(2.f-sum*sum*q*q));
                if(k<4)out.ridge=hi(out.ridge,seen*(sharp*sharp*sharp));
                calm=calm*(k<2?.45f+.75f*sharp*sharp:.75f+.4f*sharp*sharp);at=at+lean*(sum*(.05f*m*m));      // the ridges break up most on their crests, and smaller ones lean on larger ones
            }
        }
        if(!any(field>0.f))return out;
        F left=field,beside(1.f);out.height=out.height*whole-field*SINKS;if constexpr(grad)out.slope=out.slope*whole;      // left: of the ground that no larger block covers; beside: how close the next larger blocks stand. The small ones broke off them and froze in at their feet and in the gaps
        // Ice tears from flaw to flaw, so the rim of a plate is never straight.
        V torn=p,none;const V across=cross(n,along);const F wider=.1f+2.2f*smooth(-.35f,.45f,waves[1].swell<false>(p,none));      // plates pressed together here, drifted apart there
        if(any(pixel<300.f))torn=p+(along*waves[2].swell<false>(p,none)+across*folds[1].swell<false>(p,none))*230.f+(along*waves[3].swell<false>(p,none)+across*folds[3].swell<false>(p,none))*46.f+(along*waves[4].swell<false>(p,none)+across*rubble[1].swell<false>(p,none))*11.f;
        for(int k=0;k<2;k++){
            const Size& z=BLOCKS[k];const F seen=smooth(.42f*z.metres,.16f*z.metres,pixel);
            if constexpr(grad)out.rough=out.rough+left*(1.f-seen*seen)*(k?.6f*z.tilt*z.tilt+.05f:.002f);
            if(!any(seen*left>0.f))continue;
            const auto b=blocks[k].block(torn);
            auto part=[&](int from){return toF(shr(muli(b.key,int(1u<<(26-from))),26))*(1.f/63.f);};      // six bits of its number
            const F lost=part(0),lift=part(6);V lean=(V(part(12),part(18),part(24))*2.f-V(1.f))*z.tilt;lean=lean-n*dot(n,lean);
            const F gone=k?mix(F(.985f),F(z.gone),beside):z.gone*(.45f+.55f*smooth(.06f,.7f,brokenAt(p-b.from)));
            const F cliff=sqrtF(z.cliff*z.cliff+sq(.7f*pixel)),gap=cliff+z.gap*wider*(.35f+lift)*(k?F(1.f):.25f+share),t=sat((b.edge-gap+cliff)*(.5f/cliff)),stands=sel(lost<gone,F(0.f),ease(t));
            // The low side of a block that tilts goes down into the frozen slush: nothing of it lies deeper than that.
            const F flat=(k?0.f:SINKS)+z.high*(k?.35f+.65f*lift:lift-.45f)+dot(lean,b.from),soft=sqrtF(flat*flat+sq(.35f*z.cliff)),top=.5f*(flat+soft),amount=left*seen;lean=lean*(top/soft);
            out.height=out.height+amount*stands*top;
            if constexpr(grad)out.slope=out.slope+amount*(b.in*(sel(lost<gone,F(0.f),6.f*t*(1.f-t)*(.5f/cliff))*top)+lean*stands);
            out.cliff=hi(out.cliff,(k?.75f:1.f)*amount*4.f*stands*(1.f-stands)*sat(top*(.5f/z.cliff)));left=left*(1.f-stands*seen*(k?.75f:1.f));beside=mix(beside,sel(lost<gone,beside*(k?.25f:.1f)+(1.f-beside*(k?.25f:.1f))*sq(sat(1.f-b.edge*(5.f/z.metres))),F(1.f)),seen);
        }
        out.crushed=left;
        const F lies=left*(.22f+.78f*beside);V at=p;
        for(int k=0;k<4;k++){
            const float m=RUBBLE[k][0];const F seen=smooth(.45f*m,.18f*m,pixel);if constexpr(grad)out.rough=out.rough+lies*(1.f-seen*seen)*.02f;
            if(!any(seen*lies>0.f))continue;
            V one;const F cut=rubble[k].swell<true>(at,one),t=sat(.5f+(cut-.05f)*(.5f/FLANK)),up=ease(t),much=seen*lies*RUBBLE[k][1],high=.55f+cut;      // a floe tilts: it rises towards its middle, further on one side
            out.height=out.height+much*(up*high-.3f);if constexpr(grad)out.slope=out.slope+one*(much*(6.f*t*(1.f-t)*(.5f/FLANK)*high+up));
            at=at+one*(cut*(.10f*m*m));      // smaller ones lean on larger ones
        }
        return out;
    }
    // Height over the ground under the eye.
    template<bool grad> F height(V p,V axis,F pixel,Shape& o)const{
        F rise,ratio,hu(0.f),hv(0.f),ru(0.f),rv(0.f);V ex(0.f),ez(0.f);map.reach<grad>(p,rise,ratio,ex,ez,hu,hv,ru,rv);
        o=fine<grad>(p,axis,pixel,ratio+map.startRatio);if constexpr(grad)o.slope=o.slope+ex*hu+ez*hv;
        return rise+o.height+base;
    }
    // Joins the new land to the older one after all its own steps. what: cliffs, crushed ice, ridges, for the colours.
    template<bool shading> void join(V p,V axis,F pixel,F& layer,V& g,V& bed,F& variance,F& steep,F& kept,V& what)const{
        if(built){V lean;layer=layer+raised<shading>(p,pixel,lean);if constexpr(shading){g=g+lean;bed=bed+lean;}}
        V turn;const F w=share<shading>(p,turn);kept=1.f-w;what=V(0.f);if(!any(w>0.f))return;
        Shape o;const F now=height<shading>(p,axis,pixel,o),step=now-layer;
        if constexpr(shading){
            const V side=turn*step,small=g-bed;bed=bed*kept+o.slope*w+side;g=bed+small;      // small: relief of some metres and less, the same on all ice
            variance=variance*sq(kept);steep=steep*sq(kept)+o.rough*w;what=V(o.cliff,o.crushed,o.ridge)*w;
        }
        layer=sel(w<1.f,layer+step*w,now);
    }
};
} // namespace glacia
