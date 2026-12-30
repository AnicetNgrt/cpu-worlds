// A receding swash front leaves water between the grains, then a thinning
// clear interface. At the top of the wet band only the pore water remains.
struct Rind {
    F flooded=0,damp=0;
    inline static Rind sample(const Frame& f,const Intersection& hit,V normal,
                              F grain,F mask,F rock,F herb,const littoral::Swash* front=nullptr){
        auto& s=hit.field;
        F z=(f.level-7790.f)+s.raw;
        F pixel=hit.t*f.projection*1.e6f;
        F coast=::peri::mask(F(1),(mask>0.f)&(s.lake<.0001f)&(z<1.66f)&(pixel<8.f));
        if(!any(coast>0.f))return {};
        // The channel's morphological cover can extend right through
        // salt water. Only its exposed wet fraction competes with the
        // film. Raised inland water has its own pressure and optics.
        F river=smooth(.04f,1.82f,z)*sat(hi(s.riverCover,s.riverWet));
        F retain=coast*smooth(8.f,.81f,pixel)*smooth(1.66f,1.08f,z)*
                 (1.f-river)*(1.f-sat(herb));
        F tilt=sat(dot(hit.up,normal));
        retain=retain*smooth(.69f,.923f,tilt);
        if(!any(retain>0.f))return {};
        F sand=sat(.56f+.38f*s.sediment-.12f*grain-.26f*rock);
        const auto& weather=f.sea.weather;
        F pressure=weather.active?sat(F(weather.height)*.13f):F(.26f);
        F reach=.059f+.169f*pressure+.061f*sand;
        if(front)reach=mix(reach,front->peak,front->weight);
        auto readShore=[&](const littoral::ShorePatch* patch,V p,F support){
            if(any(support>0.f)){
                auto q=patch->locate(p);
                auto read=[&](auto field){return littoral::ShorePatch::bilinear(field,q.index,q.u,q.v);};
                // A fixed mark receives the instantaneous wash and earlier
                // run-up from the pressure history. Fine debris draws water
                // above it until the pores have drained.
                F mark=read(patch->wash);
                // Water released by a receding breaker percolates through
                // the bed. The active front and the recently drained sector
                // can both support a thin surface film at the same instant.
                F drain=hi(0.f,-read(patch->discharge));
                F foam=sat(read(patch->memory));
                F cap=.054f*sq(drain)/(.145f+sq(drain))+.018f*foam;
                F film=hi(mark+cap,-.052f);
                reach=mix(reach,film,support);
            }
        };
        if(auto patch=f.waterSheet)readShore(patch,hit.dp,patch->line(hit.dp));
        if(auto lens=f.waterWindow)readShore(&lens->water,hit.dp-V(lens->offset),lens->wetting(hit.dp));
        // Filter the cross-shore capillary gradient over the ground
        // footprint. A loose mineral deposit retains more than a slab.
        F band=sqrtF(.001296f+.31f*sq(pixel)*(1.f-sq(tilt)));
        F margin=z-reach+.032f*grain+.018f*s.fine;
        F pores=.137f+.301f*sand;
        F clear=.059f+.096f*sand;
        F wash=retain*ease(sat((clear+band-margin)/(clear-.023f+2.f*band)));
        F stain=retain*ease(sat((pores+band-margin)/(pores-.038f+2.f*band)));
        return {wash,stain};
    }
    inline void receive(const Frame& f,const Intersection& hit,const foliage::Field& source,
                        V d,V normal,V mineral,F aperture,F roughness,F exposed,F amber,
                        V& energy,V& main,V& secondary,littoral::Surroundings district)const{
        if(!any(damp>0.f))return;
        // Wetting suppresses scattering from the air/grain interfaces.
        // Fine pore water survives after the specular film has drained.
        F pore=hi(damp,flooded);
        F compact=1.f-pore*(.304f+.143f*flooded);
        V tint(.91f,.971f,1.f);
        V gain=mix(V(1),tint,pore)*compact;
        V scatter=V(0),glint=V(0),red=V(0);
        if(any(flooded>0.f)){
            V up=hit.up;
            F fill=flooded;
            V slope=mix(normal,mineral,.304f+.181f*(1.f-fill));
            V film=norm(mix(slope,up,.166f+.414f*fill));
            F cosine=sat(-dot(film,d));
            V reflected=d+film*(2.f*cosine);
            F rough=.027f+.139f*(1.f-fill)+.036f*sat(roughness);
            V disk=skylight::surfaceSky(f,hit.dp,up,reflected,7790.f,rough);
            // A film at the quay shares the actual pier and vessel
            // silhouettes with the waves that deposited it.
            if(district.sample){
                F pixel=hit.t*(f.projection*1.e6f);
                disk=district.sample(district.context,disk,d*(hit.t*1.e6f),
                                     reflected,up,pixel,rough,fill);
            }
            // Replace the fraction below the local horizon with upward
            // diffuse power from the surrounding ground.
            F open=ease(sat(.5f+.5f*dot(up,reflected)/rough))*aperture;
            V environment=mix(source.down,disk*disk,open);
            F fresnel=.02037f+.97963f*pow4(1.f-cosine)*(1.f-cosine);
            F reflection=lo(1.f,fresnel*cosine*2.f/
                hi(.0001f,cosine+sqrtF(sq(rough)+(1.f-sq(rough))*sq(cosine))));
            gain=gain*(1.f-fill*reflection);
            scatter=environment*(fill*reflection);
            auto star=[&](V direction,V light,F visible){
                V h=direction-d;
                F nh=sat(dot(film,h)/sqrtF(hi(.00001f,dot(h,h))));
                F hv=sqrtF(sat(.25f*dot(h,h)));
                F m=sat(dot(direction,film));
                F a=sq(rough);
                F distribution=a/sq(1.f-(1.f-a)*sq(nh));
                F geometry=m/hi(.0001f,2.f*(m*sqrtF(a+(1.f-a)*sq(cosine))+
                                   cosine*sqrtF(a+(1.f-a)*sq(m))));
                F specular=.02037f+.97963f*pow4(1.f-hv)*(1.f-hv);
                return light*(visible*fill*distribution*geometry*specular);
            };
            if(source.primary)glint=star(source.sun,source.keyLight,exposed);
            if(source.warm)red=star(source.amber,source.red,amber);
        }
        main=main*gain+glint;
        secondary=secondary*gain+red;
        energy=energy*gain+scatter+glint+red;
    }
};
