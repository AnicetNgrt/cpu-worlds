#pragma once
// Within peri::geo::igneous. Velocities and footprint are in SI units.
struct Skin {
    V rise;
    F tear,skin;
};
inline Skin pahoehoe(const Frame& f,const Intersection& hit,F footprint,F time,
                     const Ribbon& arterial,const Ribbon& tributary,F ribbon,F supply){
    F window=smooth(2.07f,.161f,footprint)*smooth(.019f,.391f,ribbon*supply);
    if(!any(window>0))return {V(0),0,0};
    // The projected gradient of an underlying stratum chooses the
    // downhill sign of each source tangent. Regularize horizontal
    // shelves rather than flipping flow direction at stationary points.
    auto sill=mineral::read(f,hit.dp,footprint,9,0x68ac2dbdu);
    V flow=mix(arterial.flow,tributary.flow,sat(tributary.aperture*1.231f));
    F gradient=dot(sill.rise,flow);
    V velocity=flow*(-.412f*gradient/sqrtF(.064f+sq(gradient)));
    float seconds;
    std::memcpy(&seconds,&time,sizeof(seconds));
    double t=double(seconds)*.21462;
    double epoch=std::floor(t);
    uint32_t sequence=uint32_t(int64_t(epoch))*0x505377ddu;
    float phase=float(t-epoch);
    auto tracer=[&](float age,uint32_t seed)->Skin{
        V point=hit.dp-velocity*age;
        auto parcel=mineral::read(f,point,footprint,11,seed);
        V normal(0);
        auto plates=mineral::fracture(f,point,footprint,11,0xfe79743bu+seed,.16f*parcel.value,&normal);
        F width=.031f+.044f*smooth(.718f,.239f,parcel.value);
        F cracks=plates.aperture(width);
        F edge=bell((plates.gap-.104f)/(.039f+plates.cone))*plates.filter;
        // A viscous surface folds where faster lava runs into a skin.
        // Couple fold spacing to the local thickness of that skin and
        // discard all unresolved high frequencies.
        F strain=dot(parcel.rise,velocity);
        F wave=sine(19.147f*parcel.value+4.41f*sill.value)*smooth(.149f,.017f,parcel.cone);
        F ridge=wave*smooth(.66f,-.2f,strain);
        V g=normal*(.085f*edge)+parcel.rise*(.29f*ridge+.071f);
        auto layer=mineral::read(f,point,footprint,12,0x681b1729u+seed,.61f*parcel.value);
        F rip=layer.joint(.247f*parcel.value,.064f);
        cracks=hi(cracks,rip*sat(.39f+1.74f*layer.value-.461f*ridge));
        g=g+layer.rise*(.129f*layer.weight);
        F thickness=sat(.56f+1.371f*parcel.value+.431f*plates.field-.866f*cracks+.46f*ridge);
        return {g,cracks,thickness};
    };
    Skin old=tracer(phase*4.6594f,sequence);
    Skin young=tracer((phase-1)*4.6594f,sequence+0x505377ddu);
    F a=phase*phase*(3-2*phase);
    return {mix(old.rise,young.rise,a)*window,mix(old.tear,young.tear,a)*window,
            mix(old.skin,young.skin,a)*window};
}
inline V glassReturn(const Frame& f,const Intersection& hit,F h,V n,V d,V np,const Ribbon& main,const Ribbon& branch,F glass,
                     F variance,F terminator,F visibility){
    F mu=sat(-dot(np,d));
    V out=d+np*(2*mu);
    F sigma=.068f+.317f*(1-glass)+.216f*sat(variance);
    F fresnel=.044f+.956f*pow4(1-mu)*(1-mu);
    auto world=skylight::sample(f,hit.dp,n,np,out,h,sigma);
    V sky=skylight::display(world.environment);
    F open=smooth(-.046f,.224f,dot(n,out));
    // Both vent paths already performed the occlusion and source
    // tests against displaced terrain. Convolve the finite emitters
    // with an isotropic lobe on the quenched glass.
    auto ray=[&](const Ribbon& a){
        F broad=sq(sigma)+.5f*a.solid;
        F mismatch=hi(0,1-dot(a.aim,out));
        F aligned=sq(broad/(broad+mismatch));
        return a.indirect*(aligned/sqrtF(.042f+broad));
    };
    sky=sky*(open*(.61f+.39f*visibility));
    V light=ray(main)+ray(branch);
    V mirror=sky+light*2.35f;
    F power=any(terminator*visibility>0)?skylight::direct(f,n,h,hit.dp):F(0);
    F solar=skylight::solar(key(),-d,np,sigma+.053f,variance,.044f)*power;
    V sun=V(.913f,.526f,.295f)*(solar*terminator*visibility);
    return skylight::display(mirror*mirror*fresnel+sun+world.ambient*.014f);
}
