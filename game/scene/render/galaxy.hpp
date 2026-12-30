// Included from maps.hpp. Kpc as the unit, orbiting inside the luminous
// disc. Star counts and gas are composited along the whole sight line.
// Values are for the fictional galaxy, not a reconstruction of Earth.
#ifndef PERI_GALACTIC_STEPS
#define PERI_GALACTIC_STEPS 70
#endif
// A tenth-magnitude star per square degree (S10) is a useful bridge
// between an integrated stellar flux and diffuse light per steradian.
// The distant sky has a fixed long-exposure calibration. It applies to
// every direction, every body and both direct and gravitational paths.
namespace photometry {
constexpr float zero=2.32e-5f;
constexpr float s10=zero*.328280635f;
constexpr float units=5500.f;
constexpr float skyScale=units*s10*.25f;
inline V diffuse(V atlas){return atlas*atlas*skyScale;}
}
inline F galaxyExp(F optical){
    const F y=1/(1+hi(0,optical)*.0625f);
    return pow16(y);
}
inline F logRadius(F r){
    F f=(r-8.16f)/(r+8.16f),w=sq(f);
    return 2*f*(1+w*(.333333f+w*(.2f+w*(.14285714f+w*.1111111f))));
}
// Nearby cold clouds live in the first 1.4 kpc. Their turbulent
// density varies in parsecs, including a tilted sheet and an evacuated
// neighbourhood. The same quadrature attenuates individual foreground
// and background stars at their own distances.
struct LocalDust {
    F column=0;
    V scattering=V(0);
};
template<bool emit=true> inline LocalDust nearbyDust(V ray,F limit){
    LocalDust result;
    // 10 to 40 pc intervals. Small compact clouds have stronger density
    // contrast than the underlying gas disk. Model their column as a
    // log-normal field, with turbulent structure down to ~1 pc.
    constexpr int steps=54;
    const F reach=lo(1.38f,.46f/hi(.01f,absF(ray.z)));
    const V direction=ray*reach;
    V T(1);
    for(int i=0;i<steps;i++){
        const float u=(i+.5f)/steps;
        const float f=u*(.44f+.56f*u),df=(.44f+1.12f*u)/steps;
        const F dist=reach*f;
        const F ds=lo(reach*df,hi(0,limit-dist+reach*(.5f*df)));
        if(!any(ds>0))break;
        const V p=direction*f+V(0,0,.021f);
        const F old=galaxyExp(absF(p.z)*9.4f);
        const F sheet=p.z+.208f*p.y+.195f*p.x-.035f;
        const F belt=bell(11.9f*sheet)*smooth(.62f,.35f,dist);
        const F bubble=smooth(.087f,.162f,dist);
        // Rotate coordinates between levels to remove grid alignments.
        V a=V(.876f*p.x+.482f*p.y,-.482f*p.x+.876f*p.y,p.z);
        a=V(7.21f*a.x,4.52f*a.y,10.48f*a.z)+V(517.27f,238.3f,94.f);
        const F warp=noise(a*.372f);
        const F large=noise(a+V(.74f*warp,warp,-.8f*warp));
        a=V(a.z,a.y+.15f*a.x,a.x-.15f*a.y)*2.59f+V(warp,large,-large);
        const F b=noise(a);
        a=V(a.y+a.x*.17f,a.x-a.y*.17f,a.z)*2.41f+V(b,-b,large);
        const F c=noise(a);
        a=V(a.x+a.z*.27f,a.z-.27f*a.x,a.y)*2.22f+V(c,large,b);
        const F detail=noise(a);
        const F fine=noise(a*2.35f+V(detail,-c,detail));
        const F fluctuations=.95f*large+.87f*b+.61f*c+.45f*detail+.328f*fine;
        const F density=pow16(hi(.1f,1+(fluctuations-.425f)*.1375f));
        const F cloud=(.64f*old+.88f*belt)*bubble*lo(50.f,density);
        const F optical=(.091f*old+cloud)*ds;
        if constexpr(emit){
            const F dilute=cloud*(.57f+.43f*large);
            const F ion=smooth(.28f,.91f,b+.5f*c)*sq(sat(.69f+.3f*detail));
            const V emission=V(.0022f,.0033f,.0062f)*dilute+
                V(.024f,.0035f,.0072f)*(ion*dilute);
            result.scattering=result.scattering+T*(emission*ds*(1/(1+.5f*optical)));
            T=T*V(galaxyExp(optical*.806f),galaxyExp(optical),galaxyExp(optical*1.29f));
        }
        result.column=result.column+optical;
    }
    return result;
}
inline Material dust(V d){
    const V pole=norm(V(-.471f,1,-.101f));
    const V north=norm(V(.008f,.104f,1.f));
    V along=norm(cross(pole,north));
    V center=cross(along,pole);
    const V dir(-dot(d,center),dot(d,along),dot(d,pole));
    const V observer(8.16f,-.044f,.021f);
    V radiance(0),T(1);
    F count=0;
    // A nonuniform quadrature samples nearby gas more densely. Its maximum
    // distance follows the disk scale height at high galactic latitude.
    const F extent=lo(25.f,3.8f/hi(.04f,absF(dir.z)));
    constexpr int steps=PERI_GALACTIC_STEPS;
    for(int i=0;i<steps;i++){
        const float frac=(i+.5f)/steps;
        const F t=extent*(frac*(.105f+.895f*frac));
        const F ds=extent*((.105f+1.79f*frac)/steps);
        const V p=observer+dir*t;
        const F r2=sq(p.x)+sq(p.y)+.001f,r=sqrtF(r2);
        // Flaring stellar disk, displaced mid-plane and an older bar.
        const F warp=.046f*sine(p.y*.741f+p.x*.473f)+.041f*p.y*smooth(8,16,r);
        const F h=p.z-warp;
        const F old=galaxyExp(r*.361f+absF(h)/(.136f+.019f*r));
        V q=V(.876f*p.x+.482f*p.y,-.482f*p.x+.876f*p.y,h);
        F bar=galaxyExp(sqrtF(.45f*sq(q.x)+1.62f*sq(q.y)+3.42f*sq(q.z)));
        F cr=4.66f*logRadius(hi(1.46f,r))-.152f;
        const F armA=(p.x*sine(cr)+p.y*sine(cr+1.57f))/r;
        const F spiral=bell(3.83f*armA)+.77f*bell(3.71f*(p.x*sine(cr+1.62f)+p.y*sine(cr+3.19f))/r);
        const F thin=galaxyExp(.299f*r+absF(h)*10.78f)*smooth(1.8f,3.8f,r);
        // Dust, blue associations and H II knots share the same turbulent
        // arms. A dark cloud attenuates only the light farther down the ray.
        V cloud=V(p.x*1.35f,p.y*1.18f,p.z*4.68f);
        F a=noise(cloud+V(7,24,106));
        F b=noise(cloud*3.06f+V(a*.83f,.45f*a,-a*.61f));
        F c=noise(p*19.72f+V(b,a,b*.5f));
        F lane=sat(.49f+.56f*a+.43f*b+.24f*c);
        F gas=(.036f+4.12f*sq(lane))*(.18f+1.45f*spiral);
        F disk=.036f*(old*1.5f+.45f*bar);
        F young=.251f*thin*gas;
        F region=young*smooth(.57f,.97f,lane)*smooth(-.54f,.56f,c+.53f*b);
        F extinction=(.118f*old+thin*(.78f+13.6f*gas))*ds*smooth(.28f,1.43f,t);
        V attenuation(galaxyExp(extinction*.786f),galaxyExp(extinction),galaxyExp(extinction*1.39f));
        V emission=V(.880f,.827f,.810f)*disk+
            V(1.08f,.871f,.720f)*(.147f*bar)+
            V(.39f,.66f,1.32f)*young+
            V(1.13f,.125f,.316f)*(region*.74f);
        V transfer=T*(V(.5f)+attenuation*.5f);
        radiance=radiance+emission*transfer*ds;
        count=count+(disk+.71f*young)*transfer.y*ds;
        T=T*attenuation;
    }
    // Every resolved foreground structure is a transverse change in
    // the same volume integral. No projected dust, tint or grain layer.
    const auto foreground=nearbyDust(dir,1.38f);
    F tau=foreground.column;
    V direct(galaxyExp(.806f*tau),galaxyExp(tau),galaxyExp(1.29f*tau));
    radiance=radiance*direct*1.61f+foreground.scattering;
    // At 8 bits per primary, sqrt companding preserves precision in
    // the faint lanes. No black pedestal, contrast or display shoulder
    // here. Undo this transform before adding any resolved star.
    V encoded(sqrtF(4*radiance.x),sqrtF(4*radiance.y),sqrtF(4*radiance.z));
    return {encoded,sat(6.8f*sqrtF(count))};
}
