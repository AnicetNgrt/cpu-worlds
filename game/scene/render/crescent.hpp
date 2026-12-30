#pragma once
// Directional, linear irradiance from the four neighbouring planets and
// the annulus. Molecular transmission, cloud passage and terrain admission
// are independent terms. The diffuse sky fit already includes atmospheric
// in-scatter, so integrate only the unscattered body term here.
namespace peri::foliage {
struct Crescent {
    using Orbit=pelagic::Medium::Return;
    using D=::ephemeris::Vector;
    static constexpr int lanes=sizeof(F)/4;
    struct Dose {
        D normal{},through{},placed{};
        D axis[96],pre[96];
        int count=0;
        void add(D s,D d,D atmosphere,D cloud,D light){
            const double cos=std::max(0.,d.dot(normal));
            if(!(LandIncident::luma(cloud)>1.e-15))return;
            axis[count]=d;
            pre[count++]=cloud;
            through=through+cloud*cos;
            placed=placed+light*cos;

        }
    };
    Dose planet[2];
    static D point(V v){return LandIncident::band(v,0);}
    static V vec(D d){return LandIncident::v(d);}
    static double luma(V v){return LandIncident::luma(point(v));}
    static void put(V& v,int j,D d){v.x.v[j]=float(d.x);v.y.v[j]=float(d.y);v.z.v[j]=float(d.z);}
    static constexpr int samples=32;
    static F horizon(const geo::Frame& f,V d,F cosine,F spread,float above){
        V up(f.up);
        V offset=d-up*cosine;
        V tangent=offset*(1.f/sqrtF(hi(1.e-12f,dot(offset,offset))));
        F limit=-1;
        for(float t=1.5f;t<20000.f;t*=1.51f){
            // Include the curvature drop and the same continuous terrain
            // as an eye ray at that distance and angular support.
            F cone=hi(.03f,spread*(t*.32f));
            V p=tangent*t;
            auto land=geo::planetSurface<false,0>(f,p,F(t),cone);
            limit=hi(limit,(land.bed-above-.5f*t*t/f.r)*(1.f/t));
        }
        F edge=limit/sqrtF(1.f+sq(limit));
        return ease(sat(.5f+.5f*(cosine-edge)/hi(.0015f,spread)));
    }
    void solve(const geo::Frame& f,double time,float above){
        D n=D{f.up.x,f.up.y,f.up.z}.unit();
        V u=vec(n);
        auto& current=Orbit::get(time);
        double h=std::max(7790.,double(f.level)+above);
        V p=u*float(10.+h*1.e-6);
        auto& clear=radiometry::solar<0>();
        auto sky=geo::skylight::medium(0,{n.x,n.y,n.z},h,time);
        F z=float(std::max(0.,h-7790.)*1.e-6);
        for(auto& q:planet)q.normal=n;
        for(int index=1;index<4;++index){
            const auto& q=current.body[index];
            V site=q.center-p;
            F k=1.f/len(site);
            V center=site*k;
            F radius=q.radius*k;
            F key=-dot(center,q.key),phaseMain=Orbit::phase(key,radius);
            V source=q.white*phaseMain+q.orange*Orbit::phase(-dot(center,q.rim),radius);
            F target=dot(center,u);
            if(!any(target+radius>-.02f))continue;
            F area=1.f;
            for(unsigned bits=q.blockers;bits;bits&=bits-1){
                auto& other=current.body[__builtin_ctz(bits)];
                V offset=other.center-p;
                F j=1.f/len(offset),size=other.radius*j;
                F separation=len(center-offset*j);
                F fraction=sq(sat(size/radius))*ease(sat((size+radius-separation)/(2.f*lo(size,radius))));
                area=area*sel(j>k,1.f-fraction,F(1));
            }
            auto group=[&](int owner,V light,D axis,float opening,D x,D y){
                if(!(luma(light)>1.e-10))return;
                D dirs[samples];double weight[samples],sum=0.;
                for(int s=0;s<samples;++s){
                    double a=::ephemeris::tau*s*.381966011250105;
                    double r=std::sqrt((s+.5)/samples);
                    D v=(x*std::cos(a)+y*std::sin(a))*r;
                    double w;
                    dirs[s]=(axis+v*opening).unit();
                    {
                        const double m=std::sqrt(1.-r*r);
                        D outward=v-axis*m;
                        w=std::max(.0,outward.dot(point(q.key)))+.1*std::max(.0,outward.dot(point(q.rim)));
                    }
                    weight[s]=w;sum+=w;
                }
                if(sum<1.e-9)return;
                for(int j=0;j<samples;j+=lanes){
                    V d;F mass;
                    for(int i=0;i<lanes;++i){
                        put(d,i,dirs[j+i]);
                        mass.v[i]=float(weight[j+i]/sum);
                    }
                    F mu=dot(d,u);
                    if(!any(mu>0.f))continue;
                    V received=light*mass;
                    V gas=received*clear.light(z,mu);
                    F footprint=F(std::max(.001f,opening*.21f));
                    F t=-dot(sky.p,d);
                    V nearest=sky.p+d*t;F r2=dot(nearest,nearest);
                    F enter=hi(0.f,t+sqrtF(hi(0.f,sq(sky.R+sky.inner)-r2)));
                    F out=hi(enter,t+sqrtF(hi(0.f,sq(sky.R+sky.outer)-r2)));
                    F column=1,range=0;V fill(0);
                    sky.column(d,enter,out,footprint,fill,column,range);
                    V screened=gas*column;
                    V admitted=screened*horizon(f,d,mu,footprint,above);
                    for(int i=0;i<lanes;++i)if(mu.v[i]>0.f)
                        planet[owner].add(LandIncident::band(received,i),dirs[j+i],
                            LandIncident::band(gas,i),LandIncident::band(screened,i),LandIncident::band(admitted,i));
                }
            };
            D aim=point(center).unit();
            D x=(std::abs(aim.y)<.98?D{0,1,0}:D{1,0,0}).cross(aim).unit();
            group(1,source*(sq(k)*area),aim,radius.v[0],x,aim.cross(x));
        }
    }
};
}
