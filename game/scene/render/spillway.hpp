#pragma once
// Included from brook.hpp. Return the energy reflectance of the
// *exposed* wall as well as direct radiance. Regional snow is not a
// Lambertian receiver inside a steep, freshly eroded rock face.
struct Face {
    V reflectance=V(1);
    F area=0;
};
// Surface data for the same rock where it stands proud of the wall.
struct Lamina { V color,normal;F wet,opening; };
// Set by terrain.hpp around its own calls, with PERI_GROUND_UNITS: the rock of this country.
inline thread_local bool ownRock=false;
inline thread_local V countryRock;
inline thread_local F ownShare;
inline V schist(const Frame& f,const Intersection& hit,V d,V ng,V n,V bank,F pixel,
        F direct,F visibility,F terminator,F dry,Face& face,const Lamp* incident=nullptr,Lamina* layer=nullptr){
    const auto& s=hit.field;
    F steep=smooth(.998f,.681f,dot(n,ng));
    F skirt=smooth(7.43f,.28f,s.margin);
    steep=steep+(.57f*skirt)*(1.f-steep);
    F cover=smooth(.014f,.39f,s.riverCover)*hi(1.f-s.riverWet,smooth(.3f,1.3f,s.margin))*steep*
            smooth(6.83f,.49f,pixel);
    if(!layer&&!any(cover>0))return bank;
    V light=key();
    // The final terrain secant already moved the ray contact. Sampling
    // the heightfield before that last correction leaves strata sliding
    // radially by the full slope times the residual tangent error.
    F range=hit.t*1.e6f;
    F twice=range*(range+2.f*f.eye*dot(d,V(f.up)));
    F z=(f.altitude-7790.f)+twice/(sqrtF(f.eye*f.eye+twice)+f.eye);
    // Use the full 3D shell displacement, including the vertical
    // distance between the upstream shelf and pool.
    // The column above the older unit is stripped by the river. Its
    // exposed stratigraphic position is measured against the tilted
    // contact *before* hydraulic incision. Its gradient points out of
    // the local bedding plane, independently of the steep cut face.
    V slope=s.sectionSlope-n*dot(n,s.sectionSlope);
    V bedding=n-slope;
    F depth=z-s.section;
    V p=hit.dp+n*z;
    F cosine=hi(.049f,sat(-dot(d,ng)));
    F grazing=pixel/cosine;
    // The interval spanned by a square angular sample along a material
    // gradient on the cut. In particular a horizontal terrace has
    // almost no vertical phase advance even at oblique incidence.
    auto extent=[&](V axis){
        V tangent=axis-ng*dot(ng,axis);
        return pixel*sqrtF(.0025f+dot(tangent,tangent)+sq(dot(tangent,d)/cosine));
    };
    F pigment=0,broken=0,sediment=0,fault=0,warp=0,drain=0,plaques=0;
    V relief(0);
    F plucked=sat(.071f+.214f*absF(s.bedStep)+.156f*s.rock+.327f*steep+.043f*s.jet);
    F deposited=sat(.24f*s.sorted+.35f*s.inundation+.238f*skirt+.21f*(1.f-plucked));
    auto rock=[&](int k,uint32_t salt,float gain,float spacing){
        auto layer=f.layers[k];
        float w=layer.wavelengthMeters;
        F amount=smooth(.94f*w,.107f*w,grazing);
        if(!any(amount>0.f))return;
        layer.salt=int32_t(uint32_t(layer.salt)+salt);
        auto v=sample<true,true,false,true>(layer,p,-f.layers[k-1].origin);
        V h=(V(layer.axisU)*v.du+V(layer.axisV)*v.dv+V(layer.axisW)*v.dw)*w;
        // A succession of thicker and thinner beds. Integrating a
        // variable accumulation rate keeps crossings in order. Even
        // the steepest interpolant leaves a positive rate of 0.348.
        F uplift=depth+warp+.131f*w*v.h;
        F nominal=uplift*(1.f/spacing);
        F u=nominal*.163f,cycle=floorF(u),stage=u-cycle;
        I episode=addi(muli(toI(cycle),pitchZ),ivec(int32_t(salt^0x7d37fa13u)));
        F a=corner(episode),b=corner(addi(episode,ivec(pitchZ)));
        F through=nominal+1.332f*mix(a,b,ease(stage));
        F rate=1.f+(1.332f*.163f*6.f)*(b-a)*stage*(1.f-stage);
        F floor=floorF(through),within=through-floor;
        I key=addi(muli(toI(floor),pitchX),ivec(int32_t(salt)));
        F pivot=.5f+.269f*corner(key);
        F strength=sat(.691f+.845f*corner(addi(key,ivec(pitchY)))+.51f*v.h);
        F bed=within-pivot;
        V axis=bedding+h*.131f;
        F frame=smooth(.761f*spacing,.131f*spacing,extent(axis)*rate);
        F lamina=smooth(.192f,.016f,absF(bed))*strength*frame*
                 sat(.42f+1.389f*v.h-.52f*sediment+.184f*pigment);
        // Joints terminate where either normal stress or the local
        // cementing fraction falls below threshold. A narrower break
        // retains the sheared offset of the side that was plucked.
        F folded=v.h+.313f*pigment-.171f*sediment;
        // Filter a split in its own direction. A crack travelling
        // across the wall can be fully visible while most bedding
        // contacts in a grazing sight line merge into the background.
        F norm2=dot(h,h);
        F aperture=extent(h)/w;
        F pressure=smooth(.049f,.68f,norm2)*sat(.769f+.722f*sediment-.332f*broken);
        F bandWidth=.074f+.49f*lo(.25f,aperture);
        F fissure=ease(sat(1.f-absF(folded)/bandWidth))*pressure*
                  (.074f/bandWidth)*smooth(.512f,.107f,aperture);
        F work=gain*amount;
        F exposed=.236f+.633f*plucked+.131f*(1.f-deposited);
        F groove=work*exposed*(.391f*lamina+fissure*sat(.537f+.491f*pigment+.263f*sediment));
        broken=broken+groove;
        F edge=ease(sat(absF(folded)/(bandWidth*1.94f)));
        F sharp=ease(sat(.5f+.5f*folded/bandWidth));
        F abrasion=work*(.851f*v.h+.142f*edge-.103f+.096f*sharp-.048f);
        pigment=pigment+abrasion;
        drain=drain+work*sharp*(1.f-sat(absF(dot(h,n))))*.381f;
        V bevel=axis*(bed*lamina*(13.9f*work)*rate);
        V split=h*((3.171f*folded*fissure+.219f+.131f*(1.f-edge))*work);
        relief=relief+(bevel+split)*exposed;
        F band=corner(addi(key,ivec(pitchZ)));
        F segment=smooth(-.141f,.144f,bed);
        F local=mix(band,corner(addi(key,ivec(int32_t(uint32_t(pitchX)+uint32_t(pitchZ))))),segment);
        // Weathering mixes the contact into the softer side only.
        // Fine mineral transitions lose contrast before the whole bed.
        sediment=sediment+work*local*frame*(.47f+.276f*plucked+.23f*strength);
        fault=fault+groove*(.36f+v.h);
        plaques=plaques+work*(.44f-absF(folded))*(.67f+.63f*segment*frame);
        // Weather progressively with depth. Each finer split inherits
        // the fixed attitude of its neighbours without another phase
        // change when a distant footprint is coarsened.
        float drift=k==10?.146f:.047f;
        warp=warp+v.h*(drift*w);
        bedding=bedding+h*drift;
    };
    rock(10,0x93d81512u,.794f,5.463f);
    rock(11,0xf43e127bu,.673f,1.598f);
    rock(12,0x7722baa1u,.701f,.483f);
    rock(13,0x1af197b3u,.581f,.114f);
    rock(14,0x541326fcu,.328f,.023f);
    V incline=relief-ng*dot(ng,relief);
    V stone=norm(ng+incline*(1.134f/sqrtF(1.f+.927f*dot(incline,incline))));
    F cavity=sat(.67f*broken+.221f*drain+.136f*fault);
    F occlusion=hi(.193f,1.f-.838f*cavity);
    F deposit=sat(.477f+.493f*pigment-.338f*fault-.197f*sediment
                    +.121f*deposited-.109f*plucked);
    F splash=skirt;
    // Capillary retention concentrates at bedding contacts. Moss
    // colonizes sheltered shelves, leaving mineral and darker seepage
    // bands on scrubbed vertical panels.
    F ledge=sat(.17f+.81f*dot(n,stone));
    F wet=sat(.17f+.32f*splash+.54f*drain+.37f*cavity+.016f*s.plunge+.019f*s.jet);
    F spores=.617f*ledge+.231f*plaques+.181f*sediment+.311f*drain+.311f*wet
           -.19f*pigment+.248f*deposited-.07f*plucked;
    F moss=smooth(.654f,.972f,spores)*(1.f-.636f*dry)*smooth(3420.f,1650.f,z);
    V rockColor=mix(V(.218f,.227f,.241f),V(.692f,.631f,.528f),deposit);
    F ferric=sat(dry*(.151f+.417f*deposit)+.391f*fault+.163f*sediment);
    rockColor=mix(rockColor,V(.551f,.263f,.126f),ferric);
    if(ownRock)rockColor=mix(rockColor,mix(countryRock*(.76f+.46f*deposit),countryRock*V(1.16f,.92f,.72f),.45f*ferric),ownShare);   // clean and stained beds of the same rock
    V lichen=mix(V(.183f,.237f,.104f),V(.49f,.541f,.282f),sat(ledge+.23f*sediment));
    rockColor=mix(rockColor,lichen,.803f*moss);
    F sun=visibility*sat(dot(stone,light));
    F sky=sat(.46f+.611f*dot(n,stone));
    F ambient=.073f+(.147f+.442f*sky)*terminator;
    F radiance=(ambient+.687f*sun*direct)*occlusion;
    V polished=norm(light-d+V(.0001f));
    F glint=pow4(sat(dot(polished,stone)));
    V mineral=rockColor*(radiance*(1.f-.247f*wet));
    mineral=mineral+V(1,.943f,.869f)*(wet*glint*glint*sun*.39f)+
                    V(.094f,.117f,.146f)*(wet*terminator*sky*occlusion);
    if(layer){
        // Record solid reflectance before the bank coverage mixes it
        // with soil. The free crystal has its own projected aperture.
        layer->color=rockColor*(1.f-.127f*wet)*sqrtF(occlusion);
        layer->normal=stone;
        layer->wet=wet;
        layer->opening=occlusion;
        return bank;
    }
    face.area=cover;
    face.reflectance=(rockColor*rockColor+V(.039f,.043f,.053f))*(occlusion*sq(1.f-.21f*wet));
    if(incident){
        // Thin films on wetted, fractured beds share both cast
        // visibility terms with the moving interface over this rock.
        V pigment=rockColor*(1.f-.247f*wet);
        V energy=incident->bank(stone)*(pigment*pigment*occlusion);
        auto sheen=[&](V axis,V flux){
            V half=norm(axis-d+V(.0001f));
            F lobe=pow4(sat(dot(half,stone)));
            return flux*(wet*sq(lobe)*sat(dot(stone,axis))*.157f);
        };
        energy=energy+sheen(light,incident->field.primary)+sheen(sunlight(),incident->field.secondary);
        energy=energy+incident->field.sky*(.041f*wet*sky*occlusion);
        return foliage::display(mix(bank*bank,energy,cover*.979f));
    }
    return mix(bank,mineral,cover*.979f);
}
