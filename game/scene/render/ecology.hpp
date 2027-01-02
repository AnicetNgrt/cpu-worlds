// Within peri::geo. Fractional area occupied after four-season growth,
// litter turnover and disturbance. Terrestrial irradiance consumes these
// same fractions from the upper atmosphere down to individual stems.
namespace ecology {
using biosphere::ready;
template<class T> struct Pools {
    T conifer,deciduous,humid,savanna,grass,tundra,scrub,sedges;
    T tree()const{return conifer+deciduous+humid+savanna;}
    T shrubs()const{return grass+tundra+scrub+sedges;}
};
using Field=Pools<F>;
// Inside the land sheet its own plants stand, and no other rule about plants holds.
inline void settle(V n,Field& f,F footprint=0.f){
    if(!landsheet::on())return;
    const auto c=landplants::cover(n,footprint);if(!any(c.inside>0.f))return;
    const F from[8]={c.conifer,c.deciduous,c.humid,c.savanna,c.grass,c.tundra,c.scrub,c.sedges};F* to[8]={&f.conifer,&f.deciduous,&f.humid,&f.savanna,&f.grass,&f.tundra,&f.scrub,&f.sedges};
    for(int k=0;k<8;k++)*to[k]=mix(*to[k],from[k],c.inside);
}
inline double clamp(double a){return std::clamp(a,0.,1.);}
inline F clamp(F a){return sat(a);}
inline double ease1(double a){a=clamp(a);return a*a*(3.-2.*a);}
inline F ease1(F a){return ease(sat(a));}
IN_FRAME Pools<double> region(double a,double b,double c)
#ifdef PART_FRAME
{
    const auto& data=biosphere::active;
    if(!data.header)return {};
    float isle[3];const bool live=biosphere::islandLife&&biosphere::islandLife(a,b,c,isle);
    int N=data.header->n,W=N+2;
    double r=1./(std::abs(a)+std::abs(b)+std::abs(c)),f=std::max(0.,-b);
    double x=(1.+(a+(a<0?-f:f))*r)*(.5*N)+.5;
    double y=(1.+(c+(c<0?-f:f))*r)*(.5*N)+.5;
    int i=int(x),j=int(y),offset=i+j*W;
    x-=i;y-=j;
    auto read=[&](const uint32_t* p,int shift){
        auto v=[&](int k){return double((p[offset+k]>>shift)&255);};
        double x0=v(0)+(v(1)-v(0))*x;
        double x1=v(W)+(v(W+1)-v(W))*x;
        return (x0+(x1-x0)*y)*(1./255.);
    };
    Pools<double> out{read(data.trees,0),read(data.trees,8),read(data.trees,16),read(data.trees,24),
            read(data.herbs,0),read(data.herbs,8),read(data.herbs,16),read(data.herbs,24)};
    if(dunes::enabled()){
        const double w=1.-.97*dunes::barren(a,b,c);
        for(double* v:{&out.conifer,&out.deciduous,&out.humid,&out.savanna,&out.grass,&out.tundra,&out.scrub,&out.sedges})*v*=w;
    }
    if(live&&biosphere::islandCool){const double l=biosphere::latitude(a,b,c);isles::settleCool<double>(out,double(isle[0]/std::max(1.e-6f,isle[1])),double(isle[1]),l*l);}
    else if(live)isles::settle<double>(out,double(isle[0]/std::max(1.e-6f,isle[1])),double(isle[1]));
    if(landsheet::on()){
        const double l=1./std::sqrt(a*a+b*b+c*c);double* to[8]={&out.conifer,&out.deciduous,&out.humid,&out.savanna,&out.grass,&out.tundra,&out.scrub,&out.sedges};Field f{};F* q[8]={&f.conifer,&f.deciduous,&f.humid,&f.savanna,&f.grass,&f.tundra,&f.scrub,&f.sedges};
        for(int k=0;k<8;k++)*q[k]=float(*to[k]);
        settle(V(F(float(a*l)),F(float(b*l)),F(float(c*l))),f);for(int k=0;k<8;k++)*to[k]=q[k]->v[0];
    }
    return out;
}
#else
;
#endif
inline I word(const uint32_t* data,I index){
#ifdef __AVX512F__
    return _mm512_i32gather_epi32(index,data,4);
#else
    return _mm512_i32gather_epi32(reinterpret_cast<const int*>(data),index,4);
#endif
}
// Full annual thermal curve at the 17 latitude knots stored by the
// vegetation solver. Interpolate the same milli-degree values in metres
// above the ocean. The unstamped map retains its original analytic law.
inline F temperature(F latitude,F metres){
    F lat2=sq(latitude);
    if(!biosphere::seasonal())return 28.7f-14.9f*lat2-35.3f*sq(lat2)-.00553f*metres;
    F u=16.f*sat(lat2),x=lo(15.f,floorF(u));
    const uint32_t* curve=biosphere::active.header->spare+2;
    I index=toI(x);
    F a=toF(word(curve,index)),b=toF(word(curve+1,index));
    return (a+(u-x)*(b-a))*.001f-64.f-.00553f*metres;
}
struct Stencil {
    I i;F x,y;int W;
    explicit Stencil(V p){
        int N=biosphere::active.header->n;W=N+2;
        F inv=1.f/hi(.001f,absF(p.x)+absF(p.y)+absF(p.z));
        F fold=hi(0.f,-p.y);
        F u=(1.f+(p.x+sel(p.x<0.f,-fold,fold))*inv)*(.5f*N)+.5f;
        F v=(1.f+(p.z+sel(p.z<0.f,-fold,fold))*inv)*(.5f*N)+.5f;
        F a=lo(float(N),hi(0.f,floorF(u))),b=lo(float(N),hi(0.f,floorF(v)));
        x=sat(u-a);y=sat(v-b);i=addi(toI(a),muli(toI(b),W));
    }
    inline void channels(const uint32_t* table,F& a,F& b,F& c,F& d)const{
        I q=word(table,i),s=word(table+1,i),t=word(table+W,i),r=word(table+W+1,i);
        auto channel=[&](int j){
            auto v=[&](I value){return toF(shr(value,j)&ivec(255));};
            return mix(mix(v(q),v(s),x),mix(v(t),v(r),x),y)*(1.f/255.f);
        };
        a=channel(0);b=channel(8);c=channel(16);d=channel(24);
    }
    template<bool full> inline Field fetch()const{
        Field f{0,0,0,0,0,0,0,0};
        channels(biosphere::active.trees,f.conifer,f.deciduous,f.humid,f.savanna);
        if constexpr(full)channels(biosphere::active.herbs,f.grass,f.tundra,f.scrub,f.sedges);
        return f;
    }
};
IN_FRAME Field region(V n,F footprint,const double* origin,V dp)
#ifdef PART_FRAME
{
    Field f=ready()?Stencil(n).fetch<true>():Field{0,0,0,0,0,0,0,0};
    if(dunes::enabled()){
        const F w=1.f-.97f*dunes::barren(n);
        for(F* v:{&f.conifer,&f.deciduous,&f.humid,&f.savanna,&f.grass,&f.tundra,&f.scrub,&f.sedges})*v=*v*w;
    }
    if(isles::on())isles::settle(n,f,origin,dp);
    settle(n,f,footprint);
    return f;
}
#else
;
#endif
IN_FRAME Field region(V n,F footprint=0.f)
#ifdef PART_FRAME
{
    constexpr double zero[3]={};
    return region(n,footprint,zero,n*1.e7f);
}
#else
;
#endif
template<class T> inline T canopy(const Pools<T>& field,T open){
    T trees=clamp(field.tree());
    T recruitment=ease1((trees-T(.013))*T(1.297));
    T spacing=clamp(T(.387)+T(1.044)*open+T(.261)*trees);
    T stems=clamp(T(1.18)*recruitment*spacing+T(.067)*open);
    return stems;
}
template<class T> inline T drought(const Pools<T>& g){
    return clamp(T(.041)+g.scrub*T(1.35)+g.grass*T(.47)+g.savanna*T(1.04)-g.humid*T(.51));
}
template<class T> inline T reserve(const Pools<T>& g){
    return clamp(T(.115)+g.sedges*T(1.42)+g.humid*T(1.37)+g.deciduous*T(.917)+
                 g.conifer*T(.61)+g.grass*T(.41)+g.savanna*T(.279));
}
// Surface spectral response mixes differently over actual rock, open
// litter and plant cover. Light and terrain shadows are applied after it.
inline V pigment(Field e,F grain){
    F forest=sat(e.tree());
    F soil=sat(1.f-forest-e.shrubs());
    V dry=mix(V(.64f,.409f,.213f),V(.916f,.739f,.496f),sat(.57f+.74f*grain));
    return dry*soil+V(.135f,.299f,.253f)*e.conifer+V(.23f,.393f,.142f)*e.deciduous+
           V(.058f,.248f,.151f)*e.humid+V(.432f,.407f,.149f)*e.savanna+
           V(.677f,.592f,.243f)*e.grass+V(.419f,.395f,.271f)*e.tundra+
           V(.628f,.44f,.241f)*e.scrub+V(.184f,.379f,.216f)*e.sedges;
}
}
