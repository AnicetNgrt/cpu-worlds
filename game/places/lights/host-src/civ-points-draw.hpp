// Second half of civ-points.hpp, included once inside civ-city.cpp before air(): namespace civcity, everything of the place is known here.
struct Dots {                                                          // the points of one picture, in blocks of 8 x 8 tiles of 32 x 32 pixels. A block picks its points from the finished tree when its first pixel asks: who draws one strip pays for one strip
    static constexpr int side=32,wide=8;
    struct Dot {int twig,a,b;float x,y,far,peak,reach;double most2;P way,light;};     // twig: its sum in the store or -1; a to b: its lamps; light: of all of them, unhidden, over distance squared
    int nx=0,ny=0,bx=0,by=0;double up=1;bool ready=false;struct Touch {int dot;float w;};struct Tile {std::once_flag one;std::array<int,side*side+1> from;std::vector<Touch> list;};
    struct Block {std::once_flag one;std::vector<Dot> dot;std::vector<int> first,list;std::unique_ptr<Tile[]> tile;std::unique_ptr<std::atomic<float>[]> seen;};std::unique_ptr<Block[]> block;std::shared_ptr<const pts::State> state;std::atomic<size_t> made{0},blocks{0};
    ~Dots(){static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;if(tell&&ready)std::fprintf(stderr,"PERI_CIV: %zu points in %zu of %d blocks of this view\n",made.load(),blocks.load(),bx*by);}
          // seen: share that is not hidden, under 0: not asked yet
};
static P p3(const float (&q)[3]){return {q[0],q[1],q[2]};}
static P p3(const double (&q)[3]){return {q[0],q[1],q[2]};}
// Does a ray from o towards this point of lamp b reach the lamp itself?
static bool reaches(const View& v,const pts::Bulb& b,P o,P to,bool forms){
    const P e=to-o;const double l=e.size();const P d=e*(1/l);Found h;h.t=l+b.r;if(!v.at.trace(o,d,.02,h)||h.mat!=Lamp||(o+d*h.t-p3(b.at)).size()>b.r*1.05+1e-3)return false;
    FormHit form;return !(forms&&!v.forms->empty()&&meet(v,o,d,.02,h.t,1/v.scale,form));
}
// Share of a lamp's area seen from o, by fixed rays over the ball round it (tubes: along the tube). They hang on the lamp, not on the camera.
static double seenFrom(const View& v,const pts::Bulb& b,P o,int rays,bool forms,int skip=0,int all=0){
    const P at=p3(b.at),e=at-o,way=e.unit(),a=(std::abs(way.y)<.9?P{0,1,0}:P{1,0,0}).cross(way).unit(),c=way.cross(a);const double turn=double(b.lamp)*.7548776662;int hit=0;if(!all)all=rays;
    for(int j=skip;j<skip+rays;++j){
        const double place=(j+.5)/all,k=b.r*1.01*std::sqrt(place),w=2.3999632297*j+6.283185307*(turn-std::floor(turn));
        hit+=reaches(v,b,o,b.tube?at+p3(b.axis)*(1.9*place-.95):at+a*(k*std::cos(w))+c*(k*std::sin(w)),forms);
    }
    return double(hit)/rays;
}
static unsigned long long pointMark(const pts::Store& s){                // of all lamps of the place: another town, another file
    unsigned long long h=1469598103934665603ull;const auto eat=[&](long long q){for(int i=0;i<8;++i){h^=(unsigned long long)(q>>(8*i)&255);h*=1099511628211ull;}};
    eat((long long)s.bulb.size());for(const auto& b:s.bulb){for(float q:b.at)eat(std::lround(q*200));eat(std::lround(b.r*2000));}return h;
}
static void makePoints(const View& v,pts::Store& s,const char* to){
    const auto t0=std::chrono::steady_clock::now();const size_t n=s.bulb.size();std::vector<unsigned char> all(n*pts::cells,0);std::atomic<size_t> next{0},rays{0};std::vector<std::thread> crew;
    for(unsigned k=0;k<std::max(1u,std::thread::hardware_concurrency());++k)crew.emplace_back([&]{for(size_t i;(i=next.fetch_add(1))<n;){
        const auto& b=s.bulb[i];unsigned char* t=all.data()+i*pts::cells;double share[pts::cells];bool any=false;const auto from=[&](int c){double x,y,z;pts::way(c%pts::around,c/pts::around,x,y,z);return p3(b.at)+P{x,y,z}.unit()*300.;};
        for(int c=0;c<pts::cells;++c){share[c]=seenFrom(v,b,from(c),1,false,c&7,8);any|=share[c]>0;}rays+=pts::cells;      // one ray in each direction, each at another spot of the lamp
        if(!any)continue;for(int c=0;c<pts::cells;++c)t[c]=(unsigned char)std::lround(255*seenFrom(v,b,from(c),8,false));rays+=8*pts::cells;
    }});
    for(auto& q:crew)q.join();std::FILE* f=std::fopen(to,"wb");if(!f)stop(std::string("cannot write ")+to);const unsigned long long head[3]={0x31504f494e5453ull,pointMark(s),n};std::fwrite(head,sizeof head,1,f);size_t kept=0;
    for(size_t i=0;i<n;++i){const unsigned char* t=all.data()+i*pts::cells;if(std::all_of(t,t+pts::cells,[](unsigned char q){return !q;}))continue;const int id=int(i);std::fwrite(&id,sizeof id,1,f);std::fwrite(t,pts::cells,1,f);++kept;}
    if(std::fclose(f))stop(std::string("cannot write ")+to);
    std::fprintf(stderr,"PERI_CIV: points file: %zu of %zu lamps can be seen from outside, %zu million rays, %.1f s\n",kept,n,rays.load()/1000000,std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());
}
static int twigOf(pts::Store& s,std::vector<int>& order,int a,int b){    // halves along the longest side, down to single lamps
    const int at=int(s.twig.size());s.twig.push_back({});P lo=p3(s.bulb[size_t(order[size_t(a)])].at),hi=lo;
    for(int i=a;i<b;++i){const P q=p3(s.bulb[size_t(order[size_t(i)])].at);lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}
    const P mid=(lo+hi)*.5,size=hi-lo;double r=0;for(int i=a;i<b;++i)r=std::max(r,(p3(s.bulb[size_t(order[size_t(i)])].at)-mid).size());int left=-1,right=-1;const int sum=b-a>=8?s.sums++:-1;
    if(b-a>1){
        const int m=(a+b)/2,axis=size.x>=size.y&&size.x>=size.z?0:size.y>=size.z?1:2;const auto of=[&](int q){return s.bulb[size_t(q)].at[axis];};
        std::sort(order.begin()+a,order.begin()+b,[&](int p,int q){return of(p)<of(q)||(of(p)==of(q)&&p<q);});left=twigOf(s,order,a,m);right=twigOf(s,order,m,b);
    }
    s.twig[size_t(at)]={{float(mid.x),float(mid.y),float(mid.z)},float(r),a,b,left,right,sum};return at;
}
// A town as light only (`light` lines of the list of places). One record per patch and layer; layer 3: the lamps themselves.
struct LightOne {float at[3],light[3],layer;unsigned char share[pts::cells];};
struct LightHead {unsigned long long magic,count;double origin[3],east[3],up[3],north[3],middle[3],half;float hours[4][24];};
static constexpr unsigned long long lightMagic=0x31544847494c5754ull;
static void lightOut(const View& v,const pts::Store& s,size_t n){       // n: so many are lamps, the rest patches of stored light
    const char* to=std::getenv("PERI_CIV_LIGHTMAKE");if(!to||!*to)return;const bool fronts=ShopFronts::on();const auto on=[&](size_t i,double h){return s.bulb[i].tube||!fronts||v.at.shopList.burns(size_t(s.bulb[i].lamp),h);};
    struct Cell {double light[3]{},at[3]{},all=0,share[pts::cells]{};};std::map<std::array<int,3>,Cell> cell;double hour[24]{};LightHead q{};q.magic=lightMagic;std::vector<LightOne> out;
    for(size_t i=0;i<n;++i){const auto& b=s.bulb[i];double w=0,seen=0;for(int c=0;c<3;++c)w+=double(b.glow[c])*b.area;for(int k=0;k<pts::cells;++k)seen+=s.share[i*pts::cells+size_t(k)];for(int h=0;h<24;++h)if(on(i,h))hour[h]+=w*seen;
        if(!on(i,21))continue;Cell& e=cell[{int(std::floor(b.at[0]/48)),int(std::floor(b.at[1]/48)),int(std::floor(b.at[2]/48))}];for(int c=0;c<3;++c)e.light[c]+=double(b.glow[c])*b.area,e.at[c]+=w*b.at[c];e.all+=w;for(int k=0;k<pts::cells;++k)e.share[k]+=w*s.share[i*pts::cells+size_t(k)];}
    std::memcpy(q.hours,s.hours,sizeof q.hours);for(int h=0;h<24;++h)q.hours[3][h]=float(hour[21]>0?hour[h]/hour[21]:0);
    for(const auto& [key,e]:cell){(void)key;if(!(e.all>0))continue;LightOne o{};for(int c=0;c<3;++c)o.at[c]=float(e.at[c]/e.all),o.light[c]=float(e.light[c]);o.layer=3;for(int k=0;k<pts::cells;++k)o.share[k]=(unsigned char)std::lround(std::clamp(e.share[k]/e.all,0.,255.));out.push_back(o);}
    for(size_t i=n;i<s.bulb.size();++i){const auto& b=s.bulb[i];LightOne o{};for(int c=0;c<3;++c)o.at[c]=b.at[c],o.light[c]=b.glow[c]*b.area;o.layer=float(-1-b.lamp);std::memcpy(o.share,s.share.data()+i*pts::cells,pts::cells);out.push_back(o);}
    if(out.empty())return;P lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};for(const auto& o:out){lo={std::min(lo.x,double(o.at[0])),std::min(lo.y,double(o.at[1])),std::min(lo.z,double(o.at[2]))};hi={std::max(hi.x,double(o.at[0])),std::max(hi.y,double(o.at[1])),std::max(hi.z,double(o.at[2]))};}
    const Place& p=v.at;const P mid=(lo+hi)*.5,world=p.outside(mid)+p.origin;q.half=(hi-lo).size()*.5+48;q.count=out.size();const auto put=[](double (&to_)[3],P e){to_[0]=e.x;to_[1]=e.y;to_[2]=e.z;};put(q.origin,p.origin);put(q.east,p.east);put(q.up,p.up);put(q.north,p.north);put(q.middle,world);
    std::FILE* f=std::fopen(to,"wb");if(!f||std::fwrite(&q,sizeof q,1,f)!=1||std::fwrite(out.data(),sizeof(LightOne),out.size(),f)!=out.size()||std::fclose(f))stop(std::string("cannot write ")+to);
    std::fprintf(stderr,"PERI_CIV: light file %s: %zu records, %zu of them lamps\n",to,out.size(),out.size()-(s.bulb.size()-n));
}
// What lit ground, walls and windows send out in each direction, measured on the drawn town (PERI_CIV_POINTGLOW). A second tree behind the lamps: used only where the town itself is not drawn, so nothing counts twice.
static void glowIn(const View& v,pts::Store& s,unsigned long long mark){
    (void)v;const char* from=std::getenv("PERI_CIV_POINTGLOW");if(!from||!*from)return;std::FILE* f=std::fopen(from,"rb");unsigned long long head[3]{};float hours[3][24];
    if(!f||std::fread(head,sizeof head,1,f)!=1||head[0]!=0x32574f4c475354ull||head[1]!=mark||std::fread(hours,sizeof hours,1,f)!=1){if(f)std::fclose(f);std::fprintf(stderr,"PERI_CIV: glow file %s is missing or belongs to another town: from afar only its lamps\n",from);return;}
    struct One {float at[3],light[3],layer;unsigned char share[pts::cells];};std::vector<One> one(size_t(std::min<unsigned long long>(head[2],1000000)));const bool whole=one.size()==head[2]&&std::fread(one.data(),sizeof(One),one.size(),f)==one.size();std::fclose(f);
    if(!whole||one.empty()){std::fprintf(stderr,"PERI_CIV: glow file %s is broken or empty\n",from);return;}
    const size_t n=s.bulb.size(),m=one.size();std::vector<int> order(n+m);for(size_t i=0;i<n+m;++i)order[i]=int(i);
    for(const One& q:one){pts::Bulb b{};for(int c=0;c<3;++c)b.at[c]=q.at[c],b.glow[c]=q.light[c];b.area=1;b.lamp=-1-std::clamp(int(q.layer),0,2);s.bulb.push_back(b);}
    std::memcpy(s.hours,hours,sizeof hours);s.glow=int(s.twig.size());twigOf(s,order,int(n),int(n+m));std::vector<pts::Bulb> sorted;for(size_t i=n;i<n+m;++i){sorted.push_back(s.bulb[size_t(order[i])]);const One& q=one[size_t(order[i])-n];s.share.insert(s.share.end(),q.share,q.share+pts::cells);}
    std::copy(sorted.begin(),sorted.end(),s.bulb.begin()+long(n));std::fprintf(stderr,"PERI_CIV: light of lit surfaces: %zu patches\n",m);lightOut(v,s,n);
}
// Strength of a layer (0 lamps on ground and walls, 1 windows, 2 signs) at a local hour, against the one it was measured at.
static float layerAt(const pts::Store& s,int layer,double hour){const double h=std::fmod(hour+24,24.);const int a=int(h)%24;const float k=float(h-std::floor(h));return s.hours[layer][a]*(1-k)+s.hours[layer][(a+1)%24]*k;}
static bool pointsReady(const View& v){
    pts::Store& s=*v.at.small;std::call_once(s.one,[&]{
        if(const char* to=std::getenv("PERI_CIV_POINTLIST"))if(std::FILE* o=std::fopen(to,"w")){const auto& l=v.at.shopList;const auto in=[](const auto& of,size_t i){return i<of.size()&&of[i]>=0;};
            for(const auto& b:s.bulb){const size_t i=size_t(b.lamp);std::fprintf(o,"%d %.3f %.3f %.3f %.4f %.6g %.6g %.6g %.6g %d %d ",b.lamp,b.at[0],b.at[1],b.at[2],b.r,b.area,b.glow[0],b.glow[1],b.glow[2],int(b.tube),b.tube?4:in(l.ofLamp,i)?1:in(l.ofHome,i)?2:in(l.ofRoom,i)?3:0);for(int h=0;h<24;++h)std::fputc(b.tube||!ShopFronts::on()||l.burns(i,h)?'1':'0',o);std::fputc('\n',o);}std::fclose(o);}
        if(const char* to=std::getenv("PERI_CIV_POINTMAKE");to&&*to)makePoints(v,s,to);
        const char* from=std::getenv("PERI_CIV_POINTFILE");if(!from||!*from)from=std::getenv("PERI_CIV_POINTMAKE");if(!from||!*from){std::fprintf(stderr,"PERI_CIV: no points file, small lamps stay as they were\n");return;}
        std::FILE* f=std::fopen(from,"rb");unsigned long long head[3]{};if(!f||std::fread(head,sizeof head,1,f)!=1||head[0]!=0x31504f494e5453ull||head[1]!=pointMark(s)||head[2]!=s.bulb.size()){if(f)std::fclose(f);std::fprintf(stderr,"PERI_CIV: points file %s is missing or belongs to another town, small lamps stay as they were\n",from);return;}
        std::vector<pts::Bulb> kept;std::vector<unsigned char> share;int id;unsigned char t[pts::cells];
        while(std::fread(&id,sizeof id,1,f)==1&&std::fread(t,sizeof t,1,f)==1&&id>=0&&size_t(id)<s.bulb.size()){kept.push_back(s.bulb[size_t(id)]);share.insert(share.end(),t,t+pts::cells);}std::fclose(f);
        if(kept.empty())return;s.bulb=std::move(kept);std::vector<int> order(s.bulb.size());for(size_t i=0;i<order.size();++i)order[i]=int(i);twigOf(s,order,0,int(order.size()));
        std::vector<pts::Bulb> sorted;sorted.reserve(order.size());s.share.resize(share.size());for(size_t i=0;i<order.size();++i){sorted.push_back(s.bulb[size_t(order[i])]);std::memcpy(s.share.data()+i*pts::cells,share.data()+size_t(order[i])*pts::cells,pts::cells);}s.bulb=std::move(sorted);
        glowIn(v,s,head[1]);
        if(const char* to=std::getenv("PERI_CIV_POINTDUMP"))if(std::FILE* o=std::fopen(to,"w")){for(const auto& b:s.bulb){const P q=v.at.outside(p3(b.at))+v.at.origin;std::fprintf(o,"%d %.4f %.4f %.4f %.4f %.4f %.6g %.6g %.6g %d\n",b.lamp,q.x,q.y,q.z,b.r,b.wide,b.area,double(b.glow[0])+b.glow[1]+b.glow[2],[&]{double m=0;for(int c=0;c<pts::cells;++c)m+=s.share[size_t(&b-s.bulb.data())*pts::cells+size_t(c)];return m/255/pts::cells;}(),int(b.tube));}std::fclose(o);}      // for measuring: lamp, place on the planet, sizes, area, brightness, mean share
        s.ready=true;std::fprintf(stderr,"PERI_CIV: points of %zu lamps, %zu MB\n",s.bulb.size(),(s.bulb.size()*(sizeof(pts::Bulb)+pts::cells)+s.twig.size()*sizeof(pts::Twig)+size_t(s.sums)*sizeof(pts::Sum))>>20);
    });
    return s.ready;
}
// Which lamps burn at this hour and how brightly: the same rules as for the bodies in trace() and for the list of lamps.
static std::shared_ptr<const pts::State> stateOf(const View& v){
    pts::Store& s=*v.at.small;const bool late_=s.light||dark(v),fronts=ShopFronts::on();const double hour=fronts||s.glow>=0||s.light?v.hour:0;std::lock_guard<std::mutex> hold(s.gate);for(const auto& q:s.state)if(q->hour==hour&&q->dusk==late_)return q;
    auto made=std::make_shared<pts::State>();made->hour=hour;made->dusk=late_;made->on.resize(s.bulb.size());const auto& list=v.at.shopList;
    for(size_t i=0;i<s.bulb.size();++i){const size_t l=size_t(s.bulb[i].lamp);made->on[i]=s.bulb[i].lamp<0?float(late_)*layerAt(s,-1-s.bulb[i].lamp,hour):s.bulb[i].tube?1.f:!fronts?float(late_):!late_&&!(l<list.ofLamp.size()&&list.ofLamp[l]>=0)?0.f:list.burns(l,hour)?1.f:0.f;}
    made->sum.resize(size_t(s.sums));
    for(size_t k=s.twig.size();k--;){                                    // children stand behind their parent
        const pts::Twig& t=s.twig[k];if(t.sum<0)continue;pts::Sum& q=made->sum[size_t(t.sum)];q=pts::Sum{};double light[3]{},at[3]{},all=0,share[pts::cells]{};
        const auto add=[&](const float (&l)[3],const float (&p)[3],float wide,auto of){const double w=double(l[0])+l[1]+l[2];if(!(w>0))return;for(int c=0;c<3;++c)light[c]+=l[c],at[c]+=w*p[c];all+=w;q.wide=std::max(q.wide,wide);for(int c=0;c<pts::cells;++c)share[c]+=w*of(c);};
        for(int side:{t.left,t.right}){const pts::Twig& u=s.twig[size_t(side)];if(u.sum>=0){const pts::Sum& e=made->sum[size_t(u.sum)];add(e.light,e.at,e.wide,[&](int c){return double(e.share[c]);});}
            else for(int i=u.a;i<u.b;++i){const pts::Bulb& b=s.bulb[size_t(i)];const float g=made->on[size_t(i)]*b.area,l[3]={b.glow[0]*g,b.glow[1]*g,b.glow[2]*g};const unsigned char* of=s.share.data()+size_t(i)*pts::cells;add(l,b.at,b.wide,[&](int c){return of[c]/255.;});}}
        for(int c=0;c<3;++c)q.light[c]=float(light[c]),q.at[c]=float(all>0?at[c]/all:t.mid[c]);for(int c=0;c<pts::cells;++c)q.share[c]=float(all>0?share[c]/all:0);
    }
    if(s.state.size()>=4)s.state.erase(s.state.begin());s.state.push_back(made);return made;
}
// Slow lamp rise at dusk (civ-dusk.hpp, PERI_CIV_LAMPDUSK): one lamp by its rank as its body in trace(), a group by the mean over all ranks.
#ifdef CIV_POINT_DUSK
static double upAll();
static double upNow(int lamp){if(!dusk::wanted())return 1;if(lamp<0)return upAll();const float r=lampRanks()[size_t(lamp)];return r<0?1:dusk::rise(r,dusk::shared().get());}
static double upAll(){if(!dusk::wanted())return 1;const auto now=dusk::shared().get();double sum=0;for(int i=0;i<32;++i)sum+=dusk::rise((i+.5)/32,now);return sum/32;}
#else
static double upNow(int){return 1;}static double upAll(){return 1;}
#endif
static void dotsOf(const View& v){
    auto made=std::make_unique<Dots>();Dots& q=*made;q.nx=(v.w+Dots::side-1)/Dots::side;q.ny=(v.h+Dots::side-1)/Dots::side;q.bx=(q.nx+Dots::wide-1)/Dots::wide;q.by=(q.ny+Dots::wide-1)/Dots::wide;q.up=upAll();
    if(pointsReady(v)){q.state=stateOf(v);q.ready=true;q.block=std::make_unique<Dots::Block[]>(size_t(q.bx*q.by));}
    v.kept->dots=std::move(made);
}
// The points of block i, j. Always the same order down the tree, so a pixel adds the same numbers in the same order whichever block or thread asks.
// How much of tree k of a light-only town is shown at this distance: 0 the soft light, always; 1 the strong patches in their own places, 2 and up their groups, by how many pixels a group covers.
static double real(const char* name,double usual){const char* q=std::getenv(name);return q&&*q?std::atof(q):usual;}
static double groupAt(double far,double scale){static const double most=real("PERI_CIV_LIGHTGROUP",12);double x=std::clamp(std::log2(std::max(1e-9,far/scale/50))/3,0.,1.);x=x*x*(3-2*x);const double wide=std::min(most,2.)+(most-std::min(most,2.))*x;return std::log2(std::max(1e-9,wide*far/scale/64))+1;}      // 2 pixels where one covers 50 m (50 km away: streets and squares are still a drawing), 12 from 400 m on (a town is a few pixels)
static double groupShare(int k,double u,int last){if(k<=0)return 1;u=std::clamp(u,0.,double(last-1));const int a=int(u);const double x=u-a,t=x*x*(3-2*x);return k-1==a?1-t:k-1==a+1?t:0;}
static void blockOf(const View& v,Dots& all,int bi,int bj){
    Dots::Block& q=all.block[size_t(bj*all.bx+bi)];const pts::Store& s=*v.at.small;const double up=all.up;const int tx0=bi*Dots::wide,ty0=bj*Dots::wide,tnx=std::min(Dots::wide,all.nx-tx0),tny=std::min(Dots::wide,all.ny-ty0);std::vector<int> open;
    static const bool both=std::getenv("PERI_CIV_POINTCROWD")!=nullptr;if(s.glow>=0&&(both||v.kept->crowd))open.push_back(s.glow);else if(s.glow>=0){const pts::Twig& g=s.twig[size_t(s.glow)];if((p3(g.mid)-v.eye).size()+g.r>25000)open.push_back(s.glow);}open.push_back(0);      // the lamps first, as always
    const int trees=int(s.root.size());for(int k=trees;--k>0;){const pts::Twig& g=s.twig[size_t(s.root[size_t(k)])];const double m=(p3(g.mid)-v.eye).size(),lo=std::floor(std::clamp(groupAt(std::max(1.,m-g.r),v.scale),0.,double(trees-2))),hi=std::floor(std::clamp(groupAt(m+g.r,v.scale),0.,double(trees-2)))+1;if(k-1>=lo&&k-1<=hi)open.push_back(s.root[size_t(k)]);}
    const bool part=(s.light&&!v.kept->alone)||(s.glow>=0&&!both&&!v.kept->crowd);

    static const double limit=number("PERI_CIV_POINTWIDE",6);const double tx=v.w*.5/v.scale,ty=v.h*.5/v.scale,less=std::min(1.,limit/(.0031*v.scale)),most=std::max(2.,.0031*v.scale*less*(1+tx*tx+ty*ty))+1;      // most: widest reach anywhere in the picture
    const double xa=(tx0*Dots::side-most-v.w*.5)/v.scale,xb=((tx0+tnx)*Dots::side+most-v.w*.5)/v.scale,yb=(v.h*.5-ty0*Dots::side+most)/v.scale,ya=(v.h*.5-(ty0+tny)*Dots::side-most)/v.scale,na=std::sqrt(1+xa*xa),nb=std::sqrt(1+xb*xb),ma=std::sqrt(1+ya*ya),mb=std::sqrt(1+yb*yb);
    while(!open.empty()){
        const int which=open.back();const pts::Twig& t=s.twig[size_t(which)];open.pop_back();const P m=p3(t.mid)-v.eye;const double z0=m.dot(v.ahead),x0=m.dot(v.right),y0=m.dot(v.over),room=t.r+.01;
        if(z0<-room||x0-z0*xa<-room*na||x0-z0*xb>room*nb||y0-z0*ya<-room*ma||y0-z0*yb>room*mb)continue;      // the whole ball outside the block
        const double away=m.size();const pts::Sum* sum=t.sum>=0?&all.state->sum[size_t(t.sum)]:nullptr;const bool near_=!(away>t.r&&t.r*v.scale<.5*(away-t.r)),bodies=sum&&2*sum->wide*v.scale>1.5*(away-t.r);
        if(sum&&!(sum->light[0]+sum->light[1]+sum->light[2]>0))continue;
        if(t.b-t.a>1&&(near_||bodies)){open.push_back(t.right);open.push_back(t.left);continue;}      // together less than one pixel wide?
        P at{0,0,0},light{0,0,0};double sum_=0;
        if(sum){light=p3(sum->light)*up;at=p3(sum->at);sum_=1;}
        else{for(int i=t.a;i<t.b;++i){const pts::Bulb& b=s.bulb[size_t(i)];const P e=p3(b.at)-v.eye;const double far=e.size(),z=e.dot(v.ahead);if(!(z>.05)||far<4*b.r)continue;const double k=all.state->on[size_t(i)]*(b.tube?1.:upNow(b.lamp))*(1-bodyShare(b.wide,far,z/far/v.scale))*b.area;if(!(k>0))continue;
            const P l=p3(b.glow)*k;const double w=l.x+l.y+l.z;light=light+l;at=at+p3(b.at)*w;sum_+=w;}if(!(sum_>0))continue;at=at*(1/sum_);}
        const P e=at-v.eye;const double far=e.size(),z=e.dot(v.ahead);if(!(z>.05))continue;const double front=z/far;if(part&&which>=s.glow){const double k=1-pts::nearShare(far*std::min(1.,.5*v.h/v.scale/.55));if(!(k>0))continue;light=light*k;}
        if(trees>1){int k=trees-1;while(k>0&&which<s.root[size_t(k)])--k;const double w=groupShare(k,groupAt(far,v.scale),trees-1);if(!(w>0))continue;light=light*w;}
        const double x=e.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-e.dot(v.over)/z*v.scale,halo=.0031*v.scale/(front*front),reach=std::max(2.,halo*less);      // .0031: how far the halo of the engine's faintest stars goes; at most 6 pixels (PERI_CIV_POINTWIDE) in the middle of the picture, reached at about twice the plain view in full HD: through a telescope it would cover thousands of pixels for every lamp and fill the memory
        if(x+reach<tx0*Dots::side||y+reach<ty0*Dots::side||x-reach>=(tx0+tnx)*Dots::side||y-reach>=(ty0+tny)*Dots::side)continue;
        q.dot.push_back({t.sum,t.a,t.b,float(x),float(y),float(far),float(v.scale*v.scale/(front*front*front)),float(reach),.0031*.0031*less*less,e*(1/far),light*(1/(far*far))});
    }
    const auto tiles=[&](const Dots::Dot& d,auto use){
        const int a=std::max(tx0,int(std::floor((d.x-d.reach)/Dots::side))),b=std::min(tx0+tnx-1,int(std::floor((d.x+d.reach)/Dots::side))),c=std::max(ty0,int(std::floor((d.y-d.reach)/Dots::side))),e=std::min(ty0+tny-1,int(std::floor((d.y+d.reach)/Dots::side)));
        for(int y=c;y<=e;++y)for(int x=a;x<=b;++x)use(size_t((y-ty0)*Dots::wide+x-tx0));};
    q.first.assign(size_t(Dots::wide*Dots::wide+1),0);for(const auto& d:q.dot)tiles(d,[&](size_t k){++q.first[k+1];});
    for(size_t k=1;k<q.first.size();++k)q.first[k]+=q.first[k-1];
    q.list.resize(size_t(q.first.back()));std::vector<int> next(q.first.begin(),q.first.end()-1);
    for(size_t i=0;i<q.dot.size();++i)tiles(q.dot[i],[&](size_t k){q.list[size_t(next[k]++)]=int(i);});
    q.seen=std::make_unique<std::atomic<float>[]>(q.dot.size());for(size_t i=0;i<q.dot.size();++i)q.seen[i].store(-1,std::memory_order_relaxed);
    q.tile=std::make_unique<Dots::Tile[]>(size_t(Dots::wide*Dots::wide));all.made+=q.dot.size();++all.blocks;
}
// Share of a point's light that reaches the eye. From 400 m on out of the file, under 250 m traced from the eye itself, people and vehicles included; smooth between.
static float seenShare(const View& v,const Dots& all,const Dots::Dot& q){
    const pts::Store& s=*v.at.small;const double x=std::clamp((double(q.far)-250)/150,0.,1.),mix=x*x*(3-2*x);const auto four=pts::four(-q.way.x,-q.way.y,-q.way.z);
    if(q.twig>=0&&mix>=1){const pts::Sum& e=all.state->sum[size_t(q.twig)];float r=0;for(int k=0;k<4;++k)r+=four.w[k]*e.share[four.at[k]];return r;}
    double sum=0,seen=0;const int rays=std::clamp(96/(q.b-q.a),4,24);
    for(int i=q.a;i<q.b;++i){const pts::Bulb& b=s.bulb[size_t(i)];const P e=p3(b.at)-v.eye;const double far=e.size(),w=(b.glow[0]+b.glow[1]+b.glow[2])*b.area*all.state->on[size_t(i)]*(b.tube?1.:upNow(b.lamp))*(1-bodyShare(b.wide,far,e.dot(v.ahead)/far/v.scale));if(!(w>0)||far<4*b.r)continue;
        double r=0;if(mix>0)for(int k=0;k<4;++k)r+=mix*four.w[k]*s.share[size_t(i)*pts::cells+size_t(four.at[k])]/255.;if(mix<1)r+=(1-mix)*seenFrom(v,b,v.eye,rays,true);sum+=w;seen+=w*r;}
    return float(sum>0?seen/sum:0);
}
struct DotClock {std::atomic<long long> list{0},area{0},add{0},asked{0};~DotClock(){if(list)std::fprintf(stderr,"PERI_CIV thread milliseconds: small lamps: list %.1f, hidden or not %.1f for %lld points, all of points() %.1f\n",list/1e6,area/1e6,asked.load(),add/1e6);}};
static DotClock dotClock;
bool ownLight(const View& v){static const bool both=std::getenv("PERI_CIV_POINTCROWD")!=nullptr;return !both&&pointsReady(v)&&v.at.small->glow>=0;}
bool points(const View& v,const Rays& r,int lanes,unsigned bits,const float back[],bool late,float add[3][most],float metres[most]){
    if(pointing()!=1||!v.kept||!v.at.small)return false;
    static const bool white=std::getenv("PERI_CIV_POINTWHITE")!=nullptr;if(white){if(!late)return false;for(int i=0;i<lanes;++i){add[0][i]=add[1][i]=add[2][i]=1;metres[i]=back[i];}return true;}
    Span all_{dotClock.add};std::call_once(v.kept->dotted,[&]{Span s{dotClock.list};dotsOf(v);});Dots& all=*v.kept->dots;if(!all.ready)return false;bool any=false;
    const auto spline=[](double t){t=std::abs(t);return t<1?(4+t*t*(3*t-6))/6:t<2?(2-t)*(2-t)*(2-t)/6:0.;};      // the stars' weights: cubic, over 4 pixels, their sum is one
    constexpr double a2=.00145*.00145;
    const auto weightAt=[&](const Dots::Dot& o,double x,double y){      // by the pixel's middle
        const double dx=x-o.x,dy=y-o.y;if(std::abs(dx)>=o.reach||std::abs(dy)>=o.reach)return 0.;
        const P e=(v.ahead+v.right*((x-v.w*.5)/v.scale)+v.over*((v.h*.5-y)/v.scale)).unit()-o.way;const double chord=e.dot(e),most2=o.most2,fade=std::clamp((1-chord/most2)*4,0.,1.);
        return .985*o.peak*spline(dx)*spline(dy)+.015*(a2/M_PI)*(1+a2/most2)*fade*fade*(3-2*fade)/((a2+chord)*(a2+chord));};
    const auto fill=[&](Dots::Block& q,int tx,int ty){                 // once per tile: every point goes only to the pixels it touches
        const size_t own=size_t(ty%Dots::wide*Dots::wide+tx%Dots::wide);Dots::Tile& t=q.tile[own];constexpr int n=Dots::side;t.from.fill(0);struct Put {int at,dot;float w;};std::vector<Put> put;
        for(int k=q.first[own];k<q.first[own+1];++k){
            const int id=q.list[size_t(k)];const Dots::Dot& o=q.dot[size_t(id)];
            const int a=std::max(tx*n,int(std::floor(o.x-o.reach-.5))),b=std::min(tx*n+n-1,int(std::ceil(o.x+o.reach-.5))),c=std::max(ty*n,int(std::floor(o.y-o.reach-.5))),e=std::min(ty*n+n-1,int(std::ceil(o.y+o.reach-.5)));
            for(int y=c;y<=e;++y)for(int x=a;x<=b;++x){const double w=weightAt(o,x+.5,y+.5);if(w>0){const int at=(y-ty*n)*n+x-tx*n;put.push_back({at,id,float(w)});++t.from[size_t(at+1)];}}
        }
        for(size_t k=1;k<t.from.size();++k)t.from[k]+=t.from[k-1];
        t.list.resize(put.size());auto next=t.from;for(const Put& p:put)t.list[size_t(next[size_t(p.at)]++)]={p.dot,p.w};
    };
    for(int i=0;i<lanes;++i){
        const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});const double z=d.dot(v.ahead);if(!(z>0))continue;
        const double x=d.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-d.dot(v.over)/z*v.scale;const int tx=int(std::floor(x/Dots::side)),ty=int(std::floor(y/Dots::side));if(x<0||y<0||tx>=all.nx||ty>=all.ny)continue;
        const int bi=tx/Dots::wide,bj=ty/Dots::wide;Dots::Block& q=all.block[size_t(bj*all.bx+bi)];std::call_once(q.one,[&]{Span s{dotClock.list};blockOf(v,all,bi,bj);});if(q.dot.empty())continue;
        Dots::Tile& t=q.tile[size_t(ty%Dots::wide*Dots::wide+tx%Dots::wide)];std::call_once(t.one,[&]{fill(q,tx,ty);});const int cell=std::min(Dots::side-1,int(y)-ty*Dots::side)*Dots::side+std::min(Dots::side-1,int(x)-tx*Dots::side);
        P sum{0,0,0};double way=0,weight=0;
        for(int k=t.from[size_t(cell)];k<t.from[size_t(cell+1)];++k){
            const int id=t.list[size_t(k)].dot;const double w=t.list[size_t(k)].w;const Dots::Dot& o=q.dot[size_t(id)];
            if((back[i]>o.far*1.1f)!=late||(!(bits>>i&1)&&r.far[i]<o.far*.997f-1.f-float(8*o.far/v.scale)))continue;      // second: land in front of it
            if(!late&&back[i]<o.far-std::clamp(30.f+.3f*(o.far-400.f),30.f,310.f)-float(8*o.far/v.scale))continue;      // something well before the lamp stands in this pixel: a pillar before the eye, a tower across the valley. The file knows only 144 directions and misses narrow things; from 1.3 km on only what is outside its rays (300 m)
            float area=q.seen[size_t(id)].load(std::memory_order_relaxed);if(area<0){Span s{dotClock.area};++dotClock.asked;area=seenShare(v,all,o);q.seen[size_t(id)].store(area,std::memory_order_relaxed);}      // two threads may both ask: the answer is the same
            if(area>0){const P l=o.light*(w*area);const double k_=l.x+l.y+l.z;sum=sum+l;way+=k_*o.far;weight+=k_;}
        }
        if(sum.x+sum.y+sum.z>0){any=true;add[0][i]=float(sum.x);add[1][i]=float(sum.y);add[2][i]=float(sum.z);metres[i]=float(way/weight);}
    }
    return any;
}
// The place as a crowd of points only, from any distance: for places that this picture does not draw (too far, or another one is nearer).
static std::shared_ptr<const View> crowdOf(const Place& p,std::vector<std::shared_ptr<const View>>& held,const Camera& c,const float a[3],const float b[3],float ra,float rb,bool alone=false){
    if(!p.small||p.small->bulb.empty())return {};const P e=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6-p.origin;const auto turn=[&](const float* q){return p.inside(P{q[0],q[1],q[2]}).unit();};
    const std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),double(a[0]),double(a[1]),double(a[2]),double(b[0]),double(b[1]),double(b[2]),double(alone)};
    static std::mutex door;static const std::shared_ptr<const Crowd> nobody=std::make_shared<Crowd>();std::lock_guard<std::mutex> hold(door);for(const auto& q:held)if(q->kept->key==id)return q;
    auto made=std::make_shared<View>(View{p,p.inside(e),{turn(a),turn(b)},{ra,rb},0,1,(p.box.hi-p.box.lo).size(),nullptr,nobody,hourOf(p,a,c.preciseTime()),0,true,p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::make_shared<Kept>(id,c.w,c.h)});
    made->kept->crowd=true;made->kept->alone=alone;while(held.size()>=4)held.erase(held.begin());held.push_back(made);return made;
}

std::shared_ptr<const View> distant(const Camera& c,const float a[3],const float b[3],float ra,float rb){if(pointing()!=1)return {};static std::vector<std::shared_ptr<const View>> held;return crowdOf(place(),held,c,a,b,ra,rb);}
struct LightTown {Place* at=nullptr;P middle;double half=0;std::vector<std::shared_ptr<const View>> held;};
static LightTown* lightTown(const char* file){                          // read once; null: missing or broken, said once
    static std::mutex door;static std::map<std::string,std::unique_ptr<LightTown>> all;std::lock_guard<std::mutex> hold(door);const auto known=all.find(file);if(known!=all.end())return known->second.get();auto& made=all[file];
    LightHead q{};std::vector<LightOne> one;std::FILE* f=std::fopen(file,"rb");bool good=f&&std::fread(&q,sizeof q,1,f)==1&&q.magic==lightMagic&&q.count>0&&q.count<=1000000;if(good){one.resize(size_t(q.count));good=std::fread(one.data(),sizeof(LightOne),one.size(),f)==one.size();}if(f)std::fclose(f);
    if(!good){std::fprintf(stderr,"PERI_CIV: light file %s is missing or broken, this town stays dark from afar\n",file);return nullptr;}
    auto town=std::make_unique<LightTown>();
    // A Place brings the whole catalogue of house parts with it: 250 MB and 20 processor seconds for every town that is nothing but light. So only its room is taken, and only what the points read is filled: frame, box, the store of light, the list of fronts. Kept until the program ends.
    void* room_=::operator new(sizeof(Place),std::align_val_t(alignof(Place)));std::memset(room_,0,sizeof(Place));town->at=static_cast<Place*>(room_);Place& p=*town->at;new(&p.small) decltype(p.small)(new pts::Store);new(&p.box) decltype(p.box)();new(&p.shopList) decltype(p.shopList)();p.origin=p3(q.origin);p.east=p3(q.east);p.up=p3(q.up);p.north=p3(q.north);town->middle=p3(q.middle);town->half=q.half;const P m=p.inside(town->middle-p.origin),r{q.half,q.half,q.half};p.box.lo=m-r;p.box.hi=m+r;
    pts::Store& s=*p.small;std::call_once(s.one,[&]{std::vector<int> order(one.size());for(size_t i=0;i<one.size();++i){order[i]=int(i);pts::Bulb b{};for(int c=0;c<3;++c)b.at[c]=one[i].at[c],b.glow[c]=one[i].light[c];b.area=1;b.lamp=-1-std::clamp(int(one[i].layer),0,3);s.bulb.push_back(b);}
        std::memcpy(s.hours,q.hours,sizeof q.hours);s.light=true;
        std::vector<int> from{0};static const double part=std::clamp(real("PERI_CIV_LIGHTPOINTS",1),0.,1.);if(part>0){
            const size_t n=one.size();const auto lightOf=[&](size_t i){return double(one[i].light[0])+one[i].light[1]+one[i].light[2];};const auto seenOf=[&](size_t i){double q=0;for(unsigned char e:one[i].share)q+=e;return q*lightOf(i);};std::vector<size_t> by(n);double whole=0,sum=0;for(size_t i=0;i<n;++i)by[i]=i,whole+=seenOf(i);std::sort(by.begin(),by.end(),[&](size_t a,size_t b){const double p=seenOf(a),q=seenOf(b);return p>q||(p==q&&a<b);});
            std::vector<size_t> strong;for(size_t i:by){if(sum>=.55*whole)break;sum+=seenOf(i);strong.push_back(i);}
            const auto put=[&](const LightOne& e){pts::Bulb b{};for(int c=0;c<3;++c)b.at[c]=e.at[c],b.glow[c]=e.light[c];b.area=1;b.lamp=-1-std::clamp(int(e.layer),0,3);order.push_back(int(s.bulb.size()));s.bulb.push_back(b);};
            from.push_back(int(one.size()));for(size_t i:strong){LightOne e=one[i];for(int c=0;c<3;++c)e.light[c]*=float(part),one[i].light[c]*=float(1-part),s.bulb[i].glow[c]=one[i].light[c];one.push_back(e);put(e);}
            const size_t a=n,z=one.size();for(double wide=64;wide<=8192;wide*=2){                       // strongest first: the first of a square is its leader, on every level the same one
                std::map<std::array<int,3>,std::vector<size_t>> square;for(size_t i=a;i<z;++i)square[{int(std::floor(one[i].at[0]/wide)),0,int(std::floor(one[i].at[2]/wide))}].push_back(i);
                from.push_back(int(one.size()));for(const auto& [key,in]:square){(void)key;LightOne e=one[in[0]];double light[3]{},share[pts::cells]{},w=0;for(size_t i:in){const double l=lightOf(i);w+=l;for(int c=0;c<3;++c)light[c]+=one[i].light[c];for(int c=0;c<pts::cells;++c)share[c]+=l*one[i].share[c];}
                    for(int c=0;c<3;++c)e.light[c]=float(light[c]);for(int c=0;c<pts::cells;++c)e.share[c]=(unsigned char)std::lround(std::clamp(w>0?share[c]/w:0,0.,255.));one.push_back(e);put(e);}
            }
        }
        for(size_t k=0;k<from.size();++k){s.root.push_back(int(s.twig.size()));twigOf(s,order,from[k],k+1<from.size()?from[k+1]:int(order.size()));}std::vector<pts::Bulb> sorted;sorted.reserve(order.size());s.share.resize(one.size()*pts::cells);for(size_t i=0;i<order.size();++i){sorted.push_back(s.bulb[size_t(order[i])]);std::memcpy(s.share.data()+i*pts::cells,one[size_t(order[i])].share,pts::cells);}s.bulb=std::move(sorted);s.ready=true;});
    made=std::move(town);return made.get();
}
bool lightSize(const char* file,double (&middle_)[3],double& half){const LightTown* t=lightTown(file);if(!t)return false;middle_[0]=t->middle.x;middle_[1]=t->middle.y;middle_[2]=t->middle.z;half=t->half;return true;}
std::shared_ptr<const View> lightOnly(const char* file,const Camera& c,const float a[3],const float b[3],float ra,float rb){
    const bool alone=ra<0;ra=std::abs(ra);if(pointing()!=1)return {};LightTown* t=lightTown(file);if(!t||(!alone&&(P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6-t->middle).size()+t->half<25000/std::min(1.,c.tanHalf/.55)))return {};return crowdOf(*t->at,t->held,c,a,b,ra,rb,alone);      // nearer it is drawn with its own light
}
