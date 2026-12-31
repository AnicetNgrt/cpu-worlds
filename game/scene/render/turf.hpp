#pragma once
// Ground contact material. Included after terrain.hpp defines Intersection.
#include "seedbed-light.hpp"
#include "plant-habit.hpp"
namespace turf {
struct Layer {F value;V gradient;};
inline Layer octave(const Frame& f,int index,V p,F span,F warp=0){
    auto field=f.layers[index];
    F gate=smooth(.624f,.094f,span*field.scale);
    if(!any(gate>0))return {0,V(0)};
    const auto& origin=f.grainOrigin[index-11];
    field.phaseX=origin.x;field.phaseY=origin.y;field.phaseZ=origin.z;field.salt=origin.salt;
    auto signal=sample<true,true>(field,p,warp);
    V gradient=V(field.axisU)*signal.du+V(field.axisV)*signal.dv+V(field.axisW)*signal.dw;
    return {signal.h*gate,gradient*(field.wavelengthMeters*gate)};
}

// A fallen leaf or a mineral inclusion is contained within a single
// 98 mm grain cell. At full filter support a leaf radius is bounded
// by .307*sqrt(1.52). For the shard use max(A,B)^2 >= .6*A^2+.4*B^2.
// This bounds the radius below .4, leaving .085 for centre jitter.
struct Inclusions {F plant=0.f,quartz=0.f,tone=0.f;};
inline Inclusions fragment(const Frame& f,V p,F width,V up,F floor,F clast){
    const auto& cell=f.layers[13];
    const auto& start=f.grainOrigin[2];
    V a(cell.axisU),b(cell.axisV),c(cell.axisW);
    F x=dot(a,p)+start.x,y=dot(b,p)+start.y,z=dot(c,p)+start.z;
    F i=floorF(x),j=floorF(y),k=floorF(z);
    I seed=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(start.salt)));
    F u=corner(addi(seed,ivec(0x1d16ebbf))),v=corner(addi(seed,ivec(0x625c1cab)));
    F w=corner(addi(seed,ivec(0x70a51455))),shape=corner(addi(seed,ivec(0x186c8789)));
    F age=corner(addi(seed,ivec(0x6bb2a79d)));
    V r(x-i-.5f-.085f*w,y-j-.5f-.085f*age,z-k-.5f-.085f*shape);
    V n=norm(V(dot(a,up),dot(b,up),dot(c,up)));
    V axis(u,v,w);
    V q=axis-n*dot(n,axis);
    F energy=dot(q,q);
    V along=q*(1.f/sqrtF(hi(.003f,energy)));
    V across(n.y*along.z-n.z*along.y,n.z*along.x-n.x*along.z,n.x*along.y-n.y*along.x);
    F t=dot(r,along)/(.264f+.043f*shape);
    F s=dot(r,across)/(.121f+.028f*u);
    F h=dot(r,n)*3.91f;
    F band=lo(.52f,.121f+4.815f*width*cell.scale);
    F fade=smooth(.021f,.005f,width)*smooth(.003f,.072f,energy);
    // A fallen leaf narrows into its stalk, bends about its midrib
    // and curls as it dries. Narrow blades leave the same basal node.
    // Use the full ellipse for compact support, including the curl.
    F vein=s-(.29f*u+.19f*shape)*sq(t);
    F blade=1.f+sq(smooth(.12f,.61f,u))*2.7f;
    F stem=.741f+.211f*sat(.5f+.93f*t);
    F tip=sat(.286f+.71f*absF(t));
    F half=stem*(1.f-.27f*tip);
    F split=absF(vein)*blade/half;
    F rib=sqrtF(.0081f+.39f*sq(band));
    F spine=bell(vein/rib)*(.09f/rib);
    F outline=hi(sq(s),sq(split));
    F leaf=ease(sat(.5f+.5f*(1.f-sq(t)-outline-sq(h))/band));
    F sliver=hi(.79f*absF(t)+.38f*absF(h),.817f*absF(s)+.247f*absF(t));
    F shard=ease(sat(.5f+.5f*(1.f-sq(sliver)-sq(h)-.5f*sq(t))/band));
    return {floor*fade*leaf,clast*fade*shard*(.168f+.431f*age),
            sat(.38f+.452f*age+.164f*spine-.117f*s)};
}

#include "strand.hpp"
// Site moisture and succession for independent garden objects.
template<class T> struct Colony { T water,bank,age; };
template<class T,class Smooth> inline Colony<T> colony(T water,T lineage,T growth,Smooth smoothUnit){
    T available=smoothUnit(water);
    T bank=smoothUnit(-.19f+available*1.193f+1.41f*lineage+.207f*growth);
    return {available,bank,smoothUnit(.836f*bank+.211f*available)};
}
#include "parent-bed.hpp"
// A lodged pair of decaying leaf blades. Their shared stem follows one
// sheltered grain cell of the bed. The tip curls, the buried end frays
// and the exposed surfaces age at different rates. Work directly in
// the lifted grain chart so adjacent pixels and cameras share the leaf.
struct Fallen {V colour;F mass;};
inline Fallen litterfall(const Frame& f,V p,V up,F span,F moisture){
    const auto& cell=f.layers[12];
    const auto& start=f.grainOrigin[1];
    float wavelength=cell.wavelengthMeters;
    V a(cell.axisU),b(cell.axisV),c(cell.axisW);
    F x=dot(a,p)+start.x,y=dot(b,p)+start.y,z=dot(c,p)+start.z;
    F i=floorF(x),j=floorF(y),k=floorF(z);
    I seed=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(start.salt)));
    F u=corner(addi(seed,ivec(0x513bcd1f))),v=corner(addi(seed,ivec(0x704718a1)));
    F w=corner(addi(seed,ivec(0x473518a7))),age=corner(addi(seed,ivec(0x2943fdab)));
    F hue=corner(addi(seed,ivec(0x0813ec25)));
    V n=V(dot(a,up),dot(b,up),dot(c,up))*wavelength;
    V stem(u,v,w);
    stem=stem-n*dot(n,stem);
    F strength=dot(stem,stem);
    stem=stem*(1.f/sqrtF(hi(.003f,strength)));
    V side=cross(n,stem);
    V r(x-i-.5f,y-j-.5f,z-k-.5f);
    F boundary=hi(sq(r.x),hi(sq(r.y),sq(r.z)));
    F half=smooth(.249f,.163f,boundary)*smooth(.003f,.072f,strength);
    F t=dot(r,stem)-.118f*hue,s=dot(r,side)-.126f*age;
    F h=dot(r,n)-.139f*u;
    F width=span*cell.scale;
    F pigment=sat(.49f+.427f*hue+.216f*age-.38f*moisture);
    // Area is the product of the integrated transverse strip and
    // the longitudinal taper. The curved twist breaks the bilateral
    // silhouette without repeating a fixed cut-out under every tree.
    auto blade=[&](F axial,F radius,F length,F wide){
        F x=axial/length;
        F p=sat(1.f-sq(x));
        F bend=radius-(.049f*v*x+.058f*w)*x;
        F rip=1.f-.52f*sat(1.f-sq(8.f*(x+.49f*age)))*sat(.58f+13.f*bend);
        F y=wide*p*(.88f+.22f*x)*rip;
        F kernel=sqrtF(.000061f+sq(y)+.283f*sq(width));
        F cover=smooth(1.48f,.41f,sq(bend/kernel))*(y/kernel);
        F grain=sqrtF(.000133f+.14f*sq(width));
        F mid=bell(bend/grain)*(.0115f/grain);
        return V(cover,cover*sat(.383f+.31f*x+.37f*mid+.18f*side.x),0.f);
    };
    V first=blade(t-.084f,s,.186f+.049f*u,.073f+.022f*w);
    V last=blade(.68f*(-t+s)-.11f,-.68f*(s+t),.131f+.033f*w,.039f+.018f*v);
    F buried=smooth(.149f,.051f,sq(h))*half*smooth(.107f,.029f,span);
    F top=first.x+last.x*(1.f-first.x);
    F ribs=first.y+last.y*(1.f-first.x);
    V copper=mix(V(.624f,.563f,.481f),V(1.577f,1.079f,.519f),pigment);
    V marks=V(.491f,.453f,.361f)*(ribs-.44f*top);
    return {(copper*top+marks)*buried,top*buried};
}

// Vary the exposed seedbed, damp roots, mulch, thatch and leaf density
// together across a continuous patch. The fine-scale normal and tint use
// derivatives from the same material lattice. The partial footprint term
// compensates for upright stems crossing an oblique contact.
// 1, or 0 where the plan of a town lets no wild plant root: a house's plot, the strip beside a way. Asked by the ground's own point, as the garden asks for its plants.
inline bool turfGridEnabled(){
    static const bool enabled=[]{
        const char* value="1";
        return value&&value[0]=='1'&&value[1]==0;
    }();
    return enabled;
}
inline F tilledScalar(const Frame& f,const Intersection& hit,V d){
    static const bool on=[]{const char* q="1";return q&&*q=='1';}();
    F kept(1.f);if(!on||!civ::growth().near(f.crust.xyz,2000.))return kept;
    constexpr int lanes=int(sizeof(F)/4);const V p=d*(hit.t*1.e6f)+V(f.up)*f.clearance;
    alignas(64) float x[lanes],y[lanes],z[lanes],k[lanes];std::memcpy(x,&p.x,sizeof x);std::memcpy(y,&p.y,sizeof y);std::memcpy(z,&p.z,sizeof z);
    const double* e=f.crust.xyz;const double l=(planets[0][0]*1.e6+double(f.level))/std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
    for(int i=0;i<lanes;i++){double q[3]={e[0]*l+x[i],e[1]*l+y[i],e[2]*l+z[i]};const double r=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);for(double& v:q)v/=r;k[i]=civ::growth().occupied(q,r,.06,2.)?0.f:1.f;}
    std::memcpy(&kept,k,sizeof k);return kept;
}
inline F tilled(const Frame& f,const Intersection& hit,V d){
    if(!turfGridEnabled())return tilledScalar(f,hit,d);
    static const bool on=[]{const char* q="1";return q&&*q=='1';}();
    F kept(1.f);if(!on||!civ::growth().near(f.crust.xyz,2000.))return kept;
    static thread_local auto sweep=std::make_unique<civ::Growth::TurfGrid>();
    const auto& ground=civ::growth();
    constexpr int lanes=int(sizeof(F)/4);const V p=d*(hit.t*1.e6f)+V(f.up)*f.clearance;
    alignas(64) float x[lanes],y[lanes],z[lanes],k[lanes];std::memcpy(x,&p.x,sizeof x);std::memcpy(y,&p.y,sizeof y);std::memcpy(z,&p.z,sizeof z);
    const double* e=f.crust.xyz;const double l=(planets[0][0]*1.e6+double(f.level))/std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
    // Widely spaced samples do not amortize the cell survey. The
    // scalar and filtered routes apply the identical occupancy test.
    const F interval=hit.t*(f.projection*1.e6f);
    const bool coarse=!any(interval<.764f),fine=any(interval<.136f);
    for(int i=0;i<lanes;i++){
        double q[3]={e[0]*l+x[i],e[1]*l+y[i],e[2]*l+z[i]};
        const double r=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);
        for(double& v:q)v/=r;
        const bool closed=coarse?ground.occupied(q,r,.06,2.):
                           fine?sweep->test<1>(ground,q,r):sweep->test<2>(ground,q,r);
        k[i]=closed?0.f:1.f;
    }
    std::memcpy(&kept,k,sizeof k);return kept;
}
// How far the ground under each ray belongs to a town: civ::Growth::settled(), as the seeds ask it. 0 on other worlds.
inline F settled(int world,V up){
    F part(0.f);const auto& ground=civ::growth();if(world!=0||ground.empty())return part;
    const auto all=[](double v){return _mm512_set1_pd(v);};
    const __m512d none=_mm512_setzero_pd(),one=all(1.);
    __m256 half[2];
    for(int h=0;h<2;h++){
        const auto wide=[h](F v){return _mm512_cvtps_pd(h?_mm512_extractf32x8_ps(v.v,1):_mm512_castps512_ps256(v.v));};
        __m512d x=wide(up.x),y=wide(up.y),z=wide(up.z),most=none;
        const __m512d l=_mm512_sqrt_pd(x*x+y*y+z*z);const __mmask8 met=_mm512_cmp_pd_mask(l,all(.5),_CMP_GT_OQ);      // the others met no ground
        x=x/l;y=y/l;z=z/l;
        if(met)ground.eachTown([&](const civ::D3& way,double radius){
            const __m512d R=all(civ::RADIUS[0]),dx=(x-all(way.x))*R,dy=(y-all(way.y))*R,dz=(z-all(way.z))*R,d=dx*dx+dy*dy+dz*dz;
            const double reach=radius+48.01;
            if(!_mm512_mask_cmp_pd_mask(met,d,all(reach*reach),_CMP_LT_OQ))return;      // all these rays are too far from this town
            const __m512d w=_mm512_min_pd(_mm512_max_pd(one-(_mm512_sqrt_pd(d)-all(radius))/all(48.),none),one);
            most=_mm512_max_pd(most,w*w*(all(3.)-all(2.)*w));
        });
        half[h]=_mm512_cvtpd_ps(_mm512_maskz_mov_pd(met,most));
    }
    return _mm512_insertf32x8(_mm512_castps256_ps512(half[0]),half[1],1);
}
// Loose ground drifts and is carried: heaps of 1.1 m, .37 m and .12 m, fixed in the planet. -1 to 1; what is finer than the pixel fades to its mean, 0.
inline float strewn(const double* p,float pixel){
    float sum=0.f;const double size[3]={1.1,.37,.12};const float part[3]={.55f,.28f,.17f};
    for(int k=0;k<3;k++){
        const float seen=std::clamp(1.5f-2.f*pixel/float(size[k]),0.f,1.f);if(!(seen>0.f))continue;
        int c[3];float u[3];for(int i=0;i<3;i++){const double q=p[i]/size[k]+7.3*k,b=std::floor(q);c[i]=int(b);const float w=float(q-b);u[i]=w*w*(3.f-2.f*w);}
        float v=0.f;for(int n=0;n<8;n++){
            uint32_t h=uint32_t(c[0]+(n&1))*0x9e3779b1u^uint32_t(c[1]+(n>>1&1))*0x85ebca77u^uint32_t(c[2]+(n>>2))*0xc2b2ae3du;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;
            v+=float(h>>8)*0x1p-24f*((n&1)?u[0]:1.f-u[0])*((n&2)?u[1]:1.f-u[1])*((n&4)?u[2]:1.f-u[2]);}
        sum+=part[k]*seen*(2.f*v-1.f);
    }
    return sum;
}
// How much of the green there is at the edge of kept ground (a house's plot, the strip beside a way): all of it from half a metre outside, tongues up to a metre
// inside, instead of a line. Of a narrow and a wide edge the greener counts. Wild plants still root up to it, so single tufts stand in the strewn sand.
template<class M>
inline F tilledEdge(const Frame& f,const Intersection& hit,V d,F plot,M close){
    static thread_local auto sweep=std::make_unique<civ::Growth::EdgeGrid>();const auto& ground=civ::growth();
    if(!ground.near(f.crust.xyz,2000.))return plot;
    constexpr int lanes=int(sizeof(F)/4);const V p=d*(hit.t*1.e6f)+V(f.up)*f.clearance;const F ask=sel(close,F(1.f),F(0.f)),wide=hit.t*(f.projection*1.e6f);
    alignas(64) float x[lanes],y[lanes],z[lanes],k[lanes],a[lanes],w[lanes];std::memcpy(x,&p.x,sizeof x);std::memcpy(y,&p.y,sizeof y);std::memcpy(z,&p.z,sizeof z);std::memcpy(k,&plot,sizeof k);std::memcpy(a,&ask,sizeof a);std::memcpy(w,&wide,sizeof w);
    const double* e=f.crust.xyz;const double l=(planets[0][0]*1.e6+double(f.level))/std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
    for(int i=0;i<lanes;i++)if(a[i]>0.f){
        double q[3]={e[0]*l+x[i],e[1]*l+y[i],e[2]*l+z[i]};const double at[3]={q[0],q[1],q[2]},r=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);for(double& v:q)v/=r;
        const double away=sweep->distance(ground,q,r);if(!(away<1.2))continue;      // open ground
        const float gap=float(away),heap=strewn(at,w[i]);      // metres to the edge, below 0 inside
        const auto green=[&](float reach,float soft){
            const float mid=std::clamp((gap-.12f)/reach,-1.f,1.f);if(!(mid>-1.f&&mid<1.f))return mid>0.f?1.f:0.f;      // the heaps have no weight here
            const float s=std::clamp(.5f+(gap-.12f)/soft+.75f*(1.f-mid*mid)*heap,0.f,1.f);return s*s*(3.f-2.f*s);
        };
        k[i]=std::max(green(1.08f,1.7f),away<.5?green(.38f,.6f):k[i]);
    }
    F open;std::memcpy(&open,k,sizeof open);return open;
}
inline V surface(const Frame& f,const Intersection& hit,V d,V ng,V ground,F h,F pixel,F footprint,
                 F visibility,F terminator,F diffuse,F growth,F slope,F dry,const terrestrial::Column& column,seedbedLight::Patch* skin=nullptr,
                 const F* planted=nullptr,const F* survey=nullptr){
    F metres=hit.t*(1.e6f*f.pixelScale());
    F zone=(planted?F(1):smooth(7790.33f,7795.f,h))*(1.f-column.frost);
    // Inclined soil loses its cover before the stone itself is
    // exposed. Keep the mineral face visible on the steep side.
    F clast=smooth(.03f,.204f,hit.field.rock);
    F opacity=zone*smooth(480.f,123.f,metres)*hi(clast,smooth(1.37f,.54f,slope))*(1-sat(hit.field.riverWet));
    if(canyonstrata::on()&&any(opacity>0.f)){V fall=hit.field.bedGradient-hit.up*dot(hit.up,hit.field.bedGradient);F part=smooth(.85f,1.40f,len(fall));if(any(part>.01f))opacity=opacity*(1.f-part*canyonstrata::share(f,hit.dp,pixel));}
    if(volcano::enabled())opacity=opacity*(1.f-volcano::openRock);      // clinker and ash have their own grain
    F beach=smooth(8.13f,1.428f,h-7790.f)*smooth(-.41f,-.163f,h-7790.f);
    if(!newland::shelter.lands.empty()&&!planted){
        const F iced=newland::iced(hit.up);
        if(any(iced>0.f)){
            beach=mix(beach,smooth(1.9f,.45f,h-7790.f)*smooth(-.41f,-.163f,h-7790.f),iced);
            const F low=smooth(7790.2f,7791.6f,h)*(1.f-column.frost);opacity=opacity+iced*(low-zone)*smooth(480.f,123.f,metres)*hi(clast,smooth(1.37f,.54f,slope))*(1-sat(hit.field.riverWet));
        }
    }
    if(isles::on())beach=sel(hit.field.islet>0.f,hit.field.coral*smooth(-.41f,-.163f,h-7790.f),beach);
    if(landsheet::on())beach=sel(hit.field.washed>0.f,hi(hit.field.coral,beach*(1.f-hit.field.surveyed)),beach);
    beach=mix(beach,hit.field.coral,hit.field.coast);      // also on the bars that a trough between two waves lays bare. Only a sheet knows where its sand ends
    // The eroded reach extends into the sea. Use the same hand-off as
    // brook::shade so exposed alluvium retains the marine deposit until
    // the inland material actually occupies its projected area.
    F level=(f.level-7790.f)+hit.field.raw;
    F channel=sel(hit.field.lake>.0001f,F(1),smooth(.04f,1.82f,level));
    // Resolve the physical sand edge before weighting its grain detail.
    // Using the strength of the detail as the amount of sand moves the
    // edge across a pixel when only the size of that pixel has changed.
    const F grainWeight=smooth(480.f,141.f,metres);
    beach=mask(beach*(1.f-channel*sat(hit.field.riverCover)),grainWeight>0.f);
    if(planted)beach=F(0);
    if(!any((opacity>0.f)|(beach>0.f)))return ground;
    F width=.593f*pixel+.407f*sqrtF(footprint*pixel);
    // Evaluate the settled ray in the lifted local frame. Both a steep
    // fracture and a flat valley now see grains of the same physical size.
    V p=d*(hit.t*1.e6f)+V(f.up)*f.clearance;
    auto bed=octave(f,11,p,width);
    auto patch=octave(f,12,p,width,.52f*bed.value);
    auto mound=octave(f,13,p,width,.536f*patch.value+.513f*bed.value);
    auto frond=octave(f,14,p,width,.568f*mound.value+.327f*patch.value);
    auto thread=octave(f,15,p,width,.89f*frond.value);
    auto speck=octave(f,16,p,width,.61f*thread.value);
    V crest(0.f);
    if((isles::on()||warmcoast::on())&&any((hit.field.coral>0.f)&(beach>0.f))){
        // Grass and sand meet in tufts and tongues; where these are finer than the pixel their share remains.
        const F room=.16f+.84f*smooth(.05f,.9f,width),lump=.42f*bed.value+.30f*patch.value+.16f*mound.value;
        beach=mix(beach,sat((beach-.5f+.55f*lump)/room+.5f),smooth(.02f,.15f,hit.field.coral));
        if(any(width<.09f)){
            // Ripples of the wind in dry sand, a hand's width apart, steeper on the lee side, fading out in patches.
            const auto& cell=f.layers[11];const auto& o=f.grainOrigin[0];const V a(cell.axisU),b(cell.axisV),c(cell.axisW);
            const F x=dot(a,p)+o.x,y=dot(b,p)+o.y,w=dot(c,p)+o.z;F size[2];V slopes[2];const float comb[2][3]={{14.f,9.f,7.f},{9.f,-14.f,8.f}};
            for(int k=0;k<2;++k){V g=a*F(comb[k][0])+b*F(comb[k][1])+c*F(comb[k][2]);g=g-hit.up*dot(g,hit.up);size[k]=sqrtF(dot(g,g)+.0001f);
                const F turn=6.2831853f*(comb[k][0]*x+comb[k][1]*y+comb[k][2]*w)+6.f*bed.value+3.2f*patch.value;
                const V course=g*6.2831853f+bed.gradient*(6.f/1.85f)+patch.gradient*(3.2f/.432f);const F step=width*6.2831853f*size[k];
                slopes[k]=course*(.0024f*(smooth(2.4f,.7f,step)*sine(turn+1.5707963f)+.34f*smooth(1.2f,.35f,step)*sine(2.f*turn+2.2f)));}
            crest=mix(slopes[1],slopes[0],smooth(-.15f,.15f,(size[0]-size[1])/(size[0]+size[1])))*smooth(-.45f,.25f,.6f*hit.field.grain+.55f*bed.value);
        }
    }
    // Beach sand lies only where no sward stands. In the plot of a house or
    // beside a way, where nothing roots, turf country shows its own earth.
    if(!planted&&any((beach>0.f)&(hit.field.islet<.0001f))){
        const F above=h-7790.f,river=hit.field.riverCover,open=survey?*survey:F(1.f);
        // Ask the plant map itself: a column out of the ground archive carries no guilds.
        // lawn: the planted ground of a town. Its grass is sown by the same share, and no sand lies on it.
        const F town=settled(f.id,hit.up);
        F mapped(0.f),lawn(0.f);
        if(any((open<1.f)|(town>0.f))){
            const auto plants=ecology::region(hit.up);const F herbs=plants.shrubs()+.34f*plants.tree();
            mapped=smooth(.04f,.22f,herbs);lawn=town*community::kept(herbs);
        }
        F turf=community::watered(above,river,lawn);
        if(warmcoast::on()){
            const F low=community::sandy(sq(biosphere::latitude(hit.up)),above,river);
            if(any(low>0.f))turf=turf*hi(community::turfed(low,community::lump(f.crust.xyz,hit.dp,width)),lawn);
        }
        turf=mix(turf,lawn,hit.field.coast);      // the law of the shore knows where its sand ends
        beach=beach*(1.f-mask(turf*hi(mix(mapped,smooth(0.f,.30f,column.sward),open),lawn),hit.field.islet<.0001f));
    }
    beach=beach*grainWeight;
    V below=ground;
    seedbedLight::Patch sand;
    if(any(beach>0.f)){
        Inclusions chips{};
        if(any((width<.021f)&(beach>0.f)))
            chips=fragment(f,p,width,hit.up,0.f,1.f);
        below=strand(hit,d,ng,ground,level,width,slope,diffuse,terminator,visibility,beach,
                     bed,patch,mound,frond,thread,speck,chips,column.bedrock,skin?&sand:nullptr,crest);
        opacity=opacity*(1.f-beach);
        if(!any(opacity>0.f)){
            if(skin)*skin=sand;
            return below;
        }
    }
    F wet=hit.field.riverCover*smooth(8.f,-.62f,hit.field.margin);
    F fertile=sat(.211f+growth*.641f+wet*.187f-.47f*sq(slope)+.373f*bed.value+.412f*patch.value);
    F loam=.82f*patch.value+.54f*mound.value+.32f*frond.value+.14f*thread.value;
    F grainTone=.51f*mound.value+.74f*frond.value+.55f*thread.value+.34f*speck.value;
    F moss=smooth(-.082f,.762f,fertile+loam*.13f+.217f*grainTone);
    F flake=smooth(-.21f,.548f,.61f*moss+grainTone-.28f*wet-.33f);
    F fibre=smooth(.057f,.548f,grainTone+.28f*thread.value-.539f*frond.value+.417f*mound.value);
    F glints=smooth(.14f,.72f,.484f*frond.value+.897f*thread.value+.914f*speck.value);
    // Leaves and twigs mask broad mineral mottling on a rooted
    // woodland floor. Keep the fine grain and cover response.
    F litter=smooth(.147f,.661f,column.trees)*smooth(.731f,.139f,dry);
    F humus=loam+(.227f*frond.value+.24f*thread.value-.451f*patch.value-.188f*mound.value)*litter;
    V earth=column.soil*hi(.429f,.88f+.354f*humus+.217f*fibre);
        F soil=moss*(1.f-dry)*sat(wet+column.trees);
    F outcrop=hi(clast,smooth(.241f,.727f,hit.field.rock+.417f*sq(slope)+.087f*bed.value));
    if(planted)soil=soil*(*planted);
    const F plot=planted?F(1):survey?*survey:tilled(f,hit,d);if(any(plot<1.f)){soil=soil*plot;outcrop=outcrop*plot;}      // no grass, and no moss on rock
    Inclusions flecks{};
    auto organic=::peri::geo::loam::depth(column,hit.field,hit.up);
    F pile=sat(.34f+.58f*organic.wood+.43f*organic.spent+.27f*bed.value-.24f*patch.value);
    F floor=hi(litter,organic.mantle*pile)*(1.f-outcrop);
    if(any((width<.021f)&(opacity>0.f)&((floor>0.f)|(clast>0.f))))
        flecks=fragment(f,p,width,hit.up,floor,clast);
        V pigment=earth;
    V husk=column.soil*mix(V(.571f,.539f,.443f),V(1.608f,1.211f,.67f),flecks.tone);
    pigment=mix(pigment,husk,flecks.plant);
    pigment=pigment*(1.f-.31f*wet);
    V slopeField=bed.gradient*.257f+patch.gradient*.321f+mound.gradient*(.268f+.33f*moss)+
        frond.gradient*.43f+thread.gradient*.356f+speck.gradient*.198f;
    slopeField=slopeField-ng*dot(ng,slopeField);
    V normal=norm(ng-slopeField);
    V k=key();
    F sun=dot(normal,k);
    F light=sqrtF(sat(sun+.053f))*terminator*visibility;
    F ao=hi(.492f,.811f+.171f*humus+.158f*grainTone+.011f*flake);
    V ambient=V(.269f,.344f,.412f)*(terminator*sat(.89f+.43f*dot(ng,k)));
    V incident=ambient+V(.049f,.052f,.055f)+V(1.1f,1.043f,.896f)*(.669f*light+.448f*diffuse);
    V color=pigment*incident*(ao*.883f);
    if(skin){
        skin->normal=normal;
        skin->albedo=pigment*(.654f+.407f*ao);
        skin->herb=soil;
        skin->polish=(.062f+.191f*wet)*glints;
    }
    F sunray=pow16(sat(dot(normal,norm(k-d))));
    F glint=(.123f+.21f*wet)*glints*visibility*terminator*sunray;
        color=color+V(.861f,.905f,.728f)*glint;
    color=color+V(.014f,.033f,.061f)*(terminator*(1-.41f*ao));
    // Exposed outcrops interrupt the herb layer. Follow their actual
    // folded sediment, bleaching polished edges and leaving lichen in
    // protected seams. Pigment uses the same fixed joints at every scale.
    if(any(outcrop>0)){
        F etched=absF(mound.value+.457f*patch.value+.21f*frond.value);
        F section=(hit.field.raw-f.low)-hit.field.section;
        F span=width*alpine::sectionExtent(hit.up,ng,d,hit.field.sectionSlope);
        F striation=sediment::band(section*6.171f+bed.value*4.21f+patch.value*1.72f+frond.value*.427f,7481)*smooth(.089f,.018f,hi(width,span));
        F fleck=sat(.489f+.431f*bed.value+.24f*patch.value+.169f*grainTone+.28f*frond.value+.172f*striation);
        V granite=column.bedrock*(.43f+1.092f*fleck);
        // The freshly fractured face is less iron stained than the
        // loose soil. The 21 mm and finer phases resolve crystal flecks.
        F crystal=.224f*thread.value+.178f*speck.value+.173f*frond.value;
        V fracture=column.bedrock*V(.673f,.817f,1.04f)*hi(.39f,.774f+.462f*fleck+crystal);
        granite=mix(granite,fracture,clast*(1.f-.72f*dry));
        granite=granite*(1.f+flecks.quartz);
        if(any((outcrop>0.f)&(width<.096f))){
            // The joint is the zero set of one broken plane. Recover the
            // warp derivative in world metres from the octave gradients.
            auto warp=[](int k,V g){
                auto a=[](int k,int j){
                    const auto& b=basis[k];
                    return float(.391*b[j]-.277*b[3+j]+.197*b[6+j]);
                };
                return dot(g,V(a(k,0),a(k,1),a(k,2)));
            };
            V b=bed.gradient*f.layers[11].scale;
            V p=patch.gradient*f.layers[12].scale+b*(.52f*warp(12,patch.gradient));
            V m=mound.gradient*f.layers[13].scale+(p*.536f+b*.513f)*warp(13,mound.gradient);
            F plane=patch.value+.373f*bed.value+.147f*mound.value;
            V g=p+b*.373f+m*.147f;
            V tangent=g-ng*dot(g,ng);
            F rise2=dot(tangent,tangent);
            F gate=smooth(.096f,.019f,width);
            F strain=smooth(-.39f,.48f,.346f*bed.value+.47f*mound.value+.327f*frond.value-.17f*thread.value);
            F exposed=.23f+.77f*strain;
            F radius=.0027f+.0069f*exposed;
            // Add the pixel variance to the seam variance and preserve
            // optical area as the aperture narrows below a pixel.
            F span=sqrtF(sq(radius)+.209f*sq(width));
            F path=plane/sqrtF(.036f+rise2);
            F open=gate*smooth(.036f,.69f,rise2)*exposed;
            F joint=bell(path/span)*(radius/span)*open;
            F rind=bell(path/(span+.023f))*open;
            F weather=gate*bell(1.71f*etched);
            granite=granite*(1.f-.641f*joint)*(1.f-.149f*weather);
            granite=granite*mix(V(1.f),V(.847f,.66f,.49f),rind*.61f);
        }
        F lichen=smooth(.26f,.732f,grainTone*.412f+moss*.42f+.261f*bed.value-.413f*etched);
        granite=mix(granite,column.herb*(.66f+.61f*fleck),lichen);
        // A clast raises the ground through its mantle. Leave the low
        // toe buried in litter and open stone only where a broken face
        // sheds the mat. Direction and relief follow the same joints
        // as the close moss and mineral patches above.
        F rooted=smooth(.081f,.481f,column.grass+1.32f*column.trees+.18f*wet)*
                 (1.f-smooth(.09f,.69f,dry))*(1.f-sat(column.frost));
        F mantle=rooted*smooth(.012f,.106f,hit.field.rock);
        if(any(mantle>0.f)){
            F drain=smooth(.977f,.467f,dot(ng,hit.up));
            F grove=smooth(.046f,.511f,column.trees);
            F hold=sat(.49f+.389f*grove+.125f*wet-.31f*drain+.27f*loam);
            F peel=.654f*bed.value-.791f*patch.value+.317f*mound.value;
            F ledge=.224f+.537f*hold+.135f*grove;
            F open=smooth(-.162f,.214f,hit.field.rock-ledge+peel-.151f*etched+.19f*drain);
            F seam=bell((bed.value+.718f*patch.value+.206f*mound.value)*8.71f);
            V base=skin?skin->albedo:pigment;
            F humus=sat(.37f+.439f*hold+.327f*bed.value+.316f*grainTone);
            V biota=mix(column.soil*V(.83f,.667f,.531f),column.herb*V(.961f,.964f,.767f),humus);
            F loss=sat(.113f+.159f*hold+.101f*grove+.097f*seam);
            V face=mix(granite*(1.f-loss),biota,.144f+.267f*hold);
            F apron=smooth(.027f,.541f,hit.field.rock)*(.163f+.196f*loam);
            V crust=mix(base,biota,sat(apron));
            granite=mix(granite,mix(crust,face,open),mantle);
            lichen=mix(lichen,1.f-open,mantle);
            if(skin){
                V scarp=bed.gradient*.393f-patch.gradient*.524f+mound.gradient*.318f;
                scarp=scarp-ng*dot(scarp,ng);
                V eroded=norm(skin->normal-scarp*(outcrop*mantle*(.119f+.317f*open)));
                skin->normal=sel(outcrop*mantle>0.f,eroded,skin->normal);
            }
        }
        V mineral=granite*incident+V(.041f,.062f,.071f)*terminator;
        color=mix(color,mineral,outcrop);
        if(skin){
            skin->albedo=mix(skin->albedo,granite,outcrop);
            skin->herb=mix(skin->herb,lichen,outcrop);
        }
    }
    if(any(dry>0.f)){
        // Eolian crusts break around the grains of the same exposed bed.
        // Fine components taper out before the plate structure and iron.
        F fissure=smooth(.145f,.008f,absF(patch.value+.413f*mound.value+.131f*frond.value-.153f));
        F dust=sat(.487f+.43f*bed.value-.413f*hit.field.rock+.289f*patch.value+.317f*flake);
        F hematite=sat(.425f+.418f*hit.field.sediment+.441f*bed.value+.188f*patch.value+
            .139f*mound.value+.129f*hit.field.ridges+.224f*thread.value);
        V red=column.soil*mix(V(1.08f,1.044f,.98f),V(.801f,.599f,.49f),hematite);
        V sand=mix(red,column.soil*1.231f,.537f*dust);
        V crust=mix(sand,column.bedrock*.651f,sat(.51f*outcrop+.147f*loam+.414f*glints));
        F wash=hi(.361f,.769f+.199f*loam+.079f*grainTone+.177f*fibre-.286f*fissure);
        V dryEarth=crust*(incident*wash)+V(.023f,.046f,.075f)*(.731f*terminator);
        // Cut the weathered crust at the actual exposed relief. Printed
        // grains disappear before the larger bedding and mineral veins.
        F rock=smooth(.038f,.406f,hit.field.rock+.071f*bed.value+.093f*sq(slope)-.022f);
        F small=smooth(.386f,.641f,.511f*bed.value-.813f*patch.value+.317f*mound.value+.609f*frond.value);
        F grains=glints*.811f+thread.value*.231f+.171f*speck.value;
        F fineBed=sat(.71f*frond.value+1.23f*thread.value+.78f*speck.value+.187f*loam);
        F cast=bell(3.71f*(fineBed-.134f));
        V gravel=mix(column.bedrock*.57f,column.soil*1.18f,sat(.273f+.483f*grainTone+.357f*grains));
        V mica=gravel*incident*(.714f+.442f*cast+.584f*fineBed);
        dryEarth=mix(dryEarth,mica,.443f*small);
        V grainsAlbedo=mix(crust*wash,gravel*(.714f+.442f*cast+.584f*fineBed),.443f*small);
        if(any(rock>0)){
            // Relative height keeps each lamination in place when the
            // origin changes. Only the coarse trend uses absolute height.
            F level=(hit.field.raw-f.low)-hit.field.section;
            F projection=hi(width,pixel*alpine::sectionExtent(hit.up,ng,d,hit.field.sectionSlope));
            F beds=level*16.3f+bed.value*4.479f+patch.value*3.761f+.85f*frond.value;
            F band=sediment::band(beds,11917)*smooth(.042f,.008f,projection);
            F speckle=sediment::band(beds*3.574f+2.21f*thread.value,2412)*smooth(.011f,.002f,projection);
            F plate=.619f*patch.value+.604f*bed.value+.263f*frond.value+.127f*thread.value;
            F fracture=plate-.101f+.171f*fineBed;
            F shadow=bell(21.f*fracture)*smooth(.173f,.017f,width);
            F pale=smooth(-.23f,.57f,plate+.25f*grainTone+.193f*speckle+.331f*grains);
            F vein=bell(12.f*(plate-.492f+.123f*band+.118f*hit.field.grain))*smooth(.328f,.058f,width);
            F colorShift=sat(.476f+.492f*plate+.069f*band+.064f*speckle+.336f*grains+.253f*grainTone);
            V iron=column.bedrock*mix(V(.501f,.327f,.216f),V(1.25f,1.f,.714f),colorShift);
            V ash=mix(column.bedrock*.38f,column.bedrock*1.336f,sat(.5f+.475f*grainTone+.083f*band+.097f*speckle));
            V sandstone=mix(iron,ash,.157f+.291f*pale+.277f*(1.f-hematite));
            sandstone=mix(sandstone,column.soil*1.316f,.412f*vein);
            F abrasive=sat(.76f+.046f*band+.19f*frond.value+.373f*thread.value+.349f*speck.value);
            V lips=patch.gradient*(.417f+.63f*shadow*signCopy(1.f,fracture))+
                    bed.gradient*(.323f+.121f*band)+frond.gradient*.432f+thread.gradient*.267f;
            V face=norm(normal-lips+ng*dot(lips,ng));
            F direct=sqrtF(sat(dot(face,k)+.044f))*visibility*terminator;
            F fade=(.71f+.36f*abrasive)*(1.f-.517f*shadow);
            V light=ambient+V(1.067f,.941f,.807f)*(.761f*direct+.308f*diffuse)+V(.023f,.031f,.042f);
            V pigment=sandstone*(light*fade)+V(.043f,.057f,.074f)*(terminator*fade);
            dryEarth=mix(dryEarth,pigment,rock);
            if(skin){
                grainsAlbedo=mix(grainsAlbedo,sandstone*fade,rock);
                skin->normal=mix(skin->normal,face,rock*dry);
            }
        }
        color=mix(color,dryEarth,dry*(1-.941f*wet));
        if(skin){
            F amount=dry*(1.f-.941f*wet);
            skin->albedo=mix(skin->albedo,grainsAlbedo,amount);
            skin->herb=skin->herb*(1.f-amount);
        }
    }
    if(skin){
        skin->coverage=sat((.863f+.137f*clast)*opacity);
        V parent=parentBed(column,hit.field,ng,hit.up,slope,growth,clast,dry,wet,litter);
        // Tangent-plane second moment of a receiver patch with
        // a projected box footprint. Mineral grains decorrelate faster
        // than rooted mats. Keep unresolved slope variance in the
        // lighting distribution when its mean normal returns to ng.
        // Compaction exposes sand between windrows of loose litter.
        // The width-filtered fields are centred on the parent. Thus the
        // opened and sheltered portions converge on the same soil as the
        // forest floor narrows below a receiver footprint.
        F mat=organic.mantle*(1.f-.736f*outcrop-.187f*clast);
        F loss=smooth(.041f,.488f,patch.value-.57f*bed.value+.19f*frond.value);
        F rake=smooth(.024f,.421f,mound.value+.41f*frond.value-.39f*bed.value);
        F sandbar=loss*rake*(1.f-.54f*organic.live);
        F fold=.256f*bed.value-.184f*patch.value+.317f*frond.value+.162f*thread.value;
        F tucked=sat(.42f+fold+.241f*pile-.37f*sandbar);
        V matTint=mix(V(1.204f,1.088f,.916f),V(.839f,.914f,.891f),tucked);
        V texture=mix(matTint,V(1.33f,1.17f,.923f),sandbar);
        V fragment=mix(V(.61f,.563f,.521f),V(1.583f,1.237f,.787f),flecks.tone);
        texture=mix(texture,fragment,flecks.plant);
        F fall=pile*(1.f-sandbar)*smooth(.131f,.57f,organic.wood+.34f*organic.spent);
        if(any((width<.107f)&(fall*mat>0.f))){
            V up=hit.up;V bank=hit.field.bedGradient;
            auto leaf=litterfall(f,p,norm(up*(1.f+dot(up,bank))-bank),width,wet);
            texture=texture+(leaf.colour-texture*leaf.mass)*fall;
        }
        V rise=frond.gradient*.107f+thread.gradient*.193f+speck.gradient*.139f;
        rise=rise-ng*dot(ng,rise);
        V matNormal=norm(ng-rise);
            F exposed=mat;
        skin->normal=mix(skin->normal,matNormal,exposed*(1.f-.55f*sandbar));
        skin->albedo=mix(skin->albedo,parent*texture,exposed);
        skin->polish=skin->polish*(1.f-.86f*exposed);
        // A settled granule has a compact centre and a crumbling rim.
        // On stone this same carrier describes an exposed cleavage.
        if(jointbed::enabled&&any((width<.046f)&(opacity>0.f))){
            auto& field=hit.field;
            // The neighboring packet may have entered the soil pass
            // while this contact is fully sealed or entirely sand.
            F rim=mask(smooth(.046f,.008f,width)*(1.f-column.frost)*smooth(.02f,.13f,field.jointGain),opacity>0.f);
            F loose=sat(1.f-outcrop-.47f*wet);
            F mulch=sat(.71f*organic.wood+.52f*organic.spent+.43f*organic.live);
            F roots=sat(mulch+.47f*mat)*(1.f-outcrop);
            F fines=sat(.52f+.42f*field.sediment-.34f*field.ridges+.16f*patch.value+.21f*wet);
            F crust=loose*dry*(1.f-.47f*fines);
                F open=1.f;
            F bone=sat(.51f+.64f*mat-.31f*sandbar-.27f*wet+.25f*pile);
            F stain=.39f*patch.value-.53f*bed.value+.19f*field.ridges;
            // The signed relief is already part of the actual contact
            // and its slope. Use that result only to expose the washed
            // crowns and the pockets where fines and litter accumulate.
            V gJoint=field.jointSlope-ng*dot(ng,field.jointSlope);
            F depth=.0024f+.006f*field.jointGain;
            F stretch=dot(gJoint,d)/hi(.073f,-dot(d,ng));
            F variance=sq(width)*(dot(gJoint,gJoint)+sq(stretch))*(1.f/12.f);
            F cut=field.jointChip/sqrtF(sq(depth)+sq(field.jointChip)+variance);
            F crest=.55f*cut+.31f*mound.value+.19f*stain;
            // Fractures divide the humic surface into soil aggregates.
            // Their opposite faces share one parent pigment. Stronger
            // organic binding rounds the boundary. Transverse width
            // includes the derivative of the contact along the eye ray.
            F joint=crest+.139f*frond.value-.117f*thread.value;
            F plate=joint/sqrtF(.0081f+sq(joint)+sq(4.84f*width));
            F clampSoil=loose*(.49f+.44f*roots+.39f*crust);
            F weather=.085f+.162f*clampSoil+.068f*outcrop;
            F dryIron=sat(.27f+.46f*dry+.42f*stain-.37f*wet);
            V tint=mix(V(.64f,.89f,1.04f),V(1.34f,.93f,.58f),dryIron);
            V burial=mix(tint,V(.97f,1.083f,.71f),roots*bone);
            // Prefer a change of mineral hue on broad exposures.
            // Their projected brightness already includes slope shading
            // and the cover profile supplied by the parent soil.
            // The broad exposure primarily shifts iron and wetness.
            // Exchange the red and blue components about the local
            // soil luminance while keeping a slight shift in value.
            V power=skin->albedo*skin->albedo*V(.229f,.689f,.082f);
            F light=dot(power,burial)/hi(.00001f,power.x+power.y+power.z);
            V wash=(burial-V(1.f)*(light-.036f))*(plate*weather);
            // The 21 mm and 4.6 mm carriers delimit millimetre pores
            // and a band of chipped edges. Their transverse contrast
            // and relief integrate out together across one aperture.
            F grade=frond.value+.096f*thread.value;
            // Bind loose grains on upward faces. Their two polarities
            // share the same mean even on a permanently shaded wall.
            F chipped=.81f+.25f*sat(.5f+crest+.36f*outcrop+.19f*dry);
            V ridge=frond.gradient+thread.gradient*.324f;
            ridge=ridge-ng*dot(ridge,ng);
            F along=dot(ridge,d)/hi(.073f,-dot(d,ng));
            F axis=.107f+.078f*roots+.056f*fines;
            F ws=sq(width*(.347f/.021f))*(dot(ridge,ridge)+sq(along)+.13f);
            F inv=1.f/sqrtF(sq(axis)+ws+sq(grade));
            F face=grade*inv;
            // A second narrow lobe follows the wall of an individual
            // pore. Its parent grain determines which side is exposed.
            F fine=thread.value+.217f*speck.value-.047f*frond.value;
            F pore=fine/sqrtF(.036f+sq(fine)+sq(width*(.51f/.0046f)));
            F offset=(face*.155f+.134f*pore+.115f*speck.value)*chipped;
            F grain=smooth(.014f,.002f,width);
            F pebbles=grain*offset*(.74f+.22f*crust-.31f*fines+.14f*outcrop);
            V gritty=V(1.057f,.983f,.935f)*pebbles;
            // Pore relief is confined to the sub-granular edge. The
            // wider crest governs weathering, with no second slope.
            V gradeN=ridge*((.271f+.104f*crust-.098f*roots)*grain*
                    axis*inv*sat(1.f-sq(face)));
            F scale=rim*open;
            V total=gritty+wash;
            // Sand and tiny chips settle together. The dry plate face
            // sheds the edges of a coarser bed. A retained organic
            // fraction softens the lip and traps the darker material.
            if(any((width<.008f)&(scale>0.f))){
                const auto& cell=f.layers[14];
                const auto& origin=f.grainOrigin[3];
                V a(cell.axisU),b(cell.axisV),c(cell.axisW);
                F x=dot(a,p)+origin.x,y=dot(b,p)+origin.y,z=dot(c,p)+origin.z;
                F i=floorF(x),j=floorF(y),k=floorF(z);
                I id=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(origin.salt)));
                F m=corner(id),v=corner(addi(id,ivec(0x57218095)));
                F u=corner(addi(id,ivec(0x11abb823))),w=corner(addi(id,ivec(0x19a6c45f)));
                // An arbitrary cut through a grain volume reveals the
                // buried and exposed fractions at one physical location.
                // The circumscribed ball fits within 0.39 cells. Even
                // with centre jitter its contribution dies inside the face.
                V r(x-i-.5f-.098f*w,y-j-.5f-.098f*u,z-k-.5f-.098f*m);
                F support=smooth(.1521f,.089f,dot(r,r));
                F bind=sat(.74f+.74f*m+.31f*crest-.31f*wet);
                if(any(support*bind>0.f)){
                    float length=cell.wavelengthMeters;
                    V up=hit.up;
                    V axis=V(dot(a,up),dot(b,up),dot(c,up))*length;
                    V split(u,v,w);
                    split=split-axis*dot(split,axis);
                    F power=dot(split,split);
                    split=split*(1.f/sqrtF(hi(.003f,power)));
                    V across=cross(axis,split);
                    F flake=1.f+.42f*sq(v)+.37f*roots;
                    F t=dot(r,split),s=dot(r,across)*flake;
                    F exposure=dot(r,axis)-.069f*v;
                    F radius=.197f+.059f*m+.034f*bone;
                    F sides=hi(absF(t)+.362f*absF(s),absF(s)+.128f*absF(t));
                    F notch=hi(sides,.92f*absF(.741f*t-.802f*s)+.047f*w);
                    F height=sqrtF(.00036f+sq(notch)+1.63f*sq(exposure));
                    F cone=width*cell.scale;
                    F width2=sq(cone)*(.195f+.093f*sq(flake));
                    F soft=sqrtF(.00024f+width2);
                    F side=smooth(-1.f,1.f,(radius-height)/soft);
                    F field=support*bind*smooth(.003f,.072f,power)*smooth(.008f,.002f,width);
                    F fill=side*field*(sq(radius)/(sq(radius)+width2));
                    F face=sat(.55f+.33f*t/radius-.369f*v+.16f*thread.value);
                    F bright=(.444f-.193f*roots)*(face-.46f+.417f*u);
                    F base=fill*(bright-.144f*(1.f-side));
                    V iron=mix(V(1.14f,.961f,.76f),V(.911f,.99f,1.176f),sat(.53f+.46f*w-.23f*dry));
                    total=total+iron*base;
                    V lean=split*t+across*(s*flake);
                    V lip=(a*lean.x+b*lean.y+c*lean.z)*length;
                    F rise=.263f-.127f*roots+.052f*crust;
                    gradeN=gradeN-(lip-ng*dot(ng,lip))*(rise*fill/radius);
                }
            }
            // Even the dark side of a chip carries a remnant
            // of the underlying material through fine pore scattering.
            V layer=V(1.f)+total*scale;
            skin->albedo=skin->albedo*V(hi(.1f,layer.x),hi(.1f,layer.y),hi(.1f,layer.z));
            F blend=smooth(.033f,.006f,width)*(.34f-.19f*outcrop);
            V local=norm(ng+(skin->normal-ng)*(1.f-blend)-gradeN);
            skin->normal=mix(skin->normal,local,scale);
            skin->polish=skin->polish*(1.f-scale*.66f*(1.f-wet)*loose);
        }
        skin->carpet=mat;
        F projected=width*(7.11f+3.09f*clast);
        F resolved=1.f/sqrtF(1.f+sq(projected));
        F scatter=sat(1.f-sq(dot(ng,skin->normal)));
        skin->unresolved=scatter*(1.f-sq(resolved))*sq(skin->coverage);
        skin->normal=mix(ng,skin->normal,resolved);
        V relative=contrast(skin->albedo,parent);
        skin->transfer=mix(V(1),relative,sqrtF(resolved))*skin->coverage;
        skin->albedo=V(0);
        if(any(sand.coverage>0.f)){
            // Both fractions are disjoint by construction. Preserve
            // the optical power of each receiver on a mixed footprint.
            F area=skin->coverage+sand.coverage;
            F q=sand.coverage/hi(1.e-7f,area);
            skin->albedo=sand.albedo*sqrtF(q);
            // The organic layer only occupies the exposed soil.
            // Pure sand must be identical to the all-sand return
            // above, even when a neighbour enters the upland model.
            auto exposed=skin->coverage>0.f;
            skin->normal=sel(exposed,mix(skin->normal,sand.normal,q),sand.normal);
            skin->herb=skin->herb*(1.f-q);
            skin->carpet=skin->carpet*(1.f-q);
            skin->polish=sel(exposed,mix(skin->polish,sand.polish,q),sand.polish);
            skin->coverage=sat(area);
        }
    }
    F weight=.452f;
    return sel(opacity>0.f,mix(below,color,opacity*weight),below);
}
}
// put-near.py
