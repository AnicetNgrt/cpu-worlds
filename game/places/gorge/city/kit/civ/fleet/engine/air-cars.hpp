#pragma once
// MANY FLYING CARS as ONE form with a tree and a distance grid of its own (agent "craft", ledger A131).
//   form cars 0 0 0 0 0         all cars of PERI_CIV_CARS/cars.tab (civ/craft/cars/lanes.py), each at its place at the picture's time
// Bodies by use from PERI_CIV_CRAFTS/bodies.tab (cars/fleet-cars.mjs): whole near the eye, wrapped in shells made from the same body farther off.
// Under 2.5 pixels it is a soft spot that covers as much of the pixel as the car would: no flicker, no dotted lines.
#include "air-traffic.hpp"
#include <thread>
namespace civcity { namespace ships {
struct Shell {alignas(32) float x[16],y[16],z[16],d[16];int n=0;
    Shell(){for(int i=0;i<16;++i){x[i]=y[i]=z[i]=0;d[i]=1e6f;}}
    void cut(P way,P through){if(n>=16)std::abort();way=way.unit();x[n]=float(way.x);y[n]=float(way.y);z[n]=float(way.z);d[n]=float(way.dot(through));++n;}
    // Slab test against all plates at once. which: the plate the ray enters through.
    bool hit(const float o[3],const float v[3],float& a,float& b,int& which)const{alignas(32) float in[16];__m256 enter=_mm256_set1_ps(a),leave=_mm256_set1_ps(b);
        for(int k=0;k<n;k+=8){const __m256 X=_mm256_load_ps(x+k),Y=_mm256_load_ps(y+k),Z=_mm256_load_ps(z+k);
            const auto dot=[&](const float q[3]){return _mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(X,_mm256_set1_ps(q[0])),_mm256_mul_ps(Y,_mm256_set1_ps(q[1]))),_mm256_mul_ps(Z,_mm256_set1_ps(q[2])));};
            const __m256 room=_mm256_sub_ps(_mm256_load_ps(d+k),dot(o));__m256 slope=dot(v);const __m256 sign=_mm256_and_ps(slope,_mm256_set1_ps(-0.f));
            slope=_mm256_or_ps(_mm256_max_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),slope),_mm256_set1_ps(1e-9f)),sign);const __m256 t=_mm256_div_ps(room,slope),back=_mm256_cmp_ps(slope,_mm256_setzero_ps(),_CMP_LT_OQ);
            const __m256 i=_mm256_blendv_ps(_mm256_set1_ps(-1e30f),t,back);_mm256_store_ps(in+k,i);enter=_mm256_max_ps(enter,i);leave=_mm256_min_ps(leave,_mm256_blendv_ps(t,_mm256_set1_ps(1e30f),back));}
        alignas(32) float e[8],l[8];_mm256_store_ps(e,enter);_mm256_store_ps(l,leave);const float p=*std::max_element(e,e+8),q=*std::min_element(l,l+8);if(!(p<q)||p<=a)return false;
        which=-1;for(int i=0;i<n;++i)if(in[i]==p)which=i;if(which<0)return false;a=p;b=q;return true;}
    // Edges are rounded over `r` metres: the plates that end near p share the normal.
    P bent(P p,int which,double r)const{P m{0,0,0};for(int i=0;i<n;++i){const double gap=d[i]-(x[i]*p.x+y[i]*p.y+z[i]*p.z),w=i==which?1:std::clamp(1-gap/r,0.,1.);if(w>0)m=m+P{x[i],y[i],z[i]}*(w*w*(3-2*w));}return m.unit();}
};
// Any body from afar: scanned once by rays from 26 sides, its surface wrapped in tight convex shells with the colours the rays found: an open ring for every fan, ten for the rest. Same outline and same paint as the body, at a fraction of the work.
struct Rough final:Form {
    struct Face {P colour;double rough=.6,metal=0;};struct Part {Shell s;Face face[16];P mid,axis;double open=0;};std::vector<Part> part;P mean{.2,.2,.2};double seen[3]={0,0,0};      // seen: what it covers from the side, from above, from ahead, m2
    explicit Rough(const Form& f,const std::vector<craft::Disc>& fans){lo=f.lo;hi=f.hi;struct Dot {P at,n,c;double rough,metal;int of=0;};std::vector<Dot> dot;const P mid=(lo+hi)*.5;const double R=(hi-lo).size()*.5;constexpr int N=30;
        for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j)for(int k=-1;k<=1;++k){if(!i&&!j&&!k)continue;const P d=P{double(i),double(j),double(k)}.unit()*-1.,u=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),v=d.cross(u);int hits=0;
            for(int a=0;a<N;++a)for(int b=0;b<N;++b){const P o=mid-d*(R+1)+u*(((a+.5)/N*2-1)*R)+v*(((b+.5)/N*2-1)*R);FormHit h;if(!f.trace(o,d,0,2*R+2,.002,h))continue;++hits;
                Dot q;q.at=o+d*(h.pane?h.paneT:h.t);q.n=h.pane?h.paneN:h.flat;if(q.n.dot(d)>0)q.n=q.n*-1.;q.c=h.pane?h.colour*.4+P{.10,.12,.14}:h.colour;q.rough=h.pane?.10:h.rough;q.metal=h.pane?.5:h.metal;dot.push_back(q);}
            if(std::abs(i)+std::abs(j)+std::abs(k)==1){const int x=i?0:j?1:2;seen[x]+=.5*hits*(2*R/N)*(2*R/N);}}
        if(dot.empty())return;P sum{0,0,0};for(const Dot& q:dot)sum=sum+q.c;mean=sum*(1./dot.size());
        // Every fan is a ring of its own that one can look through, so that the gaps between body and fans stay open.
        std::vector<const craft::Disc*> disc;for(const auto& g:fans)if(g.R>.34)disc.push_back(&g);
        for(Dot& q:dot){q.of=-1;for(size_t i=0;i<disc.size();++i){const P x=disc[i]->f.in(q.at);if(std::abs(x.y)<disc[i]->H+.10&&std::hypot(x.x,x.z)<disc[i]->R+.13){q.of=int(100+i);break;}}}
        std::vector<P> heart;for(const Dot& q:dot)if(q.of<0){heart.push_back(q.at);break;}if(!heart.empty())while(heart.size()<10){double far=-1;P at=heart[0];for(const Dot& q:dot)if(q.of<0){double e=1e30;for(const P& h:heart)e=std::min(e,(q.at-h).size());if(e>far){far=e;at=q.at;}}heart.push_back(at);}
        for(int turn=0;turn<14;++turn){std::vector<P> to(heart.size(),P{0,0,0});std::vector<int> n(heart.size(),0);for(Dot& q:dot)if(q.of<100){double e=1e30;for(size_t h=0;h<heart.size();++h){const double w=(q.at-heart[h]).size();if(w<e){e=w;q.of=int(h);}}to[size_t(q.of)]=to[size_t(q.of)]+q.at;++n[size_t(q.of)];}for(size_t h=0;h<heart.size();++h)if(n[h])heart[h]=to[h]*(1./n[h]);}
        for(size_t h=0;h<heart.size()+disc.size();++h){const craft::Disc* fan=h<heart.size()?nullptr:disc[h-heart.size()];const int id=fan?int(100+h-heart.size()):int(h);std::vector<const Dot*> own;P all{0,0,0};for(const Dot& q:dot)if(q.of==id){own.push_back(&q);all=all+q.c;}if(own.size()<6)continue;all=all*(1./own.size());Part w;int at=0;
            const auto face=[&](P d,double out=-1){d=d.unit();std::vector<double> reach;for(const Dot* q:own)reach.push_back(q->at.dot(d));std::sort(reach.begin(),reach.end());const double most=out>=0?out:std::max(reach[std::min(reach.size()-1,size_t(reach.size()*.98))],reach[reach.size()/2]+.02);w.s.cut(d,d*most);
                Face& g=w.face[at++];P c{0,0,0};double k=0,ro=0,me=0,pane=0;for(const Dot* q:own){const double e=std::max(0.,q->n.dot(d)),x=e*e*e;c=c+q->c*x;ro+=q->rough*x;me+=q->metal*x;k+=x;if(q->rough<.11)pane+=x;}if(k>.5){g.colour=c*(1/k);g.rough=ro/k;g.metal=me/k;if(pane>.35*k){g.rough=.14;g.metal=.75;g.colour=g.colour*.5+P{.28,.31,.34};}}else g.colour=all;};      // mostly glass: it glints
            if(fan){const P m=fan->f.b,y=fan->f.out(P{0,1,0});w.mid=m;w.axis=y;w.open=fan->R*.90;const double o=fan->R+.05,e=fan->H+.03;for(double s:{-1.,1.})face(y*s,(y*s).dot(m)+e);for(int i=0;i<12;++i){const P d=fan->f.out(P{std::cos(i*M_PI/6),0,std::sin(i*M_PI/6)});face(d,d.dot(m)+o);}part.push_back(w);continue;}
            for(double e:{-1.,1.}){face({e,0,0});face({0,e,0});face({0,0,e});}for(int i=0;i<8;++i)face({i&1?1.:-1.,i&2?1.:-1.,i&4?1.:-1.});part.push_back(w);}}
    bool meet(P o,P d,double from,double far,double& t,int& shell,int& plate,P& at)const{
        const double mid=-o.dot(d);const P c=o+d*mid;const float p[3]={float(c.x),float(c.y),float(c.z)},v[3]={float(d.x),float(d.y),float(d.z)};      // from the middle of the ray, so that single precision is enough at any distance
        float end=float(std::min(far-mid,1e6));shell=-1;const float start=float(std::max(from-mid,-1e6));for(size_t i=0;i<part.size();++i){float a=start,b=end;int w;const Part& q=part[i];if(!q.s.hit(p,v,a,b,w))continue;
            if(q.open>0){const auto rim=[&](float s){const P x=c+d*double(s)-q.mid;return (x-q.axis*x.dot(q.axis)).size();};if(rim(a)<q.open){if(rim(b)<q.open)continue;a=b;if(!(a>start))continue;}}      // through the open fan, or onto the inside of its ring
            if(a<end){end=a;shell=int(i);plate=w;}}
        if(shell<0)return false;t=end+mid;at=c+d*double(end);return t>from&&t<far;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{double t;int i,w;P p;if(!meet(o,d,from,far,t,i,w,p))return false;const Part& q=part[size_t(i)];FormHit g;g.t=t;g.flat=P{q.s.x[w],q.s.y[w],q.s.z[w]};g.normal=q.s.bent(p,w,std::max(.12,.7*t*pixel));g.colour=q.face[w].colour;g.rough=q.face[w].rough;g.metal=q.face[w].metal;h=g;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{double t;int i,w;P p;return meet(o,d,from,far,t,i,w,p);}
};
// One body by use: whole up to 22 cm a pixel (200 m in a plain full HD view), wrapped beyond. Shadow rays that start on it ask the whole one, all others the wrapped.
struct CarKind {unsigned file;double share;std::shared_ptr<const Rough> rough;std::vector<Beam> lamp;P lo,hi;};
struct CarPlan {struct One {int lane;double s,side,up,pace;unsigned seed;};std::vector<Lane> lane;std::vector<One> car;std::vector<CarKind> kind;std::vector<int> test;
    const CarKind* of(unsigned seed)const{const double x=((seed*2654435761u)>>8)/16777216.;for(const CarKind& k:kind)if(x<k.share)return &k;return &kind.back();}
    static CarPlan load(){CarPlan q;const char* n=std::getenv("PERI_CIV_CARS");const std::string name=std::string(n?n:"")+"/cars.tab";std::ifstream in(name);const auto bad=[&](const char* w){std::fprintf(stderr,"PERI_CIV: %s in '%s'\n",w,name.c_str());std::exit(9);};if(!in)bad("no cars");
        std::string row,word;while(std::getline(in,row)){std::istringstream s(row);if(!(s>>word))continue;
            if(word=="lane"){Lane l;int k=0;s>>k>>l.length>>l.speed;for(int i=0;i<k&&std::getline(in,row);++i){std::istringstream p(row);P x;p>>x.x>>x.y>>x.z;if(!p)break;l.at.push_back(x);}if(int(l.at.size())!=k||k<4)bad("broken lane");q.lane.push_back(std::move(l));}
            else if(word=="car"){One c;s>>c.lane>>c.s>>c.side>>c.up>>c.pace>>c.seed;if(!s||c.lane<0||size_t(c.lane)>=q.lane.size())bad("bad car");q.car.push_back(c);}}
const char* own=std::getenv("PERI_CIV_CRAFTS");std::ifstream list(std::string(own?own:"")+"/bodies.tab");if(!list)bad("no bodies.tab beside the craft");double sum=0;
        while(std::getline(list,row)){std::istringstream s(row);CarKind k;std::string use;if(!(s>>k.file>>use>>k.share))continue;sum+=k.share;q.kind.push_back(std::move(k));}if(q.kind.empty())bad("no bodies");
        {std::atomic<size_t> next{0};std::vector<std::thread> crew;for(int i=0;i<4;++i)crew.emplace_back([&]{for(size_t i;(i=next.fetch_add(1))<q.kind.size();){CarKind& k=q.kind[i];const auto whole=craft::stand("vault",k.file);k.rough=std::make_shared<Rough>(*whole,static_cast<const craft::Standing&>(*whole).c.discs);k.lamp=beams(static_cast<const craft::Standing&>(*whole).c);for(Beam& l:k.lamp)if(l.candela>2600)l.candela=2600;k.lo=whole->lo;k.hi=whole->hi;
            {FormHit h;if(whole->trace({0,whole->lo.y-1,.25},{0,1,0},0,9,0,h)&&h.t>1)k.lamp.push_back({{0,whole->lo.y-1+h.t-.06,.25},{0,-1,0},{1,.86,.66},650,.10,.85,.01,.07,5});}
            for(Beam& l:k.lamp)if(l.flash==1){FormHit h;if(whole->trace({l.at.x,whole->lo.y-1,l.at.z},{0,1,0},0,9,0,h)&&h.t>1)l.at.y=whole->lo.y-1+h.t-.05;}      // the warning lamp sits on the hull, not among the skids
            if((k.hi-k.lo).size()>9)for(int s:{-1,1})for(int e:{-1,1}){FormHit h;const P o{s*.55,whole->lo.y-1,e*.62*k.hi.z};if(whole->trace(o,{0,1,0},0,9,0,h)&&h.t>1.05)k.lamp.push_back({{o.x,whole->lo.y-1+h.t-.04,o.z},P{s*.45,-1,0}.unit(),s>0?P{.12,1,.38}:P{1,.10,.06},45,-.10,.60,.0,.045,0});}      // red and green under the edge of larger ones, to be read from a street
                  // 5: landing lamp in the belly, on only near a deck
            {const auto& own=static_cast<const craft::Standing&>(*whole);if(own.tubes.size()>=3){double high=0,all=0,z0=1e9,z1=-1e9;for(const auto& u:own.tubes){high+=(u.a.y+u.b.y)*.5/own.tubes.size();all+=craft::Standing::candela(u)*own.gain;z0=std::min({z0,u.a.z,u.b.z});z1=std::max({z1,u.a.z,u.b.z});}
                for(int s:{-1,1}){FormHit h;const double y=high-.9,far=9;const P o{s*far,y,(z0+z1)*.5};double wide=1.4;if(whole->trace(o,P{double(-s),0,0},0,far,0,h))wide=std::clamp(far-h.t,.5,2.2);k.lamp.push_back({{s*(wide+.08),y,(z0+z1)*.5},P{double(s),-.45,0}.unit(),{1,.80,.55},all*.30,-.10,.70,.0,.6,6});}}}      // 6: what the lit cabin sends out through the windows of one side; no lamp of its own to be seen
}});for(auto& c:crew)c.join();}
        double up=0;for(CarKind& k:q.kind){up+=k.share/sum;k.share=up;}
        if(const char* t=std::getenv("PERI_CIV_CARTEST")){std::istringstream s(t);int v;while(s>>v){q.test.push_back(v);if(s.peek()==':')s.ignore();}}return q;}};
inline const CarPlan& cars(){static const CarPlan q=CarPlan::load();return q;}
struct Cars final:Form,glow::Bright {
    struct One {const CarKind* body;const Form* whole;P at,x,y,z,lo,hi;unsigned seed;double size,slow=0;P into(P q)const{return {q.dot(x),q.dot(y),q.dot(z)};}P back(P q)const{return x*q.x+y*q.y+z*q.z;}};
    struct Node {P lo,hi;int a,b;};using Wide=Traffic::Wide;
    std::vector<One> all;std::vector<Node> node;std::vector<Wide> eight;double time;bool shade=true;std::map<unsigned,std::shared_ptr<const Form>> whole;
    static constexpr double cell=16,most=64;int gx=0,gy=0,gz=0;P corner{0,0,0};Lent room;
    int split(int a,int e){const int me=int(node.size());node.push_back({});Node n;n.lo=all[a].lo;n.hi=all[a].hi;n.a=a;n.b=a-e;for(int i=a;i<e;++i){const One& q=all[i];n.lo={std::min(n.lo.x,q.lo.x),std::min(n.lo.y,q.lo.y),std::min(n.lo.z,q.lo.z)};n.hi={std::max(n.hi.x,q.hi.x),std::max(n.hi.y,q.hi.y),std::max(n.hi.z,q.hi.z)};}
        if(e-a>1){const P w=n.hi-n.lo;const int m=(a+e)/2,k=w.x>w.z?(w.x>w.y?0:1):(w.z>w.y?2:1);const auto key=[k](const One& q){return k==0?q.lo.x+q.hi.x:k==1?q.lo.y+q.hi.y:q.lo.z+q.hi.z;};std::nth_element(all.begin()+a,all.begin()+m,all.begin()+e,[&](const One& p,const One& q){return key(p)<key(q);});n.a=split(a,m);n.b=split(m,e);}
        node[me]=n;return me;}
    int widen(int from){const int me=int(eight.size());eight.push_back({});std::vector<int> kids{from};
        for(;;){int best=-1;double big=-1;for(size_t i=0;i<kids.size();++i){const Node& c=node[size_t(kids[i])];if(c.b<0)continue;const double v=(c.hi-c.lo).size();if(v>big){big=v;best=int(i);}}if(best<0||kids.size()>=8)break;const Node c=node[size_t(kids[size_t(best)])];kids[size_t(best)]=c.a;kids.push_back(c.b);}
        Wide w;for(int l=0;l<8;++l){for(int c=0;c<3;++c){w.lo[c][l]=1e30f;w.hi[c][l]=-1e30f;w.mid[c][l]=0;}w.half[l]=0;w.to[l]=0;}w.n=int(kids.size());
        for(int l=0;l<w.n;++l){const Node c=node[size_t(kids[size_t(l)])];const double a[3]={c.lo.x,c.lo.y,c.lo.z},b[3]={c.hi.x,c.hi.y,c.hi.z};for(int k=0;k<3;++k){w.lo[k][l]=float(a[k]-.05);w.hi[k][l]=float(b[k]+.05);w.mid[k][l]=float((a[k]+b[k])*.5);}w.half[l]=float((c.hi-c.lo).size()*.5+.1);w.to[l]=c.b<0?-1-c.a:widen(kids[size_t(l)]);}
        eight[size_t(me)]=w;return me;}
    // Whole metres to the nearest car, up to 64, in cells of 16 m over the box of all cars: short lamp rays and everything on the ground leave at once.
    void rooms(){const P a=node[0].lo-P{most,most,most},b=node[0].hi+P{most,most,most};corner=a;gx=int((b.x-a.x)/cell)+1;gy=int((b.y-a.y)/cell)+1;gz=int((b.z-a.z)/cell)+1;if(double(gx)*gy*gz>6e7){gx=gy=gz=0;return;}room.assign(size_t(gx)*size_t(gy)*size_t(gz),static_cast<unsigned char>(most));
        const auto off=[](double lo,double hi,double c){return std::max({0.,lo-(c+cell),c-hi});};
        for(const One& q:all){const auto span=[](double lo,double hi,double from,int n){return std::pair<int,int>{std::clamp(int(std::floor((lo-most-from)/cell)),0,n),std::clamp(int(std::floor((hi+most-from)/cell))+1,0,n)};};const auto [x0,x1]=span(q.lo.x,q.hi.x,corner.x,gx);const auto [y0,y1]=span(q.lo.y,q.hi.y,corner.y,gy);const auto [z0,z1]=span(q.lo.z,q.hi.z,corner.z,gz);
            for(int k=z0;k<z1;++k){const double ez=off(q.lo.z,q.hi.z,corner.z+k*cell);for(int j=y0;j<y1;++j){const double ey=off(q.lo.y,q.hi.y,corner.y+j*cell);unsigned char* w=&room[(size_t(k)*size_t(gy)+size_t(j))*size_t(gx)];for(int i=x0;i<x1;++i){const double ex=off(q.lo.x,q.hi.x,corner.x+i*cell);w[i]=static_cast<unsigned char>(std::min(double(w[i]),std::sqrt(ex*ex+ey*ey+ez*ez)));}}}}}
    double clear(P o)const override{if(all.empty())return 1e9;const double x=(o.x-corner.x)*(1/cell),y=(o.y-corner.y)*(1/cell),z=(o.z-corner.z)*(1/cell);
        if(!(x>=0&&y>=0&&z>=0&&x<gx&&y<gy&&z<gz)){const auto off=[](double lo,double hi,double c){return std::max({0.,lo-c,c-hi});};const double a=off(lo.x,hi.x,o.x),b=off(lo.y,hi.y,o.y),c=off(lo.z,hi.z,o.z);return std::sqrt(a*a+b*b+c*c)*.999;}
        return room[(size_t(z)*size_t(gy)+size_t(y))*size_t(gx)+size_t(x)]-.1;}
    explicit Cars(double t):time(t){const CarPlan& f=cars();size_t n=f.car.size();if(!f.test.empty()){const int v=f.test[size_t(std::lround((t-std::floor(t))*64))%f.test.size()];shade=v>=0;n=std::min(n,size_t(std::abs(v)));}
        all.reserve(n);for(size_t i=0;i<n;++i){const CarPlan::One& c=f.car[i];const Lane& l=f.lane[size_t(c.lane)];P way,bend;const P p=l.point(c.s+l.speed*c.pace*t,way,bend);const double swift=way.size()*l.speed*c.pace;way=way.unit();const P side=P{way.z,0,-way.x}.unit();
            One q;q.seed=c.seed;{const double e=1-std::clamp((swift-1.5)/5,0.,1.);q.slow=e*e*(3-2*e);}q.body=f.of(c.seed);{auto& w=whole[q.body->file];if(!w)w=crewed(q.body->file,q.body->file%8,t);q.whole=w.get();}const double sway=t*.41+c.seed%991;const double air=std::clamp((swift-.8)/5,0.,1.);q.at=p+side*(c.side+.3*air*std::sin(sway*.6))+P{0,c.up+.15*air*std::sin(sway),0};      // it breathes in the air, never still
            // It banks only in turns: from how far the heading swings over some four seconds; less than .5 m/s2 is flown level.
            const double v=l.speed*c.pace,reach=2.2*v;P w1,w2,none;l.point(c.s+v*t+reach,w1,none);l.point(c.s+v*t-reach,w2,none);P push=P{w1.x-w2.x,0,w1.z-w2.z}*(v/4.4);const P flat=P{way.x,0,way.z}.unit();      // where its lane slows down before a deck it leans back, and forward when it leaves
            {const double g=push.size(),k=std::max(0.,g-.5);push=push*(g>1e-9?k/g/std::sqrt(1+k*k/11.6):0);}const P up=(P{0,9.81,0}+push).unit();q.z=(flat-up*flat.dot(up)).unit();q.y=up;q.x=q.y.cross(q.z);
            const CarKind& g=*q.body;q.size=(g.hi-g.lo).size()*.5;for(int k=0;k<8;++k){const P c8=q.at+q.back({k&1?g.hi.x:g.lo.x,k&2?g.hi.y:g.lo.y,k&4?g.hi.z:g.lo.z});if(!k)q.lo=q.hi=c8;q.lo={std::min(q.lo.x,c8.x),std::min(q.lo.y,c8.y),std::min(q.lo.z,c8.z)};q.hi={std::max(q.hi.x,c8.x),std::max(q.hi.y,c8.y),std::max(q.hi.z,c8.z)};}
            all.push_back(q);}
        if(all.empty()){lo=hi={0,0,0};}else{split(0,int(all.size()));widen(0);lo=node[0].lo-P{5,5,5};hi=node[0].hi+P{5,5,5};rooms();}
        if((hi-lo).size()<1600){const P m=(lo+hi)*.5;lo=m-P{1000,1000,1000};hi=m+P{1000,1000,1000};}      // always beside the city's tree, never in it
        if(!f.test.empty())std::fprintf(stderr,"CARS %zu%s\n",all.size(),shade?"":" without shade");}
    template<class Use> bool walk(P o,P d,double from,const double& far,double wide,Use use)const{if(all.empty())return false;
        const auto inv=[](double e){return _mm256_set1_ps(float(1/(std::abs(e)<1e-12?1e-12:e)));};const __m256 id[3]={inv(d.x),inv(d.y),inv(d.z)},from8=_mm256_set1_ps(float(from)),wide8=_mm256_set1_ps(float(wide)*1.001f),at[3]={_mm256_set1_ps(float(o.x)),_mm256_set1_ps(float(o.y)),_mm256_set1_ps(float(o.z))};
        struct Wait {int i;float a;} st[160];int n=0;st[n++]={0,0};
        while(n){const Wait w=st[--n];if(w.a>far)continue;if(w.i<0){if(use(all[size_t(-1-w.i)]))return true;continue;}const Wide& c=eight[size_t(w.i)];__m256 pad=_mm256_setzero_ps();
            if(wide>0){__m256 r=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(c.mid[k]),at[k]);r=_mm256_add_ps(r,_mm256_mul_ps(e,e));}pad=_mm256_mul_ps(wide8,_mm256_add_ps(_mm256_sqrt_ps(r),_mm256_load_ps(c.half)));}
            __m256 a=from8,b=_mm256_set1_ps(float(std::min(far*1.000001,1e30)));for(int k=0;k<3;++k){const __m256 p=_mm256_mul_ps(_mm256_sub_ps(_mm256_sub_ps(_mm256_load_ps(c.lo[k]),pad),at[k]),id[k]),q=_mm256_mul_ps(_mm256_sub_ps(_mm256_add_ps(_mm256_load_ps(c.hi[k]),pad),at[k]),id[k]);a=_mm256_max_ps(a,_mm256_min_ps(p,q));b=_mm256_min_ps(b,_mm256_max_ps(p,q));}
            unsigned hit=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)))&((1u<<c.n)-1);if(!hit)continue;alignas(32) float near[8];_mm256_store_ps(near,a);const int base=n;
            for(;hit;hit&=hit-1){const int l=__builtin_ctz(hit);if(n>=159)break;Wait q{c.to[l],near[l]};int i=n++;for(;i>base&&st[i-1].a<q.a;--i)st[i]=st[i-1];st[i]=q;}}
        return false;}
    // Lamps come on with the dusk, each car at its own moment and softly.
    // PERI_CIV_CARLAMPS=0: no lamps to be seen on the vehicles. PERI_CIV_CARLIGHT=0: they light nothing around them.
    static bool shown(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CARLAMPS");return !e||*e!='0';}();return on;}
    static bool throws(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CARLIGHT");return !e||*e!='0';}();return on;}
    double strength(const One& q,const Beam& l,double away)const{if(l.flash==5)return (.22+.78*q.slow)*burns(q.seed);      // in flight turned down, near a deck full
        double k=burns(q.seed);if(k<1&&(l.flash==1||(l.candela>400&&l.tint.z>.5)))k+=(1-k)*(l.flash==1?.10:.045)*std::clamp((900-away)/600,0.,1.);if(!(k>0))return 0;if(l.flash==1){const double period=1.1+.4*(q.seed%7)/7.,x=std::fmod(time+q.seed%1000*.013,period)/.12;k*=x<1?std::sin(M_PI*x):0;}return k;}
    // Light on decks, walls and people: only from vehicles that are slow, which they are only at a deck. No eye in it: every player gets the same list.
    bool wanders()const override{return true;}
    std::vector<civ::glow::Spot> spots()const override{std::vector<civ::glow::Spot> s;if(!throws())return s;int n=0;for(const One& q:all){if(q.slow<.004)continue;if(++n>40)break;const double k=q.slow*burns(q.seed);if(!(k>.002))continue;
            for(const Beam& b:q.body->lamp)if(b.flash>=5){civ::glow::Spot l;l.at=q.at+q.back(b.at);l.aim=q.back(b.aim);l.power=b.tint*(b.candela*k/250);l.size=b.flash==6?.7:.12;l.edge=b.edge;l.full=b.full;l.reach=std::sqrt(b.candela/1.5);s.push_back(l);}}return s;}
    static double burns(unsigned seed){const double x=std::clamp((.05+.10*(seed%64)/64.-craft::sunHigh.load(std::memory_order_relaxed))/.02+(seed?0:6),0.,1.);return x*x*(3-2*x);}
    void glints(P eye,std::vector<FormGlint>& to)const override{if(shown())return;for(const One& q:all){const double on=burns(q.seed);const P a=q.into(eye-q.at);const double away=a.size();for(const Beam& l:q.body->lamp){if(l.flash>2)continue;double k=on;if(k<1&&(l.flash==1||l.candela>400&&l.tint.z>.5)){const double z=std::clamp((900-away)/600,0.,1.);k+=(1-k)*(l.flash==1?.10:.045)*z;}if(!(k>0))continue;if(l.flash==1){const double period=1.1+.4*(q.seed%7)/7.,x=std::fmod(time+q.seed%1000*.013,period)/.12;k*=x<1?std::sin(M_PI*x):0;}if(l.flash==2){const double z=std::clamp((away-200)/200,0.,1.);k*=z*z*(3-2*z);}      // the lit cabin as one point only where its windows are too small to see
            const P e=l.at-a;const double c=k*Traffic::beam(l,e.unit()*-1.)/80;if(c>1e-3)to.push_back({q.at+q.back(l.at),l.tint*c,l.r});}}}
    // Daylight in a glazed cabin: what sky, sunlit ground and the light walls send in from four sides, asked through the real panes. The city only looks for it further off.
    static P inside(const One& q,P o,P d,const FormHit& h,double pixel){const double day=std::clamp(craft::sunHigh.load(std::memory_order_relaxed)*1.6,0.,1.);if(!(day>0))return {0,0,0};const P x=o+d*h.t,n=q.into(h.normal);double sum=0,all=0;const double fine=1-std::clamp((h.t*pixel-.008)/.010,0.,1.);
        for(int i=0;i<4;++i){const P to=P{i<2?(i?1.:-1.):0.,.32,i<2?0.:i>2?1.:-1.}.unit();const double w=.35+std::max(0.,n.dot(to));double in=.62;if(fine>0){const double real=q.whole->blocks(x+n*.012,to,1e-3,9,pixel)?.22:1;in+=(real-in)*fine;}sum+=w*in;all+=w;}
        const double k=Light*day*sum/all*(1-.8*h.metal);return {h.colour.x*k*.94,h.colour.y*k*.97,h.colour.z*k};}
    static constexpr double Light=.42,Fade=.165;
    static bool small(double size,double away,double pixel){return size*2<away*pixel*2.5;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{bool any=false;walk(o,d,from,far,0,[&](const One& q){const P a=q.into(o-q.at);if(small(q.size,a.size(),pixel))return false;FormHit g;
            if((a.size()*pixel<.22?*q.whole:static_cast<const Form&>(*q.body->rough)).trace(a,q.into(d),from,far,pixel,g)&&g.t<far){far=g.t;g.flat=q.back(g.flat);g.normal=q.back(g.normal);g.paneN=q.back(g.paneN);if(g.pane&&a.size()*pixel<.22)g.glow=g.glow+inside(q,a,q.into(d),g,pixel);h=g;any=true;
                // Sunlit ground lights the undersides, as for all craft.
                const double k=1.5*Traffic::valley*std::clamp(craft::sunHigh.load(std::memory_order_relaxed),0.,1.)*(.5-.5*h.flat.y)*(1-.7*h.metal);h.glow=h.glow+P{h.colour.x*k,h.colour.y*k*.94,h.colour.z*k*.80};}return false;});return any;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{return shade&&walk(o,d,from,far,0,[&](const One& q){const P a=q.into(o-q.at);const CarKind& k=*q.body;const bool on=a.x>k.lo.x-1&&a.y>k.lo.y-1&&a.z>k.lo.z-1&&a.x<k.hi.x+1&&a.y<k.hi.y+1&&a.z<k.hi.z+1;return (on?*q.whole:static_cast<const Form&>(*k.rough)).blocks(a,q.into(d),from,far,pixel);});}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most_)const override{int n=0;const double spread=1.1*pixel;
        const auto give=[&](const FormVeil& l){int i=n<most_?n++:l.t<out[most_-1].t?most_-1:-1;if(i<0)return;for(;i>0&&out[i-1].t>l.t;--i)out[i]=out[i-1];out[i]=l;};
        walk(o,d,from,far,1.5*spread*1.05,[&](const One& q){const P a=q.into(o-q.at),b=q.into(d);const double away=a.size();const CarKind& c=*q.body;if(away*pixel<.22){const double left=1-std::clamp((away*pixel-.13)/.09,0.,1.);FormVeil one[8];const int m=q.whole->veils(a,b,from,far,pixel,one,8);for(int i=0;i<m;++i){one[i].share*=left;one[i].flat=q.back(one[i].flat);give(one[i]);}}
            // Near the change of shape the far one fades in as a layer over the near one, and has covered it when the near one leaves: nothing jumps.
            if(const double fine=away*pixel;fine>Fade&&fine<.22){FormHit g;if(c.rough->trace(a,b,from,far,pixel,g)){const double s=(fine-Fade)/(.22-Fade),k=1.5*Traffic::valley*std::clamp(craft::sunHigh.load(std::memory_order_relaxed),0.,1.);
                FormVeil v;v.t=std::max(from+1e-3,g.t-.6);v.share=s*s*(3-2*s);v.flat=q.back(g.normal);v.colour=g.colour;v.rough=g.rough;v.metal=g.metal;const double u=k*(.5-.5*q.back(g.flat).y)*(1-.7*g.metal);v.glow={g.colour.x*u,g.colour.y*u*.94,g.colour.z*u*.80};give(v);}}
            if(small(q.size,away,pixel)){const P to=(c.lo+c.hi)*.5-a;const double t=to.dot(b);if(t>from&&t<far){const double R=1.5*std::max(q.size*.6,t*spread),e=(to-b*t).size();if(e<R){      // its true outline, seen from here, spread evenly in sum
                const double area=std::abs(b.x)*c.rough->seen[0]+std::abs(b.y)*c.rough->seen[1]+std::abs(b.z)*c.rough->seen[2],k=1-e*e/(R*R);FormVeil v;v.t=t;v.share=std::min(.97,3*area/(M_PI*R*R))*k*k;v.flat=(d*-1+P{0,.6,0}).unit();v.colour=c.rough->mean;v.rough=.5;const double u=Traffic::valley*.6*std::clamp(craft::sunHigh.load(std::memory_order_relaxed),0.,1.);v.glow={v.colour.x*u,v.colour.y*u*.94,v.colour.z*u*.80};give(v);}}}
            if(shown()&&away<6000)for(const Beam& l:c.lamp){if(l.flash==6)continue;const P to=l.at-a;const double t=to.dot(b);if(t<=from||t>=far)continue;const double R=std::max(l.r*1.2,t*spread),e=(to-b*t).size();if(e>=R)continue;
                const double z=std::clamp((t*pixel-.25)/.25,0.,1.),I=Traffic::beam(l,b*-1.)*strength(q,l,away)*(l.flash==2?z*z*(3-2*z):1);if(!(I>0))continue;const double k0=1-e*e/(R*R),k=k0*k0,top=I/(80*M_PI*R*R/3);if(top*k<2e-4)continue;
                FormVeil v;v.t=t;v.share=std::min(.9,top)*k;{const double c1=top/std::min(.9,top);const P air{std::exp(-t*hazeR),std::exp(-t*hazeG),std::exp(-t*hazeB)};v.glow={l.tint.x*c1*air.x,l.tint.y*c1*air.y,l.tint.z*c1*air.z};}v.flat=d*-1.;v.colour={0,0,0};v.rough=1;v.metal=0;give(v);}
            return false;});return n;}
};
inline std::shared_ptr<const Form> flock(unsigned,double time){return std::make_shared<Cars>(time);}
}}
