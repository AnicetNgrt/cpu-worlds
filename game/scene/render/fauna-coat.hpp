#pragma once
#include "parts.hpp"
#include "fauna-screen.hpp"

namespace peri::fauna {
// A mobile coordinate chart on the coat. A pigment is attached either to a
// feather, a moving limb, or the animal's torso. The ray cone is measured in
// that same chart before softening any high-frequency structure. Auxiliary
// terms have approximately zero mean so a retreat does not recolour a herd.
struct Surface {
    V normal,color,fibre,film;
    F gloss,aperture,roughness,anisotropy;
    F thin=0.f;
    static V unit(V a){return a*(1.f/sqrtF(hi(1.e-16f,dot(a,a))));}
    static V clean(V c){return V(sat(c.x),sat(c.y),sat(c.z));}
    IN_FAUNA explicit Surface(const Hit& hit,F angle)
#ifdef PART_FAUNA
    {
        if(!any(absF(hit.material-float(Tissue::spray))>.5f)){
            normal=hit.normal;color=hit.tint;film=V(0);
            fibre=V(0);gloss=.842f;aperture=1.f;roughness=.229f;anisotropy=0.f;
            return;
        }
        F x=hit.body.x,y=hit.body.y,z=absF(hit.body.z);
        F width=angle*hit.t;
        F cone=width*hit.invSize;
        auto kind=[&](Tissue t){return absF(hit.material-float(t))<.5f;};
        auto family=[&](Species s){return absF(hit.family-float(s))<.5f;};
        auto saddle=kind(Tissue::mantle),quill=kind(Tissue::quill);
        auto cheek=kind(Tissue::cheek),hoof=kind(Tissue::limb),lash=kind(Tissue::lashes);
        auto nose=kind(Tissue::nostril),rack=kind(Tissue::antler);
        auto fur=kind(Tissue::hair)|saddle|cheek|hoof,wing=kind(Tissue::pinion)|quill;
        auto jewel=kind(Tissue::facet),plate=kind(Tissue::carapace),inset=kind(Tissue::inset);
        auto eye=kind(Tissue::iris)|jewel;
        auto chitin=kind(Tissue::metal)|plate,horn=kind(Tissue::keratin)|inset;auto fin=kind(Tissue::fin);
        auto glacier=family(Species::snowhoof);
        F local=width*hi(len(hit.axis),len(hit.rim));
        F bold=smooth(.109f,.021f,cone);
        F fine=smooth(.016f,.003f,cone);
        F middle=smooth(.35f,.047f,local);
        F close=smooth(.078f,.017f,local);
        V broad{0},texture{0};
        const V p=hit.part;
        F t=hit.mark;
        F grain=0.f;
        if(any((hit.alpha>0.f)&(bold>0.f))){
            F speckle=noise(V(x*9.f,y*11.f,z*8.f)+V(13,74,31)*t);
            F sweep=x*32.f+y*9.f+speckle*4.57f+t*6.f;
            F stripe=sine(sweep+.78f*sine(13.f*y));
            F edge=smooth(.71f,1.f,stripe)-.15f;
            F ivory=skinBloom(hit,speckle,x,y,z);
            // The dark saddle does not continue through the throat. A dry
            // winter coat has weaker contrast than the short summer coat.
            F fall=smooth(-.11f,.141f,y)*smooth(.394f,.067f,x);
            F marking=(.079f*speckle-.024f*edge*fall)*sel(glacier,F(.41f),F(1));
            // Pelt pigments sit on the moving skull, belly and shoulder.
            // There are no independent surface coordinates for the left
            // and right halves of the jaw or the two sides of the skull.
            if(any(cheek)){
                F cheekHeight=y+.012f*speckle;
                F orbital=sq((x-.034f)*16.2f)+sq((cheekHeight-.032f)*23.5f);
                F ring=smooth(.124f,.316f,orbital)*smooth(1.19f,.591f,orbital);
                F bridge=smooth(.04f,.074f,cheekHeight)*smooth(.076f,.025f,z);
                F pale=smooth(-.027f,-.062f,cheekHeight);
                F muzzle=smooth(.138f,.216f,x)*smooth(.052f,.012f,cheekHeight);
                F furTone=.073f*speckle+.451f*ring-.179f*bridge+.233f*pale+.243f*muzzle;
                marking=sel(cheek,furTone,marking);
            }
            if(any(saddle)){
                F dorsal=smooth(.081f,.213f,y+.023f*speckle);
                F belly=smooth(-.018f,-.171f,y+.039f*speckle);
                F rump=smooth(-.311f,-.487f,x+.031f*speckle);
                F pelt=(.055f*speckle-.159f*dorsal+.371f*belly+.308f*rump)*sel(glacier,F(.64f),F(1));
                marking=sel(saddle,pelt,marking);
            }
            if(any((hit.understory>0.f)&saddle)){
                // Broken, downturned flank stripes cross the join
                // between the torso and hindquarters in body space.
                F arc=x+.43f*y*y+.165f*y+.015f*speckle;
                F turn=arc*(41.f+9.f*t)+1.85f*t;
                F width=smooth(.207f,.783f,sine(turn));
                F stripe=smooth(.17f,.09f,y)*smooth(-.163f,-.044f,y+.023f*speckle);
                F shoulder=smooth(.296f,.037f,x)*smooth(-.493f,-.394f,x);
                F flank=smooth(.074f,.154f,z)*shoulder*stripe*(width-.11f);
                marking=marking+mask(.58f*hit.understory*flank*smooth(.068f,.026f,cone),saddle);
            }
            if(any((hit.young>0.f)&saddle)){
                F spots=noise(V(17.f*x,19.f*y,21.f*z)+V(13,25,11)*t);
                F dapple=.474f*smooth(.37f,.63f,spots)-.028f;
                marking=marking+mask(hit.young*dapple*fall*smooth(.043f,.017f,cone),saddle);
            }
            broad=sel(fur,V(1)*marking,sel(chitin|horn,V(.157f,.131f,.126f)*speckle+
                      V(.066f,.058f,.044f)*stripe,sel(wing,V(1)*(.106f*speckle+.051f*stripe),
                      V(.062f,.081f,.103f)*stripe+V(.14f,.16f,.146f)*ivory)));
            broad=sel(nose|lash|eye|rack,V(1)*(.038f*speckle),broad);
        }
        if(any((hit.alpha>0.f)&(middle>0.f))){
            F along=p.x,across=p.z;
            // Each primary feather has one curved shaft and two adjoining
            // sets of angled barbs. The distal end is more translucent.
            if(any(wing|fin)){
                F signedSide=across+.131f*along*along-.054f;
                F a=absF(signedSide);
                F shaft=1.f-smooth(.011f,.0255f,a);
                F stripe=sine(along*53.f-a*23.f+3.f*t);
                F tips=smooth(.613f,.937f,along);
                F vane=mask(.172f*shaft,quill)*close-.127f*tips+.046f*close*stripe;
                texture=sel(wing|fin,V(1)*(vane*middle),texture);
                grain=sel(wing|fin,.126f*close*stripe,grain);
            }
            if(any(fur&(middle>0.f)&(hit.alpha>0.f))){
                // Distances are in body lengths on both the articulated
                // limb charts and the rigid head and torso. Match bundle
                // size across the join instead of stretching each tuft to
                // the length of the underlying muscle.
                F rx=hit.invSize/hi(.00001f,len(hit.axis));
                F rz=hit.invSize/hi(.00001f,len(hit.rim));
                V moving=V(p.x*rx,p.y*rz,p.z*rz);
                V q=sel(saddle|cheek,V(x,y,z),moving);
                F flow=sel(cheek,.021f,sel(saddle,-.126f,F(.019f)));
                F whirl=.067f*sine(q.x*4.68f+t*3.1f)*sine(q.z*6.32f+q.y*2.7f);
                V chart=V(q.x-.203f*q.y,q.y+flow*q.x+whirl-.107f*q.z,q.z+.143f*q.y+.061f*q.x);
                F locks=mask(smooth(.064f,.149f,z)*smooth(.156f,-.062f,y),glacier&saddle);
                V skirt=V(-q.y+.12f*q.x,q.x-.257f*q.y+whirl*.43f,q.z+.129f*q.x+.143f*q.y);
                chart=mix(chart,skirt,locks);
                F fold=noise(chart*V(11,38,43)+V(39,77,18)*t);
                chart=chart+V(.008f,.009f,-.004f)*fold;
                F bunch=noise(chart*V(37,131,153)+V(0,89,13)*t);
                F shade=.076f*fold*smooth(.031f,.009f,cone)+.132f*bunch*smooth(.009f,.003f,cone);
                F lift=.055f*fold*smooth(.031f,.009f,cone)+.163f*bunch*smooth(.009f,.003f,cone);
                F cord=smooth(.0039f,.0009f,cone);
                if(any(fur&(hit.alpha>0.f)&(cord>0.f))){
                    F fibre=noise(chart*V(90,381,417)+V(27,91,15)*t+V(.7f,.41f,.39f)*bunch);
                    shade=shade+.112f*fibre*cord;
                    lift=lift+.178f*fibre*cord;
                }
                texture=sel(fur,V(1.02f,.976f,.851f)*(shade*middle),texture);
                grain=sel(fur,lift*middle,grain);
            }
            if(any((nose|rack)&(hit.alpha>0.f)&(middle>0.f))){
                F grain0=noise(p*V(16,18,19)+V(53,1,71)*t);
                F grain1=noise(p*V(5,43,48)+V(24,62,81)*t);
                F shade=sel(nose,grain0,grain1);
                texture=sel(nose|rack,V(1)*(shade*close*.174f),texture);
                grain=sel(nose|rack,shade*close*.221f,grain);
            }
            if(any(horn|chitin)){
                // Branch growth and shell layers follow the moving limb.
                F rib=sine(p.x*45.f+.67f*sine(p.y*8.f+17.f*t));
                F ring=smooth(.57f,.98f,rib)-.196f;
                F grit=noise(p*V(26,11,14)+V(0,49,11)*t);
                F flash=.109f*close*grit-.135f*close*ring;
                texture=sel(horn|chitin,V(1)*flash,texture);
                grain=sel(horn|chitin,.098f*close*(rib+grit),grain);
                if(any(plate&(hit.alpha>0.f)&(middle>0.f))){
                    // Iridescent nacre lies around each overlapping scute.
                    // The ridged outer edge stays with that segment as the
                    // covers flex and the stifle bends.
                    F border=smooth(.656f,.937f,absF(p.x));
                    F pits=noise(p*V(78,52,54)+V(46,27,83)*t);
                    F shadow=smooth(.47f,.774f,pits)*.121f;
                    F seam=sine((p.y+.12f*grit+p.x*.156f)*39.f)*.052f;
                    V veins=V(1)*(.121f*grit-shadow+seam)+V(.139f,.118f,.082f)*border;
                    texture=sel(plate,veins*close,texture);
                    grain=sel(plate,.083f*close*grit-.102f*shadow*close,grain);
                }
            }
            if(any(eye)){
                F dist=sqrtF(hi(.00001f,sq(p.y)+sq(p.z)));
                F lines=noise(V(p.y*13.f/dist,p.z*13.f/dist,8.f*t));
                F dark=1.f-smooth(.14f,.64f,dist);
                texture=sel(eye,V(1)*((.23f*close*lines-.43f*dark)*middle),texture);
                if(any(jewel&(hit.alpha>0.f)&(middle>0.f))){
                    F facets=sine(73.f*p.y)+sine(35.f*p.y+63.f*p.z)+sine(-35.f*p.y+63.f*p.z+1.57f);
                    F edge=smooth(.19f,.89f,dist);
                    F band=.061f*close*facets-.366f*edge;
                    texture=sel(jewel,V(1)*(band*middle),texture);
                    grain=sel(jewel,.069f*close*facets,grain);
                }
            }
        }
        if(any((fine>0.f)&(hit.alpha>0.f))){
            F pores=noise(V(x+.41f*y,y+.05f*z,z)*V(51,171,109)+p*2.f);
            texture=texture+V(1)*(pores*fine*sel(fur|eye,F(0),F(.097f)));
        }
        V n=sel(dot(hit.normal,hit.normal)>1.e-7f,hit.normal,V(0,1,0));
        V tangent=hit.axis-n*dot(n,hit.axis);
        V across=hit.rim-n*dot(n,hit.rim);
        fibre=unit(sel(dot(tangent,tangent)>1.e-9f,tangent,across));
        normal=unit(n+cross(n,fibre)*grain);
        fibre=unit(fibre-normal*dot(normal,fibre));
        anisotropy=sel(fur,.391f,sel(wing,.337f,sel(fin,F(.184f),F(0))));
        gloss=sel(eye,1.f,sel(chitin,.781f,sel(horn,.506f,sel(wing,.347f,sel(fur,F(.161f),F(.712f))))));
        gloss=sel(nose,.538f,sel(lash,.161f,sel(rack,.219f,sel(inset,.244f,gloss))));
        F through=.029f*gloss;
        color=clean(hit.tint*(V(1)+broad*bold+texture)*sqrtF(1.f-through));
        aperture=1.f-.112f*bold*smooth(.018f,-.176f,y);
        F base=sel(eye,.102f,sel(chitin,.322f,sel(horn,.479f,sel(fur,F(.764f),F(.502f)))));
        roughness=sqrtF(hi(.007f,sq(base)+.032f*(1.f-close)));
        film=sel(plate,sel(family(Species::crucible),V(-.53f,.22f,.415f),V(.61f,-.21f,-.201f)),V(0));
        roughness=sel(plate,hi(.197f,roughness-.097f*middle),roughness);
        auto trunk=kind(Tissue::skin);
        auto swimmer=family(Species::tidal);
        if(any(swimmer&(trunk|fin)&(hit.alpha>0.f))){
            // The median stripe crosses the moving vertebrae at their
            // common rest length. Its fine pigment returns to the
            // regional average when the pixel footprint is too large.
            F aft=smooth(.049f,-.447f,x),head=smooth(.182f,.433f,x);
            F ridge=y/(.107f-.077f*aft-.064f*head);
            F field=smooth(.087f,.022f,cone);
            F profile=noise(V(11.f*x,19.f*y,14.f*z)+V(32,9,47)*t);
            F satin=noise(V(25.f*x,96.f*y,64.f*z)+V(17,11,35)*t);
            F glaze=noise(V(124.f*x,172.f*y,171.f*z)+V(31,51,13)*t);
            F soft=smooth(.009f,.0015f,cone);
            F wash=smooth(.035f,.002f,cone);
            F stroke=.026f*field*profile+.009f*wash*satin;
            F blaze=.327f+.311f*sine(12.1f*x-.13f+.21f*t)+.559f*aft;
            auto ramp=[](F a,F b,F p){return ease(sat((p-a)/(b-a)));};
            F cape=ramp(blaze-.134f-cone,blaze+.016f+cone,ridge+stroke);
            F line=y+.043f+.013f*sine(x*11.f+1.15f)-.017f*aft+stroke*.198f;
            F storm=ramp(.013f+cone,-.019f-cone,line);
            F glacier=ramp(.018f+cone,-.022f-cone,ridge*.062f+.028f+stroke*.172f);
            F flank=smooth(.025f,.105f,x)*smooth(.307f,.181f,x);
            F dusk=smooth(.008f,-.008f,(y+.011f)+.154f*x-.041f+stroke*.1f);
            F honey=flank*(.44f+.409f*t)*(1.f-.7f*storm)*(.83f-.64f*dusk);
            F edge=smooth(.31f,.09f,absF(ridge-.12f+.33f*aft));
            F cheek=smooth(.201f,.271f,x)*smooth(.392f,.292f,x);
            F maskLine=.004f+.009f*cheek;
            F track=(y+.022f)-.212f*(x-.263f)+.472f*sq(x-.262f);
            F streak=ramp(maskLine+.006f+cone,maskLine-1.6f*cone,absF(track+.032f*stroke));
            streak=streak*smooth(.104f,.233f,x)*smooth(.349f,.291f,x);
            F brim=smooth(.318f,.412f,x)*smooth(-.048f,-.031f,y);
            F country=smooth(.198f,.351f,x)*smooth(-.027f,.037f,y);
            V dark=mix(V(.109f,.143f,.196f),V(.168f,.216f,.266f),t);
            V silver=mix(V(.401f,.481f,.523f),V(.29f,.426f,.481f),t);
            V pearl=V(.846f,.861f,.84f);
            V amber=V(.789f,.683f,.478f);
            V side=mix(silver,amber,honey);
            side=mix(side,pearl,sat(.134f*edge-.052f*flank));
            side=mix(side,dark,sat(cape+.164f*country));
            side=mix(side,pearl,sat(.746f*storm+.23f*glacier));
            side=mix(side,dark,sat(streak*.926f+brim*.972f));
            F blink=smooth(.564f,.709f,glaze+.36f*satin)*soft;
            F sheen=1.f+field*.072f*profile+wash*.046f*satin+.116f*blink+.056f*soft*glaze;
            V rim=mix(dark,silver,sat(.127f+.221f*t+.156f*profile*field));
            auto fieldMat=swimmer&(trunk|fin);
            color=sel(fieldMat,clean(sel(fin,rim,side)*sheen),color);
            gloss=sel(fieldMat,.815f,gloss);
            roughness=sel(fieldMat,.225f+.109f*(1.f-field)+.044f*profile*field,roughness);
            anisotropy=sel(fieldMat,.231f,anisotropy);
            normal=sel(fieldMat,unit(normal+cross(normal,fibre)*(.047f*satin*wash+.016f*glaze*soft)),normal);
        }
        auto air=kind(Tissue::bladder),sail=kind(Tissue::ribbon),lure=kind(Tissue::veil);
        if(any((hit.alpha>0.f)&(air|sail|lure))){
            F soft=smooth(.111f,.048f,cone);
            F ridge=smooth(.044f,.017f,cone);
            F detail=smooth(.017f,.004f,cone);
            F bend=y+.079f*x+.175f*x*x-.14f*z*z;
            F skin=noise(V(4.f*x,8.f*bend,7.f*z)+V(6,47,19)*t);
            F raphe=noise(V(21.f*x-9.f*bend,26.f*bend-2.f*z,14.f*z)+V(33,6,9)*t);
            F tint=sat(.36f+1.24f*(t-.5f));
            F pale=smooth(.021f,-.069f,bend+skin*.015f);
            F line=bend+.027f+skin*.016f+.0027f*raphe;
            F rib=(x+.128f*z+.137f*bend+.51f*x*x*x)*101.f;
            F neck=smooth(.331f,.204f,x)*smooth(-.39f,-.278f,x);
            F cuff=smooth(.017f,.005f,absF(line))*(1.f-.56f*neck)*ridge;
            F groove=smooth(.684f,.98f,sine(rib+skin*1.14f+raphe*.24f))*neck;
            F dotting=noise(V(40.f*x,49.f*bend,41.f*z)+V(7,62,81)*t);
            F islands=smooth(.23f,.58f,raphe+.32f*skin);
            F dot=smooth(.39f,.68f,dotting+.41f*raphe)*detail;
            F signal=smooth(.19f,.43f,z+.076f*skin+.12f*sine(14.f*x+5.f*y));
            F edge=smooth(.74f,1.11f,absF(p.z));
            F stitches=dot*(.293f+.49f*edge)+.145f*islands*ridge;
            F warm=sat(.19f+.74f*tint+.128f*skin*soft);
            V base=mix(V(.096f,.208f,.312f),V(.336f,.17f,.109f),warm);
            V river=mix(V(.167f,.562f,.638f),V(.328f,.516f,.485f),tint);
            V cream=V(.802f,.762f,.627f);
            V saffron=V(.914f,.582f,.228f);
            F water=sat(.31f+.48f*signal+.316f*skin*soft+.198f*raphe*ridge);
            base=mix(base,river,water);
            base=mix(base,cream,.86f*pale);
            base=mix(base,saffron,cuff*.533f);
            base=base*(1.f+soft*.112f*skin+ridge*(.18f*raphe-.128f*groove));
            F speck=noise(V(91.f*x,138.f*bend,131.f*z)+V(17,91,27)*t);
            F path=noise(V(113.f*x+31.f*z,341.f*bend-51.f*z,238.f*z)+V(27,4,91)*t);
            F ridgelet=smooth(.0081f,.0028f,cone);
            F pores=smooth(.337f,.722f,speck+.347f*raphe)*ridgelet;
            F puncture=smooth(.529f,.68f,speck+.131f*dotting)*ridgelet;
            F swirl=sine(rib*2.7f-.346f*skin+1.97f*raphe+2.03f*speck);
            F capillary=smooth(.748f,.956f,swirl)*ridgelet;
            F root=smooth(.073f,.019f,absF(line+.041f+skin*.026f));
            F tissues=.069f*capillary+.186f*pores-.276f*puncture;
            base=mix(base,cream,sat(stitches*(1.f-.63f*pale)+pores*.49f));
            base=base*(1.f+tissues+ridgelet*(.147f*path-.215f*root));
            V plume=mix(V(.122f,.177f,.226f),river,.63f*water);
            F shaft=sine((x+.153f*y-.193f*z)*129.f+.82f*raphe);
            plume=mix(plume,saffron,edge*(.31f+.191f*shaft*ridge));
            plume=mix(plume,cream,stitches*.68f);
            plume=plume*(1.f+.136f*shaft*ridge+.091f*skin*soft+tissues);
            color=sel(air,clean(base),sel(sail,clean(plume),color));
            thin=sel(sail,.172f+.178f*edge,sel(lure,.268f,0.f));
            colourFilm(air,sail,lure,skin,ridge,groove+.83f*tissues,dot,shaft);
        }
    }
#else
    ;
#endif
    template<class A,class B,class C>
    void colourFilm(A air,B sail,C lure,F skin,F detail,F groove,F spots,F rays){
        auto coat=air|sail|lure;
        film=sel(coat,V(-.27f,.298f,.411f)*(1.f+.214f*skin),film);
        gloss=sel(air,.394f,sel(sail,.474f,sel(lure,.734f,gloss)));
        roughness=sel(air,.436f+.057f*detail*groove-.043f*spots,sel(sail,.416f,roughness));
        anisotropy=sel(air,.166f,sel(sail,.417f,anisotropy));
        V perturb=cross(normal,fibre)*(detail*sel(air,.083f*groove,.059f*rays));
        normal=sel(air|sail,unit(normal+perturb),normal);
        fibre=sel(air|sail,unit(fibre-normal*dot(normal,fibre)),fibre);
    }
    static F skinBloom(const Hit& hit,F blotch,F x,F y,F z){
        F phase=27.f*x+5.f*y-21.f*z+11.f*hit.mark+4.f*blotch;
        return (.47f*blotch+.53f*sine(phase))*smooth(-.119f,.021f,y);
    }
    V sparkle(V star,V view)const{
        V half=unit(star+view);
        F h=sat(dot(normal,half)),along=dot(fibre,half);
        F across=sat(1.f-h*h-along*along);
        F nv=sat(dot(normal,view)),nl=sat(dot(normal,star));
        F a2=sq(roughness),ratio=1.f+anisotropy;
        F lobe=a2/sq(hi(.002f,a2*h*h+sq(along*ratio)+across/sq(ratio)));
        F edge=1.f-sat(dot(half,star));
        F fresnel=.026f+.231f*edge*sq(sq(edge));
        F power=gloss*fresnel*nl/(.34f+nv+nl);
        V mineral=V(1)+film*(.29f+.71f*(1.f-nv));
        return mineral*(lobe*power);
    }
    V response(V star,V view)const{
        F cosine=dot(normal,star);
        V matte=color*color*sat(cosine);
        if(any(thin>0.f)){
            V diffuse=color*color*(1.f-thin);
            V back=color*V(.941f,.866f,.594f)*sat(0.f-cosine);
            matte=sel(thin>0.f,diffuse*sat(cosine)+back*thin,matte);
        }
        return matte+sparkle(star,view);
    }
};
}
