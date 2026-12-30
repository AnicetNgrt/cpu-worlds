#pragma once
// ice-material.hpp   Snow and ice as one material, for buildings, cliffs and ground. By a2716, 24 Dec 2026. One call:
//     auto m = peri::ice::look(p, n, up, px, age, wind, wet);
// Needs only render/simd.hpp (F, V, noise). Colour is linear reflectance under white light; nothing in it shines by itself.
//   p     the point in metres, in a frame that is fixed to the ground (y along up); up: unit vector away from the ground
//   n     normal; px: metres one pixel covers there: whatever is narrower fades to its own mean
//   age   0 = freshly sawn block, 1 = glacier ice that stood in sun and dust for years
//   wind  unit vector the wind blows towards (snow lies in its lee, the faces it meets are scoured blue)
//   wet   0 dry frost .. 1 meltwater runs over it (foot of walls, sunny lintels, over kitchens)
// Causes: deep ice is blue because red is swallowed on the way; bubbles make it white; every year leaves a clear and a cloudy layer and now and then a line of dust;
// snow lies where it is flat or sheltered; sun and breath frost the skin; water makes it dark and smooth.
namespace peri::ice {
struct Look {V colour;F rough;F snow;F through;F bump;};      // bump: metres in or out, for the normal; through: share of light that comes out elsewhere (0 .. .5): add it as light from behind only where there is a lamp or sky behind
inline F fade(F px,float size){return sat(1.35f-px*(2.2f/size));}
inline Look look(V p,V n,V up,F px,F age,V wind,F wet){
    const F flat=dot(n,up),high=dot(p,up),big=noise(p*.043f),mid=noise(p*.31f+V(7.1f,3.3f,1.7f)),fine=noise(p*2.7f)*fade(px,.37f),grain=noise(p*23.f)*fade(px,.043f);
    // Year layers: .25 to .7 m thick, bent by the flow; cloudy winter ice, clear summer ice, a dust line at the seam.
    const F bent=high+1.1f*big+.16f*mid,layer=bent*(2.1f+.35f*noise(V(floorF(bent*.13f),F(3.7f),F(1.2f)))),phase=frac(layer),seam=fade(px,.45f);
    const F cloudy=mix(F(.5f),smooth(.12f,.5f,phase)*smooth(1.f,.72f,phase),seam),line=smooth(.055f,.0f,lo(phase,1-phase))*seam*sat(.35f+1.6f*noise(V(floorF(layer),F(9.1f),F(4.4f))));
    // Cracks: healed ones stand white, open ones are deep blue.
    const F bend=.8f*mid+.12f*fine,c1=absF(noise(p*.62f+V(0,11.f,0)+up*bend)),c2=absF(noise(p*1.9f+V(5.f,0,2.f)+up*bend)),healed=smooth(.045f,.008f,c2)*fade(px,.09f),open=smooth(.03f,.004f,c1)*fade(px,.12f);
    const F frost=sat(.18f+.55f*age+.30f*mid+.18f*fine-.55f*wet),bubbles=sat(.22f+.40f*cloudy+.22f*big+.45f*healed+.35f*frost);
    const V deep(.105f,.330f,.455f),clear(.330f,.565f,.665f),white(.800f,.845f,.880f);
    V c=mix(mix(deep,clear,sat(1.6f*bubbles)),white,sat(1.7f*bubbles-.62f));
    c=c*(1-.45f*open);c=mix(c,V(.235f,.225f,.205f),line*(.10f+.42f*age));                                    // dust, more of it on old ice
    c=c*(1-.13f*age*sat(.5f+big))*(1+.05f*fine+.04f*grain);
    // Snow: on what is flat, in the lee, never on running water. Its surface is rippled across the wind.
    const F lee=.5f+.5f*dot(n,wind),lies=smooth(.42f,.72f,flat+.20f*(lee-.5f)+.11f*mid)*(1-.85f*wet),rime=.55f*smooth(.62f,.95f,lee)*smooth(.1f,.6f,mid+.4f*age)*(1-lies)*(1-wet),snow=sat(lies+rime);
    const V side=V(up.y*wind.z-up.z*wind.y,up.z*wind.x-up.x*wind.z,up.x*wind.y-up.y*wind.x);const F ripple=noise(V(dot(p,wind)*4.2f,dot(p,side)*.9f,F(2.2f)))*fade(px,.24f);
    const V powder=V(.835f,.868f,.905f)*(1+.035f*ripple+.03f*grain-.10f*age*sat(.4f+mid));c=mix(c,powder,snow);
    // Water: darker, smoother, a little green.
    c=c*(V(1.f)-V(.42f,.31f,.27f)*(wet*(1-snow)));
    const F rough=mix(mix(F(.34f)+.30f*frost,F(.055f),wet),F(.82f),snow);
    return {c,rough,snow,sat(.46f*(1-bubbles))*(1-snow)*(1-.5f*line),.022f*ripple*snow+.006f*fine*(1-snow)-.020f*open*(1-snow)+.0016f*grain};
}
}
