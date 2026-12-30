#pragma once
// cut.hpp   PERI_SHARE_CUT=1: the strip does not wait for its last rectangles. The gateway names them (kind cut); each takes the pixels of the picture before, full size, turned to where they belong now.
// Without the switch nothing here acts and every byte sent is as before. With it, but without the message, only the picture before is remembered.
// Refused, so the rectangle is waited for as ever: another place of the eye, a strip that was not this one in the picture before, pixels that were old already, pixels from outside the strip, places where something moved.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>
namespace cut {
inline bool enabled(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE_CUT");return v&&v[0]=='1'&&!v[1];}();return on;}
constexpr unsigned cw=16,ch=8;                                // cells in which old and moving places are remembered
constexpr double step=3e-8;                                   // 3 cm, in units of 1000 km: the same place of the eye
struct View {
    double eye[3]{},pos[3]{},f[3]{},r[3]{},u[3]{},focal=1,mx=0,my=0;int body=-2;
    template<class C> static View of(const C& c){
        View v;const auto put=[](double* d,const auto& p){d[0]=p.x;d[1]=p.y;d[2]=p.z;};
        put(v.pos,c.pos);put(v.f,c.forward);put(v.r,c.right);put(v.u,c.up);for(int k=0;k<3;++k)v.eye[k]=c.nearEye[k];
        v.focal=.5*c.h/c.tanHalf;v.mx=.5*c.w;v.my=.5*c.h;v.body=c.nearBody;return v;
    }
    bool here(const View& o)const{
        if(body!=o.body)return false;
        const double* a=body>=0?eye:pos;const double* b=body>=0?o.eye:o.pos;
        return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])<=step;
    }
    bool same(const View& o)const{return here(o)&&focal==o.focal&&!std::memcmp(f,o.f,sizeof f)&&!std::memcmp(r,o.r,sizeof r)&&!std::memcmp(u,o.u,sizeof u);}
};
// Where a point of the picture now was in the picture before: turning and zooming only, exact.
struct Turn {
    double a[3][3];bool same=false;
    Turn(const View& now,const View& old):same(now.same(old)){
        const double* axis[3]={old.r,old.u,old.f};
        for(int k=0;k<3;++k){
            const double x=dot(axis[k],now.r)/now.focal,y=-dot(axis[k],now.u)/now.focal,z=dot(axis[k],now.f)-now.mx*x-now.my*y;
            a[k][0]=x;a[k][1]=y;a[k][2]=z;}
        for(int k=0;k<3;++k){a[0][k]=old.focal*a[0][k]+old.mx*a[2][k];a[1][k]=-old.focal*a[1][k]+old.my*a[2][k];}
    }
    static double dot(const double* p,const double* q){return p[0]*q[0]+p[1]*q[1]+p[2]*q[2];}
    bool at(double x,double y,double& X,double& Y)const{
        if(same){X=x;Y=y;return true;}
        const double z=a[2][0]*x+a[2][1]*y+a[2][2];if(z<=1e-6)return false;
        X=(a[0][0]*x+a[0][1]*y+a[0][2])/z;Y=(a[1][0]*x+a[1][1]*y+a[1][2])/z;return true;
    }
};
// A rectangle of the strip; data = its pixels of the picture before (Y, U, V without gaps), once it was not waited for.
struct Kept {unsigned x=0,y=0,w=0,h=0;std::vector<uint8_t> data;};
// One strip's picture before. Belongs to the strip's encoder and goes with it.
struct Past {
    std::mutex gate;
    uint32_t id=0;                                            // the order it was drawn for; 0 = none that can be used
    unsigned x=0,y=0,w=0,h=0;                                 // the strip in the whole picture
    View view,now;
    std::vector<uint8_t> pix;                                 // Y, U, V without gaps
    std::vector<uint8_t> old,moving;                          // per cell: 1 = its pixels are not of picture id; pictures it is still taken as moving
    unsigned across()const{return w/cw;}
    // Before a strip is drawn: what the encoder's picture still holds.
    template<class Image> void keep(const Image& m,const View& v,unsigned X,unsigned Y,unsigned W,unsigned H){
        std::lock_guard l(gate);now=v;if(X!=x||Y!=y||W!=w||H!=h){id=0;x=X;y=Y;w=W;h=H;old.assign(size_t(w/cw)*((h+ch-1)/ch),0);moving=old;}
        if(!id)return;
        pix.resize(size_t(w)*h*3/2);uint8_t* to=pix.data();
        for(int k=0;k<3;++k){const unsigned d=k?2:1;for(unsigned r=0;r<h/d;++r,to+=w/d)std::memcpy(to,m.plane[k]+size_t(r)*m.i_stride[k],w/d);}
    }
    // The pixels of a rectangle (inside the strip, px py from its corner) as the picture before shows them. Called with the gate held.
    bool piece(const Turn& t,unsigned px,unsigned py,unsigned pw,unsigned ph,std::vector<uint8_t>& out)const{
        if(!id||pix.empty()||px+pw>w||py+ph>h)return false;
        for(unsigned r=py/ch;r*ch<py+ph;++r)for(unsigned c=px/cw;c*cw<px+pw;++c)if(moving[r*across()+c])return false;
        out.resize(size_t(pw)*ph*3/2);uint8_t* to=out.data();
        if(t.same){
            for(unsigned r=py/ch;r*ch<py+ph;++r)for(unsigned c=px/cw;c*cw<px+pw;++c)if(old[r*across()+c])return false;
            size_t base=0;for(int k=0;k<3;++k){const unsigned d=k?2:1;for(unsigned r=0;r<ph/d;++r,to+=pw/d)std::memcpy(to,pix.data()+base+size_t(py/d+r)*(w/d)+px/d,pw/d);base+=size_t(w/d)*(h/d);}
            return true;
        }
        for(unsigned r=0;r<ph;++r)for(unsigned c=0;c<pw;++c){
            double X,Y;if(!t.at(x+px+c+.5,y+py+r+.5,X,Y))return false;
            X-=x;Y-=y;if(X<0||Y<0||X>=w||Y>=h)return false;
            const unsigned a=unsigned(X),b=unsigned(Y);if(const size_t q=size_t(b/ch)*across()+a/cw;old[q]||moving[q])return false;
            *to++=pix[size_t(b)*w+a];
        }
        const uint8_t *U=pix.data()+size_t(w)*h,*V=U+size_t(w)*h/4;uint8_t* v=to+size_t(pw)*ph/4;
        for(unsigned r=0;r<ph/2;++r)for(unsigned c=0;c<pw/2;++c){
            double X,Y;if(!t.at(x+px+2*c+1.,y+py+2*r+1.,X,Y))return false;
            const unsigned a=unsigned(std::clamp(X-x,0.,w-1.))/2,b=unsigned(std::clamp(Y-y,0.,h-1.))/2;
            *to++=U[size_t(b)*(w/2)+a];*v++=V[size_t(b)*(w/2)+a];
        }
        return true;
    }
    // After the strip was encoded: which places are old now, and where the new pixels are not where turning alone would put them.
    // stale: rectangles {x,y,w,h} in the strip that kept old pixels.
    template<class Image> void done(uint32_t order,const Image& m,const std::vector<std::array<unsigned,4>>& stale){
        std::lock_guard l(gate);const bool known=id&&!pix.empty()&&view.here(now);std::vector<uint8_t> next(old.size(),0);
        for(const auto& s:stale)for(unsigned r=s[1]/ch;r*ch<s[1]+s[3];++r)for(unsigned c=s[0]/cw;c*cw<s[0]+s[2];++c)next[r*across()+c]=1;
        if(known){
            const Turn t(now,view);std::vector<uint8_t> go(moving.size(),0);
            for(unsigned r=0;r<moving.size()/across();++r)for(unsigned c=0;c<across();++c){
                const size_t q=size_t(r)*across()+c;double X,Y;unsigned was=0;
                if(t.at(x+c*cw+8.,y+r*ch+4.,X,Y)&&X>=x&&Y>=y&&X<x+w&&Y<y+h)was=moving[size_t((Y-y)/ch)*across()+size_t((X-x)/cw)];
                if(next[q]){go[q]=uint8_t(was);continue;}      // nothing new seen here
                unsigned sum=0,n=0;
                for(unsigned k=0;k<16;++k){
                    const unsigned px=c*cw+(k%8)*2+(k/8),py=r*ch+(k*5+k/8)%8;if(py>=h||!t.at(x+px+.5,y+py+.5,X,Y))continue;
                    const int a=int(std::floor(X-x)),b=int(std::floor(Y-y));if(a<1||b<1||a+1>=int(w)||b+1>=int(h))continue;
                    const int v=m.plane[0][size_t(py)*m.i_stride[0]+px];int least=255;
                    if(t.same)least=std::abs(v-pix[size_t(b)*w+a]);
                    else for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j)least=std::min(least,std::abs(v-pix[size_t(b+i)*w+a+j]));
                    sum+=unsigned(least);++n;
                }
                go[q]=n&&sum>3*n?6:uint8_t(was?was-1:0);
            }
            // A body moves on into the cells beside it.
            moving=go;for(unsigned r=0;r<moving.size()/across();++r)for(unsigned c=0;c<across();++c)if(go[r*across()+c]==6)
                for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j){const int a=int(c)+j,b=int(r)+i;if(a>=0&&b>=0&&a<int(across())&&size_t(b)*across()+a<moving.size())moving[size_t(b)*across()+a]=std::max<uint8_t>(moving[size_t(b)*across()+a],5);}
        }else std::fill(moving.begin(),moving.end(),0);
        old.swap(next);id=order;view=now;
    }
};
}
