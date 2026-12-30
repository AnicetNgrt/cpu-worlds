#pragma once
#include "habitat-crossing-stone.hpp"
// The street is surveyed in metres. The new walk chart begins at the
// kerb and runs outwards, including on the opposite side of the road.
// Keep the chart on each solid for stable secondary rays and streaming.
namespace peri::metropolis {
__attribute__((noinline)) inline void Inlay::ground(const colonies::Surface& s,
        F footprint,bool sea,F dusk,V& color,F& metal,F& rough,V& emit,V& normal,bool fused){
    F code=hi(0.f,s.origin-5767168.f);
    F section=floorF(code*(1.f/32768.f)),data=code-section*32768.f;
    F key=floorF(data*(1.f/1024.f));
    F gauge=.01f*(data-1024.f*key);
    F w=hi(.00037f,footprint);
    auto live=marked(s)&(section>1.5f)&(w<1.46f);
    if(!any(live))return;
    F use=smooth(1.46f,.34f,w);
    F x=s.coordinates.x,z=s.coordinates.z;
    F B=s.extents.z,L=s.extents.x;
    F along=x+L,side=z+B,end=L-absF(x);
    F incidence=hi(.028f,absF(s.incident.y));
    F dx=w*sqrtF(1+sq(s.incident.x/incidence));
    F dz=w*sqrtF(1+sq(s.incident.z/incidence));
    F span=hi(dx,dz);
    if(kerbside::streets()&1){
        // Section seven has a full plate and two differently oriented
        // arms. The first 32 transfer codes belong to the arms.
        auto arm=live&(section>6.5f)&(data<float(kerbside::reserve));
        if(any(arm)){
            kerbside::Crossing::landing(data,x,z,B,dx,dz,sea,dusk,mask(use,arm),
                                       color,metal,rough,emit);
            live=live&((section<6.5f)|(data>float(kerbside::reserve)-.25f));
            if(!any(live))return;
        }
    }
    auto street=(section<5.5f)|(section>6.5f);
    const bool civic=(kerbside::streets()&1)&&any(street&live);
    kerbside::Crossing crossing;
    auto disk=(s.kind>.5f)&(s.kind<1.5f)&(section>1.5f)&(section<2.5f);
    if(civic){
        end=sel(disk,-x,end);
        crossing.locate(section,data,x,z,B,end,along,dx,dz,sea,mask(1.f,disk));
        gauge=sel(street,crossing.site.gauge,gauge);
        key=sel(street,crossing.site.ward+crossing.site.tone,key);
    }
    F tone=yard::Finish::dice(key,27.3f);
    V chalk=V(.846f,.813f,.722f);
    V alloy=sea?V(.552f,.361f,.138f):V(.583f,.391f,.248f);
    V tar=sea?mix(V(.145f,.158f,.169f),V(.223f,.212f,.191f),tone):
              mix(V(.167f,.146f,.128f),V(.243f,.171f,.126f),tone);
    V stone=sea?mix(V(.577f,.514f,.431f),V(.494f,.511f,.496f),tone):
                mix(V(.351f,.277f,.226f),V(.466f,.398f,.34f),tone);
    const unsigned policy=options();

    auto motor=live&((section<2.5f)|(section>6.5f));
    if(any(motor)){
        // A wheel throws spray onto the outside course. The longitudinal
        // repair seam lies between the wheels, not through both tracks.
        F radius=absF(z);
        F path=absF(radius-.497f*gauge);
        F wheel=absF(path-lo(.817f,.317f*gauge));
        if(civic){
            // The one-way feeder's tyres straddle its surveyed axis.
            // Swept radius continues through both unequal end bends.
            auto loop=(gauge>3.f)&(gauge<3.2f);
            path=sel(loop,crossing.position,sel(gauge<2.f,radius,path));
            path=sel(section>6.5f,absF(crossing.position-2.01f),path);
            wheel=absF(path-sel(loop|(section>6.5f),F(.892f),lo(.849f,.427f*gauge)));
        }
        F rubbed=smooth(.441f,.048f,wheel)*smooth(.58f,.081f,dz);
        F grain=yard::Finish::dice(floorF(along*.79f+key),floorF(z*43.f));
        F fine=smooth(.037f,.007f,dz)*smooth(1.21f,.31f,dx);
        F repair=stripe(path+.034f*(grain-.5f),.041f,dz)*fine;
        F patch=yard::Finish::dice(floorF(along*.069f+key),floorF(z*.497f));
        V bed=tar*(.863f+.183f*patch-.113f*rubbed-.279f*repair+.214f*(grain-.5f)*fine);
        F paint=sat(.743f+.32f*(grain-.5f)*fine+.071f*patch-.17f*rubbed);
        F polish=.627f-.134f*rubbed;
        if(fused){
            // The airless settlement sinters its wearing course in
            // place. A molten perimeter surrounds a powder-rich core.
            // Wheels expose the smoother glass along their actual gauge.
            V soil=mix(V(.297f,.273f,.254f),V(.381f,.354f,.323f),tone);
            F fired=0.f;
            if(any(motor&(w<.226f))){
                // Each pass sees the projected pixel along its own
                // normal. Preserve the leg parallel to a grazing view.
                F pitch=.169f+.029f*tone;
                F a=.8660254f*s.incident.x/incidence,b=.5f*s.incident.z/incidence;
                F across=w*sqrtF(1+sq(a+b)),back=w*sqrtF(1+sq(a-b));
                F u=repeat(z,pitch,.045f,dz);
                F v=repeat(.8660254f*along+.5f*z,pitch,.045f,across);
                F q=repeat(.8660254f*along-.5f*z,pitch,.045f,back);
                F part=.045f/pitch,core=sq(1.f-1.5f*part);
                F near=core-(1.f-u)*(1.f-v)*(1.f-q);
                // Given one pass, the remaining unheated mean in
                // its complement is core/(1-part). The three stripe
                // indicators are pairwise independent over a cell.
                F far=(u+v+q-3.f*part)*(core/(1.f-part));
                fired=mix(near,far,smooth(.204f,.576f,span/pitch));
            }
            F dust=.933f+.086f*patch+.107f*(grain-.5f)*fine-.146f*rubbed;
            bed=soil*(dust-.097f*fired-.179f*repair);
            polish=.677f-.174f*rubbed-.147f*fired;
        }
        if(sea){
            // Weather and traffic strip dark binder from the aggregate.
            // Mix exposed aggregate and bitumen in linear reflectance.
            // A resealed crack retains fresh binder and a lower albedo.
            F age=yard::Finish::dice(key,87.61f);
            V stone=mix(V(.141f,.167f,.183f),V(.204f,.187f,.153f),tone);
            F bare=(.113f+.434f*age)*(.823f+.193f*patch+.183f*rubbed);
            V base=sqrt3(mix(tar*tar,stone,bare));
            bed=mix(base,tar,.831f*repair)*(.966f+.063f*patch+.181f*(grain-.5f)*fine);
        }
        if(civic)crossing.motor(gauge,z,end,along,dx,dz,tone,paint,section,chalk,bed,polish);
        else{
            F line=stripe(z,.089f,dz)*repeat(along,6.f,2.1f,dx);
            F crosswalk=stripe(end-4.91f,2.307f,dx)*repeat(z,.647f,.311f,dz);
            bed=mix(bed,chalk,mask(hi(line,crosswalk)*paint,section<2.5f));
        }
        if(civic&&any(motor&disk)){
            // The outside of a return is concentric with the actual
            // swept lane. Its walk and edging meet both tangent ends.
            F r=sqrtF(sq(x)+sq(z));
            F finish=smooth(2.61f,3.14f,r);
            F dr=hi(w,(absF(x)*dx+absF(z)*dz)/hi(.023f,r));
            F joint=repeat(r-3.1f,.228f,.011f,dr);
            F trim=stripe(r-3.453f,.027f,dr);
            V walk=mix(crossing.oxide*.687f,stone,smooth(3.21f,3.62f,r));
            walk=mix(walk*(1.f-.61f*joint),alloy,trim);
            bed=mix(bed,walk,mask(finish,disk));
        }
        F weight=mask(use,motor);
        color=mix(color,bed,weight);
        rough=mix(rough,polish,weight);
        metal=mix(metal,F(.018f),weight);
    }

    auto coping=live&(section>5.5f)&(section<6.5f);
    if(any(coping)){
        // This is a loft, with its extrusion along chart Y. Every
        // coping run finishes on a whole stone, including the returns.
        F length=hi(.084f,2.f*s.extents.y);
        F pitch=length/hi(1.f,floorF(length*.883f+.5f));
        F u=s.coordinates.y+.5f*length;
        F view=hi(.042f,hi(absF(s.incident.z),absF(s.incident.x)));
        F du=w*sqrtF(1+sq(s.incident.y/view));
        F cut=(frac(u/pitch+.5f)-.5f)*pitch;
        F shift=yard::Finish::dice(floorF(u/pitch),key);
        F joint=stripe(cut,.011f,du);
        F foot=smooth(.047f,-.062f,s.coordinates.z);
        F face=smooth(.23f,.037f,du);
        V kerb=sea?mix(stone,chalk,.251f):mix(stone,alloy,.487f);
        kerb=kerb*(1.f+.26f*(shift-.5f)*face-.278f*foot-.647f*joint);
        F weight=mask(use,coping);
        color=mix(color,kerb,weight);
        rough=mix(rough,.456f+.099f*foot,weight);
        metal=mix(metal,sea?F(.032f):F(.497f),weight);
        F ramp=stripe(cut+.011f,.012f,du)-stripe(cut-.011f,.012f,du);
        normal=sel(coping,unitOrZero(normal+s.chartV*(.371f*ramp*face)),normal);
    }

    auto shoulder=live&(section>4.5f)&(section<5.5f);
    auto walk=live&(section>2.5f)&(section<3.5f);
    auto masonry=walk|shoulder;
    if(!any(masonry))return;
    // The light, broad flagstones carry the feet. A narrower bonded
    // edging course takes cuts around drains, poles and thresholds.
    F clear=2.f*B;
    F inner=sel(gauge>4.f,F(.622f),F(.463f));
    F outer=hi(inner+.29f,clear-.28f);
    F lift=0,slope=0;
    if(civic&&any(walk)){
        crossing.path(clear,along,gauge,inner,outer,lift,slope);
        lift=mask(lift,walk);
        slope=mask(slope,walk);
    }
    F bands=hi(1.f,floorF((outer-inner-lift)/.428f+.5f));
    F width=(outer-inner-lift)/bands;
    F cobble=hi(1.f-positive(side-inner-lift,dz),positive(side-outer,dz));
    F setts=sel(shoulder,F(1),cobble);
    F into=sel(shoulder,side,sel(side<inner+lift,side-inner-lift,side-outer));
    F course=sel(shoulder,hi(.081f,clear/3.f),sel(setts>.5f,F(.143f),width));
    F height=sel(setts>.5f,into,side-inner-lift);
    F row=floorF(height/course);
    F small=sel(shoulder,F(.24f),F(.212f));
    F block=sel(setts>.5f,small,width*(1.71f+.43f*tone));
    F shift=frac(.5f*row)+.074f*yard::Finish::dice(key,row);
    F col=floorF(along/block+shift);
    F hue=yard::Finish::dice(col+17.f*key,row);
    F shade=yard::Finish::dice(row-key,col+37.f);
    F resolved=smooth(1.24f,.22f,span/course);
    F u=(frac(along/block+shift+.5f)-.5f)*block;
    F v=(frac(height/course+.5f)-.5f)*course;
    // Small loss of stone at a corner. Suppress the irregularity once
    // the footprint can no longer resolve a single cement bed.
    F rounding=(.0031f+.0096f*setts)*smooth(.046f,.008f,absF(v));
    F damage=(shade-.29f)*rounding*smooth(.031f,.007f,span);
    F gap=.009f+.004f*setts+damage;
    F cutX=stripe(u,gap,dx),cutZ=stripe(v,gap,dz+absF(slope)*dx);
    F cut=hi(cutX,cutZ);
    F pale=yard::Finish::dice(floorF(along*.394f)+key,floorF(side*.907f));
    F rubbed=sel(gauge>4.f,smooth(.72f,.123f,absF(side-1.47f)),
                             smooth(.49f,.096f,absF(side-.88f)));
    F wetEdge=sel(shoulder,smooth(.53f,.028f,clear-side),smooth(.737f,.143f,side));
    F variation=.93f+.13f*pale+resolved*((.24f+.393f*setts)*(hue-.5f)+.101f*(shade-.5f));
    V granite=sea?mix(V(.237f,.259f,.251f),V(.377f,.351f,.323f),tone):
                  mix(V(.228f,.169f,.147f),V(.369f,.291f,.237f),tone);
    V flags=mix(stone,granite,setts);
    V bed=flags*variation*(1.f-.289f*wetEdge+.061f*rubbed)*(1.f-.641f*cut*resolved);
    F polish=.577f-.219f*wetEdge-.129f*rubbed+.098f*cut;
    F bronze=.037f+.019f*shade;
    if(any(shoulder)){
        F gutter=clear-side;
        F strake=stripe(side-.087f,.068f,dz);
        F wear=resolved*(shade-.5f)*.34f;
        V paint=sea?V(.877f,.623f,.266f):V(.851f,.707f,.492f);
        if(civic){
            V oxide=crossing.oxide*(.789f+.393f*shade);
            bed=mix(bed,oxide,mask(.39f+.32f*crossing.arm,shoulder));
            strake=strake*(.46f-.31f*crossing.arm);
        }
        bed=mix(bed,paint,mask(strake*(.771f+wear),shoulder));
        // A recessed continuous inlet rail. Slits follow the fall.
        F slot=stripe(gutter-.074f,.106f,dz);
        F grill=repeat(along,.064f,.028f,dx)*stripe(gutter-.074f,.072f,dz);
        F seam=repeat(along,1.024f,.012f,dx);
        F cap=mask(slot,shoulder);
        bed=mix(bed,V(.196f,.209f,.194f)*(1.f-.84f*hi(grill,seam)),cap);
        bronze=mix(bronze,F(.587f),cap);
        polish=mix(polish,.286f+.13f*grill,cap);
    }
    F plate=0;
    if(any(walk)){
        // A rough warning panel faces each crossing. Its two bronze
        // seams continue the guide rail through the intervening walk.
        if(civic){
            V path=bed;
            F tin=bronze,gloss=polish;
            crossing.paving(side,clear,dx,dz,span,gauge,inner,outer,
                            lift,slope,shade,chalk,path,tin,gloss);
            bed=sel(walk,path,bed);
            bronze=sel(walk,tin,bronze);
            polish=sel(walk,gloss,polish);
        }
        F channel=side-inner-lift+.093f;
        F trim=stripe(channel,.031f,dz);
        F stop=civic?crossing.pass:stripe(end-4.91f,2.29f,dx);
        F warning=mask(stop*stripe(side-.515f,.427f,dz),walk);
        F studs=repeat(side,.062f,.027f,dz)*repeat(along,.062f,.027f,dx);
        bed=mix(bed,mix(alloy,chalk,studs*.73f),hi(mask(trim,walk),warning*.926f));
        bronze=hi(bronze,.516f*mask(trim,walk));
        if((policy&2)&&any(walk&(span<.23f))){
            F reach=smooth(.23f,.066f,span);
            // Modular cast lids are flush with the pavers, reachable
            // from the service strip with the central route open.
            F pitch=12.f+4.f*floorF(tone*2.99f);
            F x0=(frac((along+key*.874f)/pitch+.5f)-.5f)*pitch;
            F z0=side-inner-.289f;
            F r=sqrtF(sq(x0)+sq(z0));
            F dr=hi(w,(absF(x0)*dx+absF(z0)*dz)/hi(.013f,r));
            plate=mask(reach*stripe(r,.507f,dr),walk);
            F rim=stripe(r-.213f,.021f,dr);
            F bolts=stripe(absF(x0)-.16f,.028f,dx)*stripe(absF(z0)-.157f,.028f,dz);
            F hatch=repeat(x0+z0,.073f,.017f,dx+dz)*stripe(r,.37f,dr);
            V iron=mix(V(.297f,.285f,.251f),alloy,.329f);
            bed=mix(bed,iron*(1.f-.791f*rim+.957f*bolts-.421f*hatch),plate);
            bronze=mix(bronze,F(.746f),plate);
            polish=mix(polish,.29f+.138f*hatch,plate);
        }
        if(policy&4){
            F glass=repeat(along,4.62f,.178f,dx)*stripe(channel,.037f,dz);
            F halo=repeat(along,4.62f,.423f,dx)*stripe(channel,.119f,dz);
            F power=(.031f+.627f*dusk)*(.121f*halo+sqrtF(glass));
            V light=sea?V(1.18f,.597f,.221f):V(.382f,.734f,.967f);
            emit=sel(walk,light*(power*use),emit);
        }
    }
    if(any(masonry&(span<.098f))){
        F edge=.5f*gap+.006f;
        F sx=stripe(u+edge,.012f,dx)-stripe(u-edge,.012f,dx);
        F sz=stripe(v+edge,.012f,dz)-stripe(v-edge,.012f,dz);
        F gain=smooth(.098f,.023f,span)*(.306f+.153f*setts)*(1.f-plate);
        V tangent=unitOrZero(cross(normal,s.chartV));
        V bitangent=cross(tangent,normal);
        V tilt=tangent*(sx*(1.f-cutZ))+(bitangent-tangent*slope)*(sz*(1.f-cutX));
        normal=sel(masonry,unitOrZero(normal+tilt*gain),normal);
    }
    if(civic){
        // The two flush walks overlap on the inside of a bend. Their
        // top sits just above the falling gutter on the other arm.
        // Match the exact adjacent edge without cutting either plate.
        auto join=walk&(crossing.site.Y>0.f)&(crossing.site.bend>.0001f)&(end<7.f);
        if(any(join)){
            F t=crossing.site.bend*(1.f/6.f);
            F inv=1.f/(1.f+sq(t));
            F c=(1.f-sq(t))*inv,s=2.f*t*inv;
            F u=crossing.site.Y*s-end*c;
            F v=crossing.site.Y*c+end*s-gauge;
            F coverage=mask(smooth(.39f,-.04f,v)*smooth(-.36f,.02f,u),join);
            V stone=mix(granite,crossing.oxide,.463f);
            bed=mix(bed,stone*(.896f+.18f*shade-.37f*cut*resolved),coverage);
            polish=mix(polish,.532f+.066f*cut,coverage);
            emit=sel(join,emit*(1.f-coverage),emit);
        }
        if(any(masonry&(crossing.opening>0.f))){
            // An unbroken wearing course joins the two physically
            // separate levels. Preserve the collector slots as a dark
            // line across this shared, continuously supported surface.
            F joint=hi(repeat(along,.289f,.012f,dx),repeat(side,.176f,.011f,dz));
            F grade=mask(stripe(clear-side-.074f,.106f,dz),shoulder);
            V flush=mix(tar,crossing.oxide,.157f)*(.961f-.347f*joint-.48f*grade+.081f*shade);
            F weight=mask(crossing.opening,masonry);
            bed=mix(bed,flush,weight);
            polish=mix(polish,.491f+.051f*joint,weight);
            bronze=mix(bronze,.039f+.39f*grade,weight);
            emit=sel(walk,emit*(1.f-weight),emit);
        }
        if((policy&4)&&any(shoulder)){
            // Cat's eyes share the amber shoulder line, with a tighter
            // pitch in a landing zone. The inlet openings stay dark.
            F limit=1.f-crossing.gate;
            F turn=hi(crossing.arm,crossing.pass);
            F dot=hi(repeat(along,4.2f,.117f,dx),turn*repeat(along,1.05f,.117f,dx));
            F lens=dot*stripe(side-.087f,.054f,dz);
            F gain=(.032f+.89f*sq(dusk))*limit*use;
            V lamp=sea?V(1.13f,.623f,.218f):V(.423f,.733f,.958f);
            emit=sel(shoulder,lamp*(gain*sqrtF(hi(0.f,lens))),emit);
        }
    }
    F weight=mask(use,masonry);
    color=mix(color,bed,weight);
    rough=mix(rough,polish,weight);
    metal=mix(metal,bronze,weight);
}
}
