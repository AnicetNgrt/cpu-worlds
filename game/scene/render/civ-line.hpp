#pragma once
#include "parts.hpp"
// THE LINE from Pelagos to Cinder. The live elevator (spindle-view.hpp) is a bundle about 30 m wide; far away its share of a pixel goes to nothing.
// This adds exactly what is missing to stay visible: together they are never narrower than about a third of a pixel, at any distance and any zoom.
// Near by it adds nothing: where the 30 m bundle is wider than 1.5 pixels (a pixel covers less than thin0 metres) nothing is drawn; from there the extra half width grows smoothly to sqrt(own^2+least^2)-own at 0.9 pixels.
// It follows the same bent axis (spindle::sample) as the elevator itself. Switch: PERI_LINE=1. Off: nothing is prepared, covered or drawn.
#include "spindle-view.hpp"
#include "foliage-path.hpp"
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>
namespace peri::cableline {
using lift::D;
inline bool on(){static const bool set=[]{const char* p="1";return p&&*p=='1';}();return set;}
struct Line {
    static constexpr int cw=16,ch=8,lanes=int(sizeof(F)/sizeof(float));
    static constexpr double own=8,least=.18,thin0=20,thin1=34;                              // half the width the live bundle covers, metres; least half width, pixels
    struct Piece {float x0,y0,dx,dy,back,i0,i1,h0,h1;float base,per,a[3],b[3];};                  // on the screen: start, way, 1/length^2; 1/distance along the view and height over the sea at both ends; the bundle's light at the two knots, and the height of the first and 1/length between them
    D eye,right,up,forward;double zoom=1,mx=0,my=0;int nx=0,ny=0;std::vector<Piece> piece;std::vector<std::vector<unsigned short>> tile;std::vector<std::array<uint64_t,4>> used;
    // Range to the farthest endpoint, including the filter margin, in Mm.
    double outer=0;
    // Prepared once per camera and moment, like lift::View; every strip of the picture uses the same.
    static std::shared_ptr<const Line> get(const Camera& c){
        if(!on())return {};
        const auto s=spindle::sample(c.preciseTime());const double stamp=s?s.time():-1;const auto sun=::ephemeris::solarFrame(c);struct Kept {Camera c;double stamp,offset,rate;std::shared_ptr<const Line> line;};static std::mutex door;static std::vector<Kept> kept;
        std::lock_guard<std::mutex> hold(door);for(const Kept& k:kept)if(k.stamp==stamp&&k.offset==sun.offset&&k.rate==sun.rate&&!std::memcmp(&k.c,&c,sizeof c))return k.line;
        if(kept.size()>3)kept.erase(kept.begin());kept.push_back({c,stamp,sun.offset,sun.rate,make(c)});return kept.back().line;}
    IN_LIFT static std::shared_ptr<const Line> make(const Camera& c)
#ifdef PART_LIFT
    {
        if(!on()||c.w<1||c.w>4096||c.h<1||c.h>8192||!(c.tanHalf>0))return {};
        auto l=std::make_shared<Line>();l->eye=lift::observer(c);l->right=lift::basis(lift::vec(c.right));l->up=lift::basis(lift::vec(c.up));l->forward=lift::basis(lift::vec(c.forward));
        l->zoom=.5*c.h/c.tanHalf;l->mx=.5*c.w;l->my=.5*c.h;l->nx=(c.w+cw-1)/cw;l->ny=(c.h+ch-1)/ch;
        const auto s=spindle::sample(c.preciseTime());D last{},lit{};bool known=false;const auto knot=[&](int i){return s?s.at(i):D{0,spindle::span*i/spindle::count,0};};
        for(int i=0;i<=spindle::count;++i){const D p=knot(i);if(i){const size_t n=l->piece.size();l->add(last,p,c.w,c.h);
                if(l->piece.size()>n){const auto light=[&](int k){const D a=knot(std::max(0,k-1)),b=knot(std::min(int(spindle::count),k+1)),q=knot(k);return glow(q-l->eye,b-a,q.y,s?s.a->f.p[k].area+s.u*(s.b->f.p[k].area-s.a->f.p[k].area):6.3);};
                    if(!known)lit=light(i-1);const D next=light(i);Piece& e=l->piece.back();e.base=float(last.y);e.per=float(1/std::max(1.,p.y-last.y));const double a[3]={lit.x,lit.y,lit.z},b[3]={next.x,next.y,next.z};for(int q=0;q<3;++q){e.a[q]=float(a[q]);e.b[q]=float(b[q]);}lit=next;known=true;}
                else known=false;}
            // Every point of a straight segment is at most as far as
            // the more distant endpoint. Use the actual bent cable knots.
            const D offset=p-l->eye;
            l->outer=std::max(l->outer,offset.dot(offset));
            last=p;}
        l->outer=std::sqrt(l->outer)*(1.001+2.5/l->zoom)*1.e-6;
        if(l->piece.empty())return {};return l;
    }
#else
    ;
#endif
    // The light of the whole bundle there, averaged over the width it shows to the eye: the same strands, normals, material and shadow as lift::Film::resolve, so near and far agree. Linear, light unit of the engine.
    static D glow(D p,D u,double height,double area){
        using namespace lift;const double taper=std::sqrt(area/(8*spindle::pi));Ribbon rail[32];int n=0;const auto put=[&](double x,double z,double r,int type){rail[n++]={{x,0,z},r,type};};      // the list of View::supports
        const bool air=height<218000.||height>spindle::span-48000.;
        for(double s:{-1.,1.}){const double x=9.4*s;put(x,0,1.08,Spine);put(x+5.33*s,0,.51,lift::Line);put(x-5.33*s,0,.44,Frame);
            for(double l:{-1.,1.}){put(x,l*5.41,.295,lift::Line);if(air){put(x,l*6.28,.85,Shield);put(x+6.17*s,l*.47,.61,Ceramic);}put(x+4.02*s,l*4.02,taper,Strand);put(x-4.02*s,l*4.02,taper,Strand);}}
        put(-.91,0,.47,Copper);put(.91,0,.47,Copper);
        u=u*(1./u.length());D v=p-u*p.dot(u);if(v.length()<1.)return {0,0,0};v=v*(1./v.length());const D side=Film::cross3(u,v);
        std::array<double,64> edge;for(int i=0;i<n;++i){const double c=rail[i].shift.dot(side);edge[size_t(2*i)]=c-rail[i].r;edge[size_t(2*i+1)]=c+rail[i].r;}std::sort(edge.begin(),edge.begin()+2*n);
        const V d=packet(p*(1./p.length()));const F h=float(height),main=visibility(lift::frame(key()),h),second=visibility(lift::frame(sunlight()),h);D sum{0,0,0};double all=0;
        for(int i=1;i<2*n;++i){const double l=edge[size_t(i-1)],r=edge[size_t(i)],m=(l+r)*.5;if(r-l<1e-9)continue;int lead=-1;for(int j=0;j<n;++j)if(std::abs(m-rail[j].shift.dot(side))<=rail[j].r&&(lead<0||rail[j].shift.dot(v)<rail[lead].shift.dot(v)))lead=j;if(lead<0)continue;
            const double s=std::clamp((m-rail[lead].shift.dot(side))/rail[lead].r,-1.,1.);lift::Contact hit(F(0.f));hit.normal=packet(side*s-v*std::sqrt(1.-s*s));hit.range=F(1920.f);hit.style=F(float(rail[lead].style));const V out=shade(hit,d,h,main,second);sum=sum+Film::rgb(out*out)*(r-l);all+=r-l;}
        return all>0?sum*(1./all):sum;
    }
    void add(D a,D b,int w,int h){
        const D p=a-eye,q=b-eye;double x0=p.dot(right),y0=p.dot(up),z0=p.dot(forward),x1=q.dot(right),y1=q.dot(up),z1=q.dot(forward),h0=a.y,h1=b.y;const double front=40*zoom*.001+1;      // nearer than this a pixel is far finer than the bundle
        if(z0<front&&z1<front)return;
        const auto cut=[&](double& x,double& y,double& z,double& k,double X,double Y,double Z,double K){if(z<front){const double t=(front-z)/(Z-z);x+=(X-x)*t;y+=(Y-y)*t;k+=(K-k)*t;z=front;}};cut(x0,y0,z0,h0,x1,y1,z1,h1);cut(x1,y1,z1,h1,x0,y0,z0,h0);
        if(std::max(z0,z1)/zoom<=thin0)return;                               // all of it so near that the bundle shows itself
        double u0=mx+zoom*x0/z0,v0=my-zoom*y0/z0,u1=mx+zoom*x1/z1,v1=my-zoom*y1/z1,i0=1/z0,i1=1/z1,k0=h0*i0,k1=h1*i1;
        // Clip to the picture and a margin; 1/z and height/z run straight on the screen.
        double t0=0,t1=1;const auto side=[&](double d,double r){if(std::abs(d)<1e-12)return r>=0;const double t=r/d;if(d>0)t1=std::min(t1,t);else t0=std::max(t0,t);return true;};const double du=u1-u0,dv=v1-v0,m=4;
        if(!side(-du,u0+m)||!side(du,w+m-u0)||!side(-dv,v0+m)||!side(dv,h+m-v0)||t0>=t1)return;
        const double a0=u0+du*t0,b0=v0+dv*t0,a1=u0+du*t1,b1=v0+dv*t1,j0=i0+(i1-i0)*t0,j1=i0+(i1-i0)*t1,n0=k0+(k1-k0)*t0,n1=k0+(k1-k0)*t1,ex=a1-a0,ey=b1-b0,len=ex*ex+ey*ey;
        if(piece.empty()){tile.resize(size_t(nx*ny));used.assign(size_t(ny),{});}
        const unsigned short id=(unsigned short)piece.size();piece.push_back({float(a0),float(b0),float(ex),float(ey),float(len>1e-12?1/len:0),float(j0),float(j1),float(n0/j0),float(n1/j1)});
        const int r0=std::clamp(int((std::min(b0,b1)-2.5)/ch),0,ny-1),r1=std::clamp(int((std::max(b0,b1)+2.5)/ch),0,ny-1);
        for(int j=r0;j<=r1;++j){double lo=std::min(a0,a1),hi=std::max(a0,a1);if(std::abs(ey)>1e-9){const double p=std::clamp((j*ch-2.5-b0)/ey,0.,1.),q=std::clamp((j*ch+ch+2.5-b0)/ey,0.,1.);lo=std::min(a0+ex*p,a0+ex*q);hi=std::max(a0+ex*p,a0+ex*q);}
            for(int i=std::max(0,int(std::floor((lo-2.5)/cw)));i<=std::min(nx-1,int(std::floor((hi+2.5)/cw)));++i){tile[size_t(j*nx+i)].push_back(id);used[size_t(j)][size_t(i>>6)]|=uint64_t(1)<<(i&63);}}
    }
    void cover(uint64_t* out,int y)const{for(int i=0;i<4;++i)out[i]|=used[size_t(y/ch)][size_t(i)];}
    static double tent(double s){s=std::clamp(s,-1.,1.);return s<0?.5*(1+s)*(1+s):1-.5*(1-s)*(1-s);}      // a pixel's own weight is a tent two pixels wide: the line glides, it doesn't step
    void draw(int x,int y,V dir,V& color,F& depth,const orbitmap::Family::Lens& lens)const{
        const auto& list=tile[size_t(y/ch*nx+x/cw)];if(list.empty())return;
        const V d=lift::frame(lens.turn(dir));const F fx=dot(d,lift::packet(right)),fy=dot(d,lift::packet(up)),fz=dot(d,lift::packet(forward));alignas(64) float X[lanes],Y[lanes],Z[lanes],far[lanes],alpha[lanes]{},red[lanes]{},green[lanes]{},blue[lanes]{};
        std::memcpy(X,&fx,sizeof X);std::memcpy(Y,&fy,sizeof Y);std::memcpy(Z,&fz,sizeof Z);std::memcpy(far,&depth,sizeof far);bool any_=false;
        for(int i=0;i<lanes;++i){
            if(!(Z[i]>1e-6f))continue;const double px=mx+zoom*X[i]/Z[i],py=my-zoom*Y[i]/Z[i];double best=9;const Piece* hit=nullptr;double at=0;
            for(unsigned short id:list){const Piece& p=piece[id];const double ax=px-p.x0,ay=py-p.y0,t=std::clamp((ax*p.dx+ay*p.dy)*p.back,0.,1.),qx=ax-p.dx*t,qy=ay-p.dy*t,q=qx*qx+qy*qy;if(q<best){best=q;hit=&p;at=t;}}
            if(!hit||best>=4)continue;const double inv=hit->i0+(hit->i1-hit->i0)*at,z=1/inv,range=z/Z[i];if(range*1e-6>=far[i])continue;
            const double foot=z/zoom,ramp=std::clamp((foot-thin0)/(thin1-thin0),0.,1.),wide=(std::sqrt(own*own/(foot*foot)+least*least)-own/foot)*ramp*ramp*(3-2*ramp),q=std::sqrt(best),a=tent(wide-q)-tent(-wide-q);if(a<=1e-5)continue;
            alpha[i]=float(a);{const double height=(hit->h0*hit->i0+(hit->h1*hit->i1-hit->h0*hit->i0)*at)*z,m=std::clamp((height-hit->base)*hit->per,0.,1.);red[i]=float(hit->a[0]+(hit->b[0]-hit->a[0])*m);green[i]=float(hit->a[1]+(hit->b[1]-hit->a[1])*m);blue[i]=float(hit->a[2]+(hit->b[2]-hit->a[2])*m);}any_=true;}
        if(!any_)return;
        F a;V light(0);std::memcpy(&a,alpha,sizeof a);std::memcpy(&light.x,red,sizeof red);std::memcpy(&light.y,green,sizeof green);std::memcpy(&light.z,blue,sizeof blue);
        color=sel(a>0.f,foliage::display(color*color*(1.f-a)+light*a),color);
    }
};
}
