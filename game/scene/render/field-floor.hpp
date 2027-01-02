// Stationary mineral soil, humus and moss. Fallen leaves and twigs
// are resolved in turf::surface. The substrate has no moving parts.
namespace underleaf {
// An oblique frame is fixed in the planet, never in the moving view.
// Rotate and scale its double-precision origin before splitting cells.
// T is orthogonal and symmetric, so T also pulls back the gradient.
struct Grain {
    community::Grain noise;
    V axis;
    float period;
    static community::Grain anchor(const double* p,double w,double a,double b,double c){
        const double s=2.*(a*p[0]+b*p[1]+c*p[2])/(a*a+b*b+c*c);
        return community::Grain((p[0]-s*a)/w,(p[1]-s*b)/w,(p[2]-s*c)/w);
    }
    Grain(const double* p,double w,double a,double b,double c):
        noise(anchor(p,w,a,b,c)),axis(norm(V(float(a),float(b),float(c)))),period(float(w)){}
    V map(V r)const{return r-axis*(2.f*dot(r,axis));}
};
struct Spectrum {
    V grade=V(0);
    F lost=0;
    footprint::FieldMoment<F> read(const Grain& layer,V dp,F span,float strength,V shift=V(0)){
        const F scale=fieldStone::retained(span,layer.period);
        const F missing=hi(0.f,1.f-scale*scale);
        // Cubic easing of uniform signed endpoints. For t=x²(3−2x),
        // integral ((1−t)²+t²) = 26/35 and integral (dt/dx)² = 6/5.
        // A derivative differences two independent endpoints and the
        // normal projects the isotropic field onto two tangents.
        constexpr float energy=26.f/35.f;
        constexpr float height=energy*energy*energy/3.f;
        constexpr float grade2=2.f*(2.f/3.f)*(6.f/5.f)*energy*energy;
        lost=lost+missing*(grade2*strength*strength);
        if(!any(scale>0.f))return {F(0),F(height)};
        const auto z=fieldStone::fold(layer.noise,layer.map(dp)*(1.f/layer.period)+shift,
                                      span,layer.period);
        grade=grade+layer.map(z.gradient)*strength;
        return {z.height,missing*height};
    }
};
struct Floor {
    double x,y,z;
    Grain island,fan,clump,flock,pore;
    Floor(const double* p):x(p[0]),y(p[1]),z(p[2]),
        island(p,1.37,.64,.81,-.37),fan(p,.45,.26,.56,.63),
        clump(p,.158,-.52,.83,.49),flock(p,.048,.29,-.71,.41),
        pore(p,.014,.61,-.23,-.83){}
};
inline void paint(const Floor& q,V dp,V up,V n,F cover,V soil,F wood,F sward,F dry,
                  F wet,F span,V& receiver,seedbedLight::Patch& film){
    using landMaterial::join;
    // Removal of detail is not removal of substrate. Each centred grain
    // filters its own physical pitch, leaving its mineral support in place.
    const F area=cover;
    if(!any(area>0.f))return;
    Spectrum spectrum;
    const auto a=spectrum.read(q.island,dp,span,.046f);
    const auto b=spectrum.read(q.fan,dp,span,.069f,V(-.43f,.35f,.48f)*a.mean);
    const auto c=spectrum.read(q.clump,dp,span,.101f,V(.61f,-.35f,.29f)*(.52f*a.mean+b.mean));
    const auto d=spectrum.read(q.flock,dp,span,.15f,V(.31f,.41f,-.33f)*(b.mean+.78f*c.mean));
    const auto e=spectrum.read(q.pore,dp,span,.154f,V(-.49f,.31f,-.28f)*(c.mean+.69f*d.mean));
    // Evaluate the physical pigment before integrating. In particular,
    // a dark gap correlated with a clump is not a gap of the mean tint.
    struct Bed {
        V rho;
        F remains;
        Bed operator+(const Bed& b)const{return {rho+b.rho,remains+b.remains};}
        Bed operator*(float s)const{return {rho*s,remains*s};}
    };
    const auto sample=[&](F a,F b,F c,F d,F e)->Bed{
        const F grove=smooth(.03f,.42f,wood);
        const F hummock=.71f*a+.46f*b+.27f*c;
        const F hollow=sat(.49f-.46f*hummock-.21f*c+.15f*d);
        const F mulch=sat(.19f+.62f*grove+.11f*wet+.16f*hollow-.10f*dry);
        const V parent=soil*soil;
        V earth=parent*mix(V(1.f),V(.42f,.39f,.35f),mulch);
        // Broken fragments lie within the same clumps at every scale. The
        // dry and green sides vary with the water and light of this bed.
        const F rind=.76f*c+.58f*d+.37f*e;
        const F shade=sat(.18f+.36f*grove+.32f*wet-.25f*dry);
        const F colony=smooth(.17f,.82f,shade+.42f*hollow+.61f*hummock+.19f*rind);
        const F old=sat(.12f+.45f*dry+.16f*grove+.29f*hollow);
        const F broken=smooth(.29f,.88f,old+.69f*rind-.23f*hummock);
        const V moss=soil*V(.63f,.99f,.51f);
        const V duff=mix(mix(earth,moss*moss,colony),parent*V(.85f,.69f,.56f),broken);
        const F remains=sat(.19f+.34f*grove+.31f*broken+.34f*colony+
        .22f*hummock+.28f*rind);
        const V tint=mix(earth,duff,remains);
        const F fleck=.12f*a+.18f*b+.21f*c+.27f*d+.19f*e;
        const V regional=receiver*receiver;
        const F rooted=sat((.14f+1.18f*sward)*(1.f-.63f*grove));
        const F light=sat(.71f+.22f*hummock+.29f*rind-.25f*rooted);
        const F opening=sat(.47f-.58f*hummock-.26f*rind+.21f*dry);
        const F gaps=rooted*(.57f+.36f*opening);
        const V incident=mix(regional,tint*light,gaps);
        const V datum=parent*V(.81f,.81f,.81f);
        const V delta=(tint-datum)*(.23f*(.65f*rind+.35f*hummock));
        const V rho=landMaterial::bounded(incident*(1.f+fleck)+delta);
        return {rho,remains};
    };
    const Bed bed=footprint::resolveFields([](F x){return sqrtF(x);},
        [](F x){return any(x>0.f);},sample,a,b,c,d,e);
    const V rho=bed.rho;
    const F remains=bed.remains;
    const V linear=join(receiver*receiver,rho,area);
    receiver=sel(area>0.f,landMaterial::sqrtAlbedo(linear),receiver);
    // Transfer the same slope to the two stars and the sky. Never
    // replace the macro relief, contact geometry, horizon or wet film.
    const F prior=film.coverage*(1.f-area);
    const F amount=prior+area;
    const F fraction=area/hi(.000001f,amount);
    const V g=spectrum.grade;
    const V grain=n-(g-n*dot(n,g));
    film.normal=join(film.normal,grain,fraction);
    film.herb=join(film.herb,sat(.25f+.67f*remains),fraction);
    film.polish=join(film.polish,F(0.f),fraction);
    film.unresolved=join(film.unresolved,spectrum.lost,area);
    film.carpet=join(film.carpet,.24f+.35f*remains,area);
    // Absolute sand reflectance and the relative tint on the original
    // turf keep their projected shares. The new floor owns its pigment.
    film.transfer=sel(area>0.f,film.transfer*(1.f-area)+V(1.f)*area,film.transfer);
    film.albedo=sel(area>0.f,film.albedo*sqrtF(sat(1.f-fraction)),film.albedo);
    film.coverage=sel(area>0.f,amount,film.coverage);
}
inline void lay(const Frame& f,const Intersection& hit,V n,const terrestrial::Column& c,
                F cover,F wet,F pixel,F footprint,V& receiver,seedbedLight::Patch& film){
    const auto* o=f.crust.xyz;
    static thread_local Floor q(o);
    if(q.x!=o[0]||q.y!=o[1]||q.z!=o[2])q=Floor(o);
    const F span=sqrtF(hi(1.e-10f,pixel*footprint));
    paint(q,hit.dp,hit.up,n,cover,c.soil,c.trees,c.sward,c.dry,wet,span,receiver,film);
}
} // namespace underleaf
