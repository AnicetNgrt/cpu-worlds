// Reflected daylight is an integral over unresolved surface normals.
// Each visible facet contributes its projected area, Fresnel coefficient
// and joint masking of incident and outgoing paths. Store the integral,
// its angular centroid in the plane of incidence, and the angular width.
// The table depends on air/water index and slope statistics alone.
struct WaterLobe {
    F reflection,tilt,width;
    static constexpr int cols=64,rows=48;
    struct Slope {
        F low,f;
        explicit Slope(F sigma){
            const F y=sqrtF(sat(sigma/(1.f+sigma)))*float(rows-1);
            low=lo(float(rows-2),floorF(y));
            f=y-low;
        }
        F read(const float* q)const{
            const I i=toI(low);
#ifdef __AVX512F__
            return mix(F(_mm512_i32gather_ps(i,q,4)),F(_mm512_i32gather_ps(i,q+1,4)),f);
#else
            return mix(F(_mm512_i32gather_ps(q,i,4)),F(_mm512_i32gather_ps(q+1,i,4)),f);
#endif
        }
    };
    struct Table {
        alignas(64) float r[cols*rows],s[cols*rows],t[cols*rows];
        alignas(64) float diffuse[rows];
        double reflect(double cosine,int row)const{
            const double x=std::sqrt(std::clamp(cosine,0.,1.))*(cols-1);
            const int i=std::min(int(x),cols-2);
            const float* p=r+row*cols;
            return p[i]+(p[i+1]-p[i])*(x-i);
        }
        static double fresnel(double c){
            const auto square=[](double x){return x*x;};
            const double b=std::sqrt(.4375+.5625*c*c);
            return .5*(square((.75*c-b)/(.75*c+b))+square((c-.75*b)/(c+.75*b)));
        }
        // Integral of positive projected Gaussian slopes, divided
        // into the projected macro area. This is Smith's G1.
        static double visible(double cosine,double sigma){
            if(cosine<=0.)return 0.;
            const double w=sigma*std::sqrt(std::max(0.,1.-cosine*cosine));
            if(cosine>=6*w)return 1.;
            const double a=cosine/w;
            return a/(.5*a*(1+std::erf(a*.7071067811865475))+.3989422804014327*std::exp(-.5*a*a));
        }
        Table(){
            constexpr int count=384;
            double X[count],Y[count];
            for(int i=0;i<count;++i){
                // Equal-probability annuli, with both transverse signs
                // paired by symmetry. Midpoint radii never hit log(0).
                const double r=std::sqrt(-2.*std::log((i+.5)/count));
                const double p=i*2.39996322972865332;
                X[i]=r*std::cos(p);Y[i]=r*std::sin(p);
            }
            for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
                int j=y*cols+x;
                const double u=double(x)/(cols-1),v=double(y)/(rows-1);
                const double co=u*u,so=std::sqrt(std::max(0.,1.-co*co));
                if(!y){r[j]=float(fresnel(co));s[j]=t[j]=0;continue;}
                const double sigma=(v*v)/std::max(1.e-6,1.-v*v);
                const double view=visible(co,sigma);
                double area=0,light=0,first=0,second=0;
                for(int i=0;i<count;++i){
                    const double a=sigma*X[i],b=sigma*Y[i],projected=co+so*a;
                    if(projected<=0)continue;
                    area+=projected;
                    const double d=1.+a*a+b*b;
                    const double twice=2.*projected/d,ci=twice-co;
                    if(ci<=0)continue;
                    const double incident=visible(ci,sigma);
                    const double shadow=incident/(view+incident-view*incident);
                    const double w=projected*fresnel(projected/std::sqrt(d))*shadow;
                    const double elevation=std::atan2(ci,so-twice*a);
                    light+=w;first+=w*elevation;second+=w*elevation*elevation;
                }
                r[j]=float(light/area);
                const double centre=light>0?first/light:std::asin(co);
                s[j]=float(so>0?std::tan(centre-std::asin(co))/so:0.);
                t[j]=float(light>0?std::sqrt(std::max(0.,second/light-centre*centre)):0.);
            }
            for(int y=0;y<rows;++y){
                double sum=0;
                for(int x=0;x<cols-1;++x){
                    const double a=double(x)/(cols-1),b=double(x+1)/(cols-1);
                    const double h=a*a,k=b*b;
                    const double c=(2./3.)*(k*k+k*h+h*h)/(h+k);
                    sum+=(k*k-h*h)*(1.-reflect(c,y));
                }
                diffuse[y]=float(sum);
            }
        }
    };
    static const Table& data(){static const Table t;return t;}
    struct Access {
        F u,v;
        I index;
        Access(F cosine,const Slope& y){
            const F x=sqrtF(sat(cosine))*float(cols-1);
            const F a=lo(float(cols-2),floorF(x));
            index=toI(a+y.low*cols);u=x-a;v=y.f;
        }
        F read(const float* q)const{
            auto at=[&](int i)->F{
#ifdef __AVX512F__
                return _mm512_i32gather_ps(index,q+i,4);
#else
                return _mm512_i32gather_ps(q+i,index,4);
#endif
            };
            return mix(mix(at(0),at(1),u),mix(at(cols),at(cols+1),u),v);
        }
    };
    WaterLobe(F cosine,const Slope& slope,F aperture){
        const auto& table=data();
        const Access site(cosine,slope);
        reflection=site.read(table.r);tilt=site.read(table.s);
        width=sqrtF(sq(site.read(table.t))+sq(aperture)*(1.f/12.f));
    }
    static F through(F cosine,const Slope& slope){return 1.f-Access(cosine,slope).read(data().r);}
    static F diffuse(const Slope& slope){return slope.read(data().diffuse);}
    V centre(V ray,V normal,F cosine)const{
        return norm(ray+(normal-ray*cosine)*tilt);
    }
};
