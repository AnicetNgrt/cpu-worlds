#include "sea-response.hpp"
// A receiver sees one hemisphere of transported radiance. Its angular
// coordinates do not depend on either star or on the camera bearing.
// Retain the emitted power and transmission separately, so a clear
// opening in a foreground layer still passes light from the far one.
struct SeaArc {
    static constexpr int width=48,height=18,bands=5;
    static constexpr int packets=width*height/lanes;
    static constexpr int pitch=width+1,rows=height+1,page=pitch*rows;
    static constexpr double turn=shadeworld::tau;
    static constexpr double angular=turn/(8.*height);
    static_assert(width%lanes==0);
    using Beam=footprint::Layer<float,float>;
    using Collect=footprint::Integral<Beam,float>;
    struct Sample {Beam red,green,blue;};
    struct Axis {
        D east,north,zenith;
        explicit Axis(D n,bool polar=false):zenith(n){
            const D pole=polar||std::abs(n.y)>.999?D{1,0,0}:D{0,1,0};
            east=pole.cross(n).unit();north=n.cross(east);
        }
        D direction(double x,double y)const{
            const double a=(x+.5)*turn/width,b=elevation(y+.5);
            return zenith*std::sin(b)+(east*std::cos(a)+north*std::sin(a))*std::cos(b);
        }
    };
    static double elevation(double y){
        const double t=y/height;
        return (.125*turn)*(t+t*t);
    }
    struct Grid {
        Sample rays[height][width];
        void sample(const Weather& atmosphere,D axis,int k,bool polar=false){
            const Axis chart(axis,polar);
            const int i=k/(width/lanes),first=k*lanes%width;
            Collect r[lanes]{},g[lanes]{},b[lanes]{};
            // Each parent is an integral of actual pencil rays. Using a
            // prefiltered beam at each quadrature point would count the
            // aperture twice, including in the weather density selector.
            for(int y=0;y<2;++y){
                const double low=elevation(i+.5*y),high=elevation(i+.5*y+.5);
                const float area=float((std::sin(high)-std::sin(low))*(turn/(2*width)));
                for(int x=0;x<2;++x){
                    V d(0.f);
                    for(int j=0;j<lanes;++j){
                        const D q=chart.direction(first+j+x*.5-.25,i+y*.5-.25);
                        d.x.v[j]=float(q.x);d.y.v[j]=float(q.y);d.z.v[j]=float(q.z);
                    }
                    V light(0.f),pass(1.f);
                    atmosphere.apply(d,128.f,0.f,light,0.f,nullptr,nullptr,0,0,1.f,0.f,nullptr,&pass);
                    light=energy(light);
                    for(int j=0;j<lanes;++j){
                        r[j]=r[j]+footprint::integrate(Beam{light.x.v[j],pass.x.v[j]},area);
                        g[j]=g[j]+footprint::integrate(Beam{light.y.v[j],pass.y.v[j]},area);
                        b[j]=b[j]+footprint::integrate(Beam{light.z.v[j],pass.z.v[j]},area);
                    }
                }
            }
            for(int j=0;j<lanes;++j)rays[i][first+j]={r[j].value(),g[j].value(),b[j].value()};
        }
    };
    // Incident flux is weighted by the cosine of the entering ray.
    // Normalize separately per wavelength. The dielectric is the same
    // on both legs, with the same resolved and unresolved wave slopes.
    struct Incoming {
        alignas(64) float r[WaterLobe::rows],g[WaterLobe::rows],b[WaterLobe::rows];
        explicit Incoming(const Grid& field){
            const auto& table=WaterLobe::data();
            D energy[height]{},total{};double mu[height];
            for(int y=0;y<height;++y){
                const double a=std::sin(elevation(y)),b=std::sin(elevation(y+1));
                mu[y]=(2./3.)*(b*b+a*b+a*a)/(a+b);
                D ring{};
                for(const auto& leaf:field.rays[y])ring=ring+D{leaf.red.power,leaf.green.power,leaf.blue.power};
                energy[y]=ring*(b*b-a*a);total=total+energy[y];
            }
            for(int j=0;j<WaterLobe::rows;++j){
                D passed{};
                for(int y=0;y<height;++y)passed=passed+energy[y]*(1.-table.reflect(mu[y],j));
                auto ratio=[&](double p,double q){return q>0?float(p/q):table.diffuse[j];};
                r[j]=ratio(passed.x,total.x);g[j]=ratio(passed.y,total.y);b[j]=ratio(passed.z,total.z);
            }
        }
        V apply(const WaterLobe::Slope& slope)const{return V(slope.read(r),slope.read(g),slope.read(b));}
    } entering;
    // Solid-angle cells have different area near the zenith. Convolve
    // every width directly from the same angular leaves. The spatial
    // support of a reflected direction is a projected normal truncated
    // at the actual horizon. A finite residual weight represents an
    // unobscured view even if the opaque power at that location is zero.
    struct Tap{int x,y;float weight;};
    struct Kernels {
        std::vector<Tap> row[bands][rows];
        Kernels(){
            const Axis chart(D{1,0,0});
            for(int k=0;k<bands;++k)for(int i=0;i<rows;++i){
                auto& taps=row[k][i];
                if(k==0&&i<height){taps.push_back({0,i,1.f});continue;}
                const double sigma=angular*(1<<std::max(0,k-1));
                const D axis=i==height?chart.zenith:chart.direction(0,i);
                const double altitude=i==height?.25*turn:elevation(i+.5);
                const D transverse=chart.direction(0,0).cross(chart.zenith).unit();
                const D vertical=transverse.cross(axis);
                // Across the incidence plane a reflected direction is
                // compressed by the facet cosine. Include the slope
                // variance over the angular footprint at grazing.
                const double side=sigma*std::min(1.,std::hypot(std::sin(altitude),sigma));
                for(int y=0;y<height;++y){
                    const double area=(std::sin(elevation(y+1))-std::sin(elevation(y)))*turn/width;
                    for(int x=0;x<width;++x){
                        const D p=chart.direction(x,y);
                        const double da=std::atan2(p.scalar(vertical),p.scalar(axis))/sigma;
                        const double db=std::asin(std::clamp(p.scalar(transverse),-1.,1.))/side;
                        const double weight=std::exp(-.5*(da*da+db*db));
                        if(weight>5.960464477539063e-8)taps.push_back({x,y,float(area*weight)});
                    }
                }
            }
        }
    };
    Vec up,east,north;
    struct Spectrum {
        alignas(64) float r[page*bands],g[page*bands],b[page*bands];
        void put(int i,float x,float y,float z){r[i]=x;g[i]=y;b[i]=z;}
    } source,through;
    std::unique_ptr<SeaArc> cap;
    float polar=0;
    SeaArc(D axis,const Grid& field,const Grid* extra=nullptr):entering(field){
        const Axis chart(axis,extra==&field);
        if(extra&&extra!=&field){
            const double u=std::clamp((std::abs(axis.y)-.981)/.018,0.,1.);
            polar=float(u*u*(3-2*u));
            cap=std::make_unique<SeaArc>(axis,*extra,extra);
        }
        up=axis.single();east=chart.east.single();north=chart.north.single();
        static const Kernels kernels;
        for(int k=0;k<bands;++k)for(int y=0;y<rows;++y)for(int x=0;x<=width;++x){
            Collect r{},g{},b{};
            for(auto& q:kernels.row[k][y]){
                const int c=q.x+x;
                const auto& a=field.rays[q.y][c>=width?c-width:c];
                r=r+footprint::integrate(a.red,q.weight);
                g=g+footprint::integrate(a.green,q.weight);
                b=b+footprint::integrate(a.blue,q.weight);
            }
            const auto red=r.value(),green=g.value(),blue=b.value();
            const int i=k*page+y*pitch+x;
            source.put(i,red.power,green.power,blue.power);
            through.put(i,red.clear,green.clear,blue.clear);
        }
    }
    // A circular chart has a duplicated end column. The pole owns one
    // common value. Both coordinates interpolate through their joins.
    struct Lookup{
        F id,a,b,c;
        Lookup(const SeaArc& field,V ray,F widthN){
            const F u=dot(ray,V(field.east)),v=dot(ray,V(field.north)),z=sat(dot(ray,V(field.up)));
            const F x=absF(u),y=absF(v),r=lo(x,y)/hi(1.e-12f,hi(x,y)),r2=sq(r);
            F p=r*(.999866f+r2*(-.3302995f+r2*(.180141f+r2*(-.085133f+r2*.0208351f))));
            p=sel(y>x,float(.25*turn)-p,p);
            p=sel(u<0,float(.5*turn)-p,p);
            p=sel(v<0,float(turn)-p,p);
            const F pos=frac(p*float(1./turn)-float(.5/width))*width;
            const F h=float(turn*.25)-sqrtF(1-z)*(1.5707288f+z*(-.2121144f+z*(.074261f-.0187293f*z)));
            const F elev=(sqrtF(1.f+float(32./turn)*h)-1.f)*(.5f*height)-.5f;
            const F level=hi(0.f,lo(float(height),elev+sat(elev-float(height-1))));
            const F span=widthN*float(1./angular);
            const F idx=sat(span)+sat(span-1.f)+sat((span-2.f)*.5f)+sat((span-4.f)*.25f);
            const F left=lo(float(width-1),floorF(pos)),low=lo(float(height-1),floorF(level));
            const F entry=lo(float(bands-2),floorF(idx));
            a=pos-left;b=level-low;c=idx-entry;
            id=left+low*float(pitch)+entry*float(page);
        }
        V read(const Spectrum& s)const{
            auto at=[&](F cell){
                const I index=toI(cell);
                auto unit=[&](const float* f)->F{
#ifdef __AVX512F__
                    return _mm512_i32gather_ps(index,f,4);
#else
                    return _mm512_i32gather_ps(f,index,4);
#endif
                };
                return V(unit(s.r),unit(s.g),unit(s.b));
            };
            auto line=[&](F cell){return mix(at(cell),at(cell+1.f),a);};
            auto face=[&](F cell){return mix(line(cell),line(cell+float(pitch)),b);};
            return mix(face(id),face(id+float(page)),c);
        }
    };
    V incident(const WaterLobe::Slope& slope)const{
        const V v=entering.apply(slope);
        return cap?mix(v,cap->entering.apply(slope),F(polar)):v;
    }
    inline V specular(V ray,F widthN)const{
        const V v=Lookup(*this,ray,widthN).read(source);
        return cap?mix(v,Lookup(*cap,ray,widthN).read(cap->source),F(polar)):v;
    }
    inline V specular(V projection,V ray,F widthN,F elevation)const{
        const F blend=sat(hi((elevation-7793.f)/(11100.f-7793.f),(7793.f-elevation)/(7793.f-5400.f)));
        return mix(specular(ray,widthN),projection,blend);
    }
    inline footprint::Layer<V,V> layer(V ray,F widthN)const{
        const Lookup q(*this,ray,widthN);
        const footprint::Layer<V,V> primary{q.read(source),q.read(through)};
        if(!cap)return primary;
        const Lookup p(*cap,ray,widthN);
        return {mix(primary.power,p.read(cap->source),F(polar)),
                mix(primary.clear,p.read(cap->through),F(polar))};
    }
};
