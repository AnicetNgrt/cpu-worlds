// Second half of civ-points.hpp, included once inside civ-city.cpp before air(): namespace civcity, everything of the place is known here.
struct Dots {                                                          // the points of one picture, in blocks of 8 x 8 tiles of 32 x 32 pixels. A block picks its points from the finished tree when its first pixel asks: who draws one strip pays for one strip
    static constexpr int side=32,wide=4;
    struct Dot {int twig,a,b;float x,y,far,peak,reach;double most2;P way,light;};     // twig: its sum in the store or -1; a to b: its lamps; light: of all of them, unhidden, over distance squared
    struct Pane {float x,y,far,light[3],hx,hy,stop,u,v;};static constexpr int bins=side*wide/4+2;      // a lit window: light times its peak. A block keeps them in bins of 4 x 4 pixels, one bin more on every side; the pixel weighs them itself, so nothing is stored per pixel
    int nx=0,ny=0,bx=0,by=0;double up=1;std::atomic<size_t> bytes{0},panes{0};bool ready=false;struct Touch {int dot;float w;};struct Tile {std::once_flag one;std::vector<int> from;std::vector<Touch> list;};
    struct Block {std::once_flag one;std::vector<Dot> dot;std::vector<int> first,list;std::unique_ptr<Tile[]> tile;std::unique_ptr<std::atomic<float>[]> seen;std::vector<Pane> pane;std::vector<int> bin;std::unique_ptr<std::atomic<signed char>[]> open;};std::unique_ptr<Block[]> block;std::shared_ptr<const pts::State> state;std::atomic<size_t> made{0},blocks{0};
    ~Dots(){static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;if(tell&&ready)std::fprintf(stderr,"PERI_CIV: %zu points in %zu of %d blocks of this view, and %zu windows, %.2f MB\n",made.load(),blocks.load(),bx*by,panes.load(),bytes.load()/1e6);}
          // seen: share that is not hidden, under 0: not asked yet
};
static P p3(const float (&q)[3]){return {q[0],q[1],q[2]};}
// Does a ray from o towards this point of lamp b reach the lamp itself?
static bool reaches(const View& v,const pts::Bulb& b,P o,P to,bool forms){
    const P e=to-o;const double l=e.size();const P d=e*(1/l);
    if(b.host>=0){                                                      // a lamp of a form: that form first, then houses and the other forms before it
        const auto& w=v.at.small->host[size_t(b.host)];const Posed q{w.form,w.at,w.c,w.s};const double t=w.form->shows(q.into(o-q.at),q.into(d),.02,l+2*b.r+b.wide,b.id);if(!(t<1e29))return false;
        Found g;g.t=t-1e-3;if(v.at.trace(o,d,.02,g,true))return false;
        return !(forms&&v.forms->walk(o,d,.02,t-1e-3,[&](const Posed& n){if(n.form==w.form)return false;const P a=n.into(o-n.at),c=n.into(d);return n.near(a,c,.02,t-1e-3)&&n.form->blocks(a,c,.02,t-1e-3,1/v.scale);}));
    }
    Found h;h.t=l+b.r;if(!v.at.trace(o,d,.02,h)||h.mat!=Lamp||(o+d*h.t-p3(b.at)).size()>b.r*1.05+1e-3)return false;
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
static double stopAt(){static const double s=std::getenv("PERI_CIV_WINSTOP")?std::atof(std::getenv("PERI_CIV_WINSTOP")):.05;return s;}      // m before the wall where a window's sight ray ends
static bool openings(){static const bool on=number("PERI_CIV_WINPOINTS",0)>0;return on;}
// Share of a wall cell that is open towards each direction, by fixed rays of 300 m from points spread over it.
static void openCells(const View& v,pts::Store& s,const std::vector<FormWall>& cell){
    s.open.assign(s.wall.size()*pts::cells,0);std::atomic<size_t> next{0};std::vector<std::thread> crew;constexpr int rays=16;
    for(unsigned k=0;k<std::max(1u,std::thread::hardware_concurrency());++k)crew.emplace_back([&]{for(size_t i;(i=next.fetch_add(1))<s.wall.size();){
        const auto& w=s.wall[i];const auto& h=s.host[size_t(w.host)];const Posed q{h.form,h.at,h.c,h.s};const FormWall& f=cell[i];
        for(int c=0;c<pts::cells;++c){double x,y,z;pts::way(c%pts::around,c/pts::around,x,y,z);const P d=P{x,y,z}.unit();if(d.dot(p3(w.out))<=.01)continue;int free=0;
            for(int j=0;j<rays;++j){const double a=2*std::fmod(.5+(j+1)*.7548776662466927,1.)-1,b=2*std::fmod(.5+(j+1)*.5698402909980532,1.)-1;const P o=p3(w.at)+q.back(f.across*(a*f.half[0])+P{0,1,0}*(b*f.half[1]))+p3(w.out)*.05;
                const auto clear=[&](P o,P d){Found g;g.t=300;return !v.at.trace(o,d,.02,g,true)&&!v.forms->walk(o,d,.02,300,[&](const Posed& n){const P m=n.into(o-n.at),e=n.into(d);return n.near(m,e,.02,300)&&n.form->blocks(m,e,.02,300,1/v.scale);});};
                free+=clear(o,d)&&clear(o+d*300,d*-1.);}      // from both ends: a ray that starts inside another house leaves it without a hit
            s.open[i*pts::cells+size_t(c)]=(unsigned char)std::lround(255.*free/rays);}}});
    for(auto& q:crew)q.join();
}
static void makePoints(const View& v,pts::Store& s,const char* to,const std::vector<FormWall>& cell){
    const auto t0=std::chrono::steady_clock::now();const int fine=std::clamp(number("PERI_CIV_POINTRAYS",8),8,64);const size_t n=s.bulb.size();std::vector<unsigned char> all(n*pts::cells,0);std::atomic<size_t> next{0},rays{0};std::vector<std::thread> crew;
    for(unsigned k=0;k<std::max(1u,std::thread::hardware_concurrency());++k)crew.emplace_back([&]{for(size_t i;(i=next.fetch_add(1))<n;){
        const auto& b=s.bulb[i];unsigned char* t=all.data()+i*pts::cells;double share[pts::cells];bool any=false;const auto from=[&](int c){double x,y,z;pts::way(c%pts::around,c/pts::around,x,y,z);return p3(b.at)+P{x,y,z}.unit()*300.;};
        for(int c=0;c<pts::cells;++c){share[c]=seenFrom(v,b,from(c),1,false,c&7,8);any|=share[c]>0;}rays+=pts::cells;      // one ray in each direction, each at another spot of the lamp
        if(!any)continue;for(int c=0;c<pts::cells;++c)t[c]=(unsigned char)std::lround(255*seenFrom(v,b,from(c),fine,false));rays+=size_t(fine)*pts::cells;
    }});
    for(auto& q:crew)q.join();std::FILE* f=std::fopen(to,"wb");if(!f)stop(std::string("cannot write ")+to);unsigned long long head[3]={0x31504f494e5453ull,pointMark(s),n};if(!s.wall.empty())head[0]=0x32504f494e5453ull;std::fwrite(head,sizeof head,1,f);size_t kept=0;
    if(!s.wall.empty()){openCells(v,s,cell);unsigned long long two=0;std::vector<int> ids;for(size_t i=0;i<s.wall.size();++i)if(std::any_of(s.open.begin()+long(i*pts::cells),s.open.begin()+long((i+1)*pts::cells),[](unsigned char q){return q>0;}))ids.push_back(int(i));two=ids.size();std::fwrite(&two,sizeof two,1,f);
        for(int i:ids){std::fwrite(&i,sizeof i,1,f);std::fwrite(s.open.data()+size_t(i)*pts::cells,pts::cells,1,f);}
        std::fprintf(stderr,"PERI_CIV: points file: %zu of %zu wall cells with windows are open to the outside, %.1f s so far\n",ids.size(),s.wall.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());}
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
static double programMB(){double at=0;if(std::FILE* f=std::fopen("/proc/self/statm","r")){long a=0,b=0;if(std::fscanf(f,"%ld %ld",&a,&b)==2)at=b*4096./1048576;std::fclose(f);}return at;}
constexpr int openBytes=(pts::cells+7)/8;
// Wall cells in groups of neighbours: halves along the longest side, down to 32 cells.
static void nestWalls(pts::Store& s){
    std::vector<int> order(s.wall.size());for(size_t i=0;i<order.size();++i)order[i]=int(i);s.nest.clear();
    const auto cut=[&](auto& self,int a,int b)->void{P lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};for(int i=a;i<b;++i){const P q=p3(s.wall[size_t(order[size_t(i)])].at);lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}
        const P mid=(lo+hi)*.5,size=hi-lo;if(b-a<=32){double r=0;for(int i=a;i<b;++i){const auto& w=s.wall[size_t(order[size_t(i)])];r=std::max(r,(p3(w.at)-mid).size()+w.r+2);}s.nest.push_back({{float(mid.x),float(mid.y),float(mid.z)},float(r+.1),a,b});return;}
        const int axis=size.x>=size.y&&size.x>=size.z?0:size.y>=size.z?1:2,m=(a+b)/2;std::sort(order.begin()+a,order.begin()+b,[&](int p,int q){const float x=s.wall[size_t(p)].at[axis],y=s.wall[size_t(q)].at[axis];return x<y||(x==y&&p<q);});self(self,a,m);self(self,m,b);};
    if(!order.empty())cut(cut,0,int(order.size()));
    std::vector<pts::Store::Wall> wall;wall.reserve(order.size());std::vector<unsigned char> bits;bits.reserve(s.bits.size());for(int i:order){wall.push_back(s.wall[size_t(i)]);bits.insert(bits.end(),s.bits.begin()+long(i)*openBytes,s.bits.begin()+long(i+1)*openBytes);}s.wall=std::move(wall);s.bits=std::move(bits);
}
static bool pointsReady(const View& v){
    pts::Store& s=*v.at.small;std::call_once(s.one,[&]{
        static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;const double before=tell?programMB():0;struct Say {bool on;double from;~Say(){
#ifdef __GLIBC__
        malloc_trim(0);
#endif
        if(on)std::fprintf(stderr,"PERI_CIV: points of this place take %.1f MB more in the program\n",programMB()-from);}} say{tell,before};
        const char* make_=std::getenv("PERI_CIV_POINTMAKE");const bool making=make_&&*make_;std::vector<FormWall> cell;for(const Posed& q:v.forms->all){std::vector<FormBulb> own;q.form->bulbs(own);std::vector<FormWall> front;if(openings())q.form->walls(front);if(own.empty()&&front.empty())continue;
            for(const auto& w:front){const P at=q.at+q.back(w.at),n=q.back(w.out);s.wall.push_back({{float(at.x),float(at.y),float(at.z)},{float(n.x),float(n.y),float(n.z)},float(std::hypot(w.half[0],w.half[1])),int(s.host.size()),w.id});if(making)cell.push_back(w);}const int host=int(s.host.size());s.host.push_back({q.form,q.at,q.c,q.s});
            for(const auto& b:own){const P at=q.at+q.back(b.at),ax=q.back(b.axis);s.bulb.push_back({{float(at.x),float(at.y),float(at.z)},{float(b.glow.x),float(b.glow.y),float(b.glow.z)},{float(ax.x),float(ax.y),float(ax.z)},float(b.r),float(b.wide),float(b.area),int(s.bulb.size()),b.tube,host,b.id});}}
        if(const char* to=std::getenv("PERI_CIV_POINTMAKE");to&&*to)makePoints(v,s,to,cell);
        const char* from=std::getenv("PERI_CIV_POINTFILE");if(!from||!*from)from=std::getenv("PERI_CIV_POINTMAKE");if(!from||!*from){std::fprintf(stderr,"PERI_CIV: no points file, small lamps stay as they were\n");return;}
        std::FILE* f=std::fopen(from,"rb");unsigned long long head[3]{};if(!f||std::fread(head,sizeof head,1,f)!=1||(head[0]!=0x31504f494e5453ull&&head[0]!=0x32504f494e5453ull)||head[1]!=pointMark(s)||head[2]!=s.bulb.size()){if(f)std::fclose(f);std::fprintf(stderr,"PERI_CIV: points file %s is missing or belongs to another town, small lamps stay as they were\n",from);return;}
        std::vector<pts::Bulb> kept;std::vector<unsigned char> share;int id;unsigned char t[pts::cells];
        if(head[0]==0x32504f494e5453ull){      // file 2: first the wall cells with windows and how open they are
            unsigned long long two=0;std::vector<pts::Store::Wall> seen;s.open=std::vector<unsigned char>();s.bits.clear();if(std::fread(&two,sizeof two,1,f)!=1)two=0;if(openings()){const size_t room=std::min(size_t(two),s.wall.size());seen.reserve(room);s.bits.reserve(room*openBytes);}for(unsigned long long i=0;i<two&&std::fread(&id,sizeof id,1,f)==1&&std::fread(t,sizeof t,1,f)==1;++i)if(openings()&&id>=0&&size_t(id)<s.wall.size()){seen.push_back(s.wall[size_t(id)]);const size_t at_=s.bits.size();s.bits.resize(at_+openBytes,0);for(int c=0;c<pts::cells;++c)if(t[c])s.bits[at_+size_t(c>>3)]|=(unsigned char)(1u<<(c&7));}
            s.wall=std::move(seen);if(!s.wall.empty())nestWalls(s);std::fprintf(stderr,"PERI_CIV: windows of %zu wall cells as points, %zu MB\n",s.wall.size(),(s.bits.size()+s.wall.size()*sizeof(pts::Store::Wall))>>20);}
        else s.wall.clear();
        while(std::fread(&id,sizeof id,1,f)==1&&std::fread(t,sizeof t,1,f)==1&&id>=0&&size_t(id)<s.bulb.size()){kept.push_back(s.bulb[size_t(id)]);share.insert(share.end(),t,t+pts::cells);}std::fclose(f);
        if(kept.empty())return;if(!lampPoints()&&number("PERI_CIV_LAKELAMPS",0)<=0&&!s.wall.empty()){s.bulb=std::vector<pts::Bulb>();s.ready=true;return;}      // windows alone
        s.bulb=std::move(kept);std::vector<int> order(s.bulb.size());for(size_t i=0;i<order.size();++i)order[i]=int(i);twigOf(s,order,0,int(order.size()));
        std::vector<pts::Bulb> sorted;sorted.reserve(order.size());s.share.resize(share.size());for(size_t i=0;i<order.size();++i){sorted.push_back(s.bulb[size_t(order[i])]);std::memcpy(s.share.data()+i*pts::cells,share.data()+size_t(order[i])*pts::cells,pts::cells);}s.bulb=std::move(sorted);
        if(const char* to=std::getenv("PERI_CIV_POINTDUMP"))if(std::FILE* o=std::fopen(to,"w")){for(const auto& b:s.bulb){const P q=v.at.outside(p3(b.at))+v.at.origin;std::fprintf(o,"%d %.4f %.4f %.4f %.4f %.4f %.6g %.6g %.6g %d\n",b.lamp,q.x,q.y,q.z,b.r,b.wide,b.area,double(b.glow[0])+b.glow[1]+b.glow[2],[&]{double m=0;for(int c=0;c<pts::cells;++c)m+=s.share[size_t(&b-s.bulb.data())*pts::cells+size_t(c)];return m/255/pts::cells;}(),int(b.tube));}std::fclose(o);}      // for measuring: lamp, place on the planet, sizes, area, brightness, mean share
        s.ready=true;std::fprintf(stderr,"PERI_CIV: points of %zu lamps, %zu MB\n",s.bulb.size(),(s.bulb.size()*(sizeof(pts::Bulb)+pts::cells)+s.twig.size()*sizeof(pts::Twig)+size_t(s.sums)*sizeof(pts::Sum))>>20);
    });
    return s.ready;
}
// Which lamps burn at this hour and how brightly: the same rules as for the bodies in trace() and for the list of lamps.
static std::shared_ptr<const pts::State> stateOf(const View& v){
    pts::Store& s=*v.at.small;const bool late_=dark(v),fronts=ShopFronts::on();const double hour=fronts?v.hour:0;std::lock_guard<std::mutex> hold(s.gate);for(const auto& q:s.state)if(q->hour==hour&&q->dusk==late_)return q;
    auto made=std::make_shared<pts::State>();made->hour=hour;made->dusk=late_;made->on.resize(s.bulb.size());const auto& list=v.at.shopList;
    for(size_t i=0;i<s.bulb.size();++i){const size_t l=size_t(s.bulb[i].lamp);made->on[i]=s.bulb[i].host>=0?float(s.host[size_t(s.bulb[i].host)].form->burns(s.bulb[i].id,late_)):s.bulb[i].tube?1.f:!fronts?float(late_):!late_&&!(l<list.ofLamp.size()&&list.ofLamp[l]>=0)?0.f:list.burns(l,hour)?1.f:0.f;}
    made->sum.resize(size_t(s.sums));
    for(size_t k=s.twig.size();k--;){                                    // children stand behind their parent
        const pts::Twig& t=s.twig[k];if(t.sum<0)continue;pts::Sum& q=made->sum[size_t(t.sum)];q=pts::Sum{};double light[3]{},at[3]{},all=0,share[pts::cells]{};
        const auto add=[&](const float (&l)[3],const float (&p)[3],float wide,auto of){const double w=double(l[0])+l[1]+l[2];if(!(w>0))return;for(int c=0;c<3;++c)light[c]+=l[c],at[c]+=w*p[c];all+=w;q.wide=std::max(q.wide,wide);for(int c=0;c<pts::cells;++c)share[c]+=w*of(c);};
        for(int side:{t.left,t.right}){const pts::Twig& u=s.twig[size_t(side)];if(u.sum>=0){const pts::Sum& e=made->sum[size_t(u.sum)];add(e.light,e.at,e.wide,[&](int c){return double(e.share[c]);});}
            else for(int i=u.a;i<u.b;++i){const pts::Bulb& b=s.bulb[size_t(i)];const float g=made->on[size_t(i)]*b.area,l[3]={b.glow[0]*g,b.glow[1]*g,b.glow[2]*g};const unsigned char* of=s.share.data()+size_t(i)*pts::cells;add(l,b.at,b.wide,[&](int c){return of[c]/255.;});}}
        for(int c=0;c<3;++c)q.light[c]=float(light[c]),q.at[c]=float(all>0?at[c]/all:t.mid[c]);for(int c=0;c<pts::cells;++c)q.share[c]=float(all>0?share[c]/all:0);
    }
    if(s.state.size()>=2)s.state.erase(s.state.begin());s.state.push_back(made);return made;
}
// Slow lamp rise at dusk (civ-dusk.hpp, PERI_CIV_LAMPDUSK): one lamp by its rank as its body in trace(), a group by the mean over all ranks.
#ifdef CIV_POINT_DUSK
static double upNow(int lamp){if(!dusk::wanted())return 1;const float r=lampRanks()[size_t(lamp)];return r<0?1:dusk::rise(r,dusk::shared().get());}
static double upAll(){if(!dusk::wanted())return 1;const auto now=dusk::shared().get();double sum=0;for(int i=0;i<32;++i)sum+=dusk::rise((i+.5)/32,now);return sum/32;}
#else
static double upNow(int){return 1;}static double upAll(){return 1;}
#endif
static void dotsOf(const View& v){
    auto made=std::make_unique<Dots>();Dots& q=*made;q.nx=(v.w+Dots::side-1)/Dots::side;q.ny=(v.h+Dots::side-1)/Dots::side;q.bx=(q.nx+Dots::wide-1)/Dots::wide;q.by=(q.ny+Dots::wide-1)/Dots::wide;q.up=upAll();
    const P mid_=(v.at.box.lo+v.at.box.hi)*.5,to_=v.at.origin+v.at.outside(mid_),eye_=v.at.origin+v.at.outside(v.eye),way_=to_-eye_;const double along_=way_.dot(way_)>0?std::clamp(-eye_.dot(way_)/way_.dot(way_),0.,1.):0,room_=(v.at.box.hi-v.at.box.lo).size();const bool under_=(eye_+way_*along_).size()<.995*std::min(to_.size(),eye_.size())-room_&&way_.size()>4*room_;
    if(!under_&&pointsReady(v)){q.state=stateOf(v);q.ready=true;q.block=std::make_unique<Dots::Block[]>(size_t(q.bx*q.by));}
    v.kept->dots=std::move(made);
}
// The points of block i, j. Always the same order down the tree, so a pixel adds the same numbers in the same order whichever block or thread asks.
static void blockOf(const View& v,Dots& all,int bi,int bj){
    Dots::Block& q=all.block[size_t(bj*all.bx+bi)];const pts::Store& s=*v.at.small;const double up=all.up;const int tx0=bi*Dots::wide,ty0=bj*Dots::wide,tnx=std::min(Dots::wide,all.nx-tx0),tny=std::min(Dots::wide,all.ny-ty0);std::vector<int> open;if(lampPoints())open.push_back(0);
    static const double limit=number("PERI_CIV_POINTWIDE",6);const double tx=v.w*.5/v.scale,ty=v.h*.5/v.scale,less=std::min(1.,limit/(.0031*v.scale)),most=std::max(2.,.0031*v.scale*less*(1+tx*tx+ty*ty))+1;      // most: widest reach anywhere in the picture
    const double xa=(tx0*Dots::side-most-v.w*.5)/v.scale,xb=((tx0+tnx)*Dots::side+most-v.w*.5)/v.scale,yb=(v.h*.5-ty0*Dots::side+most)/v.scale,ya=(v.h*.5-(ty0+tny)*Dots::side-most)/v.scale,na=std::sqrt(1+xa*xa),nb=std::sqrt(1+xb*xb),ma=std::sqrt(1+ya*ya),mb=std::sqrt(1+yb*yb);
    while(!open.empty()){
        const pts::Twig& t=s.twig[size_t(open.back())];open.pop_back();const P m=p3(t.mid)-v.eye;const double z0=m.dot(v.ahead),x0=m.dot(v.right),y0=m.dot(v.over),room=t.r+.01;
        if(z0<-room||x0-z0*xa<-room*na||x0-z0*xb>room*nb||y0-z0*ya<-room*ma||y0-z0*yb>room*mb)continue;      // the whole ball outside the block
        const double away=m.size();const pts::Sum* sum=t.sum>=0?&all.state->sum[size_t(t.sum)]:nullptr;const bool near_=!(away>t.r&&t.r*v.scale<.5*(away-t.r)),bodies=sum&&2*sum->wide*v.scale>1.5*(away-t.r);
        if(sum&&!(sum->light[0]+sum->light[1]+sum->light[2]>0))continue;
        if(t.b-t.a>1&&(near_||bodies)){open.push_back(t.right);open.push_back(t.left);continue;}      // together less than one pixel wide?
        P at{0,0,0},light{0,0,0};double sum_=0;
        if(sum){light=p3(sum->light)*up;at=p3(sum->at);sum_=1;}
        else{for(int i=t.a;i<t.b;++i){const pts::Bulb& b=s.bulb[size_t(i)];const P e=p3(b.at)-v.eye;const double far=e.size(),z=e.dot(v.ahead);if(!(z>.05)||far<4*b.r)continue;const double k=all.state->on[size_t(i)]*(b.tube?1.:upNow(b.lamp))*(1-bodyShare(b.wide,far,z/far/v.scale))*b.area;if(!(k>0))continue;
            const P l=p3(b.glow)*k;const double w=l.x+l.y+l.z;light=light+l;at=at+p3(b.at)*w;sum_+=w;}if(!(sum_>0))continue;at=at*(1/sum_);}
        const P e=at-v.eye;const double far=e.size(),z=e.dot(v.ahead);if(!(z>.05))continue;const double front=z/far;
        const double x=e.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-e.dot(v.over)/z*v.scale,halo=.0031*v.scale/(front*front),reach=std::max(2.,halo*less);      // .0031: how far the halo of the engine's faintest stars goes; at most 6 pixels (PERI_CIV_POINTWIDE) in the middle of the picture, reached at about twice the plain view in full HD: through a telescope it would cover thousands of pixels for every lamp and fill the memory
        if(x+reach<tx0*Dots::side||y+reach<ty0*Dots::side||x-reach>=(tx0+tnx)*Dots::side||y-reach>=(ty0+tny)*Dots::side)continue;
        q.dot.push_back({t.sum,t.a,t.b,float(x),float(y),float(far),float(v.scale*v.scale/(front*front*front)),float(reach),.0031*.0031*less*less,e*(1/far),light*(1/(far*far))});
    }
    if(!s.wall.empty()){      // the lit windows of the walls: each its own point, no halo, as rays have none
        const bool late_=dark(v);static thread_local std::vector<FormLight> own;static thread_local std::vector<Dots::Pane> got;got.clear();for(const auto& n_:s.nest){{const P m=p3(n_.mid)-v.eye;const double z0=m.dot(v.ahead),x0=m.dot(v.right),y0=m.dot(v.over),room=n_.r;if(z0<-room||x0-z0*xa<-room*na||x0-z0*xb>room*nb||y0-z0*ya<-room*ma||y0-z0*yb>room*mb)continue;}for(size_t i=size_t(n_.a);i<size_t(n_.b);++i){
            const auto& w=s.wall[i];const P m=p3(w.at)-v.eye;const double z0=m.dot(v.ahead),x0=m.dot(v.right),y0=m.dot(v.over),room=w.r+2;if(z0<-room||x0-z0*xa<-room*na||x0-z0*xb>room*nb||y0-z0*ya<-room*ma||y0-z0*yb>room*mb)continue;
            const double away=m.size();if(!(away>w.r)||bodyShare(OpeningHalf,away+w.r,1/v.scale)>=1)continue;const P n=p3(w.out);if(m.dot(n)>=w.r)continue;
            const P way=m*(1/away);const auto four=pts::four(-way.x,-way.y,-way.z);double share=0;for(int k=0;k<4;++k)share+=four.w[k]*(s.bits[i*openBytes+size_t(four.at[k]>>3)]>>(four.at[k]&7)&1);if(!(share>.002))continue;
            const auto& h=s.host[size_t(w.host)];const Posed t{h.form,h.at,h.c,h.s};own.clear();h.form->lights(w.id,t.into(way),v.hour,late_,own);
            if(own.size()>1&&2*w.r*v.scale<.5*away){FormLight one{{0,0,0},{0,0,0},own[0].across,own[0].tall};double all_=0;for(const FormLight& l:own){const double k=l.light.x+l.light.y+l.light.z;one.light=one.light+l.light;one.at=one.at+l.at*k;all_+=k;}if(all_>0){one.at=one.at*(1/all_);own.assign(1,one);}}      // the whole cell is less than half a pixel
            for(const FormLight& l:own){const P at=h.at+t.back(l.at),e=at-v.eye;const double far=e.size(),z=e.dot(v.ahead),cs=-e.dot(n)/far;if(!(z>.05)||!(cs>0))continue;const double front=z/far,k=cs*(1-bodyShare(OpeningHalf,far,front/v.scale));if(!(k>0))continue;      // as r.pixel: a pixel's width across the ray
                const double x=e.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-e.dot(v.over)/z*v.scale;if(x+2<tx0*Dots::side||y+2<ty0*Dots::side||x-2>=(tx0+tnx)*Dots::side||y-2>=(ty0+tny)*Dots::side)continue;
                const P g=l.light*(k/(far*far)*v.scale*v.scale/(front*front*front));const auto spot=[](P q,unsigned k){unsigned long long h=1469598103934665603ull^k;for(double c:{q.x,q.y,q.z}){h^=(unsigned long long)std::llround(c*64);h*=1099511628211ull;h^=h>>29;}return float(2*(double(h>>40)+.5)/16777216.-1);};      // each window looks from one fixed spot of its opening: parapets, awnings and trees before it then count by their share on average
                const P a=t.back(l.across);const auto size=[&](P s,P to,double at){return std::abs(s.dot(to)-at/v.scale*s.dot(v.ahead))/z*v.scale;};static const double soft=std::clamp(std::atof(std::getenv("PERI_CIV_WINSOFT")?std::getenv("PERI_CIV_WINSOFT"):".125"),.02,1.);
                got.push_back({float(x),float(y),float(far),{float(g.x),float(g.y),float(g.z)},float(std::clamp(size(a,v.right,x-v.w*.5),soft,1.5)),float(std::clamp(size(P{0,l.tall,0},v.over,v.h*.5-y),soft,1.5)),float(far-stopAt()/std::max(cs,.02)),spot(l.at,1),spot(l.at,2)});}}}
        if(!got.empty()){const auto binOf=[&](const Dots::Pane& o){const auto in=[](double t){return std::clamp(int(std::floor(t/4))+1,0,Dots::bins-1);};return size_t(in(o.y-ty0*Dots::side)*Dots::bins+in(o.x-tx0*Dots::side));};
            q.bin.assign(size_t(Dots::bins*Dots::bins+1),0);for(const auto& o:got)++q.bin[binOf(o)+1];for(size_t k=1;k<q.bin.size();++k)q.bin[k]+=q.bin[k-1];
            std::vector<Dots::Pane> in(got.size());std::vector<int> next(q.bin.begin(),q.bin.end()-1);for(const auto& o:got)in[size_t(next[binOf(o)]++)]=o;q.pane=std::move(in);q.open=std::make_unique<std::atomic<signed char>[]>(q.pane.size());for(size_t k=0;k<q.pane.size();++k)q.open[k].store(-1,std::memory_order_relaxed);}}
    const auto tiles=[&](const Dots::Dot& d,auto use){
        const int a=std::max(tx0,int(std::floor((d.x-d.reach)/Dots::side))),b=std::min(tx0+tnx-1,int(std::floor((d.x+d.reach)/Dots::side))),c=std::max(ty0,int(std::floor((d.y-d.reach)/Dots::side))),e=std::min(ty0+tny-1,int(std::floor((d.y+d.reach)/Dots::side)));
        for(int y=c;y<=e;++y)for(int x=a;x<=b;++x)use(size_t((y-ty0)*Dots::wide+x-tx0));};
    q.first.assign(size_t(Dots::wide*Dots::wide+1),0);for(const auto& d:q.dot)tiles(d,[&](size_t k){++q.first[k+1];});
    for(size_t k=1;k<q.first.size();++k)q.first[k]+=q.first[k-1];
    q.list.resize(size_t(q.first.back()));std::vector<int> next(q.first.begin(),q.first.end()-1);
    for(size_t i=0;i<q.dot.size();++i)tiles(q.dot[i],[&](size_t k){q.list[size_t(next[k]++)]=int(i);});
    q.seen=std::make_unique<std::atomic<float>[]>(q.dot.size());for(size_t i=0;i<q.dot.size();++i)q.seen[i].store(-1,std::memory_order_relaxed);
    q.tile=std::make_unique<Dots::Tile[]>(size_t(Dots::wide*Dots::wide));all.made+=q.dot.size();++all.blocks;all.panes+=q.pane.size();all.bytes+=q.dot.capacity()*sizeof(Dots::Dot)+q.list.size()*4+q.dot.size()*4+sizeof(Dots::Tile)*size_t(Dots::wide*Dots::wide)+q.pane.capacity()*(sizeof(Dots::Pane)+1)+q.bin.size()*4;
}
// Share of a point's light that reaches the eye. From 400 m on out of the file, under 250 m traced from the eye itself, people and vehicles included; smooth between.
static bool lampSight(){static const bool on=number("PERI_CIV_LAMPSIGHT",0)>0;return on;}
static float seenShare(const View& v,const Dots& all,const Dots::Dot& q){
    const pts::Store& s=*v.at.small;if(lampSight()&&q.b-q.a<=64){      // sight rays from the eye to every lamp of the point, all the way: the file knows only 300 m around a lamp and starts its rays inside other houses
        double sum=0,seen=0;const int n=std::clamp(8/(q.b-q.a),1,4);for(int i=q.a;i<q.b;++i){const pts::Bulb& b=s.bulb[size_t(i)];const P e=p3(b.at)-v.eye;const double far=e.size(),w=(b.glow[0]+b.glow[1]+b.glow[2])*b.area*all.state->on[size_t(i)]*(b.tube?1.:upNow(b.lamp))*(1-bodyShare(b.wide,far,e.dot(v.ahead)/far/v.scale));if(!(w>0)||far<4*b.r)continue;sum+=w;seen+=w*seenFrom(v,b,v.eye,n,true);}
        return float(sum>0?seen/sum:0);}
    const double x=std::clamp((double(q.far)-250)/150,0.,1.),mix=x*x*(3-2*x);const auto four=pts::four(-q.way.x,-q.way.y,-q.way.z);
    if(q.twig>=0&&mix>=1){const pts::Sum& e=all.state->sum[size_t(q.twig)];float r=0;for(int k=0;k<4;++k)r+=four.w[k]*e.share[four.at[k]];return r;}
    double sum=0,seen=0;const int rays=std::clamp(96/(q.b-q.a),4,24);
    for(int i=q.a;i<q.b;++i){const pts::Bulb& b=s.bulb[size_t(i)];const P e=p3(b.at)-v.eye;const double far=e.size(),w=(b.glow[0]+b.glow[1]+b.glow[2])*b.area*all.state->on[size_t(i)]*(b.tube?1.:upNow(b.lamp))*(1-bodyShare(b.wide,far,e.dot(v.ahead)/far/v.scale));if(!(w>0)||far<4*b.r)continue;
        double r=0;if(mix>0)for(int k=0;k<4;++k)r+=mix*four.w[k]*s.share[size_t(i)*pts::cells+size_t(four.at[k])]/255.;if(mix<1)r+=(1-mix)*seenFrom(v,b,v.eye,rays,true);sum+=w;seen+=w*r;}
    return float(sum>0?seen/sum:0);
}
struct DotClock {std::atomic<long long> list{0},area{0},add{0},asked{0};~DotClock(){if(list)std::fprintf(stderr,"PERI_CIV thread milliseconds: small lamps: list %.1f, hidden or not %.1f for %lld points, all of points() %.1f\n",list/1e6,area/1e6,asked.load(),add/1e6);}};
static DotClock dotClock;
bool points(const View& v,const Rays& r,int lanes,unsigned bits,const float back[],bool late,float add[3][most],float metres[most]){
    if(pointing()!=1||!v.kept||!v.at.small)return false;
    Span all_{dotClock.add};std::call_once(v.kept->dotted,[&]{Span s{dotClock.list};dotsOf(v);});Dots& all=*v.kept->dots;if(!all.ready)return false;bool any=false;
    const auto spline=[](double t){t=std::abs(t);return t<1?(4+t*t*(3*t-6))/6:t<2?(2-t)*(2-t)*(2-t)/6:0.;};      // the stars' weights: cubic, over 4 pixels, their sum is one
    constexpr double a2=.00145*.00145;
    static const double lampSoft=std::clamp(std::atof(std::getenv("PERI_CIV_LAMPSOFT")?std::getenv("PERI_CIV_LAMPSOFT"):"0"),0.,1.);      // half width in pixels over which a lamp point spreads; 0: the stars' four pixels, as before
    const auto lampWeight=[&](double t){return lampSoft>0?std::max(0.,std::min(t+.5,lampSoft)-std::max(t-.5,-lampSoft))/(2*lampSoft):spline(t);};
    const auto weightAt=[&](const Dots::Dot& o,double x,double y){      // by the pixel's middle
        const double dx=x-o.x,dy=y-o.y;if(std::abs(dx)>=o.reach||std::abs(dy)>=o.reach)return 0.;
        const P e=(v.ahead+v.right*((x-v.w*.5)/v.scale)+v.over*((v.h*.5-y)/v.scale)).unit()-o.way;const double chord=e.dot(e),most2=o.most2,fade=std::clamp((1-chord/most2)*4,0.,1.);
        return .985*o.peak*lampWeight(dx)*lampWeight(dy)+.015*(a2/M_PI)*(1+a2/most2)*fade*fade*(3-2*fade)/((a2+chord)*(a2+chord));};
    const auto fill=[&](Dots::Block& q,int tx,int ty){                 // once per tile: every point goes only to the pixels it touches
        const size_t own=size_t(ty%Dots::wide*Dots::wide+tx%Dots::wide);Dots::Tile& t=q.tile[own];constexpr int n=Dots::side;if(q.first[own]==q.first[own+1])return;t.from.assign(size_t(n*n+1),0);all.bytes+=t.from.size()*4;struct Put {int at,dot;float w;};std::vector<Put> put;
        for(int k=q.first[own];k<q.first[own+1];++k){
            const int id=q.list[size_t(k)];const Dots::Dot& o=q.dot[size_t(id)];
            const int a=std::max(tx*n,int(std::floor(o.x-o.reach-.5))),b=std::min(tx*n+n-1,int(std::ceil(o.x+o.reach-.5))),c=std::max(ty*n,int(std::floor(o.y-o.reach-.5))),e=std::min(ty*n+n-1,int(std::ceil(o.y+o.reach-.5)));
            for(int y=c;y<=e;++y)for(int x=a;x<=b;++x){const double w=weightAt(o,x+.5,y+.5);if(w>0){const int at=(y-ty*n)*n+x-tx*n;put.push_back({at,id,float(w)});++t.from[size_t(at+1)];}}
        }
        for(size_t k=1;k<t.from.size();++k)t.from[k]+=t.from[k-1];
        t.list.resize(put.size());all.bytes+=put.size()*sizeof(Dots::Touch);auto next=t.from;for(const Put& p:put)t.list[size_t(next[size_t(p.at)]++)]={p.dot,p.w};
    };
    for(int i=0;i<lanes;++i){
        const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});const double z=d.dot(v.ahead);if(!(z>0))continue;
        const double x=d.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-d.dot(v.over)/z*v.scale;const int tx=int(std::floor(x/Dots::side)),ty=int(std::floor(y/Dots::side));if(x<0||y<0||tx>=all.nx||ty>=all.ny)continue;
        const int bi=tx/Dots::wide,bj=ty/Dots::wide;Dots::Block& q=all.block[size_t(bj*all.bx+bi)];std::call_once(q.one,[&]{Span s{dotClock.list};blockOf(v,all,bi,bj);});if(q.dot.empty()&&q.pane.empty())continue;
        Dots::Tile& t=q.tile[size_t(ty%Dots::wide*Dots::wide+tx%Dots::wide)];std::call_once(t.one,[&]{fill(q,tx,ty);});const int cell=std::min(Dots::side-1,int(y)-ty*Dots::side)*Dots::side+std::min(Dots::side-1,int(x)-tx*Dots::side);
        P sum{0,0,0};double way=0,weight=0;
        if(!t.from.empty())for(int k=t.from[size_t(cell)];k<t.from[size_t(cell+1)];++k){
            const int id=t.list[size_t(k)].dot;const double w=t.list[size_t(k)].w;const Dots::Dot& o=q.dot[size_t(id)];
            if((back[i]>o.far*1.1f)!=late||(!(bits>>i&1)&&r.far[i]<o.far*.997f-1.f))continue;      // second: land in front of it
            if(!late&&!(lampSight()&&o.b-o.a<=64)&&back[i]<o.far-std::clamp(30.f+.3f*(o.far-400.f),30.f,310.f))continue;      // something well before the lamp stands in this pixel: a pillar before the eye, a tower across the valley. The file knows only 144 directions and misses narrow things; from 1.3 km on only what is outside its rays (300 m)
            float area=q.seen[size_t(id)].load(std::memory_order_relaxed);if(area<0){Span s{dotClock.area};++dotClock.asked;area=seenShare(v,all,o);q.seen[size_t(id)].store(area,std::memory_order_relaxed);}      // two threads may both ask: the answer is the same
            if(area>0){const P l=o.light*(w*area);const double k_=l.x+l.y+l.z;sum=sum+l;way+=k_*o.far;weight+=k_;}
        }
        if(!q.pane.empty()){const double px=int(x)+.5,py=int(y)+.5;const int ox=bi*Dots::wide*Dots::side,oy=bj*Dots::wide*Dots::side;const auto in=[](double t){return int(std::floor(t/4))+1;};
            for(int b=in(py-2-oy);b<=in(py+2-oy);++b)for(int a=in(px-2-ox);a<=in(px+2-ox);++a){const size_t c=size_t(b*Dots::bins+a);for(int k=q.bin[c];k<q.bin[c+1];++k){const Dots::Pane& o=q.pane[size_t(k)];const double w=std::min(px+.5,double(o.x)+o.hx)-std::max(px-.5,double(o.x)-o.hx),u=std::min(py+.5,double(o.y)+o.hy)-std::max(py-.5,double(o.y)-o.hy);if(!(w>0&&u>0))continue;      // the part of the window that lies in this pixel, as endless rays would find it
                if((back[i]>o.far*1.1f)!=late||(!(bits>>i&1)&&r.far[i]<o.far*.997f-1.f))continue;
                int free=q.open[size_t(k)].load(std::memory_order_relaxed);if(free<0){Span s{dotClock.area};++dotClock.asked;const double sx=o.x+o.u*o.hx,sy=o.y+o.v*o.hy;const P to=(v.ahead+v.right*((sx-v.w*.5)/v.scale)+v.over*((v.h*.5-sy)/v.scale)).unit();const double end=o.stop;Found g;g.t=end;      // one ray from the eye to a fixed spot of it: what stands before the window, not what stands before the pixel's middle
                    free=!v.at.trace(v.eye,to,.02,g,true)&&!v.forms->walk(v.eye,to,.02,end,[&](const Posed& n){const P m=n.into(v.eye-n.at),e=n.into(to);return n.near(m,e,.02,end)&&n.form->blocks(m,e,.02,end,1/v.scale);});if(!free){Found h;h.t=o.far+3;v.at.trace(v.eye,to,.02,h);FormHit form;if(meet(v,v.eye,to,.02,h.t,1/v.scale,form))free=form.room&&form.opening.x+form.opening.y+form.opening.z>0&&form.t>o.far-3*std::max(1.,(o.far-o.stop)/stopAt());}      // something stands within a hand of the wall: does the picture's own ray see a lit opening there? Then so does the point
                    q.open[size_t(k)].store((signed char)free,std::memory_order_relaxed);}
                if(!free)continue;const P l=P{o.light[0],o.light[1],o.light[2]}*(w*u/(4.*o.hx*o.hy));const double k_=l.x+l.y+l.z;sum=sum+l;way+=k_*o.far;weight+=k_;}}}
        if(sum.x+sum.y+sum.z>0){any=true;add[0][i]=float(sum.x);add[1][i]=float(sum.y);add[2][i]=float(sum.z);metres[i]=float(way/weight);}
    }
    return any;
}
#ifndef CIV_POINT_NEAR
// The place as a crowd of points only, from any distance: for places that this picture does not draw (too far, or another one is nearer).
std::shared_ptr<const View> distant(const Camera& c,const float a[3],const float b[3],float ra,float rb){
    if(pointing()!=1)return {};const Place& p=place();if(!p.small||(p.small->bulb.empty()&&p.small->wall.empty()))return {};const P e=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6-p.origin;const auto turn=[&](const float* q){return p.inside(P{q[0],q[1],q[2]}).unit();};
    const std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),double(a[0]),double(a[1]),double(a[2]),double(b[0]),double(b[1]),double(b[2])};
    static std::mutex door;static std::vector<std::shared_ptr<const View>> held;static const std::shared_ptr<const Crowd> nobody=std::make_shared<Crowd>();std::lock_guard<std::mutex> hold(door);for(const auto& q:held)if(q->kept->key==id)return q;
    auto made=std::make_shared<View>(View{p,p.inside(e),{turn(a),turn(b)},{ra,rb},0,1,(p.box.hi-p.box.lo).size(),nullptr,nobody,hourOf(p,a),0,true,p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::make_shared<Kept>(id,c.w,c.h)});
    while(held.size()>=4)held.erase(held.begin());held.push_back(made);return made;
}
#endif
static bool lakeLamps(const View& v){
    static const bool on=number("PERI_CIV_LAKELAMPS",0)>0;if(!on||pointing()!=1||!v.kept||!v.at.small)return false;
    std::call_once(v.kept->dotted,[&]{Span s{dotClock.list};dotsOf(v);});return v.kept->dots->ready;
}
struct LakeClock {std::atomic<long long> tested{0},pixels{0},nodes{0},lamps{0},asked{0},rays{0},lists{0},ns{0},rayNs{0};~LakeClock(){static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;if(tell&&pixels)std::fprintf(stderr,"PERI_CIV lamps in water: %lld pixels; each %.1f groups in the list, %.1f calculated, %.1f lamps or groups added, %.2f shadow rays asked, %.3f new; %lld lists made; thread seconds %.2f, of these rays %.2f\n",pixels.load(),double(nodes)/pixels,double(tested)/pixels,double(lamps)/pixels,double(asked)/pixels,double(rays)/pixels,lists.load(),ns/1e9,rayNs/1e9);}};
static LakeClock lakeClock;
static double lakeLeast(){static const double least=[]{const char* q=std::getenv("PERI_CIV_LAKELEAST");return q&&*q?std::atof(q):1e-7;}();return least;}      // weakest highlight of one lamp that counts, all three colours together
// How much of lamp b shines on this grid point of the water? PERI_CIV_LAKEPEEK rays over the lamp's body (1: one to its middle, yes or no), kept in 63 steps: the answer hangs on the two alone, so it does not matter which thread asks or what was pushed out of the table.
static double lampOver(const View& v,const pts::Bulb& b,int id,int size,long long i,long long j,double high,double step){
    static const size_t many=size_t(1)<<20;static std::atomic<std::uint64_t>* const table=static_cast<std::atomic<std::uint64_t>*>(std::calloc(many,8));
    std::uint64_t k=std::uint64_t(i)*0x9E3779B97F4A7C15ull^std::uint64_t(j)*0xC2B2AE3D27D4EB4Full^std::uint64_t(id+1)*0x165667B19E3779F9ull^std::uint64_t(size+64)<<56^std::uint64_t(std::llround(high*20))*0xD6E8FEB86659FD93ull;k^=k>>31;k*=0xBF58476D1CE4E5B9ull;k^=k>>29;k|=64;
    auto& at=table[size_t(k>>43)&(many-1)];const std::uint64_t old=at.load(std::memory_order_relaxed);if((old|63)==(k|63))return double(old&63)/63;
    const auto t0=std::chrono::steady_clock::now();static const int peek=std::clamp(number("PERI_CIV_LAKEPEEK",1),1,64);const P o{(double(i)+.5)*step,high+.02,(double(j)+.5)*step};const std::uint64_t yes=peek<2?(reaches(v,b,o,p3(b.at),true)?63:0):std::uint64_t(std::lround(63*std::clamp(seenFrom(v,b,o,peek,true),0.,1.)));lakeClock.rays+=peek;lakeClock.rayNs+=(std::chrono::steady_clock::now()-t0).count();at.store((k&~63ull)|yes,std::memory_order_relaxed);return double(yes)/63;
}
// Light of all lamps too small for the mirror rays that water at p_ (from the eye) sends there, before Fresnel: chance density of the slope that mirrors the lamp, times its light over distance squared: the mean of infinitely many rays.
static P mirroredSlow(const View& v,P p_,P d,P flat,P n,double t,double spread,double pix){
    static const int rays=std::clamp(number("PERI_CIV_LAKE",6),1,Fit::most);static const double cells_=number("PERI_CIV_LAKEGRID",6),faint=number("PERI_CIV_LAKEFAINT",0)*1e-6;constexpr double cut=18;const auto t0_=std::chrono::steady_clock::now();long long nodes=0,lamps=0,asked=0;const double var=spread*.5,cone=std::min(.09,pix+1.6*std::sqrt(var)/std::sqrt(double(rays)));      // the width of the rays in send()
    const pts::Store& s=*v.at.small;const Dots& all=*v.kept->dots;const P p=v.eye+p_;P la{d.x,0,d.z};la=la.size()>1e-6?la.unit():P{1,0,0};const P lb{-la.z,0,la.x};P sum{0,0,0};const double nf=std::max(.05,n.y);int open[96],top=0;open[top++]=0;(void)flat;
    int size=int(std::ceil(std::log2(std::max(.05,cells_*pix*t))));const double step=std::ldexp(1.,size),gx=p.x/step-.5,gz=p.z/step-.5;const long long ix=(long long)std::floor(gx),iz=(long long)std::floor(gz);const double fx=gx-ix,fz=gz-iz,part[4]={(1-fx)*(1-fz),fx*(1-fz),(1-fx)*fz,fx*fz};
    // A wave tilted by a turns the mirrored ray by at most 2a, whatever the direction: groups outside that cone hold no lamp that value() would count. Lamps up to 1 m half size are allowed for by the ball.
    static const bool cone_on=number("PERI_CIV_LAKECONE",1)>0;const P away=d-n*(2*d.dot(n));const double dhm=std::max(1e-3,std::abs(d.dot(n)));
    struct Cone {double c,s;bool all;};const auto coneOf=[&](double far)->Cone{const double a=.1443*pix*(t+far)/far;const double dh=std::max(1e-3,dhm*.5),tilt=2*std::atan(std::sqrt(cut*(var+a*a/(dh*dh))));return {std::cos(tilt),std::sin(tilt),tilt>1.5};};const Cone near__=coneOf(std::max(1.,.25*t)),wide__=coneOf(1.);
    const auto beside=[&](P e,double far,double r)->bool{const Cone& k=far-r>.25*t&&far-r>1?near__:wide__;if(k.all)return false;const double b=(r+2.5/dhm)/far;if(b>=.7)return false;const double low=k.c*std::sqrt(1-b*b)-k.s*b;return e.dot(away)<low*far;};
    const auto value=[&](P at,double wide,double& far)->double{
        const P e=at-p;far=e.size();if(!(e.y>0)||!(far>1e-3))return 0;const P h=(e*(1/far)-d).unit();const double dh=std::max(1e-3,std::abs(d.dot(h)));if(!(h.y>1e-3))return 0;
        const P m=h*(nf/h.y)-n;const double x=m.dot(la),y=m.dot(lb),a=.1443*pix*(t+far)/far,b=.29*wide/far,own=a*a+b*b,va=var+own,vb=var+own/(dh*dh),q=x*x/va+y*y/vb;if(q>cut)return 0;
        return std::exp(-.5*q)*nf*nf/(2*M_PI*std::sqrt(va*vb))/(4*dh*h.y*h.y*h.y)/(far*far);};
    while(top){
        ++nodes;const pts::Twig& b=s.twig[size_t(open[--top])];const P e=p3(b.mid)-p;const double far=e.size();if(e.y<-b.r||(cone_on&&beside(e,far,b.r)))continue;const pts::Sum* q=b.sum>=0?&all.state->sum[size_t(b.sum)]:nullptr;if(q&&!(q->light[0]+q->light[1]+q->light[2]>0))continue;
        if(b.b-b.a>1){
            const double ball=b.r/std::max(1e-6,far);bool split=far<3*b.r+.01;
            if(!split){                                                  // nearest slope of the whole ball against the lobe
                const P h=(e*(1/far)-d).unit();const double dh=std::max(1e-3,std::abs(d.dot(h)));
                if(h.y>.1+ball&&dh>2*ball){
                    const P m=h*(nf/h.y)-n;const double turn=ball/(2*dh)*1.3/(h.y*h.y),a=.1443*pix*(t+far)/far,own=a*a,va=var+own,vb=var+own/(dh*dh),x=std::max(0.,std::abs(m.dot(la))-turn),y=std::max(0.,std::abs(m.dot(lb))-turn);if(x*x/va+y*y/vb>cut)continue;
                    split=!q||turn>.35*std::sqrt(std::min(va,vb))||2*q->wide>1.5*cone*(far-b.r);
                }else split=true;
            }
            if(split&&top<94){open[top++]=b.right;open[top++]=b.left;continue;}
        }
        double w=0,run=0;P light{0,0,0};const bool group=q&&b.b-b.a>1;const int id=b.a+(b.b-b.a)/2;
        if(group){w=value(p3(q->at),q->wide,run);if(!(w>0))continue;light=p3(q->light)*(w*all.up);}
        else{const pts::Bulb& l=s.bulb[size_t(b.a)];w=value(p3(l.at),l.wide,run);if(!(w>0))continue;light=p3(l.glow)*(w*all.state->on[size_t(b.a)]*(l.tube?1.:upNow(l.lamp))*(1-bodyShare(l.wide,run,cone))*l.area);}
        if(!(light.x+light.y+light.z>lakeLeast()))continue;
        ++lamps;const double weak=light.x+light.y+light.z,far_=std::max(std::clamp((run-250)/150,0.,1.),faint>0?std::clamp(2-weak/faint,0.,1.):0.),mix=far_*far_*(3-2*far_);double seen=0;      // faint ones: the share out of the file, no ray of their own
        if(mix>0){const P w_=p-(group?p3(q->at):p3(s.bulb[size_t(b.a)].at));const auto four=pts::four(w_.x,w_.y,w_.z);for(int k=0;k<4;++k)seen+=mix*four.w[k]*(group?double(q->share[four.at[k]]):s.share[size_t(b.a)*pts::cells+size_t(four.at[k])]/255.);}
        if(mix<1)for(int k=0;k<4;++k)if(part[k]>1e-3)++asked,seen+=(1-mix)*part[k]*lampOver(v,s.bulb[size_t(id)],id,size,ix+(k&1),iz+(k>>1),p.y,step);
        sum=sum+light*seen;
    }
    ++lakeClock.pixels;lakeClock.nodes+=nodes;lakeClock.lamps+=lamps;lakeClock.asked+=asked;lakeClock.ns+=(std::chrono::steady_clock::now()-t0_).count();return sum;
}
static void lampTileOf(const View& v,int bi,int bj,Kept::LampTile& q){
    static const bool thin=number("PERI_CIV_LAKETHIN",1)>0;      // 0 = keep lamps the block's waves cannot mirror too, to check that leaving them out changes no pixel
    constexpr int side=8;constexpr double cut=18;static const int rays=std::clamp(number("PERI_CIV_LAKE",6),1,Fit::most);const Kept& k=*v.kept;const pts::Store& s=*v.at.small;const Dots& all=*k.dots;const Fit* f[side*side];int many=0;int edge[4]{};int far_[4]={-99,-99,-99,-99};
    for(int j=bj*side;j<std::min(k.h,bj*side+side);++j)for(int i=bi*side;i<std::min(k.w,bi*side+side);++i){const Fit& g=fitAt(v,i,j);if(!g.many)continue;const int x=i-bi*side,y=j-bj*side,w[4]={x+y,x-y,y-x,-x-y};for(int c=0;c<4;++c)if(w[c]>far_[c])far_[c]=w[c],edge[c]=many;f[many++]=&g;}
    if(!many)return;q.water=true;const double pix=1/v.scale;const auto from=[](const float* a){return P{a[0],a[1],a[2]};};const Fit& m=*f[many/2];const P mid=from(m.p),d=mid*(1/double(m.t)),n=from(m.n);const double var=m.var,cone=std::min(.09,pix+1.6*std::sqrt(var)/std::sqrt(double(rays))),t=m.t;
    P sum{0,0,0};double wide=0,ball=0,dhm=1;P away[side*side];for(int a=0;a<many;++a){const Fit& g=*f[a];const P e=from(g.p)*(1/double(g.t)),h=from(g.n);away[a]=e-h*(2*e.dot(h));sum=sum+away[a];ball=std::max(ball,(from(g.p)-mid).size());const double dh=std::max(1e-3,std::abs(e.dot(h)));dhm=std::min(dhm,dh);const double o=.1443*pix*5/std::max(1e-3,dh*.5);wide=std::max(wide,2*std::atan(std::sqrt(cut*(g.var+o*o))));}
    const P axis=sum.unit();double turn=0;for(int a=0;a<many;++a)turn=std::max(turn,std::acos(std::clamp(axis.dot(away[a].unit()),-1.,1.)));const double open=wide+1.15*turn+.003,c0=std::cos(open),s0=std::sin(open);const bool every=open>1.5;const P p=v.eye+mid;
    // Eight pixels stand for the block: how far any other one's waves lean from the nearest of them, in widths of the lobe.
    const auto at8=[](const float* a){F8 o;std::memcpy(&o,a,32);return o;};alignas(32) float S[9][8];int pick[8];double lean=0,step=0;double low=1e9;for(int a=0;a<many;++a)low=std::min(low,double(f[a]->var));const double unit_=std::sqrt(std::max(low,1e-9));
    for(int c=0;c<8;++c){pick[c]=many>8?(c*(many-1)+3)/7:std::min(c,many-1);const Fit& g=*f[pick[c]];const P e=from(g.p)*(1/double(g.t));P la{e.x,0,e.z};la=la.size()>1e-6?la.unit():P{1,0,0};const float o[9]={g.p[0],g.p[1],g.p[2],g.n[0],g.n[1],g.n[2],g.t,g.var,0};for(int r=0;r<9;++r)S[r][c]=o[r];}
    static const bool need0_=number("PERI_CIV_LAKENEED",1)>0;for(int a=0;a<many&&!need0_;++a){double best=1e9,near_=1e9;for(int c=0;c<8;++c){const Fit& g=*f[pick[c]];const double nx=f[a]->n[0]/f[a]->n[1]-g.n[0]/g.n[1],nz=f[a]->n[2]/f[a]->n[1]-g.n[2]/g.n[1];const double l=std::sqrt(nx*nx+nz*nz),m_=(from(f[a]->p)-from(g.p)).size();if(l<best)best=l,near_=m_;}lean=std::max(lean,best);step=std::max(step,near_);}
    const F8 one=all8(1),SX=at8(S[0]),SY=at8(S[1]),SZ=at8(S[2]),NX=at8(S[3]),NY=at8(S[4]),NZ=at8(S[5]),ST=at8(S[6]),SV=at8(S[7]),SDx=SX/ST,SDy=SY/ST,SDz=SZ/ST,SL=one/root8(SDx*SDx+SDz*SDz+all8(1e-12f)),SAx=SDx*SL,SAz=SDz*SL;
    const auto counts=[&](P at,double half)->bool{
        const F8 ex=all8(float(at.x))-SX,ey=all8(float(at.y))-SY,ez=all8(float(at.z))-SZ,far=root8(ex*ex+ey*ey+ez*ez+all8(1e-12f)),i=one/far;F8 hx=ex*i-SDx,hy=ey*i-SDy,hz=ez*i-SDz;const F8 hl=one/root8(hx*hx+hy*hy+hz*hz+all8(1e-20f));hx*=hl;hy*=hl;hz*=hl;F8 dh=SDx*hx+SDy*hy+SDz*hz;dh=pick8(dh<all8(0),-dh,dh);dh=pick8(dh<all8(1e-3f),all8(1e-3f),dh);hy=pick8(hy<all8(.05f),all8(.05f),hy);
        const F8 g=NY/hy,mx=hx*g-NX,mz=hz*g-NZ,u=mx*SAx+mz*SAz,w=mz*SAx-mx*SAz,a=all8(float(.1443*pix))*(ST+far)*i,b=all8(float(.29*half))*i,own=a*a+b*b,q=root8(u*u/(SV+own)+w*w/(SV+own/(dh*dh))),more=all8(float(4.2427+1.2*lean/unit_+.15))+all8(float(1.3*step/unit_))*i/(dh*hy*hy*all8(2));
        const I8 in=q<=more;for(int c=0;c<8;++c)if(in[c])return true;return false;};
    static thread_local std::vector<float> spot[7];static thread_local std::vector<int> node,who;for(auto& a:spot)a.clear();node.clear();
    int stack[96],top=0;stack[top++]=0;
    while(top){
        const int id=stack[--top];const pts::Twig& b=s.twig[size_t(id)];const P e=p3(b.mid)-p;const double far=e.size(),r=b.r+ball+2.5/dhm;const pts::Sum* z=b.sum>=0?&all.state->sum[size_t(b.sum)]:nullptr;if(e.y<-b.r-ball-.1||(z&&!(z->light[0]+z->light[1]+z->light[2]>0)))continue;
        if(!every&&far-r>.25*t&&far>r*1.5){const double g=r/far;if(e.dot(axis)<(c0*std::sqrt(1-g*g)-s0*g)*far)continue;}
        if(b.b-b.a>1){
            const double g=b.r/std::max(1e-6,far);bool split=far<3*b.r+.01;
            if(!split){const P h=(e*(1/far)-d).unit();const double dh=std::max(1e-3,std::abs(d.dot(h)));if(h.y>.1+g&&dh>2*g){const double tilt=g/(2*dh)*1.3/(h.y*h.y),a=.1443*pix*(t+far)/far;split=!z||tilt>.35*std::sqrt(var+a*a)||2*z->wide>1.5*cone*(far-b.r);}else split=true;}
            if(split&&top<94){stack[top++]=b.right;stack[top++]=b.left;continue;}
        }
        const bool group=z&&b.b-b.a>1;if(!group&&!(all.state->on[size_t(b.a)]>0))continue;const P at=(group?p3(z->at):p3(s.bulb[size_t(b.a)].at))-v.eye;if(!need0_&&thin&&!counts(at,group?z->wide:s.bulb[size_t(b.a)].wide))continue;spot[0].push_back(float(at.x));spot[1].push_back(float(at.y));spot[2].push_back(float(at.z));spot[3].push_back(group?z->wide:s.bulb[size_t(b.a)].wide);node.push_back(id);
    }
    const int all_=int(node.size());for(int e=0;e<7;++e)spot[e].resize(size_t(all_+16),0.f);who.resize(size_t(all_+16));int left=0;
    {
        const bool big=lake512();const float* at_[3]={spot[0].data(),spot[1].data(),spot[2].data()};float P_[5][4];double least=1,reach=0,cx=0,cz=0;alignas(64) float X[side*side],Z[side*side],R[side*side];for(float& x:X)x=1e18f;for(int a=0;a<side*side;++a)Z[a]=R[a]=0;
        for(int k_=0;k_<5;++k_){const Fit& g=k_?*f[edge[k_-1]]:m;P_[k_][0]=g.p[0];P_[k_][1]=g.p[1];P_[k_][2]=g.p[2];P_[k_][3]=g.t;}
        double wander=0;for(int a=0;a<many;++a){const double ny=std::max(.05f,f[a]->n[1]);least=std::min(least,ny);X[a]=float(f[a]->n[0]/ny);Z[a]=float(f[a]->n[2]/ny);R[a]=float(4.2427*1.002*std::sqrt(double(f[a]->var))/ny);cx+=X[a];cz+=Z[a];if(a)wander=std::max(wander,std::hypot(double(X[a]-X[a-1]),double(Z[a]-Z[a-1])));}
        cx/=many;cz/=many;const float slack=float(.5*wander+.04*(*std::max_element(R,R+many)));for(int a=0;a<many;++a){R[a]+=slack;reach=std::max(reach,std::hypot(X[a]-cx,Z[a]-cz)+double(R[a]));}      // slack: an eye ray beside the pixel's middle meets a wave between those of the middles
        (big?wide16::lampNeeds:wide8::lampNeeds)(at_,spot[3].data(),all_,P_,float(ball),float(pix),float(least),spot[4].data(),spot[5].data(),spot[6].data());
        if(need0_&&thin){const int some=(big?wide16::lampsNear:wide8::lampsNear)(spot[4].data(),spot[5].data(),spot[6].data(),all_,float(cx),float(cz),float(reach),who.data());for(int a=0;a<some;++a){const size_t h=size_t(who[size_t(a)]);if((big?wide16::anyNear:wide8::anyNear)(X,Z,R,many,spot[4][h],spot[5][h],spot[6][h]))who[size_t(left++)]=int(h);}}
        else for(int a=0;a<all_;++a)who[size_t(left++)]=a;
    }
    for(int a=0;a<left;++a){
        const size_t h=size_t(who[size_t(a)]);const int id=node[h];const pts::Twig& b=s.twig[size_t(id)];const pts::Sum* z=b.sum>=0?&all.state->sum[size_t(b.sum)]:nullptr;const bool group=z&&b.b-b.a>1;const P at{spot[0][h],spot[1][h],spot[2][h]};const pts::Bulb& lamp=s.bulb[size_t(b.a)];
        const P power=group?p3(z->light)*all.up:p3(lamp.glow)*(all.state->on[size_t(b.a)]*(lamp.tube?1.:upNow(lamp.lamp))*lamp.area);
        {       // its strongest highlight anywhere in the block, with a factor of eight to spare
            const P w=at-mid;const double run=std::max(1.,w.size()-ball),i=1/w.size();const P h=(w*i-d).unit();const double dh=std::max(1e-3,.5*std::abs(d.dot(h))),hy=std::max(.05,.8*h.y),own=.1443*pix*(t+run)/run,vb=low+own*own;if(run>4*ball+2&&8*(power.x+power.y+power.z)/(6.2831853*vb*4*dh*hy*hy*hy*run*run)<lakeLeast())continue;
        }q.at[4].push_back(float(power.x));q.at[5].push_back(float(power.y));q.at[6].push_back(float(power.z));q.at[7].push_back(group?0.f:1.f);q.at[0].push_back(float(at.x));q.at[1].push_back(float(at.y));q.at[2].push_back(float(at.z));q.at[3].push_back(group?z->wide:s.bulb[size_t(b.a)].wide);for(int e=0;e<3;++e)q.at[8+e].push_back(spot[4+e][h]);q.twig.push_back(id);
    }
    q.many=int(q.twig.size());for(auto& a:q.at){a.resize(size_t(q.many+16),0.f);a.shrink_to_fit();}q.twig.shrink_to_fit();
}
// The same light as mirroredSlow(), from the list of the pixel's 8 x 8 block: first eight at a time whether the waves reach a lamp at all, then the few that count as there.
static P mirroredLamps(const View& v,P p_,P d,P flat,P n,double t,double spread,double pix){
    static const bool slow=number("PERI_CIV_LAKETILES",1)<=0;Kept& k=*v.kept;const double z=d.dot(v.ahead);const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(slow||z<=0||x<0||y<0||x>=k.w||y>=k.h)return mirroredSlow(v,p_,d,flat,n,t,spread,pix);
    // Each drawing thread holds the lists of the last 256 blocks across only: a list hangs on picture and block alone, so making it again gives the same, and memory does not grow with players or picture size.
    static thread_local std::unique_ptr<Kept::LampTile[]> mine;static thread_local unsigned long long whose=0;if(!mine||whose!=k.mark){mine=std::make_unique<Kept::LampTile[]>(256);whose=k.mark;}      // another picture: the lists of the last one go
    Kept::LampTile& q=mine[size_t(x/8)&255];const int at_=(y/8)<<12|x/8;
    if(q.block!=at_||q.mark!=k.mark){q.mark=k.mark;q.block=at_;q.water=false;q.many=0;q.twig.clear();for(auto& a:q.at)a.clear();++lakeClock.lists;lampTileOf(v,x/8,y/8,q);}if(!q.water)return mirroredSlow(v,p_,d,flat,n,t,spread,pix);
    static const int rays=std::clamp(number("PERI_CIV_LAKE",6),1,Fit::most);static const double cells_=number("PERI_CIV_LAKEGRID",6);constexpr double cut=18;const auto t0_=std::chrono::steady_clock::now();static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;long long lamps=0,asked=0,tested=0;
    const double var=spread*.5,cone=std::min(.09,pix+1.6*std::sqrt(var)/std::sqrt(double(rays)));const pts::Store& s=*v.at.small;const Dots& all=*k.dots;const P p=v.eye+p_;P la{d.x,0,d.z};la=la.size()>1e-6?la.unit():P{1,0,0};const P lb{-la.z,0,la.x};P sum{0,0,0};const double nf=std::max(.05,n.y);
    const int size=int(std::ceil(std::log2(std::max(.05,cells_*pix*t))));const double step=std::ldexp(1.,size),gx=p.x/step-.5,gz=p.z/step-.5;const long long ix=(long long)std::floor(gx),iz=(long long)std::floor(gz);const double fx=gx-ix,fz=gz-iz,part[4]={(1-fx)*(1-fz),fx*(1-fz),(1-fx)*fz,fx*fz};
    static thread_local std::vector<int> who;static thread_local std::vector<float> run_,value_;if(who.size()<size_t(q.many)){who.resize(size_t(q.many));run_.resize(size_t(q.many));value_.resize(size_t(q.many));}
    const float* at_f[8];for(int c=0;c<8;++c)at_f[c]=q.at[c].data();const float mineAt[8]={float(p_.x),float(p_.y),float(p_.z),float(n.x),float(nf),float(n.z),float(t),float(var)};
    static const bool need_=number("PERI_CIV_LAKENEED",1)>0;static thread_local std::vector<int> near_;int met=0;
    if(need_){if(near_.size()<size_t(q.many+16))near_.resize(size_t(q.many+16));const int some=(lake512()?wide16::lampsNear:wide8::lampsNear)(q.at[8].data(),q.at[9].data(),q.at[10].data(),q.many,float(n.x/nf),float(n.z/nf),float(4.2427*1.001*std::sqrt(var)/nf+1e-5),near_.data());tested=some;met=(lake512()?wide16::lampsMetOf:wide8::lampsMetOf)(at_f,near_.data(),some,mineAt,float(pix),float(cone),who.data(),run_.data(),value_.data());}
    else met=(lake512()?wide16::lampsMet:wide8::lampsMet)(at_f,q.many,mineAt,float(pix),float(cone),who.data(),run_.data(),value_.data());
    for(int h=0;h<met;++h){const int at_l=who[size_t(h)];
            const pts::Twig& tw=s.twig[size_t(q.twig[size_t(at_l)])];const pts::Sum* z_=tw.sum>=0?&all.state->sum[size_t(tw.sum)]:nullptr;const bool group=z_&&tw.b-tw.a>1;const int id=tw.a+(tw.b-tw.a)/2;const pts::Bulb& lamp=s.bulb[size_t(tw.a)];const P at=group?p3(z_->at):p3(lamp.at),e=at-p;const double run=run_[h];const P light=P{q.at[4][size_t(at_l)],q.at[5][size_t(at_l)],q.at[6][size_t(at_l)]}*double(value_[h]);if(!(light.x+light.y+light.z>lakeLeast()))continue;
            ++lamps;const double far_=std::clamp((run-250)/150,0.,1.),mix=far_*far_*(3-2*far_);double seen=0;
            if(mix>0){const auto four=pts::four(-e.x,-e.y,-e.z);for(int r=0;r<4;++r)seen+=mix*four.w[r]*(group?double(z_->share[four.at[r]]):s.share[size_t(tw.a)*pts::cells+size_t(four.at[r])]/255.);}
            if(mix<1)for(int r=0;r<4;++r)if(part[r]>1e-3)++asked,seen+=(1-mix)*part[r]*lampOver(v,s.bulb[size_t(id)],id,size,ix+(r&1),iz+(r>>1),p.y,step);
            sum=sum+light*seen;
    }
    if(tell){++lakeClock.pixels;lakeClock.nodes+=q.many;lakeClock.tested+=tested;lakeClock.lamps+=lamps;lakeClock.asked+=asked;lakeClock.ns+=(std::chrono::steady_clock::now()-t0_).count();}return sum;
}
