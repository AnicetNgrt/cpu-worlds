// Included inside TreeRange. Enclose the occupied shell in a narrow
// detector cone before generating any individual stem. The row walks
// below keep the chart's (axis,j,i) order and its original shard key.
struct Scope {
    static constexpr double R=planets[0][0]*1.e6;
    struct Span {
        int begin=1<<28, end=-(1<<28);
        void include(int lo,int hi){
            begin=std::min(begin,lo);end=std::max(end,hi);
        }
    };
    struct Pair {Span walks[2];};
    std::vector<Pair> rows;
    int first=0,lo=1,hi=0;
    bool enabled=false;
    Pair row(int j,int il,int ir)const{
        Pair p;
        if(!enabled){
            p.walks[0]={il,ir};
            return p;
        }
        p=rows[j-first];
        // The inner sphere can split one ray's altitude support. Keep
        // both possible intersections and avoid double-visiting a root.
        Span& a=p.walks[0];Span& b=p.walks[1];
        if(a.begin>b.begin)std::swap(a,b);
        for(auto& q:p.walks){
            q.begin=std::max(il,q.begin);q.end=std::min(ir,q.end);
        }
        if(a.end>=b.begin-1){a.end=std::max(a.end,b.end);b=Span{};}
        return p;
    }
    void plan(const Garden& g,const Camera& c,const double* eye,double range,
              int i,int j,int firstRow,int lastRow,const Inhabited& shell){
        // The PSF support plus both light capsules project inside the
        // same 244 m side allowance as the final altitude-interval test.
        // 384 m encloses its diagonal plus float camera roundoff.
        const double tx=c.tanHalf*c.w/c.h;
        double l=g.columnsClipped?g.leftLimit:tx,r=g.columnsClipped?g.rightLimit:tx;
        double u=g.upper,d=g.lower;
        double x=.5*(r-l),y=.5*(u-d);
        auto v=[](Vec p,int k){return k==0?p.x:k==1?p.y:p.z;};
        double axis[3],A=0.,B=0.,C=0.;
        for(int k=0;k<3;++k){
            axis[k]=v(c.forward,k)+x*v(c.right,k)+y*v(c.up,k);
            A+=axis[k]*axis[k];B+=eye[k]*axis[k];C+=eye[k]*eye[k];
        }
        double bias=std::abs(dot3(c.right,c.right)-1.f)+std::abs(dot3(c.up,c.up)-1.f)+
           std::abs(dot3(c.forward,c.forward)-1.f)+std::abs(dot3(c.right,c.up))+
           std::abs(dot3(c.right,c.forward))+std::abs(dot3(c.up,c.forward));
        double cone=.5*std::hypot(l+r,u+d)*(1.+bias)+2.*bias+2.e-6;
        if(bias>1.e-5||cone>.2||A<.99||A>1.06)return;
        enabled=true;
        const double T=range+384.;
        // p(t)=eye+t*(forward+x*right+y*up). A candidate at axial
        // depth t is no farther than e(t)=384+cone*t from p(t).
        // Intersect |p(t)|^2 with both squared moving radii. Removing
        // the inner open interval leaves at most two ordered intervals.
        const double a=A-cone*cone;
        auto interval=[&](double radius,double slope,double& near,double& far){
            const double b=B-radius*slope, c=C-radius*radius;
            const double v=b*b-a*c;
            if(v<0.)return false;
            const double s=std::sqrt(v);
            near=(-b-s)/a;far=(-b+s)/a;
            return true;
        };
        double n,f;
        if(!interval(R+shell.top+384.,cone,n,f))return;
        n=std::max(0.,n);f=std::min(T,f);
        if(n>f)return;
        auto image=[&](double t){
            double s=R/std::sqrt(C+t*(2.*B+t*A));
            return std::pair<double,double>{(eye[i]+t*axis[i])*s,(eye[j]+t*axis[j])*s};
        };
        // Restrict row storage as well as iteration. The derivative
        // of a coordinate of the normalized ray has a linear numerator.
        // On [n,f] it changes sign at most once.
        double small=image(n).second,large=image(f).second;
        if(small>large)std::swap(small,large);
        double slope=axis[j]*B-eye[j]*A;
        if(slope!=0.){
            double t=(eye[j]*B-axis[j]*C)/slope;
            if(t>n&&t<f){
                double extremum=image(t).second;
                small=std::min(small,extremum);large=std::max(large,extremum);
            }
        }
        auto margin=[&](double t){
            double extra=386.+cone*t;
            return extra*R/std::min(R,R+shell.bottom-extra);
        };
        double spread=margin(f)+width;
        firstRow=std::max(firstRow,int(std::floor((small-spread)/width)));
        lastRow=std::min(lastRow,int(std::floor((large+spread)/width)));
        if(firstRow>lastRow)return;
        first=firstRow;
        rows.resize(lastRow-firstRow+1);
        // The map R*p/|p| contracts distances outside R. For a chord
        // shorter than 1536 m its departure from the linearly sampled
        // centre is under one metre (|d²/dt²| < 7/R). Expand each
        // endpoint by e(t) and enclose the entire chord in row strips.
        auto trace=[&](double start,double stop,int k){
            if(start>stop)return;
            auto p=image(start);
            for(;;){
                double t=std::min(start+1536.,stop);
                auto q=image(t);
                double halo=margin(t);
                int y0=std::max(firstRow,int(std::floor((std::min(p.second,q.second)-halo)/width)));
                int y1=std::min(lastRow,int(std::floor((std::max(p.second,q.second)+halo)/width)));
                lo=std::min(lo,y0);hi=std::max(hi,y1);
                double slope=q.second-p.second;
                for(int y=y0;y<=y1;++y){
                    double x1=p.first,x2=q.first;
                    if(std::abs(slope)>1.e-4){
                        double dv=(y+.5)*width-p.second;
                        double m=std::clamp((dv-halo)/slope,0.,1.);
                        double n=std::clamp((dv+halo)/slope,0.,1.);
                        x1=p.first+(q.first-p.first)*m;
                        x2=p.first+(q.first-p.first)*n;
                    }
                    int i0=int(std::floor((std::min(x1,x2)-halo)/width));
                    int i1=int(std::floor((std::max(x1,x2)+halo)/width));
                    rows[y-first].walks[k].include(i0,i1);
                }
                if(t>=stop)break;
                p=q;start=t;
            }
        };
        double p,q;
        // Every point in the detector cone is hidden once the entire
        // cone has gone below the datum. The outer world is separated
        // by solid terrain or open ocean above this radius.
        double hidden,exit;
        const bool blocked=interval(R-384.,-cone,hidden,exit)&&hidden>0.&&exit-hidden>1.;
        lo=lastRow+1;hi=firstRow-1;
        if(interval(R+shell.bottom-384.,-cone,p,q)){
            trace(n,std::min(f,p),0);
            if(!blocked)trace(std::max(n,q),f,1);
        }else trace(n,f,0);
    }
};
