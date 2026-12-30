#pragma once
// Planet-fixed hillslope material. All samples use the same local metre chart
// as bedrock. Projection selects how much detail survives in each direction.
// Included from terrain.hpp within peri::geo.
#include "loam.hpp"
namespace alpine {
struct Texture{
    F height;
    V gradient,flake;
    F vein;
};
// A single 3D lattice supplies both weathered, continuously sloping
// surfaces and harder tetrahedral fracture planes. Broaden the transition
// across a shared face according to its projected width before evaluating
// the solar response. Every knot and corner coincides in the two bases.
inline Texture detail(const Frame& f,int octave,V dp,F warp,F band,V strain=V(0),F* plane=nullptr){
    const auto& layer=f.layers[octave];
    F offset=warp-f.layers[octave-1].origin;
    F a=dot(V(layer.axisU),dp)+layer.phaseX+.391f*offset;
    F b=dot(V(layer.axisV),dp)+layer.phaseY-.277f*offset;
    F c=dot(V(layer.axisW),dp)+layer.phaseZ+.197f*offset;
    a=a+strain.x;b=b+strain.y;c=c+strain.z;
    F i=floorF(a),j=floorF(b),k=floorF(c);
    F x=a-i,y=b-j,z=c-k;
    auto p=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(int32_t(uint32_t(layer.salt)+0x73c828c1u))));
    auto axis=V(layer.axisU),basisV=V(layer.axisV),basisW=V(layer.axisW);
    F t0=corner(p),t1=corner(addi(p,ivec(pitchX))),t2=corner(addi(p,ivec(pitchY))),t3=corner(addi(p,ivec(pitchX+pitchY)));
    p=addi(p,ivec(pitchZ));
    F t4=corner(p),t5=corner(addi(p,ivec(pitchX))),t6=corner(addi(p,ivec(pitchY))),t7=corner(addi(p,ivec(pitchX+pitchY)));
    F u=ease(x),v=ease(y),w=ease(z);
    F p0=mix(t0,t1,u),p1=mix(t2,t3,u),p2=mix(t4,t5,u),p3=mix(t6,t7,u);
    F l0=mix(p0,p1,v),l1=mix(p2,p3,v);
    F h=mix(l0,l1,w);
    F du=6*x*(1-x)*mix(mix(t1-t0,t3-t2,v),mix(t5-t4,t7-t6,v),w);
    F dv=6*y*(1-y)*mix(p1-p0,p3-p2,w);
    F dw=6*z*(1-z)*(l1-l0);
    V gradient=(axis*du+basisV*dv+basisW*dw)*layer.wavelengthMeters;
    // Fracture and vein masks both multiply the very same split
    // envelope in ridges(). Retain the height and differentiable
    // gradient for warping, stratification and the coarser slope.
    if(!any(band<.294f))return {h,gradient,V(0),F(0)};
    if(plane){
        // The signed mineral coordinate inside this tetrahedron. Its
        // four weights meet continuously across both face and cube edges.
        const F high=hi(x,hi(y,z)),low=lo(x,lo(y,z)),mid=x+y+z-high-low;
        const F first=sel(x<high,sel(y<high,t4,t2),t1);
        const F last=sel(x>low,sel(y>low,t3,t5),t6);
        *plane=(1.f-high)*t0+(high-mid)*first+(mid-low)*last+low*t7;
    }
    F inv=1.f/(.016f+1.81f*band);
    // Compare barycentric coordinates to select the tetrahedron. Lerp the
    // adjacent gradients over the projector's finite angular aperture.
    F xy=sat(.5f+(x-y)*inv),J=sat(.5f+(y-z)*inv),K=sat(.5f+(z-x)*inv);
    F gx=mix(mix(t3-t2,t1-t0,xy),mix(t7-t6,t5-t4,xy),K);
    F gy=mix(mix(t6-t4,t7-t5,xy),mix(t2-t0,t3-t1,xy),J);
    F gz=mix(mix(t5-t1,t4-t0,K),mix(t7-t3,t6-t2,K),J);
    F seam=hi(1-sq(2*xy-1),hi(1-sq(2*J-1),1-sq(2*K-1)));
    gx=gx*sat(lo(x,1-x)*inv);
    gy=gy*sat(lo(y,1-y)*inv);
    gz=gz*sat(lo(z,1-z)*inv);
    V flake=(axis*gx+basisV*gy+basisW*gz)*layer.wavelengthMeters;
    return {h,gradient,flake,seam};
}
// A signed fracture field is projected across the local fall line. The
// stronger flank erodes toward each stream, cutting a thin collector channel
// and exposing a steeper rim of bedrock. Feed a portion of the catchment
// into the next level. The radial component never changes the slope.
// Project a stratigraphic metre onto the cut face. A gradient along
// the line of sight spans more of the bed than one along the strike.
inline F sectionExtent(V n,V ng,V d,V slope){
    V u=n+n*dot(n,slope)-slope;
    V g=u-ng*dot(u,ng);
    return sqrtF(.0025f+dot(g,g)+sq(dot(g,d)/hi(.049f,-dot(ng,d))));
}
struct Cleavage {V slope=V(0);F pigment=0.f;};
struct Stripes{
    F cut,rock,variation,fold,fault,trace;
    V facets,crown;
    F canopy,channel,wall;
    V slope,fracture;
    F vein,regional,rough,wash;
    Cleavage joint;
};
inline Stripes ridges(const Frame& f,const Intersection& hit,V along,V d,V ng,F width,F zwidth,F height,F bare=0.f){
    Cleavage joint;
    F q=0,cut=0,rock=0,variation=0,fold=0,trees=0,fault=0,trace=0;
    V n=hit.up,facets(0),woody(0);
    F channel=0,wall=0;
    // The local bed cuts the inherited relief of the divide. Only
    // the transverse part of its residual can displace an exposed lip.
    // Avoid a second family of unrelated corrugations on every slope.
    V slope(0),fracture(0),strain(0),older(0);
    V divide=hit.field.divideGradient;
    V parent=hit.field.rangeGradient;
    V stress=divide-parent;
    stress=stress-n*dot(n,stress);
    F shear=dot(stress,stress);
    F depth=sat(.27f+.69f*dot(along,along)+.39f*hit.field.rock);
    F opened=depth*shear/(.031f+shear);
    F vein=0,regional=0,rough=0,wash=0;
    F inv=1/hi(.211f,-dot(ng,d));
    const auto& s=hit.field;
    // The parent unit is measured before the river cuts this face.
    // Subtract the same inclined contact as the exposed bank.
    F interval=(s.raw-f.low)-s.section;
    V bedFace=ng;
    // A height sample is parameterised by displacement along the
    // reference sphere. Mineral fabric occupies a volume. Restore
    // the radial component of the displacement using metres above
    // sea level from the same registered solid contact.
    V volume=hit.dp+n*(s.raw-f.low);
    // Rotate the stress axes into the exposed tangent plane. A
    // normalised projection would collapse the fall line on a cliff.
    V blendNormal=(n+bedFace)*(1.f/hi(.5f,1.f+dot(n,bedFace)));
    V down=along-blendNormal*dot(bedFace,along);
    V crossBed=stress-blendNormal*dot(bedFace,stress);
    constexpr float line[9]={.512f,.615f,.71f,.64f,.58f,.52f,.47f,.37f,.29f};
    #pragma GCC unroll 1
    for(int j=4;j<13;j++){
        const auto& layer=f.layers[j];
        F band=width*layer.scale;
        if(!any(band<.85f))break;
        const Mask faces=j<7?Mask(0):Mask((bare>0.f)&(band<.294f));
        const bool broken=any(faces);
        F planeValue=0.f;
        Texture a=detail(f,j,j<7?solidPoint(f,hit):volume,.63f*q,band,strain,broken?&planeValue:nullptr);
        // Strata inherit strain from the surrounding coarser rock.
        V move=V(a.height,older.x,older.y);
        // Preserve the outer drift without multiplying gradient
        // changes through all nine levels of the relief hierarchy.
        strain=move*.691f+older*.29f+a.gradient*(.19f/sqrtF(.384f+dot(a.gradient,a.gradient)));
        older=move;
        F low=smooth(.85f,.18f,band);
        F high=smooth(.584f,.218f,band);
        F pinch=a.height+.196f*q;
        F centre=sqrtF(.0031f+sq(pinch)+.084f*sq(lo(.7f,band)));
        F hollow=.141f-.39f*centre;
        F span=1.f+sq(8.71f*band);
        F lineWidth=.009f*span;
        F core=lineWidth/(lineWidth+sq(pinch));
        F ledge=smooth(.41f,.033f,band)/sqrtF(span);
        F edge=(.24f-core)*ledge;
        F r=pinch/centre;
        // A regional watershed shapes the parent palette. Only
        // the exposed suffix is cut through the three-dimensional bed.
        V plane=j<7?n:bedFace;
        V tangent=a.gradient-plane*dot(plane,a.gradient);
        V flake=a.flake-plane*dot(plane,a.flake);
        F split=smooth(.294f,.112f,band);
        if(broken){
            // Weathering opens a V at the displaced mineral contact.
            // Fine breaks inherit their parent's strain. The sediment-rich
            // part of the bed recedes farther into the two shoulders.
            const F x=planeValue+.196f*q;
            const F radius=.17f+.074f*sat(.5f+.75f*q+.42f*s.sediment);
            // A pixel can straddle two planes. The bevel loses slope
            // there, so include the continuous grade and a share of the
            // unresolved shear projected along the viewing direction.
            const F face2=dot(flake,flake)+sq(dot(flake,d)*inv);
            const F bed2=dot(tangent,tangent)+sq(dot(tangent,d)*inv);
            const F cone2=sq(band)*(.625f+.25f*sq(inv)+.50f*face2+.25f*bed2);
            // The aperture has density 6t(1-t), zero at both ends.
            // Match the physical shoulder's variance and add the pixel
            // variance. A width of 2.86 pitches puts its first zero at
            // Nyquist for the estimated local phase gradient.
            const F invWidth=1.f/sqrtF(.067f*.067f*(5.f/3.f)+8.183f*cone2);
            auto area=[&](F p){return ease(sat(.5f+p*invWidth));};
            const F left=area(x+radius),right=area(x-radius);
            const F inside=area(x+.5f*radius)-area(x-.5f*radius);
            // Integrate the two face slopes over the pixel. The darker
            // centre and both newly exposed shoulders exchange exactly
            // equal areas before mixing with the surrounding mineral.
            const F seen=split*smooth(.3025f,.0441f,cone2)*(j==7?.35f:j==8?.49f:j==9?.79f:1.f);
            joint.slope=joint.slope+mask(flake*((2.f*area(x)-left-right)*seen),faces);
            joint.pigment=joint.pigment+mask((left-right-2.f*inside)*seen,faces);
        }
        // A broken hand specimen is bounded by the parent fault.
        // Fine joints add pore variance, not a second mountain slope.
        F bandWeight=j<7?.57f:j<9?.718f:.564f;
        fracture=fracture+(flake-.256f*tangent)*(split*bandWeight);
        vein=vein+split*(a.vein-lo(.72f,4.71f*(.016f+1.81f*band)))*(.287f+.363f*pinch);
        V drain=j<7?along:down;
        // Use the mineral volume's joint planes on fresh faces and
        // the continuous weathered derivative on loose material. Both
        // use the same eight corner samples and strain displacement.
        // The narrow opening vanishes before the broad bed does.
        // Recent exposure retains bed faces even where the regional
        // divide is smooth. Project the same chipped face in each octave.
        const F crystalline=(opened+(.58f*depth)*(1.f-opened))*split;
        const V cutFace=tangent+(flake-tangent)*crystalline;
        V across=cutFace-drain*(.81f*dot(cutFace,drain));
        // Fine joints survive on a cliff. Loose mineral soil settles
        // across the same discontinuities on a footslope.
        F w=line[j-4]*(j<8?1.f:.716f)*(j<8?1.f:j==8?.66f+.34f*depth:.418f+.582f*depth);
        F signedBand=a.height*((j&1)?1.f:-1.f);
        cut=cut+hollow*w*low;
        variation=variation+signedBand*w*low;
        if(j<9)regional=regional+signedBand*w*low;
        F micro=smooth(.63f,.19f,band)*smooth(.011f,.071f,band);
        rough=rough+(dot(a.gradient,key())-dot(bedFace,key())*dot(a.gradient,bedFace))*micro;
        rock=rock+(centre-.315f)*w*high;
        facets=facets+across*(r*w*high*(.76f+1.68f*core));
        fault=fault+edge*w;
        trace=trace+pinch*w*low;
        if(j>=6&&j<=10&&any(band<.28f)){
            // Weathering exploits a weak contact. The shoulder on
            // the rising side gathers debris, while the other flank
            // retains a narrow seam. Average the compact profile over
            // the projected footprint before applying its derivative.
            F offset=pinch+.29f*variation-.11f*trace+.187f*hit.field.sediment;
            F dx=dot(tangent,d)*inv;
            F projected=band*sqrtF(1.f+sq(dx));
            F sleeve=.17f+projected;
            F face=offset/sleeve;
            F margin=hi(0.f,1.f-sq(face));
            F support=opened*smooth(.28f,.094f,projected)*(.17f/sleeve);
            F recess=margin*margin*support;
            F tip=face*margin*support*(.17f/sleeve);
            F exposed=sat(.46f+.34f*dot(tangent,j<7?stress:crossBed));
            channel=channel+recess*(.63f-.482f*exposed);
            wall=wall+(tip*.94f+recess*.39f)*exposed;
            slope=slope+tangent*(tip*(.168f+.412f*exposed));
        }
        if(j==9){
            // The same 30 m pocket that supplies loose sand determines
            // the crossing of its bed. A perched contour cannot drain
            // down a hill. Only the valley tangents remain connected.
            F energy=dot(tangent,tangent);
            F hold=sat(1.f-sq(dot(tangent,down))/(energy+.015f));
            F load=smooth(-.23f,.27f,.32f*trace-.21f*older.z+
                         .21f*hit.field.sediment-.42f*hit.field.rock+.08f*hold);
            F radius=(.008f+.026f*load)*sqrtF(.067f+energy);
            F wet=sq(radius);
            F width2=wet+.139f*sq(band)*(.12f+energy+sq(dot(tangent,d)*inv));
            F offset=pinch+.19f*regional-.11f*trace;
            F edge=sat(1.f-sq(offset)/width2);
            wash=(edge*(1.64f-.64f*edge))*(radius/sqrtF(width2))*
                 (hold*load*smooth(.28f,.063f,band));
        }
        q=a.height;
        if(j>=7&&j<=11&&any(band<.527f)){
            // Tectonic bands bend with the exposure and disappear when the
            // projected span of a pixel crosses more than a half layer.
            // Work in geological metres first. The same angular
            // projection suppresses a thin grazing layer even where
            // the azimuth changes rapidly across a corner.
            F y=interval*(5.816f*layer.scale)+a.height*1.41f+trace*.497f;
            F layerWidth=hi(band,zwidth*(3.46f*layer.scale));
            F gate=sat(.183f+.437f*depth+.821f*variation-.247f*pinch);
            fold=fold+sediment::band(y+.43f*q,137+313*j)*(w*gate*smooth(.527f,.065f,layerWidth));
        }
        if(j>=9){
            F stem=j==10?1.13f:j==9?.59f:.81f;
            trees=trees+stem*a.height*low;
            woody=woody+tangent*(stem*high);
        }
    }
    return {cut,rock,variation,fold,fault,trace,facets,woody,trees,channel,wall,slope,fracture,vein,regional,rough,wash,joint};
}
// A footprint sees fragments of the same rock, weathered soil, herbs,
// tree crowns and snow as the regional chart. Project local inclination,
// small-scale shadowing and reflected light per material. The five
// surface areas are immutable here. Only outgoing radiance changes.
//
// Facet moments are in slopes, consistent with Dupuy et al., "Linear
// Efficient Antialiased Displacement and Reflectance Mapping" (2013).
// The projected vertical angular variance of an isotropic slope
// distribution is half the total variance times 1-cos(theta)^2.
// Integrate the positive solar lobe by three symmetric quadrature nodes.
inline F beam(V n,V sun,F variance){
    F c=dot(n,sun)*(1.f/sqrtF(1.f+variance));
    F w=sqrtF(1.5f*variance*sat(1.f-c*c));
    return (hi(0.f,c-w)+hi(0.f,c+w)+4.f*hi(0.f,c))*(1.f/6.f);
}
inline F closed(F x){
    // Smooth saturation. A high-slope outlier cannot add unbounded
    // energy or turn the dark side of a facet negative.
    return x*(1.f/sqrtF(1.f+x*x));
}
inline V tone(V power){
    return V(sqrtF(hi(0.f,power.x)),sqrtF(hi(0.f,power.y)),sqrtF(hi(0.f,power.z)));
}
inline V divide(V x,V y){
    return V(x.x/hi(.001f,y.x),x.y/hi(.001f,y.y),x.z/hi(.001f,y.z));
}
struct Fragment {V gain=V(1),slope=V(0);F cavity=0.f;Cleavage joint;};
__attribute__((flatten)) inline V shade(const Frame& f,const Intersection& hit,V d,V ng,V ground,F h,F pixel,F footprint,
               F visibility,F terminator,F grain,const terrestrial::Column& column,Fragment* sample=nullptr,bool legacy=true){
    if(!sample&&!legacy)return ground;
    F transition=smooth(7790.5f,7796.f,h)*smooth(14300.f,7160.f,pixel);
    if(!any(transition>0.f))return ground;
    const auto& s=hit.field;
    V n=hit.up,k=key();
    auto tangent=[&](V r){return r-n*dot(n,r);};
    V bed=tangent(s.bedGradient);
    V divideG=tangent(s.divideGradient);
    V range=tangent(s.rangeGradient);
    F slope=len(bed);
    V along=bed*(1.f/sqrtF(.036f+sq(slope)));
    F width=.74f*pixel+.26f*sqrtF(footprint*pixel);
    F zwidth=width*sectionExtent(n,ng,d,s.sectionSlope);
    const F bare=mask(smooth(.30f,.82f,column.rock)*smooth(.12f,.64f,slope),transition>0.f);
    auto a=ridges(f,hit,along,d,ng,width,zwidth,h,sample?bare:F(0.f));
    // Fluvial incision follows the actual gravitational fall and the
    // break between a crest, lee slope, and its sediment apron.
    // A flat pair of slopes is unloaded. Angular decorrelation
    // alone assigns maximal damage wherever both slopes vanish.
    V bend=divideG-range;
    F strain=dot(bend,bend);
    F taper=strain/(.057f+.5f*(dot(range,range)+dot(divideG,divideG)+strain));
    F grade=sq(slope);
    // Compare the positive and negative lobes of the same inclined
    // resistant horizon used for the displacement. A flushing stream
    // or a wet bank can bury the crest. The lee retains a fine mantle.
    F water=sat(s.inundation+s.riverWet);
    F step=closed(.52f*s.bedStep)*(1.f-water);
    F crest=hi(0.f,step),apron=hi(0.f,-step);
    F sweep=grade/(.122f+grade);
    F intact=sat(.88f*sweep+.59f*crest+.19f*taper+.39f*s.rock-.23f*apron);
    F freeFace=intact*(1.f-water);
    F sediment=sat(apron+.63f*water+.51f*(1.f-intact)*(1.f-column.dry));
    F thrust=.291f*s.residual.x+.397f*s.residual.y+.312f*s.residual.z;
    F cut=.702f*a.cut+.428f*a.channel-.261f*a.rock-.212f*thrust-.096f*a.wall;
    F high=closed(.574f*a.regional+.611f*thrust-.429f*s.sediment);
    F gully=closed(3.13f*cut-.214f+.137f*taper);
    F stain=closed(.71f*step+.58f*grain+.348f*s.fine-.34f*s.sediment
                  +(.19f+.72f*freeFace)*a.fold);
    F joint=closed(1.79f*a.fault+.864f*a.rock-.75f*a.wall-.38f*a.vein);
    F cleft=closed(1.73f*a.variation+1.164f*grain+.623f*a.rock);
    F broken=sat(.123f+.61f*freeFace+.371f*taper+.213f*joint-.16f*sediment);
    F valley=closed(.781f*a.wall+.434f*a.trace-.617f*joint-.261f*high);
    // A fractured wall, a granular slope, and herb leaves need different
    // geometric normals. Bedrock retains the joint face. Soil slumps
    // down onto the local bed. A living crown grows closer to radial.
    // Exposed plate faces keep their angular relief. Fragment slopes
    // vary continuously with the real bed. Loose, incompletely exposed
    // particles settle along the slope and rooted soil fills cracks.
    // On a jointed slope, shear along the contact dominates
    // continuous undulations. Loose aprons retain the smooth slope.
    V bank=a.slope*(.32f+.96f*broken)+a.facets*(.092f+.184f*broken);
    V alongFace=along-(n+ng)*(dot(ng,along)/hi(.5f,1.f+dot(n,ng)));
    V ridge=bank+a.fracture*(.086f+.438f*broken)+alongFace*((.09f+.202f*broken)*a.fold);
    V plate=ng-ridge*((.39f+.67f*freeFace)/sqrtF(1.f+.69f*dot(ridge,ridge)));
    V loose=ng-(bank*.41f+a.fracture*.058f)*(1.f-.611f*sediment);
    V leaf=ng-(a.crown*.116f+bank*.231f)*(1.f-.517f*sediment);
    F rough=s.slopeVariance/(1.f+grade);
    F opal=closed(.59f*a.canopy+.64f*stain-.231f*a.vein-.34f*valley);
    F patch=closed(1.47f*a.canopy+.912f*cleft+.24f*grain+.317f*gully);
    // Bright vs dark strata expose carbonate and oxide in the same
    // substrate. Litter return and crown transmission respond to the
    // same water field as each stem, including lee and summit exposure.
    F fresh=joint*(.39f+.61f*freeFace);
    // Material at the broken edge is fresh. Its sheltered side
    // collects fines. Use the existing filtered contact derivative.
    const F bandContrast=(a.wall-.61f*a.channel)*freeFace;
    V rockTint=V(1)+V(.274f,.316f,.391f)*fresh+V(.192f,.083f,-.062f)*stain;
    F open=1.f+.242f*high+.138f*cleft-.229f*gully;
    F meadow=1.f+(.283f-.096f*column.dry)*patch+.171f*high-.134f*valley;
    F shale=1.f+(.164f+.217f*freeFace)*cleft-.284f*valley+.162f*stain+.18f*bandContrast;
    F openFloor=1.f-column.crowns;
    F litter=(column.soilCover+column.trees*(1.f-cover::undergrowth))*openFloor;
    F grazing=(column.grass+column.trees*cover::undergrowth)*openFloor;
    V soil=column.soil*column.soil*litter;
    V rock=column.bedrock*column.bedrock*(column.rock*openFloor);
    V herb=column.herb*column.herb*grazing;
    V snow=column.snow*column.snow*(column.frost*openFloor);
    if(sample){
        // Keep the geological response separate from the current solar
        // direction. The same pore-space, foliage and fault geometry
        // must survive in diffuse sky and artificial light at night.
        F lee=closed(.73f*gully-.61f*high+.191f*a.trace+.23f*valley);
        // Iron and organic matter follow drainage and actual cover.
        // Fine alluvium is retained in a wet, sheltered hollow. A
        // draining shoulder exposes warmer sand and oxidised grains.
        // Red tissue and blue wax already belong to the plant guild
        // in the parent spectrum. They are not new minerals.
        F drainage=sat(.16f+.28f*column.dry+.71f*sweep+.141f*step);
        F floor=1.f-sat(column.frost+column.rock);
        F relief=closed(.49f*lee-.29f*high+.32f*s.sediment);
        F supply=closed(.87f*relief+.51f*valley-.42f*stain+.227f*sediment);
        F wetland=sat(s.riverWet+s.inundation+.91f*column.trees);
        F reduced=sat(.59f*(1.f-column.dry)+.37f*supply+.51f*wetland-.32f*drainage);
        // Older material survives as a mantle beneath a dry hollow.
        // Burial mixes fines into a lee pocket, leaving the draining
        // shoulder of the same formation richer in iron oxides.
        F mobile=sat(.72f*(1.f-sweep)+.28f*sediment);
        F sorted=sat(.61f*column.dry+.39f*(1.f-wetland));
        F mantle=closed(.52f*cleft+.41f*s.sediment+.38f*step-.57f*relief);
        F iron=(1.f-reduced)*closed(.71f*stain+.38f*high-.52f*valley
              +(.71f*sweep+.62f*sorted)*mantle);
        F clay=mobile*closed(.721f*mantle+.803f*supply-.384f*fresh);
        F growth=floor*closed(.75f*supply+.59f*wetland-.73f*drainage+.38f*patch);
        V loam=V(1)+V(.166f,.139f,.109f)*cleft+V(.173f,.078f,-.071f)*iron
                  -V(.204f,.163f,.139f)*(reduced*growth)
                  +V(.115f,.137f,.142f)*clay;
        V grass=V(1)+V(-.091f,.081f,-.014f)*growth+V(.058f,.036f,-.029f)*iron;
        V local=soil*loam*(open*(1.f+.127f*stain))
               +rock*rockTint*(shale*(1.f+.171f*fresh))
               +herb*grass*(meadow*(1.f+.13f*opal))
               +snow*((1.f+.17f*joint-.27f*valley)*(1.f+.044f*high));
        // The porous mat follows the persistent drainage divide. Needles
        // and leaves collect on the sheltered side. A shallow, flushing
        // rill carries away fines and exposes the paler parent sand.
        auto mat=::peri::geo::loam::depth(column,s,n);
        F settled=mat.mantle*(1.f-sat(.51f*column.rock+.37f*broken));
        F windrow=smooth(-.47f,.31f,.483f*a.canopy-.338f*high+.171f*relief+.269f*valley);
        F pocket=sat(.24f+.53f*mat.wood+.426f*supply+.211f*lee-.273f*drainage);
        F rill=a.wash*(.467f+.53f*drainage)*(1.f-.53f*mat.live);
        // Woody litter accumulates downwind in a lee. Moss grows into
        // the older, damp mat. The guild of the trees supplies the
        // colour of the partly exposed living horizon under them.
        F basin=pocket*(.43f+.57f*windrow);
        F returnLeaf=sat(.39f+.32f*mat.wood+.57f*mat.spent-.51f*basin-.13f*high);
        V mulch=mix(V(1.181f,1.013f,.691f),V(.744f,.821f,.731f),pocket);
        V lichens=V(.802f,1.187f,.711f);
        V moss=soil*lichens;
        V carpet=column.herb*column.herb*litter;
        moss=mix(moss,carpet*(.79f+.46f*basin),basin*(1.f-.693f*column.dry));
        V skin=mix(moss,soil*mulch,returnLeaf)+herb*mix(V(1),lichens,.39f*basin);
        V wash=(soil+herb)*V(1.517f,1.09f,.719f);
        V organic=mix(skin,wash,rill);
        // Keep the low-frequency lightness of the mineral and organic
        // parent. Windrows redistribute it. Narrow shoulders washed free
        // of litter retain real albedo contrast against their margins.
        V uncovered=soil*loam*(open*(1.f+.127f*stain))+herb*grass*(meadow*(1.f+.13f*opal));
        V photopic(.2126f,.7152f,.0722f);
        F parent=dot(uncovered,photopic);
        F plain=dot(soil+herb,photopic);
        F rise=1.f+.15f*high-.106f*relief;
        F average=mix(parent,plain*rise,.42f);
        F bright=average*(1.f+.14f*(.5f-windrow)+.714f*rill);
        organic=organic*(bright/hi(.00001f,dot(organic,photopic)));
        local=local+(organic-uncovered)*settled;
        // Compressed grains on an exposed shoulder transmit farther
        // into the blue ice below. Drifting powder in the hollow scatters
        // closer to the surface. Keep the actual frost area unchanged.
        if(jointbed::enabled&&any((column.frost>0.f)&(width<.075f))){
            V face=s.jointSlope-ng*dot(s.jointSlope,ng);
            F rise=dot(face,d)/hi(.092f,-dot(d,ng));
            F spread=sq(width)*(dot(face,face)+sq(rise))*(1.f/12.f);
            F thickness=.0022f+.004f*s.jointGain;
            F exposure=s.jointChip/sqrtF(sq(thickness)+spread+sq(s.jointChip));
            F scoured=smooth(.075f,.012f,width)*smooth(.007f,.085f,s.jointGain);
            V tint=mix(V(.109f,.074f,.039f),V(.143f,.111f,.072f),sweep);
            local=local-snow*tint*(exposure*scoured);
        }
        // The individual stems or the filtered crown layer will be
        // illuminated separately above this exposed receiver.
        // Gullies and crests keep their light and dark. The hue is that of the soil, rock and plants of the place, so only a quarter of the shift stays.
        const V under=soil+rock+herb+snow,ratio=divide(local,under);const F even=dot(local,photopic)/hi(.00001f,dot(under,photopic));
        // Beyond a pixel of 60 m these marks are smaller than what the relief itself shows, and fade to their mean.
        sample->gain=mix(V(1),tone(mix(V(even,even,even),ratio,.25f)),transition*(1.f-.8f*smooth(60.f,300.f,width)));
        const Mask exposed=bare>0.f;
        if(any(exposed)){
            const F share=transition*bare*(.68f+.32f*broken);
            const V g=a.joint.slope;
            sample->joint.slope=mask(g*(.56f*share/sqrtF(1.f+1.1f*dot(g,g))),exposed);
            sample->joint.pigment=mask(.35f*share*closed(a.joint.pigment),exposed);
        }
        V slope=loose*(litter+column.frost*openFloor)+plate*(column.rock*openFloor)+leaf*grazing+ng*column.crowns;
        // Fibres settle into recesses of the bed. The tilted rock plate
        // and unmatted earth retain their own inclination.
        F fur=settled*(1.f-.62f*rill);
        sample->slope=(slope-ng)*(transition*(1.f-.78f*fur));
        sample->cavity=transition*closed(.413f*lee+.413f*valley-.431f*joint+.231f*rough)*(1.f-.79f*fur);
    }
    if(!legacy)return ground;
    // The coupled ground receiver lights its own solid and pores.
    // Evaluate the five individual beam directions only on the older
    // path which returns the illuminated complete column directly.
    V facets=tangent(s.normal);
    F bearing=dot(ng,k)-dot(n,k);
    F leeward=closed(.73f*gully-.59f*bearing-.61f*high+.191f*a.trace);
    V canopy=n-facets*.341f-a.crown*.318f-bank*.256f;
    F unlit=beam(ng,k,rough);
    F mineral=beam(norm(plate),k,rough+.036f*broken);
    F granular=beam(norm(loose),k,rough+.026f);
    F herbs=beam(norm(leaf),k,rough+.126f);
    F timber=beam(norm(canopy),k,rough+.213f);
    F split=visibility*terminator;
    F inc=hi(.072f,.178f+.861f*unlit);
    F sun=split/inc;
    F lit=.546f*split+.454f*terminator;
    F horizon=closed(.386f*leeward+.423f*valley-.431f*joint+.231f*rough);
    F enclosure=1.f-lit*(.44f*horizon+.063f*sat(grade));
    F green=closed(1.116f*leeward+.786f*patch-.217f*stain);
    V soilTint=V(1)+V(.175f,.128f,.064f)*cleft+V(.093f,.028f,-.107f)*stain-V(.174f,.126f,.068f)*green;
    V herbTint=V(1)+V(-.401f,.055f,-.167f)*green+V(.269f,.141f,.061f)*stain;
    V treeTint=V(1)+V(-.247f,.117f,.219f)*green+V(.248f,.227f,.104f)*opal;
    F forest=1.f-.527f*patch+.227f*high+.141f*gully;
    auto response=[&](F beam,F surface,F press){
        F ratio=1.f+sun*(beam-unlit);
        F value=ratio*(1.f+lit*(surface-1.f))*(1.f+press);
        return hi(.083f,lo(2.94f,value));
    };
    V trees=column.foliage*column.foliage*column.crowns;
    V sum=soil+rock+herb+trees+snow;
    V light=soil*soilTint*response(granular,open,.127f*stain)+
            rock*rockTint*response(mineral,shale,.171f*joint)+
            herb*herbTint*response(herbs,meadow,.13f*opal)+
            trees*treeTint*response(timber,forest,-.114f*valley)+
            snow*response(granular,1.f+.17f*joint-.27f*valley,.044f*high);
    V gain=tone(divide(light*enclosure,sum));
    V polished=norm(k-d);
    F glint=pow16(sat(dot(norm(plate),polished)));
    V facet=ground*gain+V(.939f,.869f,.721f)*(glint*column.rock*.069f*split);
    return mix(ground,facet,transition);
}
} // namespace alpine
