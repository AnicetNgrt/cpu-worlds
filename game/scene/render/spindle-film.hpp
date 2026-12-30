#pragma once
// Included in peri::lift after the resolved material shader. Distant
// parallel members cover disjoint pieces of the same detector. A nearest
// depth sample alone loses most of the cable, even with edge AA.
struct Ribbon {
    D shift;
    double r;
    int style;
};
struct Film {
    static constexpr int cw=32,ch=24;
    struct Tile {
        static constexpr int count=cw*ch;
        alignas(64) float r[count]{},g[count]{},b[count]{},a[count]{},t[count]{};
        void add(int i,double coverage,double d,D c){
            float w=float(coverage);
            // Inside a span, bands have already been clipped against
            // closer members. The end contributions of adjacent spans
            // partition the sample along their common major coordinate.
            r[i]+=float(c.x)*w;g[i]+=float(c.y)*w;b[i]+=float(c.z)*w;
            a[i]+=w;t[i]+=w*float(d*1.e-6);
        }
        void draw(int i,V& color,F& depth)const{
            auto load=[&](const float* v){F f;std::memcpy(&f.v,v+i,sizeof f.v);return f;};
            F opacity=load(a),z=load(t)/hi(opacity,1.e-18f);
            auto see=(opacity>0)&(z<depth);
            if(!any(see))return;
            V e(load(r),load(g),load(b));
            V merged=(color*color*hi(0,1-opacity)+e*(1/hi(1,opacity)));
            color=sel(see,sqrt3(merged),color);
            depth=sel(see&(opacity>.5f),z,depth);
        }
    };
    std::vector<std::unique_ptr<Tile>> tiles;
    unsigned active=0;
    explicit Film(int n):tiles(n){}
    inline void draw(int id,int x,int y,V& color,F& depth)const{
        if(const auto& block=tiles[id])block->draw((y%ch)*cw+(x%cw),color,depth);
    }
    // Average of clamp(x,0,1) over a linear ramp. Evaluate the constant
    // tails separately to keep the residual of a .00001 px strip.
    static double ramp(double a,double b){
        if(b<a)std::swap(a,b);
        if(a>=1.)return 1.;
        if(b<=0.)return 0.;
        if(a>=0.&&b<=1.)return .5*(a+b);
        double l=std::max(0.,a),h=std::min(1.,b);
        return (.5*(h-l)*(h+l)+std::max(0.,b-1.))/(b-a);
    }
    // Integral of a perspective trapezoid over square pixels. Choose
    // the longer projected axis so the two side functions stay bounded.
    template<class Scene>
    void record(Scene& view,D a,D b,D perpendicular,double low,double high,D c,double weight){
        D p=view.project(a),q=view.project(b),n=view.project(perpendicular);
        if(std::max(p.z,q.z)<tiny)return;
        if(p.z<tiny)p=p+(q-p)*((tiny-p.z)/(q.z-p.z));
        if(q.z<tiny)q=q+(p-q)*((tiny-q.z)/(p.z-q.z));
        const double f=view.zoom;
        const bool flip=std::abs(p.x*q.z-q.x*p.z)<std::abs(p.y*q.z-q.y*p.z);
        if(flip){std::swap(p.x,p.y);std::swap(q.x,q.y);std::swap(n.x,n.y);}
        double w=flip?view.cam.h:view.cam.w,h=flip?view.cam.w:view.cam.h;
        if(p.x*q.z>q.x*p.z)std::swap(p,q);
        const double x0=.5*w+f*p.x/p.z,x1=.5*w+f*q.x/q.z;
        if(x0>=w||x1<=0||x1-x0<=1.e-11)return;
        const double y0=.5*h+f*p.y/p.z,y1=.5*h+f*q.y/q.z;
        const double inv=1./(x1-x0);
        // Signed distance to the projected centreline, in metres along
        // the actual cross-section normal. This also handles off-axis
        // and diagonal cables without inflating the line width.
        if(std::abs(n.y)<1.e-10)return;
        if(n.y<0)std::swap(low,high);
        const double k=f/n.y;
        double al=y0+low*k/p.z,ah=y0+high*k/p.z;
        double bl=y1+low*k/q.z,bh=y1+high*k/q.z;
        if(std::min(al,bl)>=h||std::max(ah,bh)<=0)return;
        int first=int(std::max(0.,x0)),last=int(std::min(w,std::ceil(x1)));
        for(int x=first;x<last;++x){
            double l=std::max(double(x),x0),r=std::min(x+1.,x1);
            double u=(l-x0)*inv,v=(r-x0)*inv;
            double l0=al+(bl-al)*u,l1=al+(bl-al)*v;
            double h0=ah+(bh-ah)*u,h1=ah+(bh-ah)*v;
            double lo=std::min(l0,l1),hi=std::max(h0,h1);
            if(lo>=h||hi<=0)continue;
            int bottom=int(std::max(0.,lo)),end=int(std::min(h,std::ceil(hi)));
            double m=.5*(u+v);
            double z=1./((1.-m)/p.z+m/q.z);
            double d=z*std::sqrt(1.+((x+.5-.5*w)*(x+.5-.5*w)+
                     (.5*(lo+hi)-.5*h)*(.5*(lo+hi)-.5*h))/(f*f));
            for(int y=bottom;y<end;++y){
                double area=(r-l)*(ramp(h0-y,h1-y)-ramp(l0-y,l1-y));
                if(area<=0)continue;
                int px=flip?y:x,py=flip?x:y;
                int i=px/cw,j=py/ch;
                auto& slot=tiles[i+view.nx*j];
                if(!slot){
                    slot=std::make_unique<Tile>();++active;
                    view.used[j][i>>5]|=uint64_t(3)<<((2*i)&63);
                }
                slot->add((py%ch)*cw+px%cw,area*weight,d,c);
            }
        }
    }
    static inline D cross3(D a,D b){
        return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
    static D rgb(V c){return {c.x.v[0],c.y.v[0],c.z.v[0]};}
    // Solve the 1-D visibility problem in the normal plane of the
    // loaded tether. Keep the portion of every interval exposed between
    // the silhouettes of nearer ones. Its projected area multiplies
    // linear energy, never gamma-encoded brightness.
    template<class Scene>
    bool resolve(Scene& view,D a,D b,const Ribbon* beam,int count,double weight){
        D u=(b-a)*(1./(b-a).length());
        D v=a-u*a.dot(u);
        if(v.length()<64.)return false; // looking directly up the bore
        v=v*(1./v.length());
        const D n=cross3(u,v);
        struct Slice {double l,r,z;int type;};
        std::array<Slice,32> q;
        if(count>int(q.size()))return false;
        std::array<double,64> edges;
        for(int i=0;i<count;++i){
            auto& m=beam[i];
            double p=m.shift.dot(n);
            q[i]={p-m.r,p+m.r,m.shift.dot(v),m.style};
            edges[2*i]=p-m.r;edges[2*i+1]=p+m.r;
        }
        std::sort(edges.begin(),edges.begin()+2*count);
        const D mid=(a+b)*.5;
        const V d=packet(mid*(1./mid.length()));
        const float h=float(mid.y+view.eye.y);
        const auto keyPower=visibility(frame(key()),F(h));
        const auto fillPower=visibility(frame(sunlight()),F(h));
        for(int i=1;i<2*count;){
            const double l=edges[i-1];
            if(edges[i]-l<1.e-10){++i;continue;}
            auto first=[&](int index){
                int lead=-1;
                for(int j=0;j<count;++j)if(q[j].l<=edges[index-1]&&q[j].r>=edges[index]&&
                    (lead<0||q[j].z<q[lead].z))lead=j;
                return lead;
            };
            const int j=first(i);
            if(j<0){++i;continue;}
            while(i+1<2*count&&first(i+1)==j)++i;
            const double r=edges[i++];
            // Mean normal of the exposed chord. Integrate the repeating
            // joint pattern over a complete physical period.
            const double s=(l+r-q[j].l-q[j].r)/(q[j].r-q[j].l);
            Contact hit(0);
            hit.normal=packet(n*s-v*std::sqrt(std::max(0.,1.-s*s)));
            hit.range=F(1920.f);hit.style=F(float(q[j].type));
            V out=shade(hit,d,F(h),keyPower,fillPower);
            D energy=rgb(out*out);
            record(view,a,b,n,l,r,energy,weight);
        }
        return true;
    }
};
