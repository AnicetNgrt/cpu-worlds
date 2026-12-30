#pragma once
// Walls seen from less than a few metres: real depth in the relief, edges that are rounded and broken, less sky in the joints, no two copies of a part alike.
// Switch PERI_CIV_CLOSE=1; not set: nothing here is called. The steps and their numbers: wall-fine.hpp.
// All of it fades out before a pixel gets as wide as 4 mm. The height is the one of wall.hpp, so tilt, shadow and depth agree.
#include "civ/worlds/engine/wall.hpp"
namespace civ::wall {
inline double noise3(P q,unsigned k){
    const int i=int(std::floor(q.x)),j=int(std::floor(q.y)),l=int(std::floor(q.z));const double u=skin::soft(q.x-i),v=skin::soft(q.y-j),w=skin::soft(q.z-l);double r=0;
    for(int c=0;c<8;++c){const int a=c&1,b=c>>1&1,e=c>>2;r+=skin::rnd(i+a,j+b,k+unsigned(l+e)*0x9e3779b1u)*(a?u:1-u)*(b?v:1-v)*(e?w:1-w);}
    return r;
}
// Edge of a body: r: radius all along; deep: deepest break; size: how long a break is.
struct Grip {double r=0,deep=0,size=.05;};
inline Grip grip(int mat){
    switch(kind(mat)){
    case Render:return {.012,.046,.105};case Bricks:return {.005,.018,.055};case Stones:return mat==Granite?Grip{.010,.024,.085}:Grip{.008,.020,.075};
    case CastBoards:return {.005,.018,.050};case Rammed:return {.016,.038,.090};case Boards:return {.0025,.005,.050};default:return {};}
}
struct Brink {bool looked=false,gone=false,bent=false;double go=0,below=0,chip=0;P local,normal;};      // go: further along the ray, in its own unit; below: metres under the flat face
// s: a Box or a Loft (leaning, tapering, with cut corners): every body bounded by flat planes. local, ln, ld: hit, normal and ray in the part's frame.
// free(e, away): does the body really end `away` metres from here in direction e of the part's frame, with nothing flush beside it and nothing standing on it?
template<class Free> Brink brink(const Solid& s,P local,P ln,P ld,double px,unsigned key,Free free){
    Brink out;Grip g=grip(s.mat);const double share=closeShare(px);if(!(g.r>0)||(s.kind!=Box&&s.kind!=Loft)||share<=0)return out;
    const double slim=std::min({s.h.x,s.h.y,s.h.z});g.r=std::min(g.r,.45*slim)*share;g.deep=std::min(g.deep,.55*slim)*share;const double reach=g.r+1.5*g.deep;
    const P at=local-s.c,q{at.dot(s.u),at.dot(s.v),at.dot(s.w)},n=P{ln.dot(s.u),ln.dot(s.v),ln.dot(s.w)}.unit(),d{ld.dot(s.u),ld.dot(s.v),ld.dot(s.w)};
    struct Plane {P m;double room=0;bool end=false;} side[10];int count=0;
    const auto plane=[&](P m,double room){const P k{m.x/s.h.x,m.y/s.h.y,m.z/s.h.z};const double l=1/std::max(1e-12,k.size());side[count++]={k*l,room*l,false};};
    plane({0,1,0},1);plane({0,-1,0},1);const double* k=s.s;
    for(int i:{-1,1}){
        if(s.kind==Box){plane({double(i),0,0},1);plane({0,0,double(i)},1);continue;}
        plane({double(i),-k[2]-k[4]*i,0},k[0]);plane({0,-k[3]-k[5]*i,double(i)},k[1]);
        if(k[6]>0||k[7]!=0)for(int j:{-1,1})plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6]);
    }
    int f=0;for(int i=1;i<count;++i)if(side[i].m.dot(n)>side[f].m.dot(n))f=i;
    if(side[f].m.dot(n)<.9)return out;
    bool any=false;for(int i=0;i<count;++i)if(i!=f){
        const double c=n.dot(side[i].m);if(c>.80||c<-.996)continue;const double sine=std::sqrt(1-c*c),e=std::max(0.,side[i].room-side[i].m.dot(q))/sine;if(e>=reach)continue;
        const P way=(side[i].m-n*c)*(1/sine);if(free(s.u*way.x+s.v*way.y+s.w*way.z,e))side[i].end=any=true;}
    if(!any)return out;side[f].end=true;out.looked=true;const double len=std::max(1e-9,d.size());double chip=0;
    const auto distance=[&](P x){
        double big=-1e9,next=-1e9,sum=0,most=-1e9;
        for(int i=0;i<count;++i)if(side[i].end){const double a=side[i].m.dot(x)-side[i].room;if(a>big){next=big;big=a;}else next=std::max(next,a);const double m=a+g.r;most=std::max(most,m);if(m>0)sum+=m*m;}
        const double body=std::sqrt(sum)+std::min(most,0.)-g.r,w=skin::soft(1+next/reach);if(w<=0){chip=0;return body;}
        const P r=s.c+s.u*x.x+s.v*x.y+s.w*x.z;const double hurt=skin::soft((noise3(r*(1/(4.5*g.size)),key+503)-.42)*5),large=skin::soft((noise3(r*(1/g.size),key+501)-.44)*4.5)*hurt,small=noise3(r*(1/(.22*g.size)),key+502),worn=noise3(r*(1/(2.6*g.size)),key+504);
        chip=w*(large*(.66+.34*small)+.10*small*(.3+.7*hurt)+.50*std::max(0.,worn-.25));return body+g.deep*chip;};
    P x=q;double t=0;const double eps=std::max(.00015,.25*px);
    for(int step=0;step<26;++step){
        const double z=distance(x);if(z<eps)break;
        t+=std::max(.62*z,eps)/len;x=q+d*t;bool left=false;for(int i=0;i<count;++i)if(side[i].m.dot(x)>side[i].room+1e-9&&side[i].m.dot(d)>0)left=true;
        if(left){out.gone=true;out.go=t;return out;}
    }
    if(t<=0&&distance(x)>=eps)return out;
    const double e=std::max(.0009,px);const P m{distance({x.x+e,x.y,x.z})-distance({x.x-e,x.y,x.z}),distance({x.x,x.y+e,x.z})-distance({x.x,x.y-e,x.z}),distance({x.x,x.y,x.z+e})-distance({x.x,x.y,x.z-e})};
    distance(x);out.chip=chip;const P way=s.u*m.x+s.v*m.y+s.w*m.z;if(way.size()<1e-12)return out;
    out.bent=true;out.go=t;out.normal=way.unit();out.local=s.c+s.u*x.x+s.v*x.y+s.w*x.z;out.below=std::max(0.,side[f].room-side[f].m.dot(x));return out;
}
// Colour inside a break: plaster shows its ground, stone and brick are fresh and paler, wood is not grey yet.
inline P core(int mat,P c,double chip){
    const double t=std::clamp(1.5*chip-.25,0.,1.);if(t<=0)return c;const Kind k=kind(mat);
    return skin::mix(c,k==Render?P{.36,.315,.255}:k==Bricks?P{.34,.15,.085}:k==Boards?P{.30,.19,.105}:c*1.22+P{.02,.02,.018},.75*t);
}
// Highest and lowest point of each relief, measured from the plane of the body. The plane lies on the highest one, so nothing grows out of the body.
inline double reliefTop(Kind k,int mat){switch(k){case Render:return .004;case Bricks:return .004;case Stones:return mat==Granite?.020:.004;case CastBoards:return .005;case Corrugated:return .012;case Folded:return .027;case Boards:return .004;case Tiles:return .002;case Rammed:return .010;case Plates:return .010;default:return 0;}}
inline double reliefDeep(Kind k,int mat){switch(k){case Render:return .022;case Bricks:return .016;case Stones:return mat==Granite?.040:.012;case CastBoards:return .024;case Corrugated:return .024;case Folded:return .034;case Boards:return .022;case Tiles:return .016;case Rammed:return .045;case Plates:return .020;default:return 0;}}
// Where the ray really meets the relief: the shift within the wall, in the part's own metres. open: share of the sky that reaches the bottom of the joint.
inline P sunk(int mat,P p,P n,P d,double px,unsigned id,const Weather& w,const Cause& q,double& open){
    open=1;const Kind k=q.as!=None?q.as:kind(mat);const double top=reliefTop(k,mat),low=reliefDeep(k,mat);if(low<=0)return {0,0,0};
    P e{d.x*q.scale.x,d.y*q.scale.y,d.z*q.scale.z};e=e.unit();real(p,n,q);const double down=-e.dot(n),share=closeShare(px)*std::clamp((down-.06)/.08,0.,1.);if(share<=0)return {0,0,0};
    Wall m=wall(k,mat,std::max(px,.0012),id,w,q);const Chart c=chart(p,n);m.level=c.flat;m.set(q,c.b);const double x=e.dot(c.along),y=e.dot(c.up);double go=0;
    const auto height=[&](double a,double b){return m.height(a,b);};
    if(closeUp(2)){
        const auto over=[&](double l){return share*(top-height(c.a+x*l,c.b+y*l))-l*down;};                    // how far the ray still is above the relief
        const double run=std::min(.16,share*low/down);constexpr int N=12;double a=0,ga=over(0);if(ga>0)for(int i=1;i<=N;++i){const double l=run*i/N,g=over(l);if(g<=0){double lo=a,hi=l,gl=ga,gh=g;for(int z=0;z<2;++z){const double s=lo+(hi-lo)*gl/(gl-gh),v=over(s);if(v>0){lo=s;gl=v;}else{hi=s;gh=v;}}go=lo+(hi-lo)*gl/(gl-gh);break;}a=l;ga=g;go=l;}
    }
    const double a=c.a+x*go,b=c.b+y*go;
    if(closeUp(4)){const double h0=height(a,b);double shut=0;for(int i=0;i<8;++i){const double r=i<4?.007:.020,t=i*M_PI/2+(i<4?.4:1.2),rise=height(a+r*std::cos(t),b+r*std::sin(t))-h0;shut+=std::clamp(rise/std::hypot(rise,r),0.,1.);}open=1-share*std::min(.8,shut/8*1.25);}
    const P to=c.along*(x*go)+c.up*(y*go);return {to.x/q.scale.x,to.y/q.scale.y,to.z/q.scale.z};
}
// Every copy of a part starts its pattern elsewhere, by whole stones, boards or sheets sideways: joints stay where they were. Bodies of one copy share it.
inline P apart(int mat,P n,unsigned owner,const Cause& q){
    const Kind k=q.as!=None?q.as:kind(mat);double W=0;switch(k){case Render:W=.42;break;case Bricks:W=.25;break;case Stones:W=mat==Granite?.62:.95;break;case CastBoards:W=3.1;break;case Boards:W=.142*8;break;case Tiles:W=.24*5;break;case Rammed:W=2.05;break;case Corrugated:W=.836;break;case Folded:W=1.06;break;default:return {0,0,0};}
    P p{0,0,0};real(p,n,q);const Chart c=chart(p,n);const double go=W*std::floor(4096*skin::rnd(int(owner&0x7fffffff),7,611));const P to=c.along*go;return {to.x/q.scale.x,to.y/q.scale.y,to.z/q.scale.z};
}
// Round bodies: the pattern lies round them like a sheet. Along the axis stays along the axis, the arc is measured on the surface.
struct Lay {bool on=false;P p,n,A,B,N;P to(P q)const{return {-q.dot(A),q.dot(B),-q.dot(N)};}P back(P q)const{return A*-q.x+B*q.y+N*-q.z;}};      // chart: along = -x, up = y, normal = -z
inline Lay unrolled(const Solid& s,P local,P ln){
    Lay l;if(s.kind!=Cylinder&&s.kind!=Arch)return l;const P axis=s.kind==Cylinder?s.v:s.w,x=s.kind==Cylinder?s.w:s.u,y=s.kind==Cylinder?s.u:s.v;if(std::abs(ln.dot(axis))>.5)return l;
    const P q=local-s.c;const double r=std::hypot(q.dot(x),q.dot(y));if(r<.03)return l;const double R=std::round(r*50)/50,turn=std::atan2(q.dot(y),q.dot(x)),far=q.dot(axis);const P round=(y*std::cos(turn)-x*std::sin(turn));
    l.on=true;l.N=ln;const bool upright=std::abs(axis.y)>.7;l.A=upright?round:axis;l.B=upright?axis:round;l.p={-(upright?turn*R:far),upright?local.y:turn*R,0};l.n={0,0,-1};return l;
}
// A plate this thin in a colour of plaster is no wall: a door leaf, a shutter, a lid. It is painted metal.
inline bool thinPlate(const Solid& s,int mat){return s.kind==Box&&kind(mat)==Render&&std::min({s.h.x,s.h.y,s.h.z})<.032;}
// Level face of a Box: how far the edges are, and the low side. Copings and sills fall towards a long side; which one is drawn per copy.
inline void runoff(const Solid& s,P local,unsigned owner,Cause& q){
    const P axis[3]={s.u,s.v,s.w};const double h[3]={s.h.x,s.h.y,s.h.z};int up=0;for(int i=1;i<3;++i)if(std::abs(axis[i].y)>std::abs(axis[up].y))up=i;const int e=(up+1)%3,f=(up+2)%3,narrow=h[e]<h[f]?e:f,length=narrow==e?f:e;
    const P at=local-s.c;const double x=at.dot(axis[narrow]),y=at.dot(axis[length]),side=skin::rnd(int(owner&0x7fffffff),19,612)<.5?-1:1;q.rim=std::max(0.,std::min(h[narrow]-std::abs(x),h[length]-std::abs(y)));q.low=std::max(0.,h[narrow]-side*x);q.across=y+7*side;
}
}
