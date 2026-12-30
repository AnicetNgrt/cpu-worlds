// Included by wall.hpp inside namespace civ::wall, before struct Wall. What a wall shows from 1.5 m down to 30 cm: sand, crystals, pores, fibres, hair cracks.
// Every layer has the mean 0, in height and in colour, and leaves before it gets finer than a pixel: the means of wall.hpp stay right.
// PERI_CIV_CLOSE=1 switches it on. PERI_CIV_CLOSE_PARTS = sum of 1 edges, 2 depth, 4 sky in the joints, 8 offset per copy, 16 fine material, 32 dirt on level faces, 64 patterns unrolled on round bodies, 128 thin plates in a plaster colour are painted metal (off unless asked for: no view has shown one yet).
inline bool closeUp(int part){static const int on=[]{const char* q=std::getenv("PERI_CIV_CLOSE");if(!q||*q!='1')return 0;const char* p=std::getenv("PERI_CIV_CLOSE_PARTS");return p?std::atoi(p):127;}();return (on&part)!=0;}
static constexpr double closeFull=.0014,closeNone=.0040;               // pixel width up to which a step is whole, and from which it is gone
inline double closeShare(double px){return 1-skin::soft((px-closeFull)/(closeNone-closeFull));}
// Two turned lattices on top of each other: no square cells to be seen. Mean 0, about -.5 to .5.
inline double sand(double a,double b,double size,double px,unsigned k){
    const double f=skin::keep(size,px);if(f<=0)return 0;const double x=.7986*a+.6018*b,y=.7986*b-.6018*a,u=.2588*a-.9659*b,v=.2588*b+.9659*a;
    return f*(.62*(skin::noise(x/size,y/size,k)-.5)+.55*(skin::noise(u/(.63*size),v/(.63*size),k+1)-.5));
}
// Irregular cells: crystals, pebbles, cracked fields. id: 0..1 for the cell, rim: metres to its border.
struct Cell {double id=0,rim=0,x=0,y=0,x2=0,y2=0;};      // x, y: its seed, x2, y2: the seed of the nearest neighbour
inline Cell cells(double a,double b,double size,unsigned k){
    const double x=a/size,y=b/size;const int i=int(std::floor(x)),j=int(std::floor(y));double best=1e9,next=1e9;Cell c;
    for(int p=i-1;p<=i+1;++p)for(int q=j-1;q<=j+1;++q){const double dx=p+.12+.76*skin::rnd(p,q,k)-x,dy=q+.12+.76*skin::rnd(p,q,k+1)-y,r=dx*dx+dy*dy;if(r<best){next=best;c.x2=c.x;c.y2=c.y;best=r;c.x=(x+dx)*size;c.y=(y+dy)*size;c.id=skin::rnd(p,q,k+2);}else if(r<next){next=r;c.x2=(x+dx)*size;c.y2=(y+dy)*size;}}
    c.rim=(std::sqrt(next)-std::sqrt(best))*.5*size;return c;
}
// Hair cracks in plaster: borders of wandering fields, only here and there. 1 in the middle of the line.
inline double hair(double a,double b,double px){
    const double f=skin::keep(.0035,px);if(f<=0)return 0;const double here=skin::soft((skin::noise(a/.9,b/.7,711)-.56)*7);if(here<=0)return 0;
    const Cell c=cells(a+.020*(skin::noise(a/.05,b/.05,712)-.5)+.006*(skin::noise(a/.012,b/.012,713)-.5),b+.020*(skin::noise(a/.05,b/.05,714)-.5)+.006*(skin::noise(a/.012,b/.012,715)-.5),.19,716);
    const double wide=.00035+.0005*skin::noise(a/.08,b/.08,717);return f*here*(1-skin::soft((c.rim-wide)/std::max(.0005,.8*px)));
}
struct Fine {double h=0,c=0;};                                          // h: metres, c: share added to the colour
// a, b: metres on the wall. want: 1 height, 2 colour, so that nobody pays for what is not asked.
inline Fine fine(Kind k,int mat,double a,double b,double px,int want){
    Fine f;const bool H=want&1,C=want&2;if(!closeUp(16)||px>=closeNone)return f;const double all=closeShare(px);
    switch(k){
    case Render:{
        const double s=sand(a,b,.0026,px,721),m=sand(a,b,.011,px,723),wave=sand(a,b,.075,px,733),crack=hair(a,b,px);const Mark pit=mark(a,b,.031,.027,.22,.0007,.0024,.4,px,729);
        const int i=int(std::floor(a/.63)),j=int(std::floor(b/.55));const double way=rnd(i,j,725)*6.2832,cx=(i+.5)*.63+1.3*std::cos(way),cy=(j+.5)*.55+1.3*std::sin(way),r=std::hypot(a-cx,b-cy),edge=skin::soft(5*std::min({a/.63-i,i+1-a/.63,b/.55-j,j+1-b/.55})),
            stroke=(skin::noise(r/.013+.7*skin::noise(a/.04,b/.04,734),std::atan2(b-cy,a-cx)*9,728)-.5)*skin::keep(.026,px)*edge*skin::soft((skin::noise(a/.31,b/.27,735)-.40)*5);
        if(H)f.h=.00045*s+.0007*m+.0006*wave+.0006*stroke-.0017*pit.dish-.0022*crack;
        if(C)f.c=.34*s+.26*m+.22*wave+.12*stroke-.30*pit.dish+.004-.55*crack;break;}
    case Bricks:{
        const double s=sand(a,b,.0021,px,741),m=sand(a,b,.009,px,743),drag=(skin::noise(b/.0016,a/.045,745)-.5)*skin::keep(.0032,px);
        if(H){const Mark pit=mark(a,b,.019,.015,.45,.0008,.0034,.5,px,746);f.h=.0008*s+.0014*m+.0006*drag+.0012*sand(a,b,.035,px,747)-.0026*pit.dish;}
        if(C)f.c=.24*s+.28*m+.10*drag;break;}
    case Stones:{                                                       // specks of mica and quartz between finer grains; borders wander, so that no tiles are seen
        const bool granite=mat==Granite;const double u=a+.0016*(skin::noise(a/.0021,b/.0021,752)-.5)+.004*(skin::noise(a/.011,b/.011,758)-.5),v=b+.0016*(skin::noise(a/.0021,b/.0021,754)-.5)+.004*(skin::noise(a/.011,b/.011,759)-.5),size=granite?.0036:.0024,seen=skin::keep(size,px),s=sand(a,b,.0023,px,756),m=sand(a,b,.009,px,753);
        if(seen>0){const Cell c=cells(u,v,size,751);const double in=skin::soft(c.rim/(.30*size));if(H)f.h=.00035*seen*in*(c.id-.5);if(C)f.c=seen*in*(granite?(c.id<.15?-.42:c.id>.84?.30:0)+.008:.16*(c.id-.5));}
        if(H)f.h+=.0006*s+.0012*m-(granite?.0024:.0018)*mark(a,b,.041,.037,.30,.0012,.0050,.7,px,755).dish;if(C)f.c+=(granite?.42:.26)*s+.24*m+.16*sand(a,b,.031,px,757);break;}
    case CastBoards:{const double s=sand(a,b,.0023,px,761);if(H)f.h=.0005*s+.0008*sand(a,b,.012,px,763);if(C)f.c=.17*s+.16*sand(a,b,.016,px,765);break;}
    case Rammed:{                                                       // sand and clay; pebbles lie in nests, most of the wall has none
        const double s=sand(a,b,.0026,px,771),m=sand(a,b,.009,px,775),seen=skin::keep(.016,px);if(seen>0){const double nest=skin::soft((skin::noise(a/.33,b/.11,774)-.50)*4);const Cell c=cells(a+.004*(skin::noise(a/.009,b/.009,772)-.5),b,.019,773);const double bump=nest*(c.id>.80?skin::soft(c.rim/.006):0);if(H)f.h=seen*(.0016*bump-.0001);if(C)f.c=seen*(bump*(c.id>.90?.20:-.18)-.001);}
        if(H)f.h+=.0009*s+.0015*m+.0012*sand(a,b,.045,px,776)-.0026*mark(a,b,.044,.037,.25,.0010,.0042,.8,px,777).dish;if(C)f.c+=.32*s+.22*m+.16*sand(a,b,.05,px,779);break;}
    case Boards:{
        const double fibre=(skin::noise(a/.0013,b/.14,781)-.5)*skin::keep(.0026,px)+.6*(skin::noise(a/.0040,b/.33,783)-.5)*skin::keep(.008,px);const int i=int(std::floor(a/.037));double split=0;
        if(px<.002&&skin::rnd(i,int(std::floor(b/.62)),785)<.35){const double y=b/.62-std::floor(b/.62),wide=.0008*skin::soft(4*std::min(y,1-y)),x=a-(i+.2+.6*skin::rnd(i,int(std::floor(b/.62)),786))*.037-.0025*(skin::noise(b/.09,i,787)-.5);split=(1-skin::soft((std::abs(x)-wide)/std::max(.0004,.7*px)))*skin::soft((.0020-px)/.0008)*(wide>0?1:0);}
        if(H)f.h=.0007*fibre-.0026*split;if(C)f.c=.34*fibre-.6*split;break;}
    default:break;
    }
    f.h*=all;f.c*=all;return f;
}
inline Fine mortar(double a,double b,double px){Fine f;if(!closeUp(16)||px>=closeNone)return f;const double all=closeShare(px),s=sand(a,b,.0021,px,791),m=sand(a,b,.008,px,793);f.h=all*(.0008*s+.0016*m);f.c=all*(.42*s+.30*m);return f;}
// Paint on sheet metal: nearly smooth, brushed; bare places show dark primer and rust. Colour: share of the paint that is gone.
inline Fine paint(double a,double b,double age,double px){
    Fine f;const double all=closeShare(px);const Mark m=mark(a,b,.17,.21,.10+.35*age,.0015,.011,1.0,px,801);f.c=all*std::min(1.,m.in);
    f.h=all*(.00016*sand(a,b,.004,px,803)+.00012*(skin::noise(a/.0014,b/.11,804)-.5)*skin::keep(.0028,px)-.0004*m.in)+.0011*(skin::noise(a/.38,b/.45,805)-.5)*skin::keep(.7,px);return f;
}
