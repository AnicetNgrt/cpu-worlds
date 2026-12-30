#pragma once
// SNOW THAT LIES, as one surface: on round roofs, in drifts beside what stands in the wind, round the feet of posts. Every piece is a small map of depths over its own ground,
// so its rim runs out thin and ragged. Until 22 Dec 2026, 23:00 it was flat round bodies: wherever one ended there was a clear white disc.
// The maker of the town lays the pieces down, the form `snow` draws them; both know each other by the place's ground file and seed, as crag and ropes do.
#include "crust.hpp"
#include <atomic>
namespace civ::rock {
inline bool snowQuick(){static const bool on=[]{const char* q=std::getenv("PERI_ROCK_SNOWQUICK");return !q||std::atoi(q)!=0;}();return on;}      // 0: the slower search of before 23 Dec 2026, 03:40
// The angle to a hundred thousandth, without the library: two roofs' snow asks for it at every step of a ray.
inline double quickAngle(double y,double x){const double a=std::abs(x),b=std::abs(y),big=std::max(a,b);if(big<1e-300)return 0;const double q=std::min(a,b)/big,s=q*q;double r=q*(.99997726+s*(-.33262347+s*(.19354346+s*(-.11643287+s*(.05265332-s*.01172120)))));if(b>a)r=M_PI/2-r;if(x<0)r=M_PI-r;return y<0?-r:r;}
struct SnowCover {
    struct Hit {double t=0;P at,normal;double deep=0,dirt=0;bool field=false;};      // field: deep counts from the ice between the snow, FLOOR above the measured ground
    static constexpr double FLOOR=.05;P wind{1,0,0};
    // One piece. Own axes u,v,w about c. round: over a roof's ellipse, i along the ridge, j the angle from the lee eaves over the ridge; else over the ground, i and j along u and w, heights in base.
    struct Piece {
        bool round=false,field=false,shade=false;P c,u,v,w;double Z=1,R=1,x0=0,z0=0,step=.1,turn0=0,turn=.05;int nx=0,nz=0;std::vector<float> deep,base;std::vector<uint8_t> dirt;P lo,hi;double outer=0;      // lo,hi: box in its own axes
        P in(P p)const{return {p.dot(u),p.dot(v),p.dot(w)};}
        double map(const std::vector<float>& m,double a,double b)const{a=std::clamp(a,0.,nx-1.001);b=std::clamp(b,0.,nz-1.001);const int i=int(a),j=int(b);const double s=a-i,t=b-j;const size_t q=size_t(j)*nx+i;return (m[q]*(1-s)+m[q+1]*s)*(1-t)+(m[q+nx]*(1-s)+m[q+nx+1]*s)*t;}
        // Smooth over three points each way: straight between points, every slanting rim of the snow became a saw.
        double soft(double a,double b)const{a=std::clamp(a,1.,nx-2.001);b=std::clamp(b,1.,nz-2.001);const int i=int(a+.5),j=int(b+.5);const double s=a-i,t=b-j,u_[3]={.5*(.5-s)*(.5-s),.75-s*s,.5*(.5+s)*(.5+s)},v_[3]={.5*(.5-t)*(.5-t),.75-t*t,.5*(.5+t)*(.5+t)};double r=0;for(int k=0;k<3;++k){const float* q=&deep[size_t(j+k-1)*nx+i-1];r+=v_[k]*(q[0]*u_[0]+q[1]*u_[1]+q[2]*u_[2]);}return r;}
        double depth(P p)const{if(field)return soft((p.x-x0)/step,(p.z-z0)/step)-FLOOR;if(round)return map(deep,(p.x-x0)/step,(std::atan2(p.z/Z,p.y/R)-turn0)/turn);return map(deep,(p.x-x0)/step,(p.z-z0)/step);}
        // Height above the snow, about in metres; negative inside.
        double over(P p)const{
            if(!round){const double a=(p.x-x0)/step,b=(p.z-z0)/step;return p.y-map(base,a,b)-(field?soft(a,b):map(deep,a,b));}
            if(snowQuick()){const double a=p.z/Z,b=p.y/R,c=a/Z,e=b/R,r=std::sqrt(a*a+b*b),g=std::sqrt(c*c+e*e);return r<1e-6?-1:(r-1)*r/std::max(1e-6,g)-map(deep,(p.x-x0)/step,(quickAngle(a,b)-turn0)/turn);}
            const double r=std::hypot(p.z/Z,p.y/R),g=std::hypot(p.z/(Z*Z),p.y/(R*R));return r<1e-6?-1:(r-1)*r/std::max(1e-6,g)-depth(p);}
        bool trace(P o,P d,double from,double far,double pixel,Hit* h)const{
            double t0=from,t1=far;const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z},l[3]={lo.x,lo.y,lo.z},k[3]={hi.x,hi.y,hi.z};
            for(int i=0;i<3;++i){if(std::abs(b[i])<1e-12){if(a[i]<l[i]||a[i]>k[i])return false;continue;}double e=(l[i]-a[i])/b[i],f=(k[i]-a[i])/b[i];if(e>f)std::swap(e,f);t0=std::max(t0,e);t1=std::min(t1,f);if(t0>t1)return false;}
            if(round&&snowQuick()){const double az=o.z/Z,ay=o.y/R,bz=d.z/Z,by=d.y/R,A=bz*bz+by*by,B=az*bz+ay*by,C=az*az+ay*ay-outer*outer;if(A<1e-12){if(C>0)return false;}else{const double q=B*B-A*C;if(q<=0)return false;const double e=std::sqrt(q);t0=std::max(t0,(-B-e)/A);t1=std::min(t1,(-B+e)/A);if(t0>t1)return false;}}      // the thickest snow lies inside this ellipse
            double t=t0,was=t0,f=over(o+d*t),fw=f;if(f<=0){if(t0>from+1e-9){if(!h)return true;}else{t+=.02;f=over(o+d*t);if(f<=0)return false;}}      // begins on the snow itself: a ray that leaves it
            for(int n=0;n<96&&f>0;++n){was=t;fw=f;t+=std::max(f*.62,.004+.5*pixel*t);if(t>t1)return false;f=over(o+d*t);}
            if(f>0)return false;if(!h)return true;
            if(snowQuick()){double a=fw,b=f;for(int n=0;n<5;++n){const double m=was+(t-was)*std::clamp(a/std::max(1e-12,a-b),.08,.92),y=over(o+d*m);if(y>0){was=m;a=y;}else{t=m;b=y;}if(std::abs(y)<2e-4)break;}}
            else for(int n=0;n<12;++n){const double m=.5*(was+t);(over(o+d*m)>0?was:t)=m;}
            const P p=o+d*t;const double e=std::max(.035,.8*pixel*t);h->t=t;h->at=p;h->deep=depth(p);h->field=field;if(!dirt.empty()){const double a=std::clamp((p.x-x0)/step,0.,nx-1.001),b=std::clamp((p.z-z0)/step,0.,nz-1.001);const int i=int(a),j=int(b);const double s=a-i,t_=b-j;const uint8_t* q=&dirt[size_t(j)*nx+i];h->dirt=((q[0]*(1-s)+q[1]*s)*(1-t_)+(q[nx]*(1-s)+q[nx+1]*s)*t_)/255;}h->normal=P{over(p+P{e,0,0})-over(p-P{e,0,0}),over(p+P{0,e,0})-over(p-P{0,e,0}),over(p+P{0,0,e})-over(p-P{0,0,e})}.unit();return true;
        }
    };
    std::vector<Piece> piece;
    struct Node {P lo,hi;int a=0,b=0,left=-1,right=-1;};struct Tree {std::vector<Node> node;std::vector<int> order;};std::once_flag once;
    // Two trees: all that can be seen, and the few high drifts that throw a shadow. Snow on a roof lies on what already shuts out the light; with everything in one tree a lamp's ray cost four times a town without snow (22 Dec 2026).
    Tree seen,shades;double fx=0,fz=0,fs=0;int fI=0,fJ=0;std::vector<int> tile;
    void add(Piece p){piece.push_back(std::move(p));}
    // ---- Laying it down
    // A round roof: c the middle of its ellipse, u along the ridge, v up, w to windward. heat: x of the stove pipes. The wind comes over +w: there it is torn and thin, at the ridge thin, on the lee side deep, over the eaves a lip.
    void roof(P c,P u,P v,P w,double x0,double x1,double Z,double R,const std::vector<double>& heat,double heatZ,double deep,unsigned seed){
        Piece q;q.round=true;q.c={c.dot(u),c.dot(v),c.dot(w)};q.u=u;q.v=v;q.w=w;q.Z=Z;q.R=R;q.x0=x0;q.step=.07;q.nx=int((x1-x0)/q.step)+2;q.step=(x1-x0)/(q.nx-1);q.turn0=-1.78;q.nz=72;q.turn=(1.35-q.turn0)/(q.nz-1);q.deep.assign(size_t(q.nx)*q.nz,-.06f);double most=0;
        for(int j=0;j<q.nz;++j){const double th=q.turn0+j*q.turn,z=Z*std::sin(th),y=R*std::cos(th);const auto s=[](double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);};
            for(int i=0;i<q.nx;++i){const double x=x0+i*q.step,n1=noise3(x/1.7,1.5,th*Z/1.3,seed),n2=noise3(x/.55,3.5,th*Z/.45,seed),n3=noise3(x/3.4,5.5,th*Z/2.8,seed),edge=noise3(x/.8,7.5,.5,seed),slip=noise3(x/1.5,9.5,.5,seed);
                double t=deep*(.16+1.05*s(-.05,-.85,th)+.14*(1-s(0,.35,std::abs(th)))+.42*s(-.1,.2,th)*(1-s(.70,1.12+.12*edge,th)))*(.45+.75*n1+.35*n2);t-=deep*s(-.1,.55,th)*(.02+.42*n3);                      // lee, ridge, windward
                double warm=0;for(double h:heat){const double a=x-h,b=z-heatZ;warm=std::max(warm,std::exp(-(a*a+(b<0?.35:1.)*b*b)/.30));}t-=deep*1.7*warm;                      // the pipe melts a hole, and a run below it
                const double gone=-1.02-.42*std::clamp(2.6*slip-.55,0.,1.);t-=2.2*deep*s(gone,gone-.30-.10*edge,th);                                                     // where it has slid off it ends higher up
                const double end=std::min(x-x0,x1-x);t-=1.6*deep*(1-std::sqrt(std::clamp((end+.03*n2)/.16,0.,1.)));t-=.02;
                q.deep[size_t(j)*q.nx+i]=float(std::max(-.06,t));most=std::max(most,t);(void)y;}}
        const double m=most+.02;q.outer=1+m/std::min(Z,R);q.lo={x0,-R*.25,-Z-m};q.hi={x1,R+m,Z+.02};add(std::move(q));
    }
    // A drift on the ground about at: hx along the wind, hz across it, high at its crest; steep and near the thing it lies against upwind, a tail downwind. ground: height at x,z.
    void drift(P at,P wind,double hx,double hz,double high,unsigned seed,const std::function<double(double,double)>& ground,bool tail=false){      // tail: what the wind lays down behind a block: hollow close to it, then a ridge with a sharp crest that thins out downwind
        Piece q;const P v{0,1,0},w=wind.cross(v);q.c={at.dot(wind),0,at.dot(w)};q.u=wind;q.v=v;q.w=w;q.step=std::clamp(std::min(hx,hz)/9,.045,.16);q.nx=int(2*hx/q.step)+2;q.nz=int(2*hz/q.step)+2;q.x0=-.5*(q.nx-1)*q.step;q.z0=-.5*(q.nz-1)*q.step;q.deep.resize(size_t(q.nx)*q.nz);q.base=q.deep;
        q.shade=false;double low=1e9,top=-1e9;const double size=std::min(hx,hz);for(int j=0;j<q.nz;++j)for(int i=0;i<q.nx;++i){
            const double x=q.x0+i*q.step,z=q.z0+j*q.step;const P p=at+wind*x+w*z;const double X=x/hx+.30*(noise3(p.x/size*1.1,1.5,p.z/size*1.1,seed)-.5),Y=z/hz+.42*(noise3(p.x/size*1.1,5.5,p.z/size*1.1,seed)-.5);
            const double a=(X+.35)/(X<-.35?.55:1.25),torn=1+.95*std::max(0.,noise3(p.x/size*1.9,17.5,p.z/size*1.9,seed)-.38)+.55*std::max(0.,noise3(p.x/size*5.3,19.5,p.z/size*5.3,seed)-.40)+.35*std::max(0.,noise3(p.x/.31,21.5,p.z/.31,seed)-.45),r=std::sqrt(a*a+Y*Y*(1+.5*std::max(0.,X)))*torn,k=std::clamp(1-r*r,0.,1.);double t=high*std::pow(k,1.55)*(.62+.8*noise3(p.x/size*2.3,9.5,p.z/size*2.3,seed));      // torn: the wind eats bays into it; smooth ellipses lay there like a row of pillows (23 Dec 2026)
            
            if(tail){const double s=std::clamp(.5*(x/hx+1),0.,1.),mid=.30*(noise3(s*2.1,1.5,.5,seed)-.5)*2*s,off=(z/hz-mid)*(seed&1?1:-1),wide=(.92-.66*s)*(off>0?1:.52)*(.85+.3*noise3(s*5,3.5,off>0?.5:2.5,seed));
                const double back=s<.24?.30+.70*std::pow(s/.24,1.6):std::pow(std::max(0.,(1-s)/.76),1.15),across=std::max(0.,1-std::abs(off)/wide);t=high*back*std::pow(across,off>0?1.45:1.1)*(.86+.28*noise3(s*4,7.5,.5,seed));}
            else t+=.05*high*k*std::sin(9*X+3*noise3(p.x/size,13.5,p.z/size,seed));t-=.05*high+.012;const double g=ground(p.x,p.z);                         // shallow ripples across the wind; the rim lies under the ice
            const size_t n=size_t(j)*q.nx+i;q.deep[n]=float(t);q.base[n]=float(g);if(t>0){low=std::min(low,g);top=std::max(top,g+t);}}
        if(top<low)return;q.lo={q.x0,low-.02,q.z0};q.hi={-q.x0,top+.01,-q.z0};add(std::move(q));
    }
    // The ice before a town, as wind and feet leave it: long low waves of hard snow, torn on the windward side, cracks with raised lips, bare ice between. In tiles, so that every box is flat.
    // tracks: where runners went, each from a to b, bent by c; half: half the gauge.
    struct Track {P a,b,c;double half,wide;};
    std::vector<std::array<double,4>> walls;                                 // x,z to x,z: feet of walls the wind banks snow against: a scoop close to the stone, a crest, a long slope outwards
    void field(double x0,double x1,double z0,double z1,P wind,const std::vector<Track>& tracks,unsigned seed,const std::function<double(double,double)>& ground,const std::function<double(double,double)>& much){
        this->wind=wind;return;      // left out 23 Dec 2026: the field on the ground made every view 20 to 140 % slower and lay brown before the town at dusk; the ground is the planet's own
        std::vector<std::array<double,5>> line;for(const auto& t:tracks){P was=t.a;for(int i=1;i<=24;++i){const double s=i/24.,m=1-s;const P p=t.a*(m*m)+t.c*(2*m*s)+t.b*(s*s);line.push_back({was.x,was.z,p.x,p.z,double(&t-tracks.data())});was=p;}}
        this->wind=wind;const double step=.11,size=7.04;const int n=int(size/step+.5)+4,I=int((x1-x0)/size+.999),J=int((z1-z0)/size+.999);std::vector<Piece> all(size_t(I)*J);const P side=wind.cross({0,1,0});
        const auto one=[&](int k){const int ti=k%I,tj=k/I;Piece q;const double ax=x0+ti*size,az=z0+tj*size;{bool any=false;for(int j=0;j<7&&!any;++j)for(int i=0;i<7&&!any;++i)any=much(ax-step+i*(n-1)*step/6,az-step+j*(n-1)*step/6)>0;if(!any)return;}      // nothing lies here: not worked out
            q.c={0,0,0};q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};q.step=step;q.nx=q.nz=n;q.field=true;q.x0=ax-step;q.z0=az-step;q.deep.resize(size_t(n)*n);q.base=q.deep;q.dirt.resize(size_t(n)*n);double low=1e9,top=-1e9;std::vector<std::array<double,4>> near;for(const auto& l:walls)if(std::max(l[0],l[2])>ax-7&&std::min(l[0],l[2])<ax+size+7&&std::max(l[1],l[3])>az-7&&std::min(l[1],l[3])<az+size+7)near.push_back(l);
            std::vector<std::array<double,5>> here;for(const auto& l:line)if(std::max(l[0],l[2])>ax-2.5&&std::min(l[0],l[2])<ax+size+2.5&&std::max(l[1],l[3])>az-2.5&&std::min(l[1],l[3])<az+size+2.5)here.push_back(l);
            for(int j=0;j<n;++j)for(int i=0;i<n;++i){const double x=q.x0+i*step,z=q.z0+j*step,a=x*wind.x+z*wind.z,b=x*side.x+z*side.z,bend=1.6*(noise3(a/9,1.5,b/9,seed)-.5);
                const double patch=noise3(a/17,3.5,b/9,seed)*.62+noise3(a/5.5,5.5,b/2.6,seed)*.38,wave=noise3(a/2.9+bend,7.5,b/.75+bend,seed),small=noise3(a/.8,9.5,b/.26,seed),lie=much(x,z);
                double t=.34*(patch-.50+.16*(lie-1))+.13*(wave-.5)+.035*(small-.5);{const double saw=a/1.9+2.2*noise3(a/4,11.5,b/3,seed),e=saw-std::floor(saw);t+=.045*(1-e)*std::clamp(3*(t+.05)/.1,0.,1.);}                      // steps the wind cuts: steep to windward
                const Skin k_=skinAt(x,z,8.5,1,seed+5);t+=.05*std::exp(-std::pow((k_.edge-.28)/.16,2.))*std::clamp(2.4*noise3(x/11,13.5,z/11,seed)-.7,0.,1.);t-=.17*std::exp(-std::pow(k_.edge/.075,2.));                   // cracks, their lips pushed up
                double foul=0,bank=0;for(const auto& l:here){const double ex=l[2]-l[0],ez=l[3]-l[1],L=std::max(1e-6,ex*ex+ez*ez),s=((x-l[0])*ex+(z-l[1])*ez)/L;if(s<0||s>1)continue;const double off=std::abs((x-l[0])*ez-(z-l[1])*ex)/std::sqrt(L);const Track& r=tracks[size_t(l[4])];const double e=std::abs(off-r.half),worn=.55+.45*noise3(x/2.3,15.5,z/2.3,seed+unsigned(l[4]));
                    if(off<r.half+1.2){const double in=std::clamp((off<r.half?1.:1-(off-r.half)/1.2),0.,1.);t=t*(1-.55*in)+.02*in;}t+=.055*worn*std::exp(-std::pow((e-r.wide-.07)/.06,2.));if(e<r.wide+.05)t=t*(1-worn*std::clamp((r.wide+.05-e)/.05,0.,1.))-.012*worn;foul=std::max(foul,.55*worn*std::clamp(1.25-e/(r.wide+.12),0.,1.)+(off<r.half?.16*noise3(x/.7,21.5,z/.7,seed):0.));}      // pressed grooves with a raised rim
                {double d=1e9;for(const auto& l:near){const double ex=l[2]-l[0],ez=l[3]-l[1],s=std::clamp(((x-l[0])*ex+(z-l[1])*ez)/std::max(1e-6,ex*ex+ez*ez),0.,1.);d=std::min(d,std::hypot(x-l[0]-s*ex,z-l[1]-s*ez));}
                    if(d<7){const double n1=noise3(x/5.2,23.5,z/5.2,seed),n2=noise3(x/1.3,25.5,z/1.3,seed),H=.26+1.45*std::pow(std::clamp(1.5*n1-.22,0.,1.),1.3)+.22*n2,d0=.30+.55*n2,L=.9+2.6*H;bank=H*(d<d0?.60+.40*std::pow(d/d0,1.6):std::pow(std::max(0.,1-(d-d0)/L),1.7));foul=std::max(foul,std::exp(-d/.55)*std::clamp(1.7*n2-.25,0.,1.)*.9);}}
                const double ice=.022*(noise3(a/.9,17.5,b/.45,seed)-.5)+.03*(noise3(a/3.1,19.5,b/2.2,seed)-.5)-.045*std::exp(-std::pow(k_.edge/.075,2.));t=FLOOR*std::clamp(4*lie,0.,1.)+std::max({ice,std::min(t,.42),bank>.02?bank+.35*std::clamp(t,-.05,.1):-1.});q.dirt[size_t(j)*n+i]=uint8_t(255*std::clamp(foul,0.,1.));const double g=ground(x,z);                      // bare ice between: frozen waves, the same cracks
                const size_t m=size_t(j)*n+i;q.deep[m]=float(lie<=0?-.3:t);q.base[m]=float(g);if(lie>0){low=std::min(low,g);top=std::max(top,g+t);}}
            if(top<low)return;q.lo={ax,low-.04,az};q.hi={ax+size,top+.01,az+size};all[size_t(k)]=std::move(q);};
        std::atomic<int> next{0};std::vector<std::thread> t;for(int i=0;i<4;++i)t.emplace_back([&]{for(int k;(k=next++)<int(all.size());)one(k);});for(auto& q:t)q.join();fx=x0;fz=z0;fs=size;fI=I;fJ=J;tile.assign(all.size(),-1);for(size_t k=0;k<all.size();++k)if(all[k].nx){tile[k]=int(piece.size());add(std::move(all[k]));}
    }
    // ---- Looking at it
    void around(const Piece& q,P& lo,P& hi)const{lo={1e9,1e9,1e9};hi=lo*-1.;for(int i=0;i<8;++i){const P p{q.c.x+(i&1?q.hi.x:q.lo.x),q.c.y+(i&2?q.hi.y:q.lo.y),q.c.z+(i&4?q.hi.z:q.lo.z)},a=q.u*p.x+q.v*p.y+q.w*p.z;lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,a.x),std::max(hi.y,a.y),std::max(hi.z,a.z)};}}
    static int build(Tree& g,int a,int b,const std::vector<P>& l,const std::vector<P>& h){
        auto& node=g.node;auto& order=g.order;        const int me=int(node.size());node.push_back({});Node n;n.lo={1e9,1e9,1e9};n.hi=n.lo*-1.;n.a=a;n.b=b;for(int i=a;i<b;++i){const P p=l[size_t(order[size_t(i)])],q=h[size_t(order[size_t(i)])];n.lo={std::min(n.lo.x,p.x),std::min(n.lo.y,p.y),std::min(n.lo.z,p.z)};n.hi={std::max(n.hi.x,q.x),std::max(n.hi.y,q.y),std::max(n.hi.z,q.z)};}
        if(b-a>3){const bool x=n.hi.x-n.lo.x>n.hi.z-n.lo.z;const int m=(a+b)/2;std::nth_element(order.begin()+a,order.begin()+m,order.begin()+b,[&](int p,int q){const double e=x?l[size_t(p)].x+h[size_t(p)].x:l[size_t(p)].z+h[size_t(p)].z,f=x?l[size_t(q)].x+h[size_t(q)].x:l[size_t(q)].z+h[size_t(q)].z;return e<f||(e==f&&p<q);});n.left=build(g,a,m,l,h);n.right=build(g,m,b,l,h);}
        node[size_t(me)]=n;return me;
    }
    void ready(){std::call_once(once,[&]{std::vector<P> l(piece.size()),h(piece.size());for(size_t i=0;i<piece.size();++i){around(piece[i],l[i],h[i]);seen.order.push_back(int(i));if(piece[i].shade)shades.order.push_back(int(i));}for(Tree* g:{&seen,&shades})if(!g->order.empty())build(*g,0,int(g->order.size()),l,h);size_t bytes=0;for(const auto& q:piece)bytes+=4*(q.deep.size()+q.base.size());std::fprintf(stderr,"rock: snow lies in %zu pieces, %.1f MB\n",piece.size(),bytes/1e6);});}
    // The waves of the field shade each other over a step or two; farther on only drifts and blocks do. A walk over the height map, longer steps the higher the ray and the farther it is; no tree.
    bool fieldShade(P o,P d,double from,double far)const{
        if(tile.empty())return false;const auto on=[&](P p)->const Piece*{const double a=(p.x-fx)/fs,b=(p.z-fz)/fs;if(a<0||b<0||a>=fI||b>=fJ)return nullptr;const int k=tile[size_t(int(b))*size_t(fI)+size_t(int(a))];return k<0?nullptr:&piece[size_t(k)];};
        const Piece* q=on(o);if(!q||q->over(o)>.5)return false;double t=std::max(from,.03);for(int n=0;n<40&&t<far&&t<25;++n){const P p=o+d*t;q=on(p);if(!q)return false;const double y=q->over(p);if(y<-.003)return true;if(y>1.9)return false;t+=std::max(.022+.05*t,.75*y);}return false;}
    static double enters(const Node& n,P o,P i,double from,double far){const double ax=(n.lo.x-o.x)*i.x,bx=(n.hi.x-o.x)*i.x,ay=(n.lo.y-o.y)*i.y,by=(n.hi.y-o.y)*i.y,az=(n.lo.z-o.z)*i.z,bz=(n.hi.z-o.z)*i.z;const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far});return a<=b?a:1e30;}
    bool trace(P o,P d,double from,double far,double pixel,Hit* h){
        ready();static const bool all_=[]{const char* v=std::getenv("PERI_ROCK_SNOWSHADE");return v&&std::atoi(v)==1;}();const Tree& g=h||all_?seen:shades;const auto& node=g.node;const auto& order=g.order;if(!h&&!all_&&fieldShade(o,d,from,far))return true;if(node.empty())return false;const auto turn=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const P i{turn(d.x),turn(d.y),turn(d.z)};int st[48],n=0;st[n++]=0;bool any=false;
        while(n){const Node& q=node[size_t(st[--n])];if(enters(q,o,i,from,far)>1e29)continue;
            if(q.left<0){for(int k=q.a;k<q.b;++k){const Piece& p=piece[size_t(order[size_t(k)])];Hit r;if(!p.trace(p.in(o)-p.c,p.in(d),from,far,pixel,h?&r:nullptr))continue;if(!h)return true;far=r.t;*h=r;h->normal=p.u*r.normal.x+p.v*r.normal.y+p.w*r.normal.z;h->at=o+d*r.t;any=true;}continue;}
            const double a=enters(node[size_t(q.left)],o,i,from,far),b=enters(node[size_t(q.right)],o,i,from,far);const bool first=a<=b;if((first?b:a)<1e29)st[n++]=first?q.right:q.left;if((first?a:b)<1e29)st[n++]=first?q.left:q.right;}
        return any;
    }
};
inline std::shared_ptr<SnowCover> snowOf(unsigned seed){static std::mutex one;static std::map<std::string,std::shared_ptr<SnowCover>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[siteKey(seed)];if(!q)q=std::make_shared<SnowCover>();return q;}
}
