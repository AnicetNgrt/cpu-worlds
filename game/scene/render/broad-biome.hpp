#pragma once
#include "province.hpp"
// Ground pigment in a rain shadow. Reuse the resolved relief and local
// irradiance so rocky faces, channels and the grass floor stay legible.
inline V steppe(const Frame& frame,const Intersection& hit,F dry,V ground,F h,F grain,
                F diffuse,F terminator,F direct,F visibility,F grit,F lamina,const terrestrial::Column& column){
    const auto& s=hit.field;
    if(!any(dry>0.f))return ground;
    F wet=s.riverCover*smooth(22.f,-.62f,s.margin);
    F dune=smooth(-.32f,.21f,s.dune+.418f*grain+.175f*s.fine);
    F granite=smooth(.132f,.749f,s.rock+.259f*s.sediment+.043f*grain);
    F plateau=smooth(7970.f,9610.f,h+grain*427.f);
    F oxide=sat(.26f+.297f*plateau+.314f*s.ridges+.257f*grain+.318f*s.sediment
        +.237f*dune-.167f*grit+.272f*lamina);
    // Iron-rich grains darken where fragments settle, and bleached
    // colluvium collects in hollows beneath the weathering front.
    F debris=brook::cell(frame,8,solidPoint(frame,hit),0x0165b237u)*smooth(.091f,.034f,hit.t*frame.pixelScale());
    F leach=smooth(.14f,.91f,.33f*lamina-.21f*s.rock+.41f*s.dune+.153f*grain+.61f*debris+.24f);
    F black=smooth(.19f,.89f,.348f*s.ridges+.082f*grain-.267f*s.sediment-.527f*debris-.212f*dune+.34f);
    V stone=column.soil*mix(V(1.147f,1.17f,1.131f),V(.946f,.797f,.711f),oxide);
    stone=mix(stone,column.soil*1.201f,.39f*leach);
    stone=mix(stone,column.bedrock*.406f,.43f*black);
    F fracture=smooth(.061f,.438f,s.rock+.251f*lamina+.091f*s.fine);
    F facies=sat(grit+.39f*lamina-.117f*grain-.178f*dune);
    V flint=column.bedrock*(.61f+.917f*facies);
    stone=mix(stone,flint,sat(.269f*granite+.417f*fracture));
    F context=sat(.727f*ground.x+1.236f*ground.y+.319f*ground.z);
    F light=(.037f+.196f*terminator+.073f*direct*visibility+.69f*diffuse)*(.472f+.783f*context);
    V crust=stone*(light*hi(.451f,.764f+.418f*grit+.212f*grain+.099f*s.fine+.131f*lamina));
    crust=crust+V(.029f,.038f,.051f)*terminator;
    return mix(ground,crust,dry*(.533f-.421f*wet)*column.soilCover);
}

// Layered bedrock exposed by the same relief that supports the plants.
// A folded, tilted depositional coordinate traverses irregular units.
// Smaller seams follow the same deformation. Their mineral contrast
// fades toward its local expectation as a pixel spans several contacts.
struct Beds { F oxide,carbon,scarp; };
inline Beds sectionBeds(F datum,F spread,float thickness,float offset,int32_t key){
    F ratio=spread*(1.f/thickness);
    F support=smooth(.99f,.211f,ratio);
    if(!any(support>0.f))return {0,0,0};
    F q=datum*(1.f/thickness)+offset;
    F layer=floorF(q+.5f);
    F t=q-layer;
    I code=addi(muli(toI(layer),pitchX),ivec(key));
    I left=addi(code,ivec(-pitchX));
    F w=lo(.493f,.179f+.664f*ratio);
    F position=sat(.5f+.5f*t/w);
    F f=ease(position);
    F a=corner(left),b=corner(code);
    F m=corner(addi(left,ivec(pitchY))),n=corner(addi(code,ivec(pitchY)));
    F wall=(b-a)*sq(4.f*position*(1.f-position))*(.179f/w);
    return {mix(a,b,f)*support,mix(m,n,f)*support,wall*support};
}
// A joint forms at a transition in a three dimensional rock field.
// Erosion profile, stain and shadow follow the tilted contact normal.
// The physical width grows with local porosity and exposure.
struct Joint {
    V normal;
    F cut,rust,cast;
};
inline Joint crack(V plane,V ng,F u,F pressure,F cone,F fill){
    V tangent=plane-ng*dot(ng,plane);
    F l=sqrtF(.036f+dot(tangent,tangent));
    V axis=tangent*(1/l);
    F s=u;
    F radius=.0074f+.0257f*pressure;
    F width=radius+.613f*cone*l;
    F q=s/width;
    F gate=smooth(.312f,.072f,cone)*(radius/width)*smooth(.156f,.68f,l);
    F opening=sat(1.f-sq(q));
    F lip=gate*opening;
    F slope=lip*q;
    F sun=dot(key(),axis);
    F wash=gate*sq(sat(1.f-sq((s-.042f*sun)/(width+.041f))));
    F iron=sq(sat(1.f-sq(s/(width+.039f))))*gate;
    F coverage=smooth(.07f,.86f,fill);
    return {axis*(slope*coverage),lip*opening*coverage,iron*coverage,wash*coverage};
}
inline Joint fissure(const Frame& f,const Intersection& hit,V ng,F rock,F tilt,F width,F rough,F fold,F outlier,F lamina){
    if(!any(width*f.layers[8].scale<.312f))return {V(0),0,0,0};
    const auto& s=hit.field;
    const auto& a=f.layers[8];const auto& b=f.layers[9];
    F wash=smooth(.061f,.698f,rough+.468f*fold-.245f*s.rock+.174f*lamina);
    F shape=rock*smooth(.063f,.551f,tilt+.326f*wash);
    F dose=sat(.383f+.462f*rough+.277f*lamina+.37f*s.sediment);
    F d1=.716f*fold+.086f*s.residual.z;
    auto first=alpine::detail(f,8,solidPoint(f,hit),d1,width*a.scale);
    F matrix=first.height-.217f*fold+.207f*outlier+.091f*s.ridges+.083f*s.sediment;
    F d2=.387f*matrix+.215f*outlier;
    auto second=alpine::detail(f,9,solidPoint(f,hit),d2,width*b.scale);
    F cleave=second.height-.173f*matrix+.112f*lamina+.081f*s.fine;
    F fleck=sat(.51f+.53f*lamina-.39f*s.fine+.46f*fold+.32f*outlier);
    auto j=crack(first.gradient,ng,matrix,wash,width*a.scale,.357f*shape+.613f*dose);
    auto k=crack(second.gradient,ng,cleave,.83f*dose,width*b.scale,.339f*shape+.671f*wash);
    F joint=1.f+smooth(-.111f,.016f,-absF(matrix))*.287f;
    F weather=.271f+.801f*fleck;
    return {(j.normal+k.normal*joint)*weather,sat(j.cut+joint*k.cut)*weather,
            sat(j.rust+.71f*k.rust),sat(j.cast+k.cast*joint)*weather};
}
inline V outcropBeds(const Frame& frame,const Intersection& hit,V ng,V ground,F h,F grain,
              F diffuse,F terminator,F direct,F visibility,F grit,F lamina,F dry,F footprint,F pixel,const terrestrial::Column& column){
    const auto& s=hit.field;
    V n=hit.up;
    F metres=hit.t*(1.e6f*frame.pixelScale());
    F lateral=dot(n,s.divideGradient);
    V incline=s.divideGradient-n*lateral;
    F steep=len(incline);
    F open=smooth(7794.f,7840.f,h)*smooth(12800.f,10600.f,h)*smooth(172000.f,43000.f,metres);
    V edge=s.bedGradient-n*dot(n,s.bedGradient);
    F actual=lo(1.7f,len(edge));
    F rough=sat(.413f+.42f*grain+.54f*lamina-.19f*s.ridges+.61f*s.sediment);
    F stable=.392f*steep+.608f*actual;
    F rock=smooth(.41f,1.19f,stable+.255f*(grit-.52f)+.509f*(rough-.47f)+.19f*s.rock);
    F exposure=open*((.533f+.178f*dry)*rock)*1.16f;
    if(!any(exposure>0.f))return ground;
    // The deformation wavelength exceeds a typical outcrop by orders of
    // magnitude. At eye level these beds remain nearly parallel.
    const V solid=solidPoint(frame,hit);
    F warp=brook::cell(frame,6,solid,0x765ad7dbu);
    F bend=.17f*s.sediment+.22f*warp;
    F fold=brook::cell(frame,7,solid,0x6172ea5u)*smooth(211.f,84.f,pixel);
    // Tilt the beds at regional scale, then displace them by erosional
    // faults that also determine where the loose cover exposes the wall.
    F outlier=brook::cell(frame,8,solid,0x561b1ee7u)*smooth(61.f,19.f,pixel);
    F shear=(.94f*s.grain-.63f*s.sediment+.69f*s.rock+.594f*s.fine)*smooth(13.f,4.7f,pixel);
    F breach=outlier+.306f*shear+.24f*grain+.228f*s.sediment;
    F notch=smooth(.029f,.242f,absF(breach));
    F relief=11.57f*shear+24.31f*outlier+1.57f*lamina;
    F slip=smooth(-.073f,.053f,breach)*(.58f+.79f*fold);
    F datum=(h-7790.f)+173.f*s.ridges+169.f*warp+73.f*fold+31.1f*bend;
    datum=datum+1.94f*s.sediment+.75f*grain+relief*.383f+9.1f*slip;
    F patch=smooth(-.41f,.384f,.273f*fold+.304f*bend+.29f*grain+.61f*rough-.251f);
    F pavement=smooth(.061f,.792f,.37f*grit+.249f*lamina+.521f*shear
        +.35f*rough+.49f*outlier+.193f*(actual-steep));
    F block=smooth(.721f,1.43f,stable+.174f*shear+.214f*outlier+.121f*lamina);
    exposure=exposure*(.526f+.647f*patch)*(.491f+.571f*hi(pavement,block));
    F width=(.73f*pixel+.27f*footprint)*hi(.37f,lo(2.07f,stable)+.156f);
    F broad=sat(.571f+.38f*s.ridges+.067f*grain+.229f*warp+.317f*dry);
    auto a=sectionBeds(datum,width,93.23f,.646f,202319);
    auto b=sectionBeds(datum,width,24.32f,.712f,198014);
    auto c=sectionBeds(datum,width,6.17f,.311f,61553037);
    // Lamina resolves the sub-metre fractures at walking distance.
    F layers=.312f*a.oxide+.429f*b.oxide+.403f*c.oxide+.408f*lamina
        +.34f*shear+.261f*outlier-.126f*notch;
    F vein=.297f*a.carbon+.419f*b.carbon+.337f*c.carbon-.374f*lamina+.438f*breach;
    F face=.186f*a.scarp+.261f*b.scarp+.313f*c.scarp+.337f*lamina+.249f*shear;
    F ferric=sat(.07f+.749f*broad+.418f*layers+.27f*grain+.317f*lamina);
    F carbonate=smooth(.433f,.89f,vein-.38f*layers+.31f*grit+.138f*bend);
    F shale=smooth(.23f,.78f,-vein+.273f*layers+.183f*s.sediment);
    V red=column.bedrock*mix(V(1.264f,1.11f,.99f),V(.991f,.751f,.601f),ferric);
    V stone=mix(column.bedrock*.52f,column.bedrock*1.443f,sat(.724f*grit+.53f*layers));
    V bed=mix(stone,red,dry*(.643f+.209f*pavement));
    bed=mix(bed,column.bedrock*1.226f,.61f*carbonate);
    bed=mix(bed,column.bedrock*.452f,.613f*shale);
    // Broken surfaces expose harder ledges. Low cloud and sky still
    // illuminate the sheltered strata that face away from the key.
    auto chip=fissure(frame,hit,ng,rock,stable,pixel+.17f*footprint,rough,fold,outlier,lamina);
    F rust=sat(.31f+.46f*grain+.39f*s.sediment+.24f*lamina);
    V rind=column.bedrock*mix(V(.52f,.51f,.613f),V(1.367f,1.062f,.803f),rust);
    bed=mix(bed,rind,chip.rust*.186f);
    V rockNormal=norm(ng-incline*(.887f*face)+V(-.061f,.104f,.081f)*(grain+lamina)-chip.normal*2.08f);
    F sun=visibility*terminator*sqrtF(sat(dot(rockNormal,key())+.056f));
    F scarp=.267f*(1.f-notch)+.361f*absF(face);
    F tint=hi(.423f,1.03f+.351f*grain+.321f*lamina+.217f*s.fine-.984f*scarp);
    F sky=sat(.59f+.38f*dot(rockNormal,n)-.101f*lo(1.7f,steep));
    V irradiance=V(.055f,.061f,.081f)+V(.209f,.243f,.331f)*(sky*terminator)
        + V(1.02f,.923f,.871f)*(.29f*diffuse+.64f*sun+.049f*direct*visibility);
    V cliff=mix(bed,column.snow,column.frost)*irradiance*(tint*hi(.286f,1.f-chip.cut*.247f-chip.cast*.173f));
    F luma=.236f*ground.x+.687f*ground.y+.077f*ground.z;
    F shade=.236f*cliff.x+.687f*cliff.y+.077f*cliff.z;
    cliff=cliff*hi(.67f,lo(1.71f,1.f+.436f*(luma-shade)/(.062f+shade)));
    F shore=s.riverCover*smooth(22.f,.06f,s.margin);
    return mix(ground,cliff,sat(exposure*(1.f-.82f*shore)));
}
