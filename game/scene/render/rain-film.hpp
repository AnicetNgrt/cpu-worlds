#pragma once
// Inside peri::geo. Surface response to Pelagos precipitation. The
// resolved rings represent the continuum of small impacts, independent
// of the much sparser optically resolved large drops in showers.hpp.
namespace stormfilm {
struct Coat {
    V gradient=V(0);
    F variance=0;
    F spray=0;
    float damp=0;
};
// Independent global frames prevent a repeated pattern of paired
// ripples. Undo the terrain warp before applying an integer subdivision
// to BOTH the local phase and the hash of the global cell.
template<int multiple> inline void packet(const Frame& f,int index,V point,V up,
                   F pixel,F strength,uint32_t salt,double duration,Coat& q){
    const auto& s=f.layers[index];
    float origin=f.layers[index-1].origin;
    F u=multiple*(dot(V(s.axisU),point)+(s.phaseX-.391f*origin));
    F v=multiple*(dot(V(s.axisV),point)+(s.phaseY+.277f*origin));
    F w=multiple*(dot(V(s.axisW),point)+(s.phaseZ-.197f*origin));
    F i=floorF(u),j=floorF(v),k=floorF(w);
    I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),
        addi(muli(toI(k),pitchZ),ivec(int32_t(uint32_t(s.salt)*multiple+salt))));
    // Bound TMS1 cameras retain the fractional second even after long
    // sessions. Tests and legacy frames may supply only their own time.
    double now=ephemeris::body()==0&&float(ephemeris::time())==f.now?
        ephemeris::time():double(f.now);
    double frames=now/duration,cycle=std::floor(frames);
    F phase=float(frames-cycle)+.5f+.5f*corner(t);
    F wrap=floorF(phase);
    F age=(phase-wrap)*float(duration);
    t=addi(t,muli(addi(ivec(int32_t(int64_t(cycle))),toI(wrap)),0x4abe1a9d));
    auto random=[&](int seed){return corner(addi(t,ivec(seed)));};
    // Distinct impact locations for every spacetime cell. Taper before
    // reaching a face so no fragment crosses into an unrelated packet.
    // Every cell has a fresh onset each cycle. Even the latest event
    // decays completely before the next random cohort replaces it.
    age=hi(0.f,age-float(duration-.618)*(.5f+.5f*random(0x6bb18f)));
    F dx=u-i-.5f-.098f*random(0x65315a9);
    F dy=v-j-.5f-.098f*random(0x91331b5);
    F dz=w-k-.5f-.098f*random(0x35114cb);
    F r2=sq(dx)+sq(dy)+sq(dz);
    F gate=smooth(.156f,.094f,r2)*strength;
    if(!any(gate>0.f))return;
    V offset=(V(s.axisU)*dx+V(s.axisV)*dy+V(s.axisW)*dz)*(sq(s.wavelengthMeters)*(1.f/multiple));
    F height=dot(offset,up);
    V tangent=offset-up*height;
    F distance=sqrtF(.0000014f+dot(tangent,tangent));
    F intensity=smooth(.081f,.018f,absF(height))*(.787f+.354f*random(0x1542a799));
    // Linear deep-water gravity/capillary dispersion with density
    // 1000 kg/m^3 and surface tension .073 N/m. For lambda=29.5 mm
    // the carrier travels at .248 m/s, the energy at .187 m/s.
    F time=smooth(0.f,.033f,age)*smooth(.614f,.309f,age);
    // Draw the impact size once at birth. Under gravity-capillary
    // dispersion, wavelength changes both the crest and group velocity.
    F waveNumber=212.98933f*(1.f+.303f*random(0x452a017));
    F surface=.000073f*sq(waveNumber);
    F omega=sqrtF(waveNumber*(9.80665f+surface));
    F cg=(9.80665f+3.f*surface)*(.5f/omega);
    F x=distance-(.0063f+cg*age);
    F envelope=bell(x/(.0131f+.019f*age))/(1.f+3.82f*age);
    F wave=sine(waveNumber*distance-omega*age);
    // Integrate over the elliptical detector footprint. Shorter waves
    // reach the unresolved slope distribution first.
    F response=smooth(3.82f,.89f,pixel*waveNumber);
    F lift=.269f*wave*envelope*time*gate*intensity*response;
    q.gradient=q.gradient+tangent*(lift/distance);
    F splash=bell((distance-.006f-.123f*age)*138.f)*smooth(0.f,.016f,age)*smooth(.166f,.041f,age);
    q.spray=q.spray+gate*intensity*splash*response;
}
inline Coat sample(const Frame& f,const Intersection& hit,const sunshower::Window* storm,V ray,F pixel){
    Coat q;
    if(!storm||!(storm->wet>0.f))return q;
    q.damp=storm->wet;
    if(!(storm->impact>0.f)||!any(hit.t<.000103f))return q;
    F scale=smooth(.000103f,.000043f,hit.t);
    F cosine=dot(ray,hit.up);
    F area=sq(pixel)/hi(.031f,absF(cosine));
    // Relative tangent travel during the exposure. Transfer this
    // unresolved part of the wave spectrum to slope variance, instead
    // of aliasing the carrier during low and fast flight.
    V velocity(f.shutter);
    V drift=velocity-ray*(dot(velocity,hit.up)/signCopy(hi(.075f,absF(cosine)),cosine));
    F blur=sqrtF(area+(.0041f*.0041f)*dot(drift,drift));
    F strength=sqrtF(sat(storm->impact))*scale;
    F visible=smooth(.0191f,.0042f,blur);
    q.variance=.00107f*sq(strength)*(1.f-.611f*sq(visible));
    if(!any((strength>0.f)&(visible>0.f)))return q;
    packet<1>(f,12,hit.dp,hit.up,blur,strength,0x65158a7du,.773,q);
    packet<5>(f,11,hit.dp,hit.up,blur,strength*.87f,0x8bc43105u,.849,q);
    return q;
}
inline V settle(const Frame& f,const Intersection& hit,const Coat& q,V ground,V ng,V d,F grain,
                F slope,F roughness,F moisture,F visibility,F terminator,F growth){
    F reach=smooth(.00394f,.00082f,hit.t);
    F wet=reach*q.damp*smooth(11721.f,9872.f,hit.field.raw+f.level);
    if(!any(wet>0.f))return ground;
    // Water collects on shallow concave mineral surfaces. Highly porous
    // slopes darken before they develop a connected specular film.
    F hollow=sat(.518f-.371f*grain-.242f*hit.field.fine-.339f*hit.field.sediment);
    F puddle=smooth(.39f,.104f,slope)*smooth(.322f,.77f,hollow+.227f*wet);
    F supply=wet*(1.f-.623f*moisture);
    F pooled=puddle*smooth(.337f,.827f,supply);
    F film=sat(supply*(.373f+.306f*hollow-.164f*growth)+.451f*pooled);
    V normal=norm(mix(ng,hit.up,.847f*pooled)-q.gradient*(.074f+.88f*pooled));
    F cosine=sat(-dot(normal,d));
    V reflected=d+normal*(2.f*cosine);
    F rho=.061f+.217f*(1.f-pooled)+.249f*roughness;
    V sky=f.dome?daylight::root(f.dome->specular(reflected,rho)):
          LightTransport::reflection(0,hit.up,reflected,rho);
    F fresnel=.02037f+.97963f*pow4(1.f-cosine)*(1.f-cosine);
    F facet=sat(dot(normal,norm(key()-d)));
    F high=pow16(facet);
    F sun=pow4(high)*visibility*terminator*(.094f+.706f*pooled);
    V cover=ground*(1.f-supply*(.246f+.134f*hollow));
    V light=mix(cover*cover,sky*sky,film*fresnel)+V(1,.933f,.826f)*(sun*film);
    // Secondary spray scatters the local reflected light. This also
    // follows the companion star through twilight and under cloud shadow.
    F bubble=sat(.46f*pooled*q.spray);
    V result=daylight::root(mix(light,sky*sky,bubble));
    return sel(wet>0.f,result,ground);
}
} // namespace stormfilm
