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
    fieldStone::Relief read(V dp,F span,V fold=V(0))const{
        if(!any(span<.74f*period))return {};
        auto z=fieldStone::fold(noise,map(dp)*(1.f/period)+fold,span,period);
        z.gradient=map(z.gradient);
        return z;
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
    const F area=cover*smooth(1.37f,.083f,span);
    if(!any(area>0.f))return;
    const auto a=q.island.read(dp,span);
    const auto b=q.fan.read(dp,span,V(-.43f,.35f,.48f)*a.height);
    const auto c=q.clump.read(dp,span,V(.61f,-.35f,.29f)*(.52f*a.height+b.height));
    const auto d=q.flock.read(dp,span,V(.31f,.41f,-.33f)*(b.height+.78f*c.height));
    const auto e=q.pore.read(dp,span,V(-.49f,.31f,-.28f)*(c.height+.69f*d.height));
    const F grove=smooth(.03f,.42f,wood);
    const F hummock=.71f*a.height+.46f*b.height+.27f*c.height;
    const F hollow=sat(.49f-.46f*hummock-.21f*c.height+.15f*d.height);
        const F mulch=sat(.19f+.62f*grove+.11f*wet+.16f*hollow-.10f*dry);
    const V parent=soil*soil;
    V earth=parent*mix(V(1.f),V(.42f,.39f,.35f),mulch);
    // Broken fragments lie within the same clumps at every scale. The
    // dry and green sides vary with the water and light of this bed.
    const F rind=.76f*c.height+.58f*d.height+.37f*e.height;
        const F shade=sat(.18f+.36f*grove+.32f*wet-.25f*dry);
    const F colony=smooth(.17f,.82f,shade+.42f*hollow+.61f*hummock+.19f*rind);
        const F old=sat(.12f+.45f*dry+.16f*grove+.29f*hollow);
    const F broken=smooth(.29f,.88f,old+.69f*rind-.23f*hummock);
        const V moss=soil*V(.63f,.99f,.51f);
        const V duff=mix(mix(earth,moss*moss,colony),parent*V(.85f,.69f,.56f),broken);
    const F remains=sat(.19f+.34f*grove+.31f*broken+.34f*colony+
                       .22f*hummock+.28f*rind);
    const V tint=mix(earth,duff,remains);
    const F fleck=.12f*a.height+.18f*b.height+.21f*c.height+.27f*d.height+.19f*e.height;
        // A subpixel sample returns the inherited colour of the same
        // surface. Carry only the local contrast of the pores and moss.
        const V regional=receiver*receiver;
        const F rooted=sat((.14f+1.18f*sward)*(1.f-.63f*grove));
        const F light=sat(.71f+.22f*hummock+.29f*rind-.25f*rooted);
        const F opening=sat(.47f-.58f*hummock-.26f*rind+.21f*dry);
        const F gaps=rooted*(.57f+.36f*opening)*smooth(.39f,.045f,span);
        const V incident=mix(regional,tint*light,gaps);
        const V datum=parent*V(.81f,.81f,.81f);
        const V delta=(tint-datum)*(.23f*(.65f*rind+.35f*hummock));
        const V rho=landMaterial::bounded(incident*(1.f+fleck)+delta);
    const V linear=join(receiver*receiver,rho,area);
    receiver=sel(area>0.f,landMaterial::sqrtAlbedo(linear),receiver);
    // Transfer the same slope to the two stars and the sky. Never
    // replace the macro relief, contact geometry, horizon or wet film.
    const F prior=film.coverage*(1.f-area);
    const F amount=prior+area;
    const F fraction=area/hi(.000001f,amount);
    const V g=a.gradient*.046f+b.gradient*.069f+c.gradient*.101f+
              d.gradient*.15f+e.gradient*.154f;
        const V grain=n-(g-n*dot(n,g));
    film.normal=join(film.normal,grain,fraction);
    film.herb=join(film.herb,sat(.25f+.67f*remains),fraction);
    film.polish=join(film.polish,F(0.f),fraction);
    film.unresolved=join(film.unresolved,.0047f*smooth(.002f,.041f,span),area);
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
