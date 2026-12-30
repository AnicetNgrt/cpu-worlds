#pragma once
// Signs of the streets, made from their owner: five ways of making one (brush, enamel, neon, opal box, points of light), six bodies each, and what stands on
// it follows from the trade, the house's address, its age and the script of its people. Same trade: same word, everywhere, so the script can be learned.
// One description for every distance. Below about 1.3 texels a pixel, strokes and tubes are worked out for the ray; beyond that they are read from a store of their
// exact means at 1, 2, 4 ... texels; when a sign is narrower than sixteen to eight pixels its light no longer hangs on one ray: air() adds it by the share of the pixel it covers.
// Everything that does not move is made once per owner and kept. Axes as in glow.hpp: x along the wall, y up, wall z = 0, street z > 0; Stand: y = 0 is the ground.
#include "letters.hpp"
#include "../n2/script.hpp"
#include <array>
#include <atomic>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <map>
#include <string>
namespace civ::glow {
enum Craft_ {Brush,Enamel,Neon,Opal,Points,crafts};
enum More {Cook=trades,Boats,Paper,Stop,Inn,Office,Home,allTrades};
enum Script {Cord,Frames,Ring,scripts};
// Whom a sign belongs to, in the one number a `form` line has.
// Two kinds of number. Below 2^31: the first fourteen trades, as before. From 2^31 on: a shop by worlds/SIGN-RULES.md, its trade the one its room has (28, order of open_rooms::TRADES; 28 = a home, only its number).
enum State_ {New,Weathered,Repaired,Repainted,Changed,HalfDead,Dead,Gone};      // Dead and Gone only on empty rooms
struct Owner {
    unsigned raw;int trade,script,age,number;bool lamp;unsigned who;bool shop=false,lit=true,both=false,home=false;int state=Weathered;
    // who: the family (0..2047), so shops of one family bear one name. both: a second script below, where two peoples buy. lit: dark outside and the room open.
    static unsigned of(int trade,int script,int state,int number,unsigned who,bool both,bool lamp,bool lit){return 1u<<31|(who&0x7ffu)|unsigned(both)<<11|unsigned(number&127)<<12|unsigned(trade&31)<<19|unsigned(script&3)<<24|unsigned(state&7)<<26|unsigned(lamp)<<29|unsigned(lit&&state<Dead)<<30;}
    static unsigned pack(int trade,int script,int age,int number,unsigned who,bool lamp){return (who&0x3fffu)|unsigned(number&127)<<14|unsigned(trade&15)<<21|unsigned(script&3)<<25|unsigned(age&7)<<27|unsigned(lamp)<<30;}
    explicit Owner(unsigned r):raw(r),trade(std::min(int(r>>21&15),allTrades-1)),script(std::min(int(r>>25&3),scripts-1)),age(int(r>>27&7)),number(int(r>>14&127)),lamp(r>>30&1),who(r&0x3fffu){home=trade==Home;
        if(r>>31){shop=true;trade=std::min(int(r>>19&31),28);home=trade==28;script=std::min(int(r>>24&3),scripts-1);state=int(r>>26&7);number=int(r>>12&127);lamp=r>>29&1;lit=r>>30&1;both=r>>11&1;who=r&0x7ffu;age=state==New?0:3;}}
    double worn()const{if(!shop)return odds(20);static const double from[8]={.03,.32,.20,.12,.12,.50,.74,.74},more[8]={.05,.48,.30,.20,.20,.30,.26,.26};return from[state]+more[state]*odds(20);}
    double odds(int k)const{return rnd(int(who)+number*131,k,1201);}
};
// ---- what is written
inline void emblem(std::vector<Stroke>& o,int trade,double x,double y,double z){
    if(trade<trades){picture(o,trade,x,y,z);return;}int t=0;const double pi=M_PI;const auto l=[&](double a,double b,double c,double d){o.push_back(line(x+a*z,y+b*z,x+c*z,y+d*z,0,t++));};const auto b=[&](double a,double c,double r,double p,double q){o.push_back(bow(x+a*z,y+c*z,r*z,p,q,0,t++));};
    switch(trade){
    case Cook:b(0,.02,.36,pi*1.03,pi*1.97);l(-.43,.04,.43,.04);l(-.13,-.38,.13,-.38);for(int k=-1;k<2;++k){b(.17*k+.05,.17,.06,pi*.6,pi*1.4);b(.17*k-.05,.30,.06,-pi*.4,pi*.4);}break;
    case Boats:for(int k=0;k<3;++k){const double a=k*2*pi/3+.5,c=std::cos(a),s=std::sin(a);b(.25*c-.11*s,.25*s+.11*c,.20,a-pi*.80,a+pi*.02);b(.25*c+.11*s,.25*s-.11*c,.20,a-pi*.02,a+pi*.80);}b(0,0,.07,0,2*pi);break;
    case Paper:l(-.28,-.38,-.28,.38);l(-.28,.38,.10,.38);l(.10,.38,.28,.20);l(.28,.20,.28,-.38);l(-.28,-.38,.28,-.38);l(.10,.38,.10,.20);l(.10,.20,.28,.20);for(int k=0;k<3;++k)l(-.17,.06-.14*k,.17-.08*(k==2),.06-.14*k);break;
    case Stop:l(-.45,.30,.45,.40);l(0,.34,0,.18);for(int e:{-1,1}){l(e*.30,.10,e*.30,-.26);b(e*.22,.10,.08,e>0?0:pi*.5,e>0?pi*.5:pi);b(e*.22,-.26,.08,e>0?pi*1.5:pi,e>0?pi*2:pi*1.5);}l(-.22,.18,.22,.18);l(-.22,-.34,.22,-.34);l(-.30,-.10,.30,-.10);l(0,.18,0,-.10);break;
    case Inn:l(-.40,.02,0,.24);l(0,.24,.40,.02);l(-.30,-.38,-.30,.02);l(.30,-.38,.30,.02);l(-.22,-.24,.22,-.24);l(-.22,-.24,-.22,-.12);b(.16,.34,.13,pi*.55,pi*1.75);b(.22,.36,.11,pi*.62,pi*1.60);break;
    case Office:for(int e:{-1,1}){l(e*.32,-.38,e*.32,.04);l(e*.20,-.38,e*.20,.04);l(e*.38,-.38,e*.14,-.38);}b(0,.04,.32,0,pi);b(0,.04,.20,0,pi);b(0,-.18,.09,0,2*pi);break;
    default:l(-.34,-.02,0,.28);l(0,.28,.34,-.02);l(-.24,-.34,-.24,.03);l(.24,-.34,.24,.03);l(-.24,-.34,.24,-.34);}
}
// Numbers: one cord per digit, base six; as many knots as the digit says, a loop for nothing. Highest digit on the reader's left, which is -x.
inline void numeral(std::vector<Stroke>& o,double x,double y,double w,double h,int value,int& tube){
    int d[4],n=0;do{d[n++]=value%6;value/=6;}while(value&&n<4);const double step=std::min(w/n,.62*h);for(int i=0;i<n;++i){const double a=x+step*((n-1)*.5-i);if(!d[i]){o.push_back(line(a,y+h/2,a,y+.16*h,0,tube));o.push_back(bow(a,y,.16*h,0,2*M_PI,0,tube++));o.push_back(line(a,y-.16*h,a,y-h/2,0,tube++));continue;}o.push_back(line(a,y+h/2,a,y-h/2,0,tube++));for(int k=0;k<d[i];++k){const double q=y+h*(.36-.18*k);o.push_back(line(a-.24*step,q,a+.24*step,q,0,tube++));}}
}
inline void word(std::vector<Stroke>& o,int script,double x,double y,double w,double h,unsigned id,double half,int& tube){
    if(script==Cord){rope(o,x,y,w,h,id,0,tube);return;}if(script==Ring){ring(o,x,y,w,h,id,0,tube);return;}
    Word t;t.half=half;int n=0;timber(t,w,h,id,n);for(Stroke s:t.stroke){s.x0+=x;s.x1+=x;s.y0+=y;s.y1+=y;s.tube+=tube;o.push_back(s);}tube+=n;
}
// Strokes with a grid of who is near: exact up to `limit`, there and beyond: limit.
struct Ink {
    std::vector<Stroke> s;double A=1,B=1,cell=.04,limit=.05;int w=0,h=0;std::vector<unsigned> from;std::vector<unsigned short> list;
    void close(double a,double b,double l){A=a;B=b;limit=l;cell=std::max({.012,std::max(a,b)/40,.4*l});w=std::max(1,int(std::ceil(2*A/cell)));h=std::max(1,int(std::ceil(2*B/cell)));from.assign(1,0);list.clear();for(int j=0;j<h;++j)for(int i=0;i<w;++i){const double x=-A+(i+.5)*cell,y=-B+(j+.5)*cell;for(size_t k=0;k<s.size();++k)if(s[k].off(x,y)<limit+.7072*cell)list.push_back((unsigned short)k);from.push_back(unsigned(list.size()));}}
    double near(double x,double y,int& which)const{double e=limit;const int i=int((x+A)/cell),j=int((y+B)/cell);if(x<-A||y<-B||i>=w||j>=h)return e;const unsigned c=unsigned(j*w+i);for(unsigned k=from[c];k<from[c+1];++k){const double d=s[list[k]].off(x,y);if(d<e)e=d,which=list[k];}return e;}
};
// ---- the exact means of a face: colour and own light, 1 texel, 2, 4 ... in the end the whole
struct Look {P colour{.3,.3,.3},glow{0,0,0};double rough=.6,cover=1;};      // cover: share of the place that is face at all
struct Means {
    struct Cell {float v[7];};struct Level {int w,h;std::vector<Cell> c;};std::vector<Level> level;double A=1,B=1,texel=.01;P whole,wholeColour;double filled=0;
    // put-signstore.py: SignStore, the two finest levels of the signs that somebody is near to.
    struct Fine {std::vector<Level> l;size_t bytes=0;};
    struct SignStore {
        struct Entry {std::once_flag once;std::shared_ptr<const Fine> fine;uint64_t used=0;size_t bytes=0;};
        std::mutex lock;std::unordered_map<uint64_t,std::shared_ptr<Entry>> all;size_t held=0;uint64_t tick=0;
        static size_t limit(){static const size_t v=[]{const char* e=std::getenv("PERI_CIV_SIGNSTORE");return e?size_t(std::max(0.,std::atof(e))*1e6):size_t(0);}();return v;}
        static SignStore& own(){static SignStore* const s=new SignStore;return *s;}
        std::shared_ptr<const Fine> get(uint64_t id,const std::function<void(Means&)>& again){
            std::shared_ptr<Entry> e;{const std::lock_guard<std::mutex> hold(lock);auto& q=all[id];if(!q)q=std::make_shared<Entry>();q->used=++tick;e=q;}
            std::call_once(e->once,[&]{Means m;again(m);auto n=std::make_shared<Fine>();for(int i=0;i<cut;++i){n->bytes+=m.level[size_t(i)].c.size()*sizeof(Cell);n->l.push_back(std::move(m.level[size_t(i)]));}e->fine=n;
                const std::lock_guard<std::mutex> hold(lock);const auto at=all.find(id);if(at!=all.end()&&at->second==e){e->bytes=n->bytes;held+=n->bytes;}
                while(held>limit()){auto old=all.end();for(auto q=all.begin();q!=all.end();++q)if(q->second->bytes&&q->second!=e&&(old==all.end()||q->second->used<old->second->used))old=q;if(old==all.end())break;held-=old->second->bytes;all.erase(old);}});
            return e->fine;}
    };
    static constexpr int cut=2;std::function<void(Means&)> again;uint64_t id=0;
    void keepCoarse(std::function<void(Means&)> f){if(!SignStore::limit()||int(level.size())<=cut+1)return;static std::atomic<uint64_t> n{0};id=++n;again=std::move(f);for(int i=0;i<cut;++i)std::vector<Cell>().swap(level[size_t(i)].c);}
    const Level& at(size_t i)const{      // a thread keeps the last four signs it looked at, so most looks need no lock
        if(!id||i>=size_t(cut))return level[i];struct Slot {uint64_t id=0;std::shared_ptr<const Fine> f;};thread_local Slot s[4];
        for(int k=0;k<4;++k)if(s[k].id==id){if(k)std::swap(s[k],s[0]);return s[0].f->l[i];}
        for(int k=3;k>0;--k)s[k]=std::move(s[k-1]);s[0].f=SignStore::own().get(id,again);s[0].id=id;return s[0].f->l[i];}
    template<class F> void fill(double a,double b,double t,F look){                  // look(x,y,Look&) -> share of the texel that is face
        A=a;B=b;const int w=std::max(2,int(std::ceil(2*a/t))),h=std::max(2,int(std::ceil(2*b/t)));texel=2*a/w;Level l{w,h,{}};l.c.resize(size_t(w)*h);
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){Look k;const double in=look(-a+2*a*(i+.5)/w,-b+2*b*(j+.5)/h,k);Cell& c=l.c[size_t(j)*w+i];c.v[0]=float(k.colour.x*in);c.v[1]=float(k.colour.y*in);c.v[2]=float(k.colour.z*in);c.v[3]=float(k.glow.x*in);c.v[4]=float(k.glow.y*in);c.v[5]=float(k.glow.z*in);c.v[6]=float(in);}
        level.clear();level.push_back(std::move(l));while(level.back().w>1||level.back().h>1){const Level& p=level.back();Level q{(p.w+1)/2,(p.h+1)/2,{}};q.c.resize(size_t(q.w)*q.h);const double sx=double(p.w)/q.w,sy=double(p.h)/q.h;
            for(int j=0;j<q.h;++j)for(int i=0;i<q.w;++i){double s[7]{};for(int y=int(j*sy);y<std::min(p.h,int(std::ceil((j+1)*sy-1e-9)));++y)for(int x=int(i*sx);x<std::min(p.w,int(std::ceil((i+1)*sx-1e-9)));++x){const double g=(std::min(x+1.,(i+1)*sx)-std::max(double(x),i*sx))*(std::min(y+1.,(j+1)*sy)-std::max(double(y),j*sy));for(int k=0;k<7;++k)s[k]+=g*p.c[size_t(y)*p.w+x].v[k];}for(int k=0;k<7;++k)q.c[size_t(j)*q.w+i].v[k]=float(s[k]/(sx*sy));}
            level.push_back(std::move(q));}
        const Cell& c=level.back().c[0];filled=c.v[6];const double k=1/std::max(1e-9,filled);wholeColour=P{c.v[0],c.v[1],c.v[2]}*k;whole=P{c.v[3],c.v[4],c.v[5]}*k;}
    void one(const Level& l,double x,double y,double* s,double g)const{const double u=std::clamp((x/A+1)*.5*l.w-.5,0.,l.w-1.),v=std::clamp((y/B+1)*.5*l.h-.5,0.,l.h-1.);const int i=std::min(int(u),std::max(0,l.w-2)),j=std::min(int(v),std::max(0,l.h-2)),I=std::min(i+1,l.w-1),J=std::min(j+1,l.h-1);const float a=float(u-i),b=float(v-j),k[4]={float(g)*(1-a)*(1-b),float(g)*a*(1-b),float(g)*(1-a)*b,float(g)*a*b};const Cell* q[4]={&l.c[size_t(j)*l.w+i],&l.c[size_t(j)*l.w+I],&l.c[size_t(J)*l.w+i],&l.c[size_t(J)*l.w+I]};for(int e=0;e<4;++e)for(int n=0;n<7;++n)s[n]+=k[e]*q[e]->v[n];}
    void get(double x,double y,double px,Look& k)const{const double e=std::clamp(std::log2(std::max(px/texel,1e-9))+.25,0.,double(level.size()-1));const int i=int(e);double s[7]{};one(at(size_t(i)),x,y,s,1-(e-i));if(e>i)one(at(size_t(i)+1),x,y,s,e-i);const double g=1/std::max(1e-6,s[6]);k.colour=P{s[0],s[1],s[2]}*g;k.glow=P{s[3],s[4],s[5]}*g;k.cover=s[6];}
};
// ---- bodies
enum Mount_ {Flat,Blade,Hung,Stand,Banner};enum Rim_ {Square,Disc,Oval,Arch,Arrow,Cutout};
struct Build_ {int mount,rim;double a,b,h,off;};      // half width, half height, half depth, middle of it before the wall (Blade, Hung: free gap to the wall)
inline const Build_& bodyOf(int craft,int v){
    static const Build_ all[crafts][6]={
        {{Flat,Square,1.18,.29,.020,.085},{Hung,Square,.37,.27,.017,.20},{Hung,Cutout,.42,.42,.020,.18},{Stand,Arch,.31,.47,.011,0},{Banner,Square,.27,.86,.0016,.16},{Flat,Arch,.52,.40,.022,.09}},
        {{Flat,Square,.43,.28,.004,.030},{Flat,Disc,.27,.27,.004,.034},{Blade,Oval,.31,.21,.004,.07},{Flat,Square,.135,.56,.004,.028},{Flat,Arrow,.40,.125,.004,.030},{Flat,Square,.115,.085,.003,.018}},
        {{Blade,Square,.36,.98,.060,.34},{Flat,Square,1.02,.25,.045,.12},{Blade,Disc,.44,.44,.052,.30},{Flat,Cutout,.56,.56,.040,.14},{Hung,Arch,.36,.38,.040,.22},{Blade,Square,.19,1.52,.055,.30}},
        {{Blade,Square,.30,.42,.095,.30},{Flat,Square,1.12,.22,.085,.13},{Blade,Disc,.35,.35,.090,.28},{Hung,Square,.23,.25,.110,.24},{Blade,Square,.18,.96,.085,.26},{Flat,Arch,.46,.36,.085,.13}},
        {{Flat,Square,.80,.10,.050,.12},{Blade,Square,.10,.50,.050,.24},{Flat,Disc,.27,.27,.050,.11},{Flat,Square,.42,.21,.050,.12},{Hung,Square,.29,.145,.045,.22},{Blade,Square,.24,.32,.050,.26}}};
    return all[craft][v];}
struct Slab {Panel at;bool back;};                                // its face is at z = +h; back: the same face on the other side
struct Fixed {                                                    // all of a sign that does not move
    Owner own;Ink old;bool ghost=false;int craft,var;Build_ b;double A,B,H;Ink ink;int tubes=0;double line=.01,thin=.01;std::vector<Slab> slab;Body body;std::vector<Shine> plain;std::vector<int> plainOf;std::vector<Spot> spots;Means means,tired;bool restless=false;
    P ground,mark,accent,tint[2];double candela=0,bright=0;std::vector<Piece_> piece;struct Hood {P at,axis;double r;P glow;};std::vector<Hood> hood;std::vector<double> tubeAt;size_t holders=0;P lo,hi;double R=.006,D=.034;int W=0,Hn=0;double pitch=.01,axx=.5,ayy=.5,axy=0;
    static P pick(const P* c,int n,double r){return c[std::min(n-1,int(r*n))];}
    // distance to the outline, inside negative
    double rim(double x,double y)const{
        switch(b.rim){case Disc:return std::hypot(x,y)-A;case Oval:{const double k=std::hypot(x/A,y/B),g=std::hypot(x/(A*A),y/(B*B));return k<1e-9?-B:k*(k-1)/g;}
        case Arch:{const double top=.42*std::min(A,B),R_=(A*A+top*top)/(2*top);return std::max(plate_(x,y,A,B,.006),std::hypot(x,y-(B-R_))-R_);}
        case Arrow:{const double X=own.odds(41)<.5?x:-x;return std::max(plate_(x,y,A,B,.004),((X-(A-B))+std::abs(y))*.7071);}
        case Cutout:{int k;return ink.near(x,y,k)-ink.limit+.004;}
        default:return plate_(x,y,A,B,craft==Enamel?.022:craft==Opal?.03:.006);}}
    Fixed(int c,int v,unsigned raw):own(raw),craft(c),var(v),b(bodyOf(c,v)){
        const double big=.90+.22*own.odds(1);A=b.a*big;B=b.b*(b.rim==Disc?big:big*(.95+.1*own.odds(2)));if(b.rim==Disc)B=A;H=b.h;if(craft==Points){pitch=var==0?.0105:var==1?.0125:.0110;W=std::max(8,int(std::lround(2*A/pitch)));Hn=std::max(8,int(std::lround(2*B/pitch)));A=W*pitch/2;B=Hn*pitch/2;}
        colours();write();stand();if(craft!=Points)store();lights();
    }
    void colours(){
        static const P board[7]={{.46,.40,.28},{.09,.19,.20},{.24,.055,.035},{.055,.075,.14},{.12,.16,.075},{.52,.36,.10},{.075,.07,.065}},ink_[7]={{.27,.055,.03},{.60,.50,.31},{.66,.54,.34},{.62,.56,.44},{.64,.55,.32},{.09,.05,.035},{.62,.44,.16}};
        static const P glaze[7]={{.030,.055,.16},{.62,.60,.53},{.33,.035,.028},{.045,.17,.115},{.60,.43,.055},{.035,.035,.04},{.52,.55,.50}},on[7]={{.66,.65,.60},{.045,.055,.14},{.66,.63,.54},{.65,.64,.56},{.05,.045,.045},{.66,.60,.42},{.32,.04,.03}};
        // Tubes: what a trade usually burns; a third of the owners have a colour of their own.
        static const P gas[8]={{1.,.018,.004},{.36,.76,1.},{.05,1.,.30},{1.,.27,.02},{1.,.10,.46},{1.,.62,.30},{.24,.20,1.},{.86,.95,1.}};static const int usual[allTrades]={1,5,2,4,3,2,7,0,3,5,7,6,1,5};
        static const int gasOf[29]={5,2,4,0,5,7,1,3,2,3,5,0,4,3,1,5,2,4,0,2,5,4,0,5,3,1,1,6,5};const int g=own.odds(3)<.67?(own.shop?gasOf[own.trade]:usual[own.trade]):int(own.odds(4)*7.999);int g2=int(own.odds(5)*7.999);if(g2==g)g2=(g+1+int(own.odds(6)*5))%8;const int i=int(own.odds(7)*6.999);
        if(craft==Brush||craft==Points)ground=board[i],mark=ink_[i];else if(craft==Enamel)ground=glaze[i],mark=on[i];else if(craft==Neon){static const P dark[4]={{.030,.034,.036},{.045,.028,.024},{.024,.040,.040},{.040,.038,.032}};ground=dark[i%4];mark={.36,.36,.34};}
        else{ground={1,1,1};static const P film[5]={{.02,.03,.04},{.45,.02,.015},{.02,.09,.30},{.03,.20,.09},{.05,.04,.04}};mark=film[i%5];}
        accent=craft==Opal?pick(std::array<P,4>{{{.95,.42,.05},{.75,.05,.03},{.10,.45,.75},{.85,.75,.55}}}.data(),4,own.odds(8)):mix(mark,P{.62,.22,.05},.7);
        tint[0]=even(gas[g]);tint[1]=even(gas[g2]);
    }
    // What a shop's sign says, in the city's own writing: picture, word of the trade, name of the family, number. Returns the height of a letter.
    static void strokes(std::vector<Stroke>& o,const std::vector<n2::Mark>& m,double x,double y,double s,int& t){for(const n2::Mark& e:m){const n2::Mark k=n2::turned(e);if(k.arc)o.push_back(glow::bow(x+k.ax*s,y+k.ay*s,k.bx*s,k.by*2*M_PI,(k.by+k.sweep)*2*M_PI,0,t++));else o.push_back(glow::line(x+k.ax*s,y+k.ay*s,x+k.bx*s,y+k.by*s,0,t++));}}      // +x is the reader's right
    static double text(std::vector<Stroke>& o,const n2::Text& q,double x,double y,double w,double h,int& t){if(q.marks.empty())return h;const double s=std::min(w/q.w,h/1.12);strokes(o,q.marks,x-q.w*s/2,y-.55*s,s,t);return s;}
    double say(std::vector<Stroke>& o,int what,double x,double y,double w,double h,int& t)const{
        const int trade=ghost&&own.state==Changed?(own.trade+3+int(own.odds(61)*20))%28:own.trade;
        if(what==0){strokes(o,n2::picture(trade),x,y,std::min(w,h),t);return std::min(w,h);}
        if(what==3)return text(o,n2::writeNumber(unsigned(own.number)+1),x,y,w,h,t);
        const n2::Word q=what==1?n2::tradeWord(trade):n2::invent(n2::mix(own.who,ghost?498:497));const auto script=n2::Script(own.script);
        if(what==1&&own.both){const double s=text(o,n2::write(script,q),x,y+.20*h,w,h*.60,t);text(o,n2::write(own.script==Cord?n2::Script::Rings:n2::Script::Cord,q),x,y-.34*h,w*.8,h*.30,t);return s*.6;}
        return text(o,n2::write(script,q),x,y,w,h,t);}
    void write(){      // under fresh paint the old owner's name, or the old trade, still shows
        if(own.shop&&craft<=Enamel&&(own.state==Repainted||own.state==Changed)){ghost=true;lay();old=std::move(ink);ink=Ink{};tubes=0;ghost=false;}lay();}
    void lay(){
        std::vector<Stroke>& o=ink.s;const double k=b.rim==Disc||b.rim==Oval?.70:b.rim==Arch?.84:b.rim==Arrow?.80:.88,a=A*k-(craft==Opal?.012:0),e=b.rim==Arch?B*.80:b.rim==Disc?B*.72:B*.84,low=b.rim==Arch?-.06*B:0;line=craft==Neon?R:std::clamp((craft==Enamel?.060:.070)*std::min(a,e),.0035,.026);
        thin=line;const unsigned says=900u+17u*unsigned(own.trade),name=40000u+own.who;const bool bare=own.home;const auto put=[&](int what,double x,double y,double w,double h){const size_t n=o.size();int t=0;if(own.shop&&own.state==Dead&&(what==2||(what==1&&own.odds(62)<.5)))return;      // a dead sign has lost whole pieces, the name first
            if(own.shop){const double s=say(o,what,x,y,w,h,t);if(what)thin=std::min(thin,s*.045);}else if(what==0)emblem(o,own.trade,x,y,std::min(w,h));else if(what==3)numeral(o,x,y,w,h,own.number+1,t);else{const double fine=own.script==Ring?.040:own.script==Frames?.045:.050;thin=std::min(thin,std::min(h,w)*fine);word(o,own.script,x,y,w,h,what==1?says:name,craft==Neon?R:std::min(line,h*fine),t);}int most=0;for(size_t i=n;i<o.size();++i){o[i].tube+=tubes;most=std::max(most,o[i].tube+1);o[i].tint=what==2?1:0,o[i].wide=what==0?0:1;}tubes=std::max(tubes,most);};
        if(craft==Points){}
        else if(b.rim==Cutout){if(own.shop){int t=0;say(o,own.home?3:0,0,0,2*std::min(A,B)*.84,2*std::min(A,B)*.84,t);}else emblem(o,own.trade,0,0,2*std::min(A,B)*.84);for(auto& s:o)tubes=std::max(tubes,s.tube+1);}
        else if(bare||craft==Enamel&&var==5){put(3,0,low,2*a,2*e*.86);}
        else if(a>2.1*e){const double z=2*e;if(a>3.4*e){put(0,-a+z/2,low,z,z);const double free=2*a-z*1.12,w1=free*.56,w2=free*.36;put(1,-a+z*1.12+w1/2,low,w1,z*.86);put(craft==Enamel?3:2,a-w2/2,low,w2,z*.66);}else{put(0,-a+z/2,low,z,z);put(1,(z*1.1)/2,low,2*a-z*1.1,z*.84);}}
        else if(e>1.4*a){const double z=2*a*.96,left=2*e-z*1.06;put(0,0,low+e-z/2,z,z);const int n=std::clamp(int(left/(1.05*a)),1,4);for(int i=0;i<n;++i)put(i==0?1:i==n-1&&n>2?3:2,0,low+e-z*1.06-left*(i+.5)/n,2*a*.94,left/n*.80);}
        else{const double z=1.24*e;put(0,0,low+e-z/2,2*a,z);put(1,0,low-e+.33*e,2*a*(b.rim==Disc||b.rim==Oval?.66:.94),.60*e);}
        ink.close(A,B,b.rim==Cutout?(craft==Neon?.075:.052):std::max(.05,3*line));
        if(craft==Neon)for(const Stroke& s:o)if(!steady_(s.tube))restless=true;
    }
    bool dead(int t)const{if(own.shop)return !own.lit||rnd(int(own.who)+3,t,1202)<(own.state==HalfDead?.36:.006);return rnd(int(own.who)+3,t,1202)<.035+.01*own.age*(own.odds(9)<.3);}
    bool steady_(int t)const{const double r=rnd(int(own.who)+3,t,1203);if(own.shop)return own.state!=HalfDead||own.odds(10)>.15||r>.12;return own.odds(10)>.30||r>.12;}
    // ---- what carries it
    void stand(){
        body.id=own.raw|1u;const Body::Skin iron{Dark},steel{Hull,{.26,.27,.26},{},.42},rubber{Dark,{.02,.02,.021},{},.6},box{Hull,own.who%2?P{.17,.18,.165}:P{.10,.115,.12}},clay{Hull,{.50,.46,.38},{},.35},brass{Bronze};const bool two=b.mount==Blade||b.mount==Hung;
        const auto arm=[&](double y,double out){body.rod({0,y,0},{0,y,out},.011,iron);body.box({-.03,y-.055,0},{.03,y+.055,.008},iron);body.rod({0,y+.035,.006},{0,y+.035,.014},.007,iron);body.rod({0,y-.035,.006},{0,y-.035,.014},.007,iron);};
        if(b.mount==Flat){slab.push_back({{{0,0,b.off},{1,0,0},{0,1,0},{0,0,1}},false});const double z=b.off-H;if(craft==Enamel){for(double x:{-.80,.80})for(double y:{-.74,.74}){if(var==1)continue;const double X=x*A,Y=y*B;if(rim(X,Y)>-.012)continue;body.rod({X,Y,0},{X,Y,z},.009,iron);body.rod({X,Y,b.off+H-.001},{X,Y,b.off+H+.0028},.0062,brass);}if(var==1)for(int k=0;k<3;++k){const double g=k*2.0944+.5236,X=.80*A*std::cos(g),Y=.80*A*std::sin(g);body.rod({X,Y,0},{X,Y,z},.009,iron);body.rod({X,Y,b.off+H-.001},{X,Y,b.off+H+.0028},.0062,brass);}if(var==4)body.rod({0,0,0},{0,0,z},.014,iron);}
            else{const int n=std::max(2,int(A/.42)+1);for(int k=0;k<n;++k){const double x=A*.82*(2.*k/(n-1)-1);double y0=-B*.62,y1=B*.62;if(b.rim==Cutout)y0=-.12*B,y1=.12*B;if(craft==Brush)body.box({x-.028,y0,0},{x+.028,y1,z},{Timber});else{body.box({x-.018,y0,0},{x+.018,y1,.006},iron);for(double y:{y0+.03,y1-.03})body.rod({x,y,0},{x,y,z},.010,iron);}}}}
        else if(two){const double z=b.off+A;slab.push_back({{{0,0,z},{0,0,-1},{0,1,0},{1,0,0}},true});if(b.mount==Blade){const double y=b.rim==Square?B*.66:B*.30;for(double e:{-y,y}){const double in=b.rim==Square?A:A*std::sqrt(std::max(0.,1-sq_(e/B)));arm(e,z-in+.02);}if(B>.6)body.rod({0,y-.42,.01},{0,y-.02,z-A-.01},.008,iron);}
            else{const double y=B+.15;arm(y,z+A*.86);body.rod({0,y-.34,.008},{0,y-.008,.30},.008,iron);body.rod({0,y,z+A*.86},{0,y,z+A*.86+.012},.018,iron);for(double e:{-.62,.62}){const double Y=[&]{for(double q=B;q>-B;q-=.004)if(rim(-e*A,q)<-.004)return q;return 0.;}();body.rod({0,y,z+e*A},{0,Y-.012,z+e*A},craft==Brush?.0032:.006,craft==Brush?Body::Skin{Dark}:steel);body.rod({0,y-.014,z+e*A},{0,y+.014,z+e*A},.016,iron);}}}
        else if(b.mount==Banner){slab.push_back({{{0,0,b.off+A},{0,0,-1},{0,1,0},{1,0,0}},true});body.rod({0,B+.004,0},{0,B+.004,b.off+2*A+.05},.013,{Timber});body.rod({0,-B-.004,b.off-.02},{0,-B-.004,b.off+2*A+.02},.009,{Timber});body.box({-.035,B-.06,0},{.035,B+.07,.010},iron);body.cable({0,B+.05,.01},{0,B+.018,b.off+2*A},.0,.003,rubber);}
        else{const double lean=.20,mid=B+.07;for(int e:{-1,1}){const P out=(P{0,std::sin(lean),e*std::cos(lean)}).unit(),right{double(e),0,0},up=out.cross(right);slab.push_back({{P{0,mid*std::cos(lean),e*(.03+mid*std::sin(lean))}+P{0,.03,0},right,up,out},false});const Panel& p=slab.back().at;for(int s:{-1,1})body.add(Box,p.c+right*(s*(A-.018))-out*.020-up*.035,{.018,B+.035,.011},{Timber},up,right);}body.rod({-A+.03,2*mid*std::cos(lean)-.045,0},{A-.03,2*mid*std::cos(lean)-.045,0},.007,iron);body.cable({A-.02,.30,.11},{A-.02,.30,-.11},.035,.003,rubber);}
        if(own.shop&&own.state==Gone)slab.clear();      // taken down: what held it is still there
        // Edges and frames
        if(craft==Opal){const Body::Skin rimmed{Hull,own.who%3==0?P{.045,.075,.085}:own.who%3==1?P{.10,.03,.025}:P{.055,.055,.06}};for(const Slab& s:slab){const Panel& p=s.at;const auto at=[&](double x,double y,double z){return p.c+p.right*x+p.up*y+p.out*z;};const double H1=H+.010,t=.011;if(b.rim==Disc){for(int k=0;k<28;++k){const double g=k*tau_/28;body.add(Box,at((A+t*.6)*std::cos(g),(A+t*.6)*std::sin(g),0),{(A+t)*std::tan(M_PI/28)*1.02,t,H1},rimmed,p.right*std::cos(g)+p.up*std::sin(g),p.right*-std::sin(g)+p.up*std::cos(g));}}else{for(int e:{-1,1}){body.add(Box,at(e*(A+t*.8),b.rim==Arch?-.10*B:0,0),{t,b.rim==Arch?B*.90:B+2*t,H1},rimmed,p.up,p.right);if(e<0||b.rim!=Arch)body.add(Box,at(0,e*(B+t*.8),0),{A,t,H1},rimmed,p.up,p.right);}}}}
        // Neon: a painted sheet rim stands a finger past the tubes, so from the side one sees a case and no pegs, and rain drips off before the glass.
        if(craft==Neon&&b.rim!=Cutout)for(const Slab& s:slab){const Panel& p=s.at;const Body::Skin side_{Hull,mix(ground,box.paint,.5)};const auto at=[&](double x,double y,double z){return p.c+p.right*x+p.up*y+p.out*z;};const double H1=H+(s.back?1.:.5)*(D+.014),mid=s.back?0:.5*(D+.014),t=.004;
            if(b.rim==Disc){for(int k=0;k<36;++k){const double g=k*tau_/36;body.add(Box,at((A+t)*std::cos(g),(A+t)*std::sin(g),mid),{(A+2*t)*std::tan(M_PI/36)*1.02,t,H1},side_,p.right*std::cos(g)+p.up*std::sin(g),p.right*-std::sin(g)+p.up*std::cos(g));}}
            else{const double top=.42*std::min(A,B),R_=(A*A+top*top)/(2*top),up=b.rim==Arch?B-top:B;for(int e:{-1,1})body.add(Box,at(e*(A+t),(up-B)/2,mid),{(up+B)/2+2*t,t,H1},side_,p.right,p.up);body.add(Box,at(0,-B-t,mid),{A,t,H1},side_,p.up,p.right);
                if(b.rim!=Arch)body.add(Box,at(0,B+t,mid),{A,t,H1},side_,p.up,p.right);else{const double half=std::asin(std::min(1.,A/R_));for(int k=0;k<18;++k){const double g=half*(2*(k+.5)/18-1);body.add(Box,at((R_+t)*std::sin(g),B-R_+(R_+t)*std::cos(g),mid),{(R_+2*t)*std::tan(half/18)*1.03,t,H1},side_,p.right*std::sin(g)+p.up*std::cos(g),p.right*std::cos(g)-p.up*std::sin(g));}}}}
        if(craft==Points)for(const Slab& s:slab){const Panel& p=s.at;const auto at=[&](double x,double y,double z){return p.c+p.right*x+p.up*y+p.out*z;};const double H1=H+.016,t=.013;if(b.rim==Disc){for(int k=0;k<28;++k){const double g=k*tau_/28;body.add(Box,at((A+t*.6)*std::cos(g),(A+t*.6)*std::sin(g),0),{(A+t)*std::tan(M_PI/28)*1.02,t,H1},box,p.right*std::cos(g)+p.up*std::sin(g),p.right*-std::sin(g)+p.up*std::cos(g));}}else for(int e:{-1,1}){body.add(Box,at(e*(A+t),0,0),{t,B+2*t,H1},box,p.up,p.right);body.add(Box,at(0,e*(B+t),0),{A,t,H1},box,p.up,p.right);}
            if(b.mount==Flat&&b.rim!=Disc){body.add(Box,at(0,B+2*t+.002,H1+.045),{A+2*t,.002,.045+H1},box,p.up,p.right);}}
        // Current: a transformer and its cables for tubes, a small box and a cable for the rest; painted and enamel signs have a hooded lamp or nothing.
        if(craft==Neon){const P c=b.mount==Flat?P{A*.55,-B-.11,.045}:b.mount==Hung?P{.10,B+.02,.05}:P{0,B+.10,b.off+A*.4};const bool on=b.mount==Blade&&b.rim==Square;body.box(c-P{.075,.055,.045},c+P{.075,.055,.045},box);for(int k=0;k<4;++k)body.box(c+P{-.079,-.030+.018*k,-.030},c+P{.079,-.024+.018*k,.030},iron);
            const P in=on?P{0,B,b.off+A*1.2}:b.mount==Blade?P{0,B*.92,b.off+A}:b.mount==Hung?P{0,B*.90,b.off+A*.7}:b.rim==Cutout?P{0,-.10*B,b.off-H}:P{A*.40,-B*.90,b.off-H};for(double e:{-.018,.018}){body.cable(c+P{e,on?.03:.05,.02},in+P{e*.4,0,0},.03,.0036,rubber);body.rod(c+P{e,.052,.02},c+P{e,.080,.02},.008,clay);}body.cable(c+P{0,0,-.04},{c.x+.05,c.y+(b.mount==Flat?-.30:.26),.008},.05,.006,rubber);
            holders=body.solid.size();for(const Slab& s:slab)for(int f=0;f<(s.back?2:1);++f){const Panel p=side(s,f);for(const Stroke& q:ink.s){const int m=std::max(1,int(std::lround(q.length()/.22)));const auto spot=[&](double t,double z){const P a=q.at(t);return p.c+p.right*a.x+p.up*a.y+p.out*(H+z);};for(int i=0;i<m;++i){const double t=(i+.5)/m;body.rod(spot(t,0),spot(t,D-R*.8),.0032,clay);}if(!(q.arc&&q.a1-q.a0>6.2))for(double t:{0.,1.})body.rod(spot(t,0),spot(t,D*.60),R*1.15,rubber);}}}
        else if(craft==Opal||craft==Points){if(b.mount==Flat){body.box({A*.4-.05,-B-.17,0},{A*.4+.05,-B-.07,.045},box);body.cable({A*.4,-B-.08,.03},{A*.30,-B+.02,b.off-H-.005},.03,.006,rubber);}else body.cable({.012,B*.5,b.off+.01},{.03,B*.5+.22,.01},.06,.006,rubber);holders=body.solid.size();}
        else{holders=body.solid.size();if(own.lamp&&b.mount!=Stand&&b.mount!=Banner){const int n=b.mount==Flat&&A>.75?2:1;const P warm=even({1.,.60,.27});const double L=!own.lit?0:own.odds(12)<.5?6500:3800,r=.027;for(int s=0;s<(b.mount==Flat?1:1);++s)for(int k=0;k<n;++k){const double x=n==2?(k?.52:-.52)*A:0;P root,top,at,axis;
                    if(b.mount==Flat){root={x,B+.09,0};top={x,B+.30,.13};at={x,B+.17,b.off+.36+.12*B};axis=(P{0,-1,-.75}).unit();}else{root={0,B+.34,0};top={0,B+.44,.14};at={.24,B+.24,b.off+A};axis=(P{-.62,-1,0}).unit();}
                    body.box(root-P{.03,.06,0},root+P{.03,.06,.008},iron);body.rod(root,top,.0075,iron);const P elbow=at-axis*.085+(b.mount==Flat?P{0,.04,-.10}:P{0,.10,0});body.rod(top,elbow,.0075,iron);body.rod(elbow,at-axis*.07,.0075,iron);
                    Solid& h=body.add(Curve,at-axis*.040,{.092,.046,.092},{Hull,own.who%2?P{.055,.11,.09}:P{.17,.05,.035}},axis*-1.);const double q[8]={1,1,-.42,.06,0,0,.50,0};std::copy(q,q+8,h.s);body.rod(at-axis*.10,at-axis*.066,.021,iron);body.add(Oval,at,{r,r*1.1,r},{Hull,{.8,.78,.7},warm*(L*unit_),.3},axis*-1.);if(L<=0)continue;hood.push_back({at,axis,r,warm*L});
                    Spot l;l.at=at+axis*.03;l.aim=axis;l.size=.05;l.edge=.05;l.full=.45;l.reach=12;l.power=warm*(L*M_PI*r*r*1.8/250);spots.push_back(l);}}}
        body.close();lo=body.lo;hi=body.hi;for(const Slab& s:slab)for(int i=0;i<8;++i){const P q=s.at.c+s.at.right*(i&1?A:-A)+s.at.up*(i&2?B:-B)+s.at.out*(i&4?H+D+.02:-H-D-.02);lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}
        // The means of its iron and wood, one per kind of skin: beyond a few millimetres a pixel nobody needs more.
        for(size_t i=0;i<body.solid.size();++i){int k=-1;for(size_t j=0;j<i&&k<0;++j)if(body.solid[j].mat==body.solid[i].mat&&(body.skin[j].paint-body.skin[i].paint).size()<1e-9&&(body.skin[j].glow-body.skin[i].glow).size()<1e-9&&body.skin[j].rough==body.skin[i].rough)k=plainOf[j];if(k<0){k=int(plain.size());Shine sum;sum.colour=P{0,0,0};sum.rough=sum.metal=0;int n=0;const Solid& q=body.solid[i];for(int e=0;e<48;++e){const P n0=e&1?q.u:q.v;Hit h;h.t=1;h.n=n0;h.id=int(i);Shine s;const P at=q.c+q.u*(q.h.x*(2*rnd(e,1,77)-1))+q.v*(q.h.y*(2*rnd(e,2,77)-1))+q.w*(q.h.z*(2*rnd(e,3,77)-1));body.dress(h,at+n0,n0*-1.,.012,s);sum.colour=sum.colour+s.colour;sum.rough+=s.rough;sum.metal+=s.metal;++n;}sum.colour=sum.colour*(1./n);sum.rough/=n;sum.metal/=n;sum.glow=body.skin[i].glow;plain.push_back(sum);}plainOf.push_back(k);}
    }
    Panel side(const Slab& s,int f)const{Panel p=s.at;if(f){p.right=p.right*-1.;p.out=p.out*-1.;}return p;}
    // ---- faces
    double wide(int w)const{return ink.s[size_t(w)].wide?thin:line;}      // half the width of a stroke
    double tubeLight(double x,double y,double z,P* two,bool steady)const{(void)steady;two[0]=two[1]={0,0,0};for(const Piece_& q:piece){const double v=onPlane(q,x,y,z);const bool s=steady_(q.tube);two[s?0:1]=two[s?0:1]+tint[q.tint]*(candela*v);}return 0;}
    void store(){
        const double t=std::clamp(std::max(A,B)/110,.004,.012);
        if(craft==Neon){candela=700*2*R;std::vector<Stroke> on;for(const Stroke& s:ink.s)if(!dead(s.tube))on.push_back(s);piece=pieces(on);{double l=1e-9,xx=0,yy=0,xy=0;for(const Piece_& q:piece){const double a=q.x1-q.x0,b_=q.y1-q.y0;l+=q.l;xx+=a*a/q.l;yy+=b_*b_/q.l;xy+=a*b_/q.l;}axx=xx/l;ayy=yy/l;axy=xy/l;}
            const auto lit_=[this,t](Means& m){m.fill(A,B,t,[&](double x,double y,Look& k){P two[2];tubeLight(x,y,D,two,true);const double in=std::clamp(.5-rim(x,y)/t,0.,1.);k.colour=ground;k.glow=times(ground,two[0])*(1/M_PI);int w=0;const double e=ink.near(x,y,w);const double c=std::clamp((R-e)/t+.5,0.,1.)*std::min(1.,2*R/t);if(e<ink.limit&&c>0&&!dead(ink.s[size_t(w)].tube)&&steady_(ink.s[size_t(w)].tube))k.glow=k.glow+tint[ink.s[size_t(w)].tint]*(700*c);return in;});};lit_(means);means.keepCoarse(lit_);
            const auto weary_=[this,t](Means& m){m.fill(A,B,t,[&](double x,double y,Look& k){P two[2];tubeLight(x,y,D,two,true);const double in=std::clamp(.5-rim(x,y)/t,0.,1.);k.colour=ground;k.glow=times(ground,two[1])*(1/M_PI);int w=0;const double e=ink.near(x,y,w);const double c=std::clamp((R-e)/t+.5,0.,1.)*std::min(1.,2*R/t);if(e<ink.limit&&c>0&&!dead(ink.s[size_t(w)].tube)&&!steady_(ink.s[size_t(w)].tube))k.glow=k.glow+tint[ink.s[size_t(w)].tint]*(700*c);return in;});};if(restless){weary_(tired);tired.keepCoarse(weary_);}
            return;}
        if(craft==Opal){bright=!own.lit?0:own.age>=4?120:85;const double step=.17;const bool tall=B>A;const double wide=tall?A:B;const int n=std::max(1,int(std::lround(2*wide/step)));for(int i=0;i<n;++i)tubeAt.push_back(-wide+2*wide*(i+.5)/n);}
        const auto pane_=[this,t](Means& m){m.fill(A,B,t,[&](double x,double y,Look& k){k=face(x,y,t,{0,0,-1});return std::clamp(.5-rim(x,y)/t,0.,1.);});};pane_(means);means.keepCoarse(pane_);
    }
    // Paint, enamel, or a lit pane at a place of the face, averaged over px. v: the ray in the axes of the face, for what lies behind glass.
    Look face(double x,double y,double px,P v)const{
        Look k;int w=0;const double e0=ink.near(x,y,w);const int seed=int(own.who);const double rimd=-rim(x,y);
        if(craft==Brush){
            const bool cloth=b.mount==Banner;const double hand=line*.22*(noise(x/.05,y/.05,seed+813)-.5)*keep(.1,px)+line*.35*(noise(x/.09,y/.07,seed+814)-.5);const double e=e0+hand*(ink.s[size_t(w)].wide?thin/line:1.)-wide(w);P c=ground*(1+(cloth?.10:.20)*(noise(x/.35,y/.02,seed+812)-.5)*keep(.03,px)+.16*(noise(x/.4,y/.3,seed+811)-.5));
            const P ink_=(ink.s[size_t(w)].tint?accent:mark)*(1+.25*(noise(x/.006,y/.05,815)-.5)*keep(.012,px));if(b.rim==Cutout){const double in=inkAt(std::abs(e0-ink.limit+.014)-.0035,px);c=mix(mark*.9,ground,std::clamp(.5-(e0-line*1.2)/std::max(px,.0008),0.,1.));c=mix(c,ground*.5,in);}else{if(!old.s.empty()){int j=0;c=mix(c,mix(mark,ground,.35),.34*inkAt(old.near(x,y,j)-line*.9,px));}c=mix(c,ink_,inkAt(e,px));if(!cloth)c=mix(c,mark,.85*inkAt(std::abs(rimd-.030)-.0045,px));}
            if(cloth){const double thread=1+.18*keep(.0022,px)*std::cos(x*tau_/.0011)*std::cos(y*tau_/.0011),fade=.80+.20*noise(x/.2,y/.5,seed+820);k.colour=c*(thread*fade);k.rough=.92;return k;}
            const double grainy=grain(x*.4,y*2.2,.05,4,px,seed+821),stripes=noise(x/.6,y/.0045,seed+822)-.5;const P wood=P{.25,.195,.14}*std::max(.3,1+1.1*grainy+.45*stripes*keep(.009,px));const double plank=.145,seam=inkAt(std::abs(wave_(y/plank+.27*(seed%4)))*plank-.0012,px)*(b.rim==Cutout?0:1);
            const double n=.5+.55*(noise(x/.11,y/.011,seed+816)-.5)*keep(.022,px)+.45*(noise(x/.4,y/.06,seed+817)-.5)*keep(.12,px),kk=keep(.02,px),amount=std::min(.85,(.05+.035*own.age*0+.22*own.worn())+.45*std::exp(-(y+B)/.09)+.35*std::exp(-std::max(0.,rimd)/.025)),bare=kk*wall::Wall::eaten(amount,n)+(1-kk)*amount;
            const double run=std::max(0.,noise(x/.022,y/.6,seed+818)-.62)*keep(.044,px)*2;c=c*(1-.35*run*soft((B-y)/.3));k.colour=mix(mix(c,wood,.96*bare+.03),P{.02,.018,.015},.8*seam);k.rough=.62+.2*bare;return k;}
        if(craft==Enamel){
            const double e=e0-wide(w);P c=ground*(1+.05*(noise(x/.12,y/.12,seed+831)-.5));if(b.rim!=Arrow||var!=5)c=mix(c,mark,inkAt(std::abs(rimd-.020)-.0028,px));if(!old.s.empty()){int j=0;c=mix(c,mix(mark,ground,.5),.22*inkAt(old.near(x,y,j)-line*.9,px));}c=mix(c,ink.s[size_t(w)].tint?mix(mark,accent,.0):mark,inkAt(e,px));
            // Knocked off at the rim and round the screws; iron rusts there and runs down the glass.
            double from=rimd;for(double X:{-.80,.80})for(double Y:{-.74,.74})if(var!=1)from=std::min(from,std::hypot(x-X*A,y-Y*B)-.004);const double worn=own.shop?1.25*own.worn():.35+.9*own.odds(20),n=noise(x/.016,y/.016,seed+832)*.6+noise(x/.005,y/.005,seed+833)*.4*keep(.01,px)+.2*(1-keep(.01,px));const double lost=worn*.055*std::max(0.,n-.36)/.4-std::max(0.,from);const double chip=std::clamp(.5+lost/std::max(px,.0012),0.,1.)*soft((noise(x/.07,y/.07,seed+834)-.40)/.12);
            const double white=std::clamp(.5+(lost+.0022)/std::max(px,.0010),0.,1.)*soft((noise(x/.07,y/.07,seed+834)-.40)/.12);const P rust=P{.17,.070,.030}*(.7+.7*noise(x/.004,y/.004,seed+835)*keep(.008,px)+.35*(1-keep(.008,px)));
            const double streak=.40*worn*soft((noise(x/.013,y/.7,seed+836)-.58)/.2)*keep(.02,px)*soft((B-y)/.1);c=mix(c,P{.26,.13,.065},streak);const double dust=.22*std::exp(-std::max(0.,y+B)/.05)+.10*noise(x/.2,y/.1,seed+837);c=mix(c,P{.33,.28,.21},dust*.6);k.colour=mix(mix(c,P{.42,.41,.37},white),rust,chip);k.rough=.13+.6*chip+.25*dust;return k;}
        if(craft==Opal){
            // Three things in a row: tubes, 60 mm of air, the pane with film on it. Tubes shift behind the pane as one walks past.
            const bool tall=B>A;const double gap=H*.72,sx=std::clamp(v.x/std::max(.25,std::abs(v.z)),-2.,2.)*gap*.62,sy=std::clamp(v.y/std::max(.25,std::abs(v.z)),-2.,2.)*gap*.62;P l{0,0,0};double lit=0;
            static const P white[4]={even({.82,1.,.98}),even({.88,1.,.90}),even({1.,.86,.74}),even({1.,.93,.80})};const double u0=tall?x:y,u=u0+(tall?sx:sy),along=tall?y:x,L=tall?B:A;for(size_t i=0;i<tubeAt.size();++i){const double r=rnd(seed,int(i),841),much=own.shop&&own.state==HalfDead&&int(i)==int(own.odds(63)*double(tubeAt.size()))?.02:r<.06?.05:r<.25?.55:.90+.1*r,q=u-tubeAt[i],s=gap*.62,end=soft((L-std::abs(along))/.05);const double soft_=.0034/(q*q+s*s)*(.25+.75*end),core=.55*std::exp(-sq_(q/.016))*end*keep(.05,px)+.55*.0284/ (2*std::max(A,B)>0?.17:.17)*end*(1-keep(.05,px));l=l+white[(seed+int(i)*(r>.7))&3]*(much*(.62*soft_+1.35*core));lit+=much;}
            const double grime=1-.45*std::exp(-std::max(0.,(b.rim==Square?y+B:rimd))/.025)-.18*std::exp(-std::max(0.,rimd)/.012)-.16*noise(x/.12,y/.2,seed+842);double flies=0;if(b.rim==Square&&y<-B+.05){const int i=int(std::floor(x/.018));if(rnd(i,seed,824)<.30)flies=.7*keep(.006,px)*inkAt(std::hypot(x-(i+.5)*.018,(y+B-.007-.022*rnd(i,seed,825))*1.6)-.0028,px);}
            const double e=e0-wide(w);P film=ink.s[size_t(w)].tint?accent*.55:mark;P through{1,1,1};const bool turned=own.odds(14)<.38;const double in=inkAt(e,px);if(turned){const P field=mix(mark,accent,.25);through=mix(field,P{.95,.95,.90},in);}else{through=mix(P{.97,.96,.92},film,in);if(own.odds(15)<.5)through=times(through,mix(P{1,1,1},accent,inkAt(std::abs(rimd-.030)-.007,px)));}
            k.glow=times(l,through)*(bright*std::max(.1,grime)*(1-flies));k.colour=own.lit?mix(P{.13,.13,.125},P{.04,.04,.04},turned?.4:in):through*(.42*std::max(.1,grime));k.rough=.15;return k;}      // unlit: the film as daylight shows it
        k.colour=ground;k.rough=.5;return k;
    }
    void lights(){
        if(craft==Brush||craft==Enamel||!own.lit)return;P all=means.whole+(restless?tired.whole*.8:P{0,0,0});double area=4*A*B*means.filled;if(craft==Points){area=4*A*B*(b.rim==Disc?.785:1);all=even({1.,.46,.05})*(260*.16);}
        for(const Slab& s:slab)for(int f=0;f<(s.back?2:1);++f){const Panel p=side(s,f);const int n=std::max(A,B)>.9?2:1;for(int i=0;i<n;++i){Spot q;const double e=n==2?(i?.5:-.5):0;q.at=p.c+p.right*(A>B?e*A:0)+p.up*(B>=A?e*B:0)+p.out*(H+.05);q.aim=p.out;q.size=.42*std::min(A,B)+.28*std::max(A,B)/n;q.edge=craft==Neon&&b.rim!=Cutout?.03:-.06;q.full=.75;q.power=all*(area*.95/n/250);q.reach=std::clamp(std::sqrt(std::max({q.power.x,q.power.y,q.power.z})/.0012),5.,38.);spots.push_back(q);}}
    }
};
template<class T,class F> std::shared_ptr<const T> keptBy(uint64_t id,F make){static std::mutex lock;static std::map<uint64_t,std::shared_ptr<const T>> all;{std::lock_guard<std::mutex> hold(lock);const auto e=all.find(id);if(e!=all.end())return e->second;}const std::shared_ptr<const T> fresh=make();std::lock_guard<std::mutex> hold(lock);return all.emplace(id,fresh).first->second;}
// What the points of a display say: beads for minutes or prices, words that walk along, a dial.
inline P pointed(const Fixed& f,double now,int i,int j){
    const double x=i+.5,y=j+.5;const int W=f.W,H=f.Hn;const unsigned id=f.own.who;static const P colours[4]={{1.,.46,.05},{1.,.12,.04},{.20,1.,.42},{.75,.88,1.}};const P c=colours[int(f.own.odds(30)*3.999)],d=colours[(int(f.own.odds(30)*3.999)+1+int(id%3))%4];
    const auto disc=[](double e,double r){return std::clamp(r+.5-e,0.,1.);};    if(f.b.rim==Disc){const double X=x-W/2.,Y=y-H/2.,r=std::hypot(X,Y),a=std::atan2(X,Y)/tau_+(X<0?1:0),R=W/2.-2;const double day=std::fmod(now/3600.+id%24,24.)/24.;double v=0;if(r>R-3)for(int k=0;k<24;++k){const double g=k*tau_/24;v=std::max(v,disc(std::hypot(X-R*std::sin(g),Y-R*std::cos(g)),k%6?.35:1.1));}const double ring_=disc(std::abs(r-R*.76),1.3)*(a<day);const int beads=1+int(now/600+id)%5;double w=0;for(int k=0;k<beads;++k)w=std::max(w,disc(std::hypot(X-(k-(beads-1)*.5)*5,Y+1),1.7));return c*v+d*std::max(ring_,w);}
    const bool tall=H>W;const double run=now*(tall?6:9),L=tall?H:W,S=tall?W:H;const double u=tall?H-y:x,v=tall?x:y;      // along and across the way the words walk
    const double p=u+run,step=S*2.6;const int n=int(std::floor(p/step));const double q=p-n*step-step*.5;const int kind=int(rnd(n,int(id),1301)*3.999);double e=0;
    if(kind==0){const int b=2+int(rnd(n,int(id),1302)*3.99);for(int k=0;k<b;++k)e=std::max(e,disc(std::hypot(q-(k-(b-1)*.5)*S*.42,v-S*.5),S*.13));}
    else{const double low=S*.14,top=S*.86,w=step*.40;e=disc(std::abs(tall?v-S*.80:v-(top-1.2*(1-sq_(q/w)))),.55)*(std::abs(q)<w);const int cords=2+int(rnd(n,int(id),1303)*2.99);for(int k=0;k<cords;++k){const double a=(k+.5-cords*.5)*2*w/cords+1.5*(rnd(n*7+k,int(id),1304)-.5),end=low+(top-low)*(rnd(n*7+k,int(id),1305)<.4?.42:0);if(v>end&&v<top)e=std::max(e,disc(std::abs(q-a),.55));const double knot=end+(top-end)*(.3+.3*rnd(n*7+k,int(id),1306));e=std::max(e,disc(std::hypot(q-a,(v-knot)*1.5),1.25));}}
    (void)L;return (kind==0?d:c)*e;
}
struct Maker final:Sign {                                        // one sign as it is at this moment
    std::shared_ptr<const Fixed> f;double now;std::vector<double> level;std::shared_ptr<Means> points;P steadyGlow;double tired=1;
    static constexpr double lens=.30,full=520;
    Maker(int craft,int var,unsigned raw,double t):f(keptBy<Fixed>(uint64_t(raw)<<8|unsigned(craft*8+var),[&]{return std::make_shared<Fixed>(craft,var,raw);})),now(t){
        lo=f->lo;hi=f->hi;spots=f->spots;if(craft==Neon){level.resize(size_t(f->tubes)+1,1.);if(f->restless){const double slow=noise(t/3.1,double(f->own.who%97),1204);tired=slow<.56?.92:rnd(int(std::floor(t*17)),int(f->own.who),1205)<.45?.14:.80;}for(int i=0;i<f->tubes;++i)level[size_t(i)]=f->dead(i)?0:f->steady_(i)?1:tired;}
        if(craft==Points){points=std::make_shared<Means>();const Fixed& q=*f;const double tick=std::floor(t*8)/8;points->fill(q.A,q.B,q.pitch,[&](double x,double y,Look& k){const int i=int((x+q.A)/q.pitch),j=int((y+q.B)/q.pitch);const double r=rnd(i/16+9*(j/16),int(q.own.who),852),a=rnd(i,j,int(q.own.who)+856)<.006?0:.78+.22*r;k.glow=pointed(q,tick,i,j)*(q.own.lit?full*.283*a:0.);k.colour={.045,.045,.045};return q.rim(x,y)<0?1.:0.;});}
        steadyGlow=craft==Points?points->whole:f->means.whole+(f->restless?f->tired.whole*tired:P{0,0,0});
    }
    // Share of a sign's light that is given by air(): 0 while it is sixteen pixels or more across its short side, 1 below eight.
    // v: the ray in the axes of the face; a sign seen along the wall is narrower.
    double byShare(double t,double pixel,P v)const{return std::clamp((16-2*std::min(f->A*std::sqrt(std::max(.0225,1-v.x*v.x)),f->B*std::sqrt(std::max(.0225,1-v.y*v.y)))/(t*pixel))/8,0.,1.);}
    // A round tube shines as wide from the side as from the front, a flat face does not: what the means, which are flat, have to be raised by.
    double raised(P v)const{if(f->craft!=Neon)return 1;const double s=v.x*v.x*f->axx+v.y*v.y*f->ayy+2*v.x*v.y*f->axy;return std::min(3.,std::sqrt(std::max(0.,1-s))/std::max(.05,std::abs(v.z)));}
    P extra_(double x,double y)const{P l{0,0,0};if(!f->restless)return l;for(const Piece_& q:f->piece)if(!f->steady_(q.tube))l=l+f->tint[q.tint]*(f->candela*tired*onPlane(q,x,y,f->D));return l;}
    void seen(double x,double y,double px,P v,Look& k)const{
        const Fixed& q=*f;
        if(q.craft==Points){const double u=(x+q.A)/q.pitch,w=(y+q.B)/q.pitch,p=px/q.pitch,near_=1-soft((p-.4)/.8);points->get(x,y,px,k);if(near_>0){const Means::Level& l=points->level[0];const int i=std::clamp(int(u),0,l.w-1),j=std::clamp(int(w),0,l.h-1);const float* c=l.c[size_t(j)*l.w+i].v;const double r=std::hypot(u-i-.5,w-j-.5),in=wall::part::dot_(lens,r,std::max(p,.03)),dome=1.25-.5*sq_(std::min(1.,r/lens));k.glow=mix(k.glow,P{c[3],c[4],c[5]}*(in*dome/.283),near_);k.colour=mix(k.colour,mix(P{.018,.018,.020},P{.11,.11,.105},in),near_);k.rough=.55-.3*in*near_;}else k.rough=.45;return;}
        const double near_=wall::part::fade(.8*q.means.texel,1.6*q.means.texel,px);k.rough=q.craft==Enamel?.24:q.craft==Neon?.5:q.craft==Opal?.17:.68;if(near_<1){q.means.get(x,y,px,k);if(q.restless){Look e;q.tired.get(x,y,px,e);k.glow=k.glow+e.glow*tired;}k.glow=k.glow*raised(v);}
        if(near_>0){Look n;if(q.craft==Neon){n.colour=q.ground;n.rough=.5;Look a;q.means.get(x,y,q.means.texel,a);P two[2];q.tubeLight(x,y,q.D,two,true);n.glow=times(q.ground,two[0]+two[1]*tired)*(1/M_PI);}else n=q.face(x,y,px,v);k.colour=mix(k.colour,n.colour,near_);k.glow=mix(k.glow,n.glow,near_);k.rough=mix_(k.rough,n.rough,near_);}
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        const Fixed& q=*f;double end=far;bool any=false;Hit bh;bh.t=far;const bool solid=q.body.tree->trace(o,d,from,bh);if(solid)end=bh.t;int which=-1,panel=0;P hitA,hitB,n2;bool front=false,tube=false;P tubeN;double round=1;/* how squarely the ray meets the tube's axis */const Stroke* w=nullptr;
        for(size_t i=0;i<q.slab.size();++i){const Slab& sl=q.slab[i];const P a=sl.at.into(o),b=sl.at.turn(d);const double over=q.craft==Neon?q.D+q.R*1.5:0,Z1=q.H+over,Z0=sl.back?-Z1:-q.H;double t=from,out=end;const double p[3]={a.x,a.y,a.z},v[3]={b.x,b.y,b.z},l[3]={-q.A,-q.B,Z0},h[3]={q.A,q.B,Z1};bool in=true;
            for(int k=0;k<3&&in;++k){if(std::abs(v[k])<1e-12){in=p[k]>=l[k]&&p[k]<=h[k];continue;}const double x=(l[k]-p[k])/v[k],y=(h[k]-p[k])/v[k];t=std::max(t,std::min(x,y));out=std::min(out,std::max(x,y));}if(!in||t>=out)continue;
            const double px0=std::max(1e-5,t*pixel);
            if(q.craft==Neon&&px0<q.means.texel*1.6*std::max(.2,std::abs(b.z))){const double away=std::max(std::abs(b.z),.02);for(int f_=0;f_<(sl.back?2:1);++f_){const double sgn=f_?-1:1;if(b.z*sgn>0)continue;const double r=q.R;double u=std::max(t,(sgn*(q.H+q.D+r)-a.z)/b.z);const double stop=std::min(out,(sgn*(q.H+q.D-r)-a.z)/b.z);(void)away;
                    for(int k=0;k<60&&u<stop;++k){const P c=a+b*u;int id=0;const double X=f_?-c.x:c.x,e=q.ink.near(X,c.y,id),z=c.z*sgn-q.H-q.D,gap=std::hypot(e,z)-r;if(gap>r*4e-3){u+=gap;continue;}const Stroke& st=q.ink.s[size_t(id)];const double g=1e-5;P m{(st.off(X+g,c.y)-st.off(X-g,c.y))/(2*g)*e*(f_?-1:1),(st.off(X,c.y+g)-st.off(X,c.y-g))/(2*g)*e,z*sgn};if(m.size()<1e-9)break;m=m.unit();if(m.dot(b)>=0)break;if(u<end){const P along{-m.y,m.x,0};const double al=along.size();round=al<1e-6?1:std::sqrt(std::max(.04,1-sq_(along.dot(b)/al)));end=u;tube=true;front=false;which=int(i);panel=f_;hitA=c;hitB=b;tubeN=m;w=&st;any=true;}break;}}}
            // The slab itself
            double u=t;if(over>0){if(std::abs(b.z)<1e-12){if(std::abs(a.z)>q.H)continue;}else{const double x=(-q.H-a.z)/b.z,y=(q.H-a.z)/b.z;u=std::max(u,std::min(x,y));out=std::min(out,std::max(x,y));}if(u>=out)continue;}
            P c=a+b*u;const bool flat=std::abs(std::abs(c.z)-q.H)<1e-6;const auto edge=[&](P e){return q.rim(b.z>0&&sl.back?-e.x:e.x,e.y);};double e=edge(c);
            if(flat&&e<=0){if(u<end)end=u,which=int(i),front=true,tube=false,panel=c.z<0,hitA=c,hitB=b,any=true;continue;}
            const double run=std::hypot(b.x,b.y);if(run<1e-9)continue;for(int k=0;k<40&&u<out;++k){c=a+b*u;e=edge(c);if(e<3e-4){const double g=1e-3;P m{edge(c+P{g,0,0})-edge(c-P{g,0,0}),edge(c+P{0,g,0})-edge(c-P{0,g,0}),0};m=m.size()<1e-9?P{-b.x,-b.y,0}.unit():m.unit();if(m.dot(b)<0&&u<end)end=u,which=int(i),front=tube=false,panel=0,hitA=c,hitB=b,n2=m,any=true;break;}u+=std::max(3e-4,.85*e/run);}
        }
        if(!any){if(!solid)return false;const double px=bh.t*pixel,k=wall::part::fade(.0020,.0060,px);const Shine& m=q.plain[size_t(q.plainOf[size_t(bh.id)])];if(k>0)q.body.dress(bh,o,d,pixel,s);if(k<1){Shine e=k>0?s:Shine{};e.t=bh.t;e.flat=bh.n;e.normal=k>0?s.normal:bh.n;e.colour=mix(m.colour,s.colour,k);e.rough=mix_(m.rough,s.rough,k);e.metal=mix_(m.metal,s.metal,k);e.glow=k>0?s.glow:m.glow;s=e;}
            if(q.own.lit&&q.body.solid[size_t(bh.id)].kind==Curve&&bh.n.dot(q.body.solid[size_t(bh.id)].v)<-.9)s.glow=even({1.,.62,.30})*(900*unit_),s.colour={.75,.73,.68};
            if(!q.hood.empty()){const double px=bh.t*pixel;s.glow=s.glow*(1-(q.body.solid[size_t(bh.id)].kind==Curve?hoodShare(px):bulbShare(px,q.hood[0].r)));}
            if(q.craft==Neon&&size_t(bh.id)>=q.holders){{int best=0;double near_=1e9;P at;for(size_t i=0;i<q.slab.size();++i){const P c=q.slab[i].at.into(o+d*bh.t);if(std::abs(c.z)<near_)near_=std::abs(c.z),best=int(i),at=c;}const bool back=at.z<0;const Panel face_=q.side(q.slab[size_t(best)],back);const P n=face_.out,v=face_.turn(d);const double slant=px/std::max(.2,std::abs(v.z)),g=1-wall::part::fade(q.means.texel*.8,q.means.texel*1.6,slant);if(g>0){Look e;e.colour=q.ground;const P b=q.slab[size_t(best)].at.turn(d),m=std::abs(b.z)>1e-6?at+b*(((back?-q.H:q.H)-at.z)/b.z):at;const double X=back?-m.x:m.x;if(v.z<0&&q.rim(X,m.y)<0)seen(X,m.y,slant,v,e);s.glow=mix(s.glow,e.glow*(unit_*(1-byShare(bh.t,pixel,v))),g);s.colour=mix(s.colour,e.colour,g);s.normal=mix(s.normal,n,g).unit();}}}
            return true;}
        const Slab& sl=q.slab[size_t(which)];const Panel p=q.side(sl,panel);const double px=std::max(1e-5,end*pixel);s=Shine{};s.t=end;const double x=panel?-hitA.x:hitA.x,y=hitA.y;const P v=p.turn(d);
        if(tube){const double on=level[size_t(w->tube)],c=std::min(1.,std::abs(tubeN.dot(hitB))/round),rim=.10+1.97*std::pow(c,6.);const double slant=px/std::max(.2,std::abs(v.z)),g=wall::part::fade(q.means.texel*.8,q.means.texel*1.6,slant);
            // The means lie on the plate and hold this tube already: read where the ray meets the plate, not here, or it would shine twice.
            Look k;k.colour=q.ground;if(g<1&&std::abs(hitB.z)>1e-6){const P m=hitA+hitB*(((panel?-q.H:q.H)-hitA.z)/hitB.z);const double X=panel?-m.x:m.x;if(q.rim(X,m.y)<0)seen(X,m.y,slant,v,k);}s.flat=s.normal=sl.at.back(tubeN);s.colour=mix(k.colour,on>.5?P{.30,.29,.28}:P{.36,.36,.34},g);s.rough=.12+.4*(1-g);s.glow=mix(k.glow,q.tint[w->tint]*(700*on*mix_(1,rim,soft((2*q.R/px-1.5)/2))),g)*unit_;return true;}
        if(!front){s.flat=s.normal=sl.at.back(n2);const bool lit=q.craft==Opal;s.colour=q.craft==Brush&&q.b.mount!=Banner?P{.17,.13,.09}*(.8+.5*noise(x/.05+y/.05,hitA.z/.004,877)*keep(.008,px)):q.craft==Enamel?P{.14,.07,.04}:lit?P{.10,.10,.10}:q.ground*.8;s.rough=.7;return true;}
        Look k;seen(x,y,px/std::max(.2,std::abs(v.z)),v,k);s.flat=s.normal=p.out;const double r=-q.rim(x,y);P bend{0,0,0};if(px<.02){const double g=1e-3;if(q.craft==Enamel)bend=p.right*(.13*x/q.A)+p.up*(.13*y/q.B)+(p.right*(noise(x/.05,y/.05,q.own.who+871)-.5)+p.up*(noise(x/.05,y/.05,q.own.who+872)-.5))*(.05*keep(.05,px));else if(q.b.mount==Banner)bend=p.right*(.34*std::sin(x*17+2.2*std::sin(y*2.1+now*.8)+now*1.3)*(.35+.65*(.5-y/q.B/2)));
            if(r<.004&&q.craft!=Points&&q.craft!=Opal){const P m{q.rim(x+g,y)-q.rim(x-g,y),q.rim(x,y+g)-q.rim(x,y-g),0};bend=bend+(p.right*m.x+p.up*m.y)*(1/(2*g))*(1-r/.004)*wall::part::fade(.001,.006,px);}}s.normal=(p.out+bend).unit();
        if(s.normal.dot(d)>-1e-3)s.normal=p.out;s.colour=k.colour;s.rough=k.rough;s.glow=k.glow*(unit_*(1-byShare(end,pixel,v)));if(solid&&false)(void)bh;return true;
    }
    bool blocks(P o,P d,double from,double far)const{              // for shadows: the plate by its outline, and what carries it
        const Fixed& q=*f;Hit h;h.t=far;if(q.body.tree->trace(o,d,from,h,true))return true;for(const Slab& sl:q.slab){const P a=sl.at.into(o),b=sl.at.turn(d);for(double z:{-q.H,q.H}){if(std::abs(b.z)<1e-9)break;const double t=(z-a.z)/b.z;if(t<=from||t>=far)continue;const P c=a+b*t;if(std::abs(c.x)<q.A&&std::abs(c.y)<q.B&&q.rim(b.z>0&&sl.back?-c.x:c.x,c.y)<0)return true;}}return false;}
    bool shines()const{return f->craft>=Neon;}
    // Bulbs and the insides of their hoods are smaller than a pixel from ten metres on: from there their light is given by the share, too.
    static double bulbShare(double px,double r){return std::clamp((px/r-.45)/.5,0.,1.);}static constexpr double mouth=.092;static double hoodShare(double px){return std::clamp((px/mouth-.30)/.4,0.,1.);}
    bool gives(P o,double pixel)const{                             // is air() anything at all for an eye at o?
        for(const auto& h:f->hood)if(bulbShare((h.at-o).size()*pixel,h.r)>0)return true;if(!shines())return false;for(const Slab& sl:f->slab)for(int e=0;e<(sl.back?2:1);++e){const Panel p=f->side(sl,e);const P c=p.c+p.out*f->H-o;const double t=c.size();if(p.out.dot(c)<0&&byShare(t*1.05,pixel,p.turn(c*(1/t)))>0)return true;}return false;}
    // The light of a sign that has become a few pixels or less, by the share of the pixel that it covers. o, d in its axes; far: what the ray ran into.
    P air(P o,P d,double from,double far,double pixel)const{
        P sum{0,0,0};for(const auto& h:f->hood){const P c=h.at-o;const double t=c.dot(d),px=t*pixel;if(t<=from||t>far+.6+px)continue;const double g=bulbShare(px,h.r);if(g<=0)continue;const double open=-c.dot(h.axis)/c.size();if(open<-.25)continue;const P off=d*t-c;P side_=P{0,1,0}.cross(d);const double l=side_.size();if(l<1e-6)continue;side_=side_*(1/l);const double x=off.dot(side_),y=off.dot(d.cross(side_));
            const auto part=[&](double half){const auto one=[&](double v){return std::max(0.,std::min(v+px/2,half)-std::max(v-px/2,-half))/px;};return one(x)*one(y);};sum=sum+h.glow*(g*soft((open+.25)/.75)*part(.8862*h.r));if(open>.02)sum=sum+even({1.,.62,.30})*(900*hoodShare(px)*part(.8862*mouth*std::sqrt(open)));}
        if(!shines())return sum*unit_;for(const Slab& sl:f->slab)for(int e=0;e<(sl.back?2:1);++e){const Panel p=f->side(sl,e);const P c=p.c+p.out*f->H-o;const double t=c.dot(d);if(t<=from||t>far+.6+t*pixel)continue;const P way=c*(1/c.size());const double g=byShare(t,pixel,p.turn(way));if(g<=0)continue;const double turn=-p.out.dot(way);if(turn<=0)continue;
            const double px=t*pixel;const P off=d*t-c;P side_=p.up.cross(way);const double l=side_.size();if(l<1e-6)continue;side_=side_*(1/l);const P high=way.cross(side_);const double a=f->A*std::sqrt(std::max(0.,1-sq_(p.right.dot(way)))),b=f->B*std::abs(p.up.dot(high)),x=off.dot(side_),y=off.dot(high);
            const auto over=[&](double v,double h){return std::max(0.,std::min(v+px/2,h)-std::max(v-px/2,-h))/px;};const double share=over(x,a)*over(y,b);if(share>0){const auto middle=[&](double v,double h){return .5*(std::min(v+px/2,h)+std::max(v-px/2,-h))/std::max(1e-6,h);};const double X=middle(x,a)*f->A*(p.right.dot(side_)<0?-1:1),Y=middle(y,b)*f->B;const double wide=px*std::clamp(std::max(f->A/std::max(1e-6,a),f->B/std::max(1e-6,b)),1.,5.);Look k;if(f->craft==Points)points->get(X,Y,wide,k);else{f->means.get(X,Y,wide,k);if(f->restless){Look e;f->tired.get(X,Y,wide,e);k.glow=k.glow+e.glow*tired;}}sum=sum+k.glow*(share*g*raised(p.turn(way))*k.cover);}}
        return sum*unit_;
    }
};
}
