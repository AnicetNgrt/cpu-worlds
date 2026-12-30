#pragma once
#include <array>
#include <cstdio>
#include <map>
#include "sure.hpp"      // sine, cosine and the like, the same bits on every processor and compiler (house kit, from ready-6a on)
#include <map>
// Quays of stone, one piece at a time, each with its own ends: natural bank may lie on either side. Read by civ-city.cpp after the house kit.
// Own axes of a piece: x along it, y height above the sea, z from the water into the land; the outer face is z = 0.
// All bodies are the kit's exact solids; small things that repeat (bollard, ring, drain, ladder) are parts stored once.
#include "house_at.hpp"
namespace civ {
struct QuayKit {
    enum Flag {EndLeft=1,EndRight=2,Water=4,Stairs=8,Ladder=16,Doors=32,Bare=64,Break=128};     // Bare: a terrace front stands before this piece. Break: another builder begins at the left end. From bit 8 on: builder 0..7, then the number of the run
    int bollard,ring,drain,door,ladder,eye,stones[4];
    struct Paved {int at;double half;unsigned seed;};mutable std::vector<Paved> paved;                    // solids that wear the engine's own worn paving (way.hpp); whoever calls piece() hands them on and empties the list
    explicit QuayKit(HouseKit& kit){
        Build b;const auto store=[&]{return kit.lib.f.add(b.take());};
        // Cast bollard, .62 m high: foot plate, waist, head wider than the waist so that a rope stays on it.
        b.drum(0,0,0,.05,.24,.24,Dark);b.drum(0,0,.05,.13,.185,.185,Dark);b.drum(0,0,.13,.44,.125,.125,Dark);b.put(Oval,{0,.51,0},{.205,.115,.205},Dark);for(int i=0;i<4;++i){const double a=M_PI/4+i*M_PI/2;b.put(Oval,{.205*sure::cos(a),.055,.205*sure::sin(a)},{.025,.018,.025},Rust);}bollard=store();
        // Mooring ring, 30 cm, hanging from an eye in a stone with a hollow worn by it.
        b.box(-.27,.27,-.36,.16,-.045,.2,Granite);b.put(Oval,{0,0,-.075},{.05,.05,.07},Rust);{Solid& q=b.put(Arch,{0,-.15,-.10},{.165,.165,.017},Rust);const double r=.80;const double v[8]={0,0,r,r,0,0,1,1};std::copy(v,v+8,q.s);}ring=store();
        // Drain: a stone spout that throws the water clear of the wall.
        b.box(-.19,.19,-.14,.20,-.05,.3,Granite);b.box(-.15,-.08,-.10,.05,-.30,0,Granite);b.box(.08,.15,-.10,.05,-.30,0,Granite);b.box(-.15,.15,-.14,-.08,-.32,0,Granite);b.box(-.08,.08,-.08,.10,-.055,-.045,Dark);drain=store();
        // Store or boat door, 2.4 m wide, 2.5 m high: two leaves of boards on straps, stone sill. Stands at the back of an arch.
        b.box(-1.4,1.4,-.12,0,-.35,.1,Granite);for(int i=0;i<12;++i){const double x=-1.2+.2*i;b.box(x+.004,x+.196,.02,2.5,-.07-.006*(i%3),0,Timber);}for(int s:{-1,1})for(double y:{.45,1.95}){b.box(s>0?.12:-1.15,s>0?1.15:-.12,y,y+.09,-.095,-.07,Rust);}for(int s:{-1,1})b.box(s>0?1.2:-1.32,s>0?1.32:-1.2,0,2.62,-.11,.05,Timber);b.box(-1.32,1.32,2.5,2.64,-.11,.05,Timber);door=store();
        // Dry stone, 2 m wide, 1 m high below y = 0, every stone a body of its own: courses of uneven height, joints never above each other
        for(int v=0;v<4;++v){Dice e(5003+v*17);std::vector<double> last,now;for(double y=0;y>-.999;){double r=e.of(.17,.31);if(1+y-r<.14)r=1+y;now.clear();for(double x=-1;x<.999;){double q=x+r*e.of(1.5,3.4);for(double l:last)if(std::abs(q-l)<.07)q=l+.12;if(1-q<r*.8)q=1;const double z=-e.of(.02,.07);b.loft(y-r+.006,y-.006,{(x+q)/2,(z+.12)/2,(q-x)/2-.006,(.12-z)/2,.025},{(x+q)/2+e.of(-.008,.008),(z+.13)/2,(q-x)/2-.012,(.11-z)/2,.025},Quarry);now.push_back(q);x=q;}last=now;y-=r;}
            b.box(-1,1,-1,0,0,.1,Dark);stones[v]=store();}
        // One metre of iron ladder, repeated downwards.
        for(int s:{-1,1})b.rod({.21*s,-1,-.14},{.21*s,0,-.14},.021,Rust);for(int i=0;i<3;++i)b.rod({-.21,-.17-i/3.,-.14},{.21,-.17-i/3.,-.14},.014,Rust);for(int s:{-1,1})b.rod({.21*s,-.5,-.14},{.21*s,-.5,.03},.014,Rust);ladder=store();
        // Iron ring let into an edge stone, lying down
        b.drum(0,0,-.02,.012,.055,.055,Rust);b.ring(.09,0,.012,.034,.105,.105,.022,Rust);eye=store();
    }
    // Paving from x0 to x1, z0 to z1. Its pattern runs on over all pieces of a run that lie in one line
    void deck(Build& b,double x0,double x1,double z0,double z1,double top,unsigned seed)const{if(x1-x0<.05||z1-z0<.05)return;paved.push_back({int(b.all.size()),(z1-z0)/2,seed});b.put(Box,{(x0+x1)/2,top-.13,(z0+z1)/2},{(x1-x0)/2,.12,(z1-z0)/2},Slab);}
    // A face of dry stone from x0 to x1, y0 to y1, its top edge at z
    void rubble(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z)const{const int n=std::max(1,int(std::lround((x1-x0)/2.1))),m=std::max(1,int(std::lround((y1-y0)/1.05)));const double w=(x1-x0)/n,s=(y1-y0)/m;for(int j=0;j<m;++j)for(int i=0;i<n;++i)[&]{const auto o0_=stones[int(d.of(0,3.999))];const auto o6_=unsigned(d.of(1,1e6));b.place(o0_,{x0+w*(i+.5),y1-s*j,z-.03*j},0,w/2,s,1,o6_);}();}
    // middle of the front edge (x, z north), spin, half length, width into the land, underside, top, water or paving in front, flags, seed
    // The houses agent's homes in the quay (k7/quay_homes.hpp) are deeper than mine. Only with their file and PERI_CIV_QUAY_HOMES=1.
    static bool theirHomes(){
#if __has_include("k7/quay_homes.hpp")
        static const bool on=[]{const char* n=std::getenv("PERI_CIV_QUAY_HOMES");return n&&*n=='1';}();return on;
#else
        return false;
#endif
    }
    mutable std::map<std::pair<long,long>,double> opened;                                            // how deep the body is really open behind a front, by the place of the piece in cm
    static std::pair<long,long> spot(double x,double z){return {std::lround(x*100),std::lround(z*100)};}
    // Where the edge stones (row 0) and the kerb at the back (row 1) of a piece begin and end, and the stone they share with the next piece at a bend. PERI_CIV_KERBJOIN=1
    static bool joined(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_KERBJOIN");return e&&*e=='1';}();return on;}
    struct Row {double from,to;struct Corner {double at,turn;bool mine;};std::vector<Corner> corner;};mutable std::map<std::pair<long,long>,std::array<Row,2>> rows;mutable bool rowsRead=false;
    void readRows(const char* file)const{
        if(rowsRead||!joined())return;rowsRead=true;std::FILE* g=std::fopen(file,"r");if(!g)return;struct Piece {double x,z,yaw,half,wide,top;int flags;};std::vector<Piece> all;char line[512];
        while(std::fgets(line,sizeof line,g)){Piece p;double low,front;if(std::sscanf(line,"quay %lf %lf %lf %lf %lf %lf %lf %lf %d",&p.x,&p.z,&p.yaw,&p.half,&p.wide,&low,&p.top,&front,&p.flags)==9)all.push_back(p);}std::fclose(g);
        std::map<std::pair<long,long>,std::vector<size_t>> near;for(size_t i=0;i<all.size();++i)near[{std::lround(all[i].x/40),std::lround(all[i].z/40)}].push_back(i);long met=0;
        for(size_t i=0;i<all.size();++i){const Piece& p=all[i];auto& mine=rows[spot(p.x,p.z)];
            for(int r=0;r<2;++r){Row& w=mine[size_t(r)];w={-p.half,p.half,{}};if(r&&!(p.flags&Water&&p.wide>2.2))continue;
                const auto off=[&](const Piece& k){return r?k.wide-.11:.195;};const auto point=[&](const Piece& k,double x){const double s=sure::sin(k.yaw),o=sure::cos(k.yaw);return P{k.x+x*o+off(k)*s,0,k.z+off(k)*o-x*s};};
                for(int e:{-1,1}){const P end=point(p,e*p.half);double least=1.6;const Piece* other=nullptr;size_t who=0;
                    for(long a=-1;a<2;++a)for(long b_=-1;b_<2;++b_){const auto at=near.find({std::lround(p.x/40)+a,std::lround(p.z/40)+b_});if(at!=near.end())for(size_t j:at->second){const Piece& k=all[j];if(j==i||std::abs(k.top-p.top)>.05||(r&&!(k.flags&Water&&k.wide>2.2)))continue;const double far=(point(k,-e*k.half)-end).size();if(far<least)least=far,other=&k,who=j;}}
                    if(!other)continue;const double bend=std::remainder(other->yaw-p.yaw,2*M_PI);if(std::abs(bend)>1.2)continue;
                    const P u{sure::cos(p.yaw),0,-sure::sin(p.yaw)},n{sure::cos(other->yaw),0,-sure::sin(other->yaw)},o=point(*other,-e*other->half);double t;      // along this piece, from its own end
                    if(std::abs(bend)<.05)t=(o-end).dot(u)/2;else{const P d=o-end;const double cross=u.x*n.z-u.z*n.x;t=(d.x*n.z-d.z*n.x)/cross;}
                    if(std::abs(t)>1.6)continue;const double at=e*p.half+t,room=.17+std::abs(std::tan(bend/2))*(r?.11:.265);(e<0?w.from:w.to)=at-e*room;w.corner.push_back({at,bend/2,i<who});++met;}
            }}
        std::fprintf(stderr,"PERI_CIV_KERBJOIN: %zu quay pieces, %ld row ends share a corner stone\n",all.size(),met);
    }
    void piece(Build& b,double x,double z,double spin,double half,double wide,double low,double top,double front,int flags,unsigned seed)const{
        const P at=b.at;const double yaw=b.yaw;b.at={x,0,z};b.yaw=spin;Dice d(seed*2654435761ull+11);const double h=top-front,lay=.24,L=2*half;const bool water=flags&Water;
        const double open=flags&Stairs?2.6:0,x0=-half,x1=half-open;                                 // the stairs take the right end
        const bool bare=flags&Bare,arcade=h>3.2;const int hand=flags>>8&7;const unsigned run=unsigned(flags)>>11;const double in=bare?std::min(theirHomes()?4.1:2.55,wide-.3):arcade?1.15:h>1.2?.10:.03;
        // One builder: stone of the face, breadth of a bay, breadth of a pier, how round the arch is, stone of the ring
        struct Hand {int face,ring;double bay,pier,rise;};static const Hand hands[8]={{Ashlar,Granite,4.6,.46,.50},{Quarry,Granite,3.7,.62,.44},{Brick,Granite,5.2,.50,.36},{Granite,Ashlar,6.4,.78,.56},{Ashlar,Brick,4.1,.55,.30},{Tuff,Granite,5.6,.66,.48},{Quarry,Brick,4.9,.58,.60},{Sand,Granite,3.9,.48,.40}};const Hand& H=hands[hand];
        if(bare)opened[spot(x,z)]=in;b.box(x0,half,low,top-lay,in,wide,Ashlar);
        // Edge stones of uneven length with real joints, their front edge worn round by ropes
        const auto rows_=rows.find(spot(x,z));const bool meet_=joined()&&rows_!=rows.end();
        if(meet_)for(int r=0;r<2;++r){if(r&&!(water&&wide>2.2))continue;const Row& w=rows_->second[size_t(r)];Dice k(seed*40503ull+97+unsigned(r));
            const auto stone=[&](double m,double l,double turn){const double lift=k.of(-.007,.007);if(r)b.loft(top-.4,top+.035+lift,{m,wide-.11,l/2-.003,.11,.006},{m,wide-.11,l/2-.007,.104,.010},Quarry,turn);else{const double out=-.07+k.of(-.003,.003);b.loft(top-lay-.02,top+lift,{m,(out+.46)/2,l/2-.003,(.46-out)/2,.008},{m,(out+.46)/2+.004,l/2-.007,(.46-out)/2-.008,.014},Quarry,turn);}};
            for(double a=w.from;a<w.to-.05;){double l=k.of(.75,1.5);if(w.to-a-l<.6)l=w.to-a;stone(a+l/2,l,0);a+=l;}
            for(const auto& e:w.corner)if(e.mine)stone(e.at,2*(.17+std::abs(std::tan(e.turn))*(r?.11:.265)),e.turn);}
        for(double a=x0;a<half-.05;){double l=d.of(.75,1.5);if(half-a-l<.6)l=half-a;const double lift=d.of(-.010,.007),back=.46,out=-.07+d.of(-.012,.012),gap=.0015+[&]{const double g=.007*d.of(0,1);return g*d.of(0,1);}();if(!meet_)b.loft(top-lay-.02,top+lift,{a+l/2,(out+back)/2,l/2-gap,(back-out)/2,.03},{a+l/2,(out+back)/2+.008,l/2-gap-.005,(back-out)/2-.012,.05},Quarry);a+=l;}
        // Behind them the worn paving; on wide quays two rows of long stones for the wheels of carts
        if(wide>5.2){const double g0=2.35,g1=g0+1.5,t=.21;deck(b,x0,half,.43,g0-t,top,run*3+1);deck(b,x0,half,g0+t,g1-t,top,run*3+2);deck(b,x0,half,g1+t,wide,top,run*3+3);
            for(double c:{g0,g1})for(double a=x0;a<half-.05;){double l=d.of(1.0,2.1);if(half-a-l<.7)l=half-a;const double y=top-.012+d.of(-.004,.003);b.loft(top-lay,y,{a+l/2,c,l/2-.003,t-.002,.02},{a+l/2,c,l/2-.008,t-.006,.03},Quarry);a+=l;}
        }else if(wide>.8)deck(b,x0,half,.43,wide,top,run*3+1);
        if(water&&wide>2.2)for(double a=x0;a<half-.05;){double l=d.of(.7,1.6);if(half-a-l<.5)l=half-a;const double lift_=d.of(-.01,.01);if(!meet_)b.loft(top-.4,top+.035+lift_,{a+l/2,wide-.11,l/2-.004,.11,.02},{a+l/2,wide-.11,l/2-.010,.10,.03},Quarry);a+=l;}      // kerb at the back: no paving ends in bare earth
        if(h<=.35){b.at=at;b.yaw=yaw;return;}
        if(bare){}else if(arcade){
            const int n=std::max(1,int(std::lround((x1-x0)/H.bay)));const double w=(x1-x0)/n,pier=std::min(H.pier,w*.2),crown=top-lay-.55;const double r=w/2-pier,rise=std::min(r,std::max(.6,(crown-front)*H.rise)),spring=crown-rise;
            for(int i=0;i<n;++i){
                const double c=x0+w*(i+.5);b.arch(c,.5,spring,top-lay,w/2,.5,r,rise,Kit::Round,H.face);const double fate=d.of(0,1);
                {Solid& q=b.put(Arch,{c,spring+(rise+.32)/2,-.012},{r+.32,(rise+.32)/2,.05},fate>.90?Brick:H.ring);const double hy=(rise+.32)/2;const double v[8]={0,-1,r/(r+.32),rise/hy,0,-1,1,2};std::copy(v,v+8,q.s);}      // ring of cut stones round the arch
                const double sill=std::max(front+.45,low);if(!water&&fate<.13){                                                                       // walled up long ago, in another stone, with a small window or a door left
                        const double q=std::min(.5,r*.35),y0=fate<.06?front:front+1.15,y1=std::min(front+2.05,spring+rise*.5);const int fill=d.odds(.5)?Brick:Quarry;if(y1-y0>.6){b.box(c-r,c-q,low,y1,.26,.62,fill);b.box(c+q,c+r,low,y1,.26,.62,fill);if(y0>front)b.box(c-q,c+q,low,y0,.26,.62,fill);b.box(c-r,c+r,y1+.16,crown,.27,.62,fill);b.box(c-q-.12,c+q+.12,y1,y1+.17,.20,.62,Granite);for(int k=0;k<5;++k)b.box(c-q+2*q*k/5+.004,c-q+2*q*(k+1)/5-.004,y0,y1,.44+.005*(k%2),.49,Timber);}}
                    else if(!water&&fate<.21){                                                                 // fallen in and mended: the breach closed with dry stone, two beams hold what stands
                        const double y=front+(crown-front)*d.of(.35,.6);rubble(b,d,c-r,c+r,std::max(low,front-.4),y,.18);b.box(c-r,c+r,std::max(low,front-.4),y,.3,1.1,Quarry);for(int s:{-1,1})b.rod({c+s*r*.55,y-.1,.45},{c+s*r*.42,crown-.05,.45},.11,Timber);b.rod({c-r*.8,crown-.12,.45},{c+r*.8,crown-.12,.45},.12,Timber);}
                    else if(flags&Doors&&!water&&crown-front>2.9&&d.odds(.6))b.place(door,{c,front+.12,1.14});
                else if(water&&d.odds(.5))b.box(c-r,c+r,low,sill,.55,1.2,Granite);                     // a bench or landing in the arch, just over the water
            }
            for(int i=0;i<=n;++i){const double c=x0+w*i,a=std::max(x0,c-pier),e=std::min(x1,c+pier);b.box(a,e,low,spring,0,1,H.face);b.loft(front-.25,front+.85,{(a+e)/2,.42,(e-a)/2+.10,.60},{(a+e)/2,.47,(e-a)/2+.02,.53},Granite);b.box(a-.05,e+.05,spring-.16,spring+.02,-.06,1.02,Granite);}
        }else{
            const double foot=std::max(low,front-1.2);rubble(b,d,x0,x1,foot,top-lay-.02,0);b.box(x0,x1,foot,top-lay-.02,.09,.5,Quarry);      // each metre stands 3 cm further out than the one above
            if(h>1.2){for(double a=x0+d.of(1.5,3);a<x1-1;a+=d.of(5.5,7.5))b.loft(foot,top-lay-.35,{a,.1,.52,.42},{a,.22,.36,.24},Granite);b.box(x0,x1,foot,front+.16,-.20,.3,Granite);}
        }
        if(flags&Break&&h>1.2&&!bare)b.loft(std::max(low,front-1.),top-lay-.06,{-half+.15,.1,.62,.62},{-half+.15,.16,.46,.34},d.odds(.5)?Granite:Quarry);      // a buttress where one builder's wall meets the next
        // Free ends: a stouter corner of cut stone, turned round the corner
        for(int s:{-1,1})if(flags&(s<0?EndLeft:EndRight)){const double e=s*half;b.box(std::min(e,e-s*.75),std::max(e,e-s*.75)+0,low,top-lay-.021,-.09,.9,Granite);b.box(s>0?half-.02:-half-.06,s>0?half+.06:-half+.02,low,top-lay-.021,-.05,wide,Quarry);b.box(s>0?half-.3:-half-.07,s>0?half+.07:-half+.3,top-lay-.02,top+.004,.63,wide,Granite);}
        if(flags&Stairs){                                                                              // down along the wall into the water, usable at every level: the lowest step lies 1.2 m under it
            const double end=front-1.2,go=.31,up=.165;const int n=std::max(1,int(std::ceil((top-end)/up)));const double run=n*go,from=half-.4,out=1.75;
            for(int i=0;i<n;++i){const double y=top-(i+1)*up,a=from-go*(i+1);if(a<x0)break;b.box(a-.02,a+go,std::max(low,y-1.4),y,-out,0,Quarry);}
            b.box(from,half,low,top-lay,-out,.1,Quarry);b.box(from,half,top-lay-.02,top,-out-.05,meet_?-.04:.6,Granite);
            const double q=std::min(run,from-x0);for(double a=0;a<q;a+=1.55){const double y=top-a/go*up;b.rod({from-a,y-.1,-out+.09},{from-a,y+.92,-out+.09},.022,Rust);}b.rod({from,top+.92,-out+.09},{from-q,top-q/go*up+.92,-out+.09},.026,Rust);
        }
        if(h>1.6&&!bare)for(double a=x0+d.of(2,4);a<x1-1;a+=d.of(8,11))b.place(drain,{a,top-.72,arcade?0.:-.03});
        if(water&&h>.9){
            for(double a=x0+d.of(1.2,2.6);a<half-.5;a+=d.of(5.8,7.6)){if(d.odds(.7))b.place(bollard,{a,top,.40},d.of(0,6));if(d.odds(.8)&&a+1.4<half)b.place(eye,{a+1.4,top-.004,.24},d.of(0,6));}
            const double y=std::min(top-.75,front+1.15);for(double a=x0+d.of(2,3.5);a<x1-.6;a+=d.of(4.4,6.2))if(!arcade)b.place(ring,{a,y,-.10});
            if(flags&Ladder){const double a=x0+d.of(.35,.6)*(x1-x0)*.5;const int n=int(std::ceil(h+1.5));for(int i=0;i<n;++i)b.place(ladder,{a,top-i,-.06});for(int s:{-1,1})b.tube({a+.21*s,top,-.14},{a+.21*s,top+.9,-.05},{a+.21*s,top,.55},.021,Rust);}
        }
        b.at=at;b.yaw=yaw;
    }
};
}
