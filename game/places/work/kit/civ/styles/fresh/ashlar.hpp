#pragma once
// ASHLAR: a rule that turns the plain bodies of a work into laid stone. No picture on a wall: every block is a body of its own, set a little further out or in than its neighbour,
// courses level all round and of uneven height, voussoirs round every arch, slabs on what is walked on, long mouldings in lengths a cart can carry, here and there a block lost.
// Only bodies of Quarry (the rock on the spot) and Rock (the better stone, for dressings) are laid; what is hidden in another body or in the land gets nothing.
// The size of the blocks follows from the size of the work: `most` blocks are the budget.
#include <unordered_map>
#include <functional>
#include <vector>
namespace civ::fresh {
struct Ashlar_ {
    Kit& b;Dice d;double H=1;std::vector<Solid> old;std::unordered_map<long long,std::vector<int>> grid;std::function<double(double,double)> land;size_t lost=0,laid=0;std::vector<P> holes;      // holes: where a block is gone, soil gathers
    static constexpr double cellM=6;
    static long long key(int x,int y,int z){return ((long long)(x+4096)<<40)|((long long)(y+4096)<<20)|(long long)(z+4096);}
    Ashlar_(Kit& k,unsigned seed,std::function<double(double,double)> l):b(k),d(seed*613u+29u),land(std::move(l)){d.of(0,1);}
    static bool stone(int m){return m==Quarry||m==Rock;}
    static bool in(const Solid& s,P p){const P q=p-s.c;const double x=q.dot(s.u),y=q.dot(s.v),z=q.dot(s.w);if(std::abs(x)>s.h.x||std::abs(y)>s.h.y||std::abs(z)>s.h.z)return false;if(s.kind==Box)return true;
        if(s.kind==Loft){const double t=y/s.h.y;return std::abs(x-s.h.x*s.s[4]*t)<s.h.x*(s.s[0]+s.s[2]*t)&&std::abs(z-s.h.z*s.s[5]*t)<s.h.z*(s.s[1]+s.s[3]*t);}
        if(s.kind==Arch&&s.s[6]<=0&&s.s[2]>0&&s.s[3]>0){const double e=(x/s.h.x-s.s[0])/s.s[2],f=(y/s.h.y-s.s[1])/s.s[3];return e*e+f*f>1;}return false;}
    void index(){for(size_t i=0;i<old.size();++i){const P r=old[i].reach(),c=old[i].c;if(std::max({r.x,r.y,r.z})<.2)continue;for(int x=int(std::floor((c.x-r.x)/cellM));x<=int(std::floor((c.x+r.x)/cellM));++x)for(int y=int(std::floor((c.y-r.y)/cellM));y<=int(std::floor((c.y+r.y)/cellM));++y)for(int z=int(std::floor((c.z-r.z)/cellM));z<=int(std::floor((c.z+r.z)/cellM));++z)grid[key(x,y,z)].push_back(int(i));}}
    bool open(P p,int self)const{const auto it=grid.find(key(int(std::floor(p.x/cellM)),int(std::floor(p.y/cellM)),int(std::floor(p.z/cellM))));if(it==grid.end())return true;for(int i:it->second)if(i!=self&&in(old[size_t(i)],p))return false;return true;}
    double lineAt(int k)const{return (k+.34*(skin_(k)-.5))*H;}
    static double skin_(int k){unsigned h=unsigned(k)*0x9e3779b1u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
    void lay(P c,P half,P U,P V,P N,int m){Solid& q=b.put(Box,{0,0,0},half,m);q.c=c;q.u=U;q.v=V;q.w=N;++laid;}
    int other(int m){return d.odds(m==Quarry?.05:.03)?(m==Quarry?int(Rock):int(Quarry)):m;}
    // An upright or leaning face: two level edges. deep: how thick the body behind is. free(y,x): false where a stone may not stand (an arch).
    void face(P b0,P b1,P t0,P t1,P N,double deep,int m,int self,bool ends,const std::function<bool(double,double,double,double)>* free=nullptr,double* area=nullptr){
        const P U=(b1-b0).unit();const double yb=b0.y,yt=t0.y,h=yt-yb,l=std::max((b1-b0).size(),(t1-t0).size());if(h<.45||l<.7)return;const P up=((t0+t1)*.5-(b0+b1)*.5),V=(up-U*up.dot(U)).unit();const P n=U.cross(V).dot(N)>0?U.cross(V):U.cross(V)*-1.;const double lean=std::max(.2,V.y);
        if(area){int seen=0;for(int i=0;i<4;++i)for(int j=0;j<4;++j){const double t=(j+.5)/4;const P L=b0+(t0-b0)*t,R=b1+(t1-b1)*t,p=L+(R-L)*((i+.5)/4)+n*.3;seen+=open(p,self)&&p.y>land(p.x,p.z)-.6;}*area+=h*l*seen/16.;return;}
        const double thick=std::min(.42*std::max(.6,H),deep*.42);int k=int(std::floor(yb/H))-1;while(lineAt(k+1)<yb+.12)++k;
        for(double y=yb;y<yt-.05;++k){double e=lineAt(k+1);if(yt-e<.24)e=yt;e=std::min(e,yt);const double y0=y;y=e;const double q0=(y0-yb)/h,q1=(e-yb)/h,ch=e-y0;const P L0=b0+(t0-b0)*q0,L1=b0+(t0-b0)*q1,R0=b1+(t1-b1)*q0,R1=b1+(t1-b1)*q1;const double a=std::max(L0.dot(U),L1.dot(U)),z=std::min(R0.dot(U),R1.dot(U));if(z-a<.25)continue;
            const P mid=(L0+L1)*.5;const P base=mid-U*mid.dot(U);const double corner=ends?((k&1)?.035:0):((k&1)?0:.035);double x=a-corner;const double end=z+corner;
            while(x<end-.05){double w=d.of(1.05,2.75)*std::max(.5,std::min(ch,1.25*H));if(end-x-w<.45*H)w=end-x;w=std::min(w,end-x);const double xm=x+w/2;x+=w;const P at=base+U*xm;const P out=at+n*.3;const bool there=open(out,self)||open(out-U*(w*.4),self)||open(out+U*(w*.4),self);if(!there||at.y+ch/2<land(at.x,at.z)-.5)continue;if(free&&!(*free)(xm-w/2,xm+w/2,y0,e))continue;
                if(w>.6&&d.odds(.012)){holes.push_back(at-V*(ch/2/lean-.05));++lost;continue;}
                const double foot=std::clamp(1-(at.y-land(at.x,at.z))/9,0.,1.),proud=.018+(.035+.055*foot)*std::min(1.5,H)*std::pow(d.of(0,1),1.4);const double g=.006+.006*H;lay(at+n*((proud-thick)/2),{w/2-g*d.of(.5,1.3),ch/2/lean-g*d.of(.5,1.3),(proud+thick)/2},U,V,n,other(m));}}}
    // A level surface: slabs in rows, hollowed by a hair where people walk is left to the stair itself.
    void top(P c,P U,P W,double hu,double hw,int m,int self,double* area=nullptr){if(hu<.45||hw<.45)return;if(hw>hu){std::swap(U,W);std::swap(hu,hw);}const auto seen=[&](P p){return open(p+P{0,.3,0},self)&&p.y>land(p.x,p.z)-.05;};
        if(area){int s=0;for(int i=0;i<4;++i)for(int j=0;j<4;++j)s+=seen(c+U*(hu*(i-1.5)/2)+W*(hw*(j-1.5)/2));*area+=4*hu*hw*s/16*.6;return;}
        const int rows=std::max(1,int(std::lround(2*hw/std::clamp(1.05*H,.7,1.7))));std::vector<double> r{-hw};for(int i=1;i<rows;++i)r.push_back(-hw+2*hw*(i+d.of(-.16,.16))/rows);r.push_back(hw);
        for(int i=0;i<rows;++i)for(double x=-hu;x<hu-.05;){double w=d.of(.9,2.2)*std::clamp(1.05*H,.7,1.7);if(hu-x-w<.5)w=hu-x;const P p=c+U*(x+w/2)+W*((r[size_t(i)]+r[size_t(i)+1])/2);x+=w;if(!seen(p)||d.odds(.006))continue;const double up=d.of(.012,.034);lay(p+P{0,(up-.2)/2,0},{w/2-d.of(.004,.012),(up+.2)/2,(r[size_t(i)+1]-r[size_t(i)])/2-d.of(.004,.012)},U,P{0,1,0},U.cross(P{0,1,0}),other(m));}}
    void body(int i,double* area){const Solid& s=old[size_t(i)];const P Y{0,1,0};
        if(s.kind==Box&&s.v.y>.999){const P c=s.c;const double hy=s.h.y;for(int f:{-1,1}){
                {const P m=c+s.w*(f*s.h.z);const P a=m-s.u*s.h.x,e=m+s.u*s.h.x;face(a-Y*hy,e-Y*hy,a+Y*hy,e+Y*hy,s.w*f,2*s.h.z,s.mat,i,true,nullptr,area);}
                {const P m=c+s.u*(f*s.h.x);const P a=m-s.w*s.h.z,e=m+s.w*s.h.z;face(a-Y*hy,e-Y*hy,a+Y*hy,e+Y*hy,s.u*f,2*s.h.x,s.mat,i,false,nullptr,area);}}
            top(c+Y*hy,s.u,s.w,s.h.x,s.h.z,s.mat,i,area);}
        else if(s.kind==Loft&&s.v.y>.999&&s.s[6]<.02){const double M=s.h.x;const auto at=[&](double x,double t,double z){return s.c+s.u*(M*s.s[4]*t+x*M*(s.s[0]+s.s[2]*t))+Y*(t*s.h.y)+s.w*(s.h.z*s.s[5]*t+z*s.h.z*(s.s[1]+s.s[3]*t));};for(int f:{-1,1}){
                face(at(-1,-1,f),at(1,-1,f),at(-1,1,f),at(1,1,f),s.w*f,2*s.h.z*std::max(.1,s.s[1]-std::abs(s.s[3])),s.mat,i,true,nullptr,area);face(at(f,-1,-1),at(f,-1,1),at(f,1,-1),at(f,1,1),s.u*f,2*M*std::max(.1,s.s[0]-std::abs(s.s[2])),s.mat,i,false,nullptr,area);}
            const double tx=M*(s.s[0]+s.s[2]),tz=s.h.z*(s.s[1]+s.s[3]);top(s.c+Y*s.h.y+s.u*(M*s.s[4])+s.w*(s.h.z*s.s[5]),s.u,s.w,tx,tz,s.mat,i,area);}
        else if(s.kind==Arch&&s.v.y>.999&&s.s[6]<=0&&s.s[4]==0&&s.s[5]==0&&s.s[2]>0){      // voussoirs through the whole depth, courses beside and above them
            const double r=s.s[2]*s.h.x,rise=s.s[3]*s.h.y,hy=s.h.y;const P o=s.c-Y*hy;const double ring=std::min({std::max(.45,.62*H),2*hy-rise-.05,1.6});
            if(area){*area+=2*(2*s.h.x*2*hy-M_PI/2*r*rise)+M_PI*r*2*s.h.z*.5;return;}
            const int n=std::max(5,int(std::lround(M_PI*(r+ring/2)/std::clamp(.62*H,.34,1.1)))|1);const int deep=std::max(1,int(std::lround(2*s.h.z/std::clamp(1.9*H,1.1,2.6))));if(ring>.2)for(int k=0;k<n;++k){const double q=M_PI*(k+.5)/n,cs=std::cos(q),sn=std::sin(q);const P R=(s.u*(cs/r)+Y*(sn/rise)).unit(),T=s.w.cross(R);const double wide=M_PI/n*(std::hypot(r*sn,rise*cs)+ring*.5);const bool key_=k==n/2;for(int j=0;j<deep;++j){const double z0=-s.h.z+2*s.h.z*j/deep,z1=-s.h.z+2*s.h.z*(j+1)/deep,e0=j?.006:-d.of(.02,.07)-(key_?.10:0),e1=j+1<deep?.006:-d.of(.02,.07)-(key_?.10:0);const double in_=d.of(.01,.045),rr=ring*(key_?1.18:k%2?1.:.86);const P m=o+s.u*(r*cs)+Y*(rise*sn)+R*((rr-in_)/2)+s.w*((z0+e0+z1-e1)/2);if(!open(m+s.w*((j?1:-1)*(z1-z0)),i)&&deep<3&&false)continue;lay(m,{(rr+in_)/2,wide-.007,(z1-e1-z0-e0)/2},R,T,s.w,other(s.mat));}}
            for(int f:{-1,1}){const P m=o+s.w*(f*s.h.z);const P a=m-s.u*s.h.x,e=m+s.u*s.h.x;const double mid=o.dot(s.u);const std::function<bool(double,double,double,double)> free=[&](double x0,double x1,double y0,double y1){const double nx=std::max({0.,x0-mid,mid-x1}),ny=std::max(0.,y0-o.y);const double A=r+ring*.8,B=rise+ring*.8;(void)y1;return nx*nx/(A*A)+ny*ny/(B*B)>=.97;};face(a,e,a+Y*(2*hy),e+Y*(2*hy),s.w*f,2*s.h.z,s.mat,i,true,&free,area);}
            top(s.c+Y*hy,s.u,s.w,s.h.x,s.h.z,s.mat,i,area);}
    }
    // a long moulding becomes stones of one to three metres, none quite in line with the next
    // a raking wall beside a flight: a coping that follows the slope, courses under it square to the slope
    bool rake(const Solid& s){if(s.kind!=Box||s.v.y>=.999||s.v.y<.5||std::abs(s.w.y)>.01||s.h.x<.9)return false;const double T=2*s.h.y;std::vector<double> y{s.h.y};double q=std::min(.34,T);for(double done=0;done<T-.05;){if(T-done-q<.3)q=T-done;done+=q;y.push_back(s.h.y-done);q=d.of(.42,.72);}
        for(size_t j=0;j+1<y.size();++j){const double hy=(y[j]-y[j+1])/2,my=(y[j]+y[j+1])/2;for(double x=-s.h.x;x<s.h.x-.02;){double l=d.of(.75,j?1.9:1.5);if(s.h.x-x-l<.45)l=s.h.x-x;Solid q_=s;const double out=j?d.of(-.045,.02):d.of(.02,.045);q_.c=s.c+s.u*(x+l/2)+s.v*(my+(j?0:d.of(-.004,.012)));q_.h={l/2-d.of(.004,.012),hy-.005,s.h.z+out};q_.mat=j?other(Quarry):int(Rock);b.all.push_back(q_);++laid;x+=l;}}
        Solid core=s;core.h.y=std::max(.05,s.h.y-.06);core.h.z=std::max(.05,s.h.z-.09);core.c=s.c-s.v*.05;b.all.push_back(core);return true;}
    bool bar(const Solid& s){if(rake(s))return true;if(s.kind!=Box||s.v.y<.999)return false;const bool alongU=s.h.x>=s.h.z;const double L=alongU?s.h.x:s.h.z,w=alongU?s.h.z:s.h.x;if(L<1.5||s.h.y>.6||w>1.25)return false;const P U=alongU?s.u:s.w;const double most=std::clamp(3.2*std::max(w,s.h.y)*2,1.3,2.9);const int n=std::max(2,int(std::ceil(2*L/most)));std::vector<double> x{-L};for(int k=1;k<n;++k)x.push_back(-L+2*L*(k+d.of(-.2,.2))/n);x.push_back(L);
        for(int k=0;k<n;++k){Solid q=s;const double h=(x[size_t(k)+1]-x[size_t(k)])/2;q.c=s.c+U*((x[size_t(k)]+x[size_t(k)+1])/2)+P{0,d.of(-.010,.004),0};(alongU?q.h.x:q.h.z)=h-d.of(.003,.009);(alongU?q.h.z:q.h.x)=w+d.of(-.012,.010);b.all.push_back(q);++laid;}return true;}
    void run(double most,double least,double biggest){
        old=b.all;index();double area=0;for(size_t i=0;i<old.size();++i)if(stone(old[i].mat))body(int(i),&area);H=std::clamp(std::sqrt(area/(1.75*std::max(100.,most))),least,biggest);
        b.all.clear();for(const Solid& s:old)if(!stone(s.mat)||!bar(s))b.all.push_back(s);
        for(size_t i=0;i<old.size();++i)if(stone(old[i].mat)&&!(old[i].kind==Box&&old[i].v.y>.999&&old[i].h.y<=.6&&std::min(old[i].h.x,old[i].h.z)<=1.25))body(int(i),nullptr);
        std::fprintf(stderr,"ashlar: %.0f m2 to be seen, courses of about %.2f m, %zu stones laid, %zu lost\n",area,H,laid,lost);}
};
}
