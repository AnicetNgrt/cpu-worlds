#pragma once
#include "habitat-craft.hpp"
namespace peri::yard {
// Orthographic visibility in metres. A convex plate or pipe is projected
// analytically, including circular endcaps. Rasterise only the occupied
// portions of each row. Receiver coordinates remain independent of tiles.
struct SunField {
    Pt origin;
    Pt light=Pt{-.82,.34,-.085}.unit();
    Pt a=alongY.cp(light).unit(),b=light.cp(a);
    void aim(Pt n){
        light=n.unit();
        a=(std::abs(light.y)<.98?alongY:alongZ).cp(light).unit();
        b=light.cp(a);
    }
    std::unique_ptr<float[]> z;
    static constexpr int stripe=24;
    std::vector<std::vector<unsigned>> rows;
    struct Cut {int first,end;};
    double density=1.;
    int n=0;
    struct Point {double x,y,z;};
    Point project(Pt p)const{return {p.dp(a)*density,p.dp(b)*density,p.dp(light)};}
    Point transform(Pt p)const{
        auto q=project(p-origin);q.x+=.5*n;q.y+=.5*n;return q;
    }
    void plane(Point p,Point u,Point v,Cut cut){
        double det=u.x*v.y-u.y*v.x;
        if(std::abs(det)<.013)return;
        double inv=1./det;
        double slope=(u.z*v.y-v.z*u.y)*inv,rise=(v.z*u.x-u.z*v.x)*inv;
        double extent=std::abs(u.y)+std::abs(v.y);
        int y0=std::max(cut.first,int(std::ceil(p.y-extent)));
        int y1=std::min(cut.end-1,int(std::floor(p.y+extent)));
        for(int y=y0;y<=y1;++y){
            double dy=y-p.y;
            double lo=0.,hi=n-1.;
            auto bound=[&](Point q){
                if(std::abs(q.y)<1.e-10)return;
                double center=p.x+dy*(q.x/q.y),width=std::abs(det/q.y);
                lo=std::max(lo,center-width);
                hi=std::min(hi,center+width);
            };
            bound(u);bound(v);
            int xlo=int(std::ceil(lo)),xhi=int(std::floor(hi));
            if(xlo>xhi)continue;
            double start=p.z+dy*rise-p.x*slope;
            float* row=z.get()+y*n;
            for(int x=xlo;x<=xhi;++x)row[x]=std::max(row[x],float(start+slope*x));
        }
    }
    void curved(const Form& s,Point o,Point x,Point y,Point w,Cut cut){
        const bool ball=s.type==2;
        double ex=std::hypot(x.x,w.x),ey=std::hypot(x.y,w.y);
        auto u=s.u*(1./s.half.x),v=s.v*(1./s.half.y),f=s.w*(1./s.half.z);
        double h0=std::abs(y.y)+ey;
        int y0=std::max(cut.first,int(std::ceil(o.y-h0)));
        int y1=std::min(cut.end-1,int(std::floor(o.y+h0)));
        if(y0>y1)return;
        Pt I{a.dp(u)/density,a.dp(v)/density,a.dp(f)/density};
        Pt J{b.dp(u)/density,b.dp(v)/density,b.dp(f)/density};
        Pt D{light.dp(u),light.dp(v),light.dp(f)};
        double z1=D.y;
        if(!ball)D.y=0.;
        double inv=1./std::max(1.e-25,D.dp(D));
        double endInv=1./(std::abs(z1)>1.e-18?z1:1.e-18);
        for(int j=y0;j<=y1;j++){
            const double dy=j-o.y;
            double low=-1.,high=1.;
            if(std::abs(y.y)>.0001){
                double t=dy/y.y,h=ey/std::abs(y.y);
                low=std::max(low,t-h);high=std::min(high,t+h);
            }
            int xlo=std::max(0,int(std::ceil(o.x+std::min(y.x*low,y.x*high)-ex)));
            int xhi=std::min(n-1,int(std::floor(o.x+std::max(y.x*low,y.x*high)+ex)));
            float* row=z.get()+j*n;
            const Pt init=J*dy;
            for(int i=xlo;i<=xhi;i++){
                Pt P=init+I*(i-o.x);
                double mid=-D.dp(P)*inv;
                Pt closest=P+D*mid;
                double radial=1.-closest.x*closest.x-closest.z*closest.z;
                if(ball)radial-=closest.y*closest.y;
                if(radial<=0.)continue;
                double span=std::sqrt(radial*inv);
                double depth=mid+span;
                if(!ball){
                    const double cap=-P.y*endInv;
                    depth=std::min(depth,cap+std::abs(endInv));
                    if(depth<mid-span||depth<cap-std::abs(endInv))continue;
                }
                row[i]=std::max(row[i],float(o.z+depth));
            }
        }
    }
    void triangle(Point P,Point Q,Point R,Cut cut){
        auto delta=[](Point a,Point b){return Point{a.x-b.x,a.y-b.y,a.z-b.z};};
        Point u=delta(Q,P),v=delta(R,P);
        double det=u.x*v.y-u.y*v.x;
        if(std::abs(det)<.01)return;
        double inv=1./det;
        int y0=std::max(cut.first,int(std::ceil(std::min({P.y,Q.y,R.y}))));
        int y1=std::min(cut.end-1,int(std::floor(std::max({P.y,Q.y,R.y}))));
        int x0=std::max(0,int(std::ceil(std::min({P.x,Q.x,R.x}))));
        int x1=std::min(n-1,int(std::floor(std::max({P.x,Q.x,R.x}))));
        for(int y=y0;y<=y1;++y){
            float* dst=z.get()+n*y;
            for(int x=x0;x<=x1;++x){
                double a=(v.y*(x-P.x)-v.x*(y-P.y))*inv;
                double b=(-u.y*(x-P.x)+u.x*(y-P.y))*inv;
                if(a>=-1.e-7&&b>=-1.e-7&&a+b<=1.0000001)dst[x]=std::max(dst[x],float(P.z+a*u.z+b*v.z));
            }
        }
    }
    void hull(const Form& s,Cut slice){
        const auto& k=s.section;
        Point edge[2][8],end[2];
        constexpr int X[]={1,1,1,-1,-1,-1,-1,1};
        constexpr int Z[]={-1,1,1,1,1,-1,-1,-1};
        for(int i=0;i<2;++i){
            int d=i*2-1;
            Pt c=s.mid+s.v*(s.half.y*d)+s.u*(k.ox*s.half.x*d)+s.w*(k.oz*s.half.z*d);
            end[i]=transform(c);
            for(int j=0;j<8;++j){
                double cut=k.cut+k.dc*d;
                bool side=(j&2)==0;
                double x=k.x+k.dx*d-(side?0:cut),z=k.z+k.dz*d-(side?cut:0);
                edge[i][j]=transform(c+s.u*(X[j]*x*s.half.x)+s.w*(Z[j]*z*s.half.z));
            }
        }
        for(int j=0;j<8;++j){
            int h=(j+1)&7;
            for(int i=0;i<2;++i)triangle(end[i],edge[i][j],edge[i][h],slice);
            triangle(edge[0][j],edge[1][j],edge[1][h],slice);
            triangle(edge[0][j],edge[0][h],edge[1][h],slice);
        }
    }
    void draw(const Form& s,Cut cut){
        Point o=transform(s.mid);
        Point x=project(s.u*s.half.x),y=project(s.v*s.half.y),w=project(s.w*s.half.z);
        double sx=std::abs(x.x)+std::abs(y.x)+std::abs(w.x);
        double sy=std::abs(x.y)+std::abs(y.y)+std::abs(w.y);
        if(o.x+sx<0||o.y+sy<0||o.x-sx>=n||o.y-sy>=n||std::min(sx,sy)<.34)return;
        if(s.type==3){hull(s,cut);return;}
        if(s.type){
            if(s.type==1&&s.half.x*density<.39)return;
            curved(s,o,x,y,w,cut);return;
        }
        auto front=[&](Point normal,Point u,Point v){
            double sign=normal.z<0?-1.:1.;
            plane({o.x+normal.x*sign,o.y+normal.y*sign,o.z+normal.z*sign},u,v,cut);
        };
        front(x,y,w);front(y,w,x);front(w,x,y);
    }
    void build(const std::vector<Form>& scene,Pt offset,int side,double dots){
        n=side;density=dots;origin=offset;
        z=std::unique_ptr<float[]>(new float[size_t(n)*n]);
        rows.resize((n+stripe-1)/stripe);
        for(unsigned id=0;id<scene.size();++id){
            const auto& q=scene[id];
            if(q.type==1&&q.half.x*density<.39)continue;
            double cy=.5*n+(q.mid-origin).dp(b)*density;
            double ey=(q.half.x*std::abs(q.u.dp(b))+q.half.y*std::abs(q.v.dp(b))+q.half.z*std::abs(q.w.dp(b)))*density;
            if(ey<.339||cy+ey<0||cy-ey>=n)continue;
            if(n<1000){
                double cx=.5*n+(q.mid-origin).dp(a)*density;
                double ex=(q.half.x*std::abs(q.u.dp(a))+q.half.y*std::abs(q.v.dp(a))+q.half.z*std::abs(q.w.dp(a)))*density;
                if(ex<.339||cx+ex<0||cx-ex>=n)continue;
            }
            int top=std::max(0,int(std::floor(cy-ey-.001)))/stripe;
            int bot=std::min(n-1,int(std::ceil(cy+ey+.001)))/stripe;
            for(int j=top;j<=bot;j++)rows[j].push_back(id);
        }
    }
    void batch(const std::vector<Form>& scene,int j){
        Cut cut{stripe*j,std::min(n,stripe*(j+1))};
        std::fill(z.get()+cut.first*n,z.get()+cut.end*n,-1.e8f);
        for(unsigned k:rows[j])draw(scene[k],cut);
    }
    F visibility(V hit,V normal,F fallback=1.f)const{
        if(!z)return fallback;
        V offset=hit-V(origin.f());
        V A(a.f()),B(b.f()),L(light.f());
        F x=dot(offset,A)*float(density)+float(.5*n);
        F y=dot(offset,B)*float(density)+float(.5*n);
        auto covered=(x>0)&(y>0)&(x<n-1)&(y<n-1);
        if(!any(covered))return fallback;
        F i=lo(n-2,hi(0,floorF(x))),j=lo(n-2,hi(0,floorF(y)));
        I p=toI(j*n+i);
        const float gap=float(1./density);
        F incidence=hi(.13f,dot(normal,L));
        // Receiver-plane depth bias removes stair steps where an oblique
        // mirror is sampled on a discrete light-space grid.
        F slopeX=dot(normal,A)*gap/incidence;
        F slopeY=dot(normal,B)*gap/incidence;
        F h=dot(offset,L)+gap*(.206f+.105f/incidence);
        auto tap=[&](int u,int v){
            const auto* src=z.get()+u+v*n;
#ifdef __AVX512F__
            F top(_mm512_i32gather_ps(p,src,4));
#else
            F top(_mm512_i32gather_ps(src,p,4));
#endif
            F target=h+(x-i-u)*slopeX+(y-j-v)*slopeY;
            return sat(.5f+(target-top)*(2.91f/gap));
        };
        F s=mix(mix(tap(0,0),tap(1,0),x-i),mix(tap(0,1),tap(1,1),x-i),y-j);
        return sel(covered,s,fallback);
    }
};
}
