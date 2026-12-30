// A view can see the same angular stone in air and through the
// refracted freshwater column. Resolve the underwater part against
// the measured bed before drawing the exposed terrestrial geometry.
// The waterline clips an existing stone. Its mineral composition,
// staining and colonisation live in stone coordinates on both sides.
static uint32_t detritusAt(const Frame& sample,float zone,float gravel){
    // Joint debris inherits a common protolith.
    // The long beds and fluvial transport remain
    // coherent even when the fragments tumble.
    auto grain=[&](int i){return sample.layers[i].origin;};
    float unit=smooth1(.518f+.31f*grain(4)-.283f*grain(6)+.268f*grain(9)
                       +.117f*grain(10));
    float ferric=smooth1(.32f-.352f*grain(7)+.341f*grain(8)+.22f*grain(9));
    return 0x40000000u|(uint32_t(.5f+255.f*unit)<<22)|
        (uint32_t(.5f+63.f*zone)<<16)|(uint32_t(.5f+63.f*ferric)<<10)|
        (uint32_t(.5f+31.f*gravel)<<5);
}
struct Shingle {
    F lithology,life,iron,fixed,damp;
    Shingle():lithology(0.f),life(0.f),iron(0.f),fixed(0.f),damp(0.f){}
    Shingle(uint32_t bits,float radius,bool shore){
        lithology=float((bits>>22)&255u)*(1.f/255.f);
        life=float((bits>>16)&63u)*(1.f/63.f);
        iron=float((bits>>10)&63u)*(1.f/63.f);
        float ground=float((bits>>5)&31u)*(1.f/31.f);
        float immersion=float(bits&31u)*(1.f/31.f);
        float rim=shore?1.f:0.f;
        float scour=std::max(rim*.88f,std::max(ground,immersion*.73f));
        fixed=smooth1((radius-.039f)*4.09f)*(1.f-scour);
        damp=.086f+.35f*rim+.686f*immersion+.271f*ground;
    }
    V salt(F tone)const{
        return V(41.8f*lithology+7.82f*tone,.65f+16.9f*tone,29.31f*lithology-11.71f*tone);
    }
    V albedo(V granite,F texture,F tip,F sky,F lumps,F chips,F feldspar,F rind,
             F ridge,F crack,F crystals,F& moisture)const{
        // Capillary staining recedes from the exposed top.
        moisture=sat(damp+(.16f+.33f*life)*(1.f-tip)+.103f*chips);
        // Related fragments share intrusive grain and iron.
        // Exposure reveals different sections of each bed.
        F ironOxide=sat(iron*(.51f+.49f*rind)+.19f*ridge+.088f*chips);
        V groundmass=mix(V(.248f,.227f,.205f),V(.552f,.533f,.495f),
                          sat(.089f+.791f*lithology+.229f*texture));
        V pan=mix(groundmass,granite,.346f+.163f*rind);
        pan=pan*V(1.f+ironOxide*.192f,1.f-ironOxide*.045f,1.f-ironOxide*.197f);
        pan=pan*(1.f-.16f*moisture+.072f*feldspar+.091f*crystals-.16f*crack);
        // Stable, damp shoulders can host patches of lichen.
        // Moving shingle cannot sustain the same coverage.
        F patch=smooth(.227f,.504f,.362f*lumps+.274f*chips+.112f*feldspar+
                       .22f*sky+.128f*life-.157f*ridge);
        F colony=patch*(fixed*(.91f*life))*smooth(.118f,.741f,sky);
        V rindLife=mix(V(.182f,.201f,.101f),V(.356f,.394f,.219f),
                       sat(.356f+.793f*moisture+.136f*chips));
        rindLife=mix(V(.430f,.420f,.370f),rindLife,smooth(.18f,.55f,moisture));      // dry crusts are pale grey, only damp ones green
        return mix(pan,rindLife,colony);
    }
};
struct BottomClast {
    Vec center,axis;
    float radius,height,tone,fade,reach,travel;
    uint32_t source;
};
std::vector<BottomClast> immersed;
void immerse(Vec center,Vec axis,float radius,float height,float tone,
             float fade,float column,float wet,float distance,uint32_t source){
    if(wet<=.04f||column<=0.f||distance>=68.f||column>2.65f||radius<.027f)return;
    const float weight=fade*smooth1((68.f-distance)/16.f)*smooth1((radius-.027f)*25.f);
    if(!(weight>0.f))return;
    // The projected foot of a submerged stone can move beyond the
    // exposed silhouette. Any point in its finite ray interval is
    // inside this enlarged sphere about the camera-relative centre.
    float travel=std::min(3.35f,.078f+2.64f*column+1.23f*radius);
    float reach=.009f+std::sqrt(height*height+1.79f*radius*radius);
    if(!outside(center,reach+travel))
        immersed.push_back({center,axis,radius,height,tone,weight,reach,travel,source});
}
struct BedFacet {
    Vec normal;
    float bound;
};
struct BedRock {
    BottomClast clast;
    BedFacet planes[9];
    explicit BedRock(const BottomClast& q):clast(q){
        int i=0;
        StoneCone::facets(q.axis,q.radius,q.height,q.tone,[&](Vec n,float h){
            if(i<10){if(!(i&1))planes[i/2]={n,h};}
            else planes[i-5]={n,h};
            ++i;
        });
    }
};
std::vector<BedRock> deposit;
std::vector<std::vector<unsigned>> bottomBins;
void indexBottom(){
    deposit.clear();
    bool reset=true;
    for(int k=0;k<nParts;++k)for(const auto& block:part(k).immersed){
        auto box=project(view,0,block.center,block.reach+block.travel);
        int a=std::max(band.left,box.x0),b=std::min(band.right,box.x1);
        int u=std::max(band.first,box.y0),v=std::min(band.last,box.y1);
        if(b<=a||v<=u)continue;
        if(reset){
            bottomBins.resize(tiles.size());
            for(auto& bin:bottomBins)bin.clear();
            reset=false;
        }
        unsigned j=unsigned(deposit.size());
        for(int y=u/rowSize;y<=(v-1)/rowSize;++y)
        for(int x=a/32;x<=(b-1)/32;++x)
            bottomBins[tileAt(x,y)].push_back(j);
        deposit.emplace_back(block);
    }
}
bool hasBottom(int x,int y)const{
    return body==0&&!deposit.empty()&&!bottomBins[tileAt(x>>5,y/rowSize)].empty();
}
__attribute__((noinline)) void riverBed(int x,int y,V d,F pixel,V& color,F depth)const{
    const auto& q=submerged::view;
    // Intersect from the actual water surface. The original sensor ray
    // still owns the air path in front of it and any foreground contact.
    auto live=(q.cover>0.f)&(q.path>.0001f)&(q.surface>0.f)&
              (q.receiver<depth*1.e6f+.005f);
    if(!any(live))return;
    const V origin=d*mask(q.surface,live);
    const V ray=sel(live,q.refracted,d);
    const F path=mask(q.path,live),surface=mask(q.surface,live);
    F nearest=path,alpha=0.f,tone=0.f;
    V grain(0.f),worn(0.f);
    F tip=0.f;
    Shingle fabric;
    for(unsigned index:bottomBins[tileAt(x>>5,y/rowSize)]){
        const auto& block=deposit[index];
        const auto& rock=block.clast;
        V center=V(rock.center)-origin;
        F limit=lo(path,rock.travel);
        F along=lo(limit,hi(0.f,dot(center,ray)));
        V test=center-ray*along;
        auto hit=live&(dot(test,test)<(rock.reach*rock.reach));
        if(!any(hit))continue;
        F first=0.f,last=limit,incidence=1.f;
        V normal(rock.axis);
        for(int i=0;i<5;++i){
            const auto& plane=block.planes[i];
            V n(plane.normal);
            F h=dot(ray,n);
            F inv=1.f/sel(absF(h)>.0000001f,h,.0000001f);
            F middle=dot(center,n)*inv,span=absF(inv)*plane.bound;
            F front=middle-span;
            auto near=front>first;
            normal=sel(near,n*signCopy(-1,h),normal);
            incidence=sel(near,absF(inv),incidence);
            first=hi(first,front);last=lo(last,middle+span);
        }
        hit=hit&(first<last)&(first<nearest);
        if(!any(hit))continue;
        for(int i=5;i<9;++i){
            const auto& plane=block.planes[i];
            V n(plane.normal);
            F h=dot(ray,n);
            F inv=1.f/sel(absF(h)>.0000001f,h,.0000001f);
            F end=(dot(center,n)+plane.bound)*inv;
            auto near=(h<0.f)&(end>first);
            normal=sel(near,n,normal);
            incidence=sel(near,absF(inv),incidence);
            first=sel(near,end,first);
            last=sel((h>0.f)&(end<last),end,last);
        }
        hit=hit&(first<last)&(first>0.f)&(first<nearest);
        if(!any(hit))continue;
        F cut=hi(.00001f,lo(.55f*rock.radius,pixel*(surface+first)*(1.f+incidence)));
        F cover=sat((last-first)/cut)*smooth(.999f,.81f,first/rock.travel);
        // Keep only the nearest wet solid. A more distant stone can
        // never alter the coverage or appearance of a nearer one.
        alpha=sel(hit,cover*rock.fade,alpha);
        nearest=sel(hit,first,nearest);
        tone=sel(hit,rock.tone,tone);
        V local=ray*first-center;
        Shingle material(rock.source,rock.radius,(rock.source&0x80000000u)!=0);
        fabric.lithology=sel(hit,material.lithology,fabric.lithology);
        fabric.life=sel(hit,material.life,fabric.life);
        fabric.iron=sel(hit,material.iron,fabric.iron);
        fabric.fixed=sel(hit,material.fixed,fabric.fixed);
        fabric.damp=sel(hit,material.damp,fabric.damp);
        V axis(rock.axis);
        float metric=(rock.radius*rock.radius)/(rock.height*rock.height)-1.f;
        V radial=norm(sel(hit,local+axis*(dot(local,axis)*metric),axis));
        float wear=(rock.source&0x80000000u)?.69f:.312f;
        worn=sel(hit,mix(normal,radial,wear),worn);
        tip=sel(hit,sat(.5f+.5f*dot(local,axis)/rock.height),tip);
        grain=sel(hit,V(dot(local,V(block.planes[0].normal)),
                         dot(local,V(block.planes[1].normal)),
                         dot(local,V(rock.axis))),grain);
    }
    if(!any(alpha>0.f))return;
    // Match the angular stone's exposed silicates, lamination and
    // weathering. The column handles refraction and attenuation.
    F cone=(surface+nearest)*pixel;
    V salt=fabric.salt(tone);
    F lumps=noise(grain*6.37f+salt);
    F veins=noise(grain*V(12.37f,15.92f,73.6f)+V(lumps*.22f,.83f,tone*9.41f))*smooth(.031f,.009f,cone);
    F chips=noise(grain*62.7f+salt)*smooth(.021f,.005f,cone);
    F feldspar=noise(grain*234.f+salt)*smooth(.0067f,.0015f,cone);
    F texture=.493f*lumps+.47f*chips+.212f*veins+.42f*feldspar;
    F ridge=smooth(.41f,.73f,veins+.32f*lumps);
    F tint=sat(.219f+.54f*fabric.lithology+.521f*texture+.142f*ridge);
    F rind=smooth(.186f,.673f,.643f*veins+.37f*chips+.214f*feldspar+.27f*lumps);
    F stone=sat(.83f*tint+.194f*feldspar+.261f*ridge+.154f*chips+.134f*rind);
    F crack=bell((veins+chips*.36f+lumps*.42f)*12.56f)*smooth(.036f,.009f,cone);
    F crystals=smooth(.17f,.71f,feldspar+.21f*chips+.31f*veins);
    V granite=mix(V(.197f,.183f,.167f),V(.754f,.684f,.591f),stone);
    granite=granite*(1.f-.324f*crack+.17f*crystals);
    granite=mix(granite,V(.531f,.319f,.163f),rind*(.143f+.18f*ridge));
    V normal=norm(sel(alpha>0.f,worn+V(lumps,chips,veins)*.27f,V(radialUp)));
    F sky=sat(.5f+.5f*dot(normal,V(radialUp)));
    F moisture;
    V paint=fabric.albedo(granite,texture,tip,sky,lumps,chips,feldspar,rind,
                          ridge,crack,crystals,moisture);
    color=q.through(color,nearest,paint*paint,normal,alpha);
}
