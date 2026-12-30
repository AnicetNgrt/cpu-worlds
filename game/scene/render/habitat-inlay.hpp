#pragma once
// Public surfaces use the physical running direction of the street,
// which may differ from the tangent frame of the rest of the island.
// Metres in the actual chart of the deck. A packet can span arbitrary
// materials, so a detail opened by one pixel never affects its neighbours.
namespace peri::metropolis {
struct Inlay {
    static unsigned options(){
        static const unsigned field=[](){
            const char* p="1";
            return p?unsigned(std::atoi(p)&7):7u;
        }();
        return field;
    }
    static inline auto coping(const colonies::Surface& s){
        return (s.origin>5963775.f)&(s.origin<5996544.f)&(absF(s.normal.y)<.96f);
    }
    static inline auto marked(const colonies::Surface& s){
        auto flat=(s.normal.y>.97f)&((s.origin<5898240.f)|(s.origin>5931007.f));
        return (s.origin>5767167.f)&(s.origin<6029312.f)&(flat|coping(s));
    }
    static F positive(F d,F w){return sat(.5f+d/w);}
    static F stripe(F x,F span,F w){
        return hi(0.f,positive(x+span*.5f,w)-positive(x-span*.5f,w));
    }
    // A genuine footprint integral on the repeated interval. Above one
    // cycle tend toward the conserved average to avoid distant moire.
    static F repeat(F x,F period,F span,F w){
        F q=(frac(x/period+.5f)-.5f)*period;
        F centre=stripe(q,span,w);
        F neighbor=stripe(period-absF(q),span,w);
        return mix(centre+neighbor,span/period,smooth(.63f,1.14f,w/period));
    }
    static F noise(F x,F y){
        F a=floorF(x),b=floorF(y);
        F u=x-a,v=y-b;
        u=u*u*(3.f-2.f*u);v=v*v*(3.f-2.f*v);
        return mix(mix(yard::Finish::dice(a,b),yard::Finish::dice(a+1,b),u),
                   mix(yard::Finish::dice(a,b+1),yard::Finish::dice(a+1,b+1),u),v);
    }
    static void ground(const colonies::Surface& s,F footprint,bool sea,F dusk,
                       V& color,F& metal,F& rough,V& emit,V& normal,bool fused);
    // One delta, one treatment and one exposure for each bed. The
    // code retains width information even inside a reflected view.
    __attribute__((noinline)) static void draw(const colonies::Surface& s,
            F footprint,bool sea,F dusk,V& color,F& metal,F& rough,V& emit,V& normal,bool fused=false){
        auto live=marked(s);
        if(!any(live))return;
        unsigned policy=options();
        F code=hi(0.f,s.origin-5767168.f);
        F section=floorF(code*(1.f/32768.f)),data=code-section*32768.f;
        if(any(live&(section>1.5f))){
            ground(s,footprint,sea,dusk,color,metal,rough,emit,normal,fused);
            live=live&(section<1.5f);
            if(!any(live))return;
        }
        F role=floorF(data*(1.f/1024.f));
        F gauge=.01f*(data-1024.f*role);
        F tone=yard::Finish::dice(role,27.3f);
        // Only lanes on elevated crossings remain in this packet.
        auto railway=section>.5f;
        F L=hi(1.f,s.extents.x),B=hi(.42f,s.extents.z);
        F x=s.coordinates.x,z=s.coordinates.z;
        F along=x+L,edge=B-absF(z);
        F incidence=hi(.028f,absF(s.incident.y));
        // Along and across a grazing view a pixel covers very
        // different physical widths. Keep thin sidelines resolvable.
        F w=hi(.00037f,footprint);
        F dx=w*sqrtF(1+sq(s.incident.x/incidence));
        F dz=w*sqrtF(1+sq(s.incident.z/incidence));
        F dist=hi(dx,dz);
        F use=smooth(1.46f,.34f,footprint);
        F deckSeed=yard::Finish::dice(role,floorF(L));
        F period=2*L/hi(1.f,floorF(2*L/(10.11f+tone*6.37f)+.5f));
        F strip=lo(1.173f,B*.211f);
        F step=lo(.71f,strip*.72f);
        F radius=absF(z);
        F band=edge-strip;
        F walk=1-positive(band,dz);
        V mortar=sea?V(.346f,.338f,.316f):V(.381f,.281f,.241f);
        V aggregate=sea?V(.499f,.491f,.439f):V(.477f,.349f,.266f);
        V paver=mix(mortar,aggregate,tone);
        V kerb=sea?V(.278f,.301f,.317f):V(.214f,.156f,.138f);
        V tar=mix(V(.145f,.156f,.157f),kerb,.23f+deckSeed*.27f);
        V paint=sel(railway,mix(tar,paver,walk),mix(paver,kerb,.417f*walk));
        F cover=smooth(.137f,.034f,dist);
        F tile=repeat(band,step,.012f,dz);
        F transverse=repeat(along,period/7.f,.012f,dx);
        F wear=repeat(x+deckSeed*1.387f,period,.779f,dx);
        F shoulders=positive(.423f-edge,dz);
        // Dark pieced kerbs, wear where a wheel or a boot actually
        // goes and periodic joints across an entire structural bay.
        F railPath=absF(radius-gauge);
        F runner=sel(railway,railPath,absF(radius-B*.31f));
        F rubbed=1.f/(1.f+sq(runner*2.7f));
        F joint=repeat(along,period,.123f,dx);
        F clamp=repeat(along,period,.041f,dx);
        F edgeDust=1.f-.293f*shoulders;
        F tileChoice=yard::Finish::dice(floorF((band+.5f*step)/step)+role,
                                    floorF(along*(7.f/period)+.5f));
        F texture=(tone-.4f)*.093f+cover*(tileChoice-.5f)*.144f;
        F darken=1.f-.316f*hi(tile,transverse);
        paint=paint*((.941f+texture-.174f*rubbed)*edgeDust*darken);
        V seam=V(.193f,.177f,.164f)*(.811f+.211f*wear);
        paint=mix(paint,seam,joint)*(1.f-.613f*clamp);
        F alloy=.23f*joint,gloss=sat(.164f*joint+.231f*rubbed);
        // A shared track assembly. Line density follows the clear
        // gauge of the lane, outside the protected rolling surface.
        V pale=V(.827f,.802f,.736f);
        V oxide=sea?mix(V(.724f,.408f,.093f),V(.812f,.231f,.074f),tone):
                    mix(V(.852f,.645f,.283f),V(.927f,.818f,.696f),tone);
        V route=sea?mix(V(.17f,.344f,.38f),V(.04f,.287f,.374f),tone):
                    mix(V(.433f,.14f,.061f),V(.369f,.227f,.219f),tone);
        F safety=band;
        F tactile=stripe(safety,.349f,dz);
        F inset=absF(safety)-.214f;
        F rim=stripe(inset,.041f,dz);
        F panel=repeat(along+.181f,period/7.f,.391f,dx);
        F chevron=repeat(along*signCopy(1.f,z)-absF(safety)*.781f,period/3.f,.117f,dx+.781f*dz);
        V safetyColor=mix(route,pale,.178f*panel+.617f*chevron);
        paint=mix(paint,safetyColor,tactile);
        paint=mix(paint,oxide,rim*.817f);
        F plinth=mask(stripe(railPath,1.097f,dz),railway);
        F shoe=repeat(along,period/11.f,.182f,dx);
        paint=mix(paint,V(.089f,.096f,.104f)*(.76f+.59f*shoe),plinth);
        F flash=mask(stripe(railPath-.491f,.062f,dz),railway);
        paint=mix(paint,pale,flash);
        F cut=stripe(radius,1.02f,dz);
        F center=stripe(radius-.375f,.027f,dz);
        F axis=sel(railway,radius-.602f,radius-.288f);
        F line=repeat(along,period/3.f,.696f,dx);
        F divider=hi(center*.7f,stripe(axis,.087f,dz)*line);
        paint=mix(paint,kerb,.61f*cut);
        paint=mix(paint,pale,.816f*divider);
        F scattering=0;
        if((policy&2)&&any(live&(footprint<.247f))){
            F taper=smooth(.247f,.061f,footprint);
            F perforation=repeat(safety,.071f,.031f,dz)*repeat(along,.064f,.028f,dx);
            F warning=tactile*taper;
            if(any(live&(warning>0)&(dist<.061f))){
                // Raised, truncated studs on the tactile strip. The
                // two opposed shoulders cancel when a pixel covers both.
                F x=(frac(along/.064f+.5f)-.5f)*.064f;
                F z=(frac(safety/.071f+.5f)-.5f)*.071f;
                F face=warning*mask(1.f,live)*smooth(.061f,.013f,dist);
                F capX=repeat(x,.064f,.037f,dx),capZ=repeat(z,.071f,.039f,dz);
                F sx=repeat(x-.014f,.064f,.009f,dx)-repeat(x+.014f,.064f,.009f,dx);
                F sz=repeat(z-.015f,.071f,.009f,dz)-repeat(z+.015f,.071f,.009f,dz);
                V t=unitOrZero(cross(normal,s.chartV)),b=cross(t,normal);
                F sign=-signCopy(1.f,s.coordinates.z);
                V tilt=t*(sx*capZ)+b*(sz*capX*sign);
                normal=sel(face>0,unitOrZero(normal+tilt*(.311f*face)),normal);
            }
            F drainage=edge-.266f;
            F duct=stripe(drainage,.188f,dz)*taper;
            F slits=repeat(along,.067f,.041f,dx)*stripe(drainage,.132f,dz);
            paint=mix(paint,V(.146f,.158f,.161f)*(1.f-.755f*slits),duct);
            paint=mix(paint,oxide,warning*perforation*.824f);
            F seal=absF(frac(along/period-.23f)*period-.5f*period);
            F hatch=absF(edge-.461f);
            F coverX=stripe(seal,1.217f,dx);
            F coverZ=stripe(hatch,.428f,dz);
            F cover=coverX*coverZ*taper;
            F flange=hi(stripe(seal-.497f,.062f,dx),stripe(hatch-.132f,.041f,dz));
            F bolts=stripe(seal-.417f,.094f,dx)*stripe(hatch-.121f,.071f,dz);
            F louver=repeat(along,.111f,.041f,dx);
            paint=mix(paint,V(.291f,.316f,.322f)*(1.f-.61f*flange+.721f*bolts-.226f*louver),cover);
            alloy=hi(alloy,hi(cover,.612f*duct));
            gloss=hi(gloss,.319f*alloy);
            // Staggering the access plates follows the pitch of the
            // mechanical bay. This line stays inside the running deck.
            F centerPlate=stripe(along-period*floorF(along/period)-period*.497f,1.12f,dx)*
                                    stripe(radius,.446f,dz);
            F groove=stripe(radius-.163f,.021f,dz);
            F stud=stripe(radius-.137f,.047f,dz)*repeat(along,.47f,.054f,dx);
            V iron=V(.244f,.284f,.297f)*(.797f-.429f*groove+.414f*stud);
            paint=mix(paint,iron,centerPlate*taper);
            scattering=hi(scattering,centerPlate*taper);
            // Aggregate has long stains that run downhill along the
            // verge. Attenuate frequencies before the grazing limit.
            F streak=noise(along*.69f+role,z*1.87f);
            F stain=noise(along*.221f,z*.482f+role*.23f);
            F distress=smooth(.614f,.951f,.71f*streak+.29f*stain);
            paint=paint*(1.f-taper*(.283f*distress+.083f*(.92f-stain)));
        }
        if(policy&4){
            // A sequence of inset guide lenses shares the slow walking
            // cadence and reverses across the two sides of the route.
            float tick=float(std::remainder(::ephemeris::time(),5.));
            F phase=frac((along*signCopy(1.f,z))/period-tick*.2f);
            F pulse=sq(sat(1.f-absF(phase-.5f)*3.3f));
            F power=.143f+.577f*dusk+.376f*pulse;
            F lum=repeat(along,period/5.f,.324f,dx)*stripe(safety+.164f,.042f,dz);
            F halo=repeat(along,period/5.f,.67f,dx)*(.73f/(1.f+sq((safety+.164f)*13.8f)));
            F lights=power*(sqrtF(lum)+.287f*halo);
            V hue=sea?V(.427f,.861f,1.f):V(1.09f,.568f,.231f);
            emit=sel(live,hue*lights*use,emit);
        }
        F weight=mask(use,live);
        metal=mix(metal,.043f+.638f*hi(scattering,alloy),weight);
        rough=mix(rough,.611f-.332f*gloss,weight);
        color=mix(color,paint,weight);
    }
};
}
#include "habitat-streetstone.hpp"
