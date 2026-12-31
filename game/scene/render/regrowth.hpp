#pragma once
// A long-lived record of windthrow, flood and burn openings. A windward
// ridge and a newly abandoned bar can intercept the same seed rain and
// still have different probabilities of retaining crowns. The map is on
// the body, independent of observer, weather replay and rendering tier.
namespace regrowth {
inline bool active(){
    return cover::active.roots&&cover::active.grouped()&&alluvial::active()&&biosphere::seasonal();
}
template<class T> struct Shape {
    T u,v,w,i,j,k,air,lee,lift;
    Shape(T x,T y,T z,T h){
        constexpr auto p=::ephemeris::polar;
        T band=T(p.x)*x+T(p.y)*y+T(p.z)*z;
        T hill=(h-T(7790))*T(.0039);
        // Long-fetch exposure in body coordinates. The wet front varies
        // over several catchments. The windthrow paths turn within it.
        air=T(.000237)*x-T(.000074)*y+T(.000037)*z;
        lee=T(.000071)*x+T(.000299)*y-T(.000093)*z;
        lift=T(.000031)*x+T(.000083)*y+T(.000281)*z;
        // A storm track has a longer zonal than polar reach. Such
        // alignment weakens near the poles and at lee-side folds.
        T zonal=T(.000819)*band;
        T a=T(.000801)*x+T(p.x)*zonal-T(.081)*hill;
        T b=T(.000801)*y+T(p.y)*zonal+T(.032)*hill;
        T c=T(.000801)*z+T(p.z)*zonal+T(.136)*hill;
        i=T(.819)*a-T(.515)*b+T(.255)*c;
        j=T(.279)*a+T(.736)*b+T(.615)*c;
        k=T(-.506)*a-T(.432)*b+T(.746)*c;
        // Across a scar the boundary follows partly the local contour,
        // partly the wind and partly the exposure of the entire slope.
        T rim=T(.00337)*band;
        u=T(.00471)*x+T(p.x)*rim+T(.41)*hill;
        v=T(.00471)*y+T(p.y)*rim-T(.78)*hill;
        w=T(.00471)*z+T(p.z)*rim+T(.37)*hill;
    }
    void drift(T fetch){
        i=i+T(.781)*fetch;
        j=j-T(.649)*fetch;
        k=k+T(.327)*fetch;
    }
    void disturb(T fetch,T gust){
        u=u+T(.68)*gust+T(.473)*fetch;
        v=v+T(.41)*gust-T(.921)*fetch;
        w=w-T(.92)*gust+T(.295)*fetch;
    }
};
// Patches susceptible to windthrow break up over the age of their
// local margin. Combine the windward rank with the part of near-root
// variation orthogonal to the recruitment rank. Otherwise a single
// clearing is counted twice and too many healthy plants vanish.
template<class T> inline T front(T storm,T scar,T run,T edge){
    return T(.957f)*storm+T(.146f)*scar-(T(.237f)*run+T(.091f)*edge);
}
struct Anchor {
    double x,y,z;
    community::Grain wind,storm,scar,run,edge;
    Anchor(const double* p,Shape<double> a,const community::Bands<double>& b,bool point):
        x(p[0]),y(p[1]),z(p[2]),wind(a.air+197.,a.lee-693.,a.lift+1471.),
        storm(0.,0.,0.),scar(0.,0.,0.),run(b.a,b.b,b.c),edge(b.u(),b.v(),b.w()){
        // An individual plant uses its absolute displacement. An optical
        // packet instead receives one offset for each of its supports.
        const float fetch=point?wind.here():0.f;
        a.drift(fetch);
        storm=community::Grain(a.i-2038.,a.j+401.,a.k-604.);
        if(point)a.disturb(fetch,storm.here());
        scar=community::Grain(a.u+731.,a.v-301.,a.w+295.);
    }
    Anchor(const double* p,double h,bool point=true):Anchor(p,Shape<double>(p[0],p[1],p[2],h),
         community::Bands<double>(p[0],p[1],p[2],h-7790.),point){}
    float front()const{return regrowth::front(storm.here(),scar.here(),run.here(),edge.here());}
    float signal()const{return scar.here()+.522f*run.here()+.247f*edge.here();}
};
template<class T> struct Event { T share,gap,stress,rank,exposure,damage; };
template<class T> inline void injury(community::Site<T>& patch,T damage){
    // Recent fire and exposure kill tissue on the live margin. Roots
    // survive there. The lost interior admits no fictitious body.
    patch.green=patch.green*(1.f-.915f*damage);
    patch.straw=patch.straw+(.937f-patch.straw)*damage;
    patch.bud=patch.bud*(1.f-damage);
}
inline F minimum(F a,F b){return lo(a,b);}
inline double minimum(double a,double b){return std::min(a,b);}
inline F maximum(F a,F b){return hi(a,b);}
inline double maximum(double a,double b){return std::max(a,b);}
template<class T> inline T ratio(T density,T share,T gap){
    // Within each soil and climate class, duty-weighted recruitment
    // returns to its former mean. At saturation, a closed stand cannot
    // store many replacements and therefore keeps more old stems.
    T p=ecology::clamp(density);
    T change=minimum(T(.983)/(T(1)-share),T(.983)*(T(1)-p)/maximum(T(.00001),p*share));
    return T(1)+(share-gap)*change;
}
inline constexpr float ceiling=1.42f;
// Average a release over the unresolved area of a physical footprint.
// The interpolation kernel changes the variance of the field before the
// rank threshold. Averaging the rank itself fills narrow holes prematurely.
struct Footprint {
    F signalVariance,stormVariance;
    F* unresolved;
    template<bool wake> static inline F probability(F exact,F value,F p,F variance,F& retained){
        // Fit inverse rank in [0.03,0.26] in the units of the underlying
        // signal, with a different intrinsic width for the two events.
        F t=sqrtF(p);
        F threshold=wake?-.941248f+t*(1.675277f+t*(-1.194107f+1.065623f*t)):
                         -1.162319f+t*(2.522947f+t*(-2.530566f+1.868396f*t));
        F width=wake?.173f+1.23f*p:.085f+.66f*p;
        // A cubic transition's derivative has variance width^2/20.
        // Add unresolved variance in quadrature before integrating.
        F span=sqrtF(sq(width)+(wake?2.71f:3.60f)*variance);
        // Preserve the fraction of the broadened boundary occupied by
        // the intrinsic transition. A whole visible margin has ratio one.
        retained=width/span;
        F integrated=ease(sat(.5f+(threshold-value)/span));
        return mix(exact,integrated,smooth(.002f,.041f,variance));
    }
};
template<class T> inline Event<T> event(T signal,T rise,T dry,T access,T wet,T tilt,T wind,T aperture,T storm,T district,const Footprint* image=nullptr){
    auto ramp=[](T v){return community::ramp(v);};
    T fire=ramp((dry-.31f)*1.84f);
    T rim=ramp((rise-8020.f)*.00127f);
    T ridge=ramp(1.47f*tilt+.88f*wind-.194f);
    T gallery=ramp(2.4f*access);
    T renew=4.f*gallery*(1.f-gallery);
    T stress=community::unit(.61f*fire+.52f*ridge+.51f*rim+.37f*renew-.62f*gallery);
    T shore=ramp(1.87f*wet);
    T scars=.051f+.063f*stress+.035f*renew+.025f*fire+.031f*shore;
    T force=.037f+.055f*stress+.035f*rim+.021f*renew+.015f*ridge;
    force=force*(1.f-.54f*gallery);
    // A moist wood closes an opening in some twenty years, a dry one shows its scar for a century.
    T humid=ramp((.495f-dry)*2.34f+.61f*gallery);
    scars=scars*(1.f-.75f*humid);force=force*(1.f-.75f*humid);
    T share=scars+(1.f-scars)*force;
    // Regime controls the size distribution of openings as well as their
    // total amount. Continuous dry fuel spreads a loss across a district.
    // In a moist stand, local windthrow and tree falls dominate. Retain
    // the same long-run area exposed by either disturbance.
    T spread=.349f*fire+.094f*ridge;
    force=force*(1.f-.346f*humid)+spread*scars;
    scars=(share-force)/(1.f-force);
    // Convert the signed, trilinear field to equal-area ranks. Its
    // finite transition has the same integral as a binary opening.
    T z=signal*2.35f;
    // Analytic inverse central CDF fitted to the same chart over
    // 2,097,152 equal-area probes, at elevations from sea to snow line.
    T u=z*z;
    T k=z*(.762917f+u*(.095109f+.0306694f*u));
    T rank=.5f+.5f*k/alluvial::root(1.f+k*k);
    T shortEdge=1.f,longEdge=1.f;
    T release=ramp(.5f+(scars-rank)/(.684f*scars));
    if constexpr(std::is_same_v<T,F>)if(image)
        release=Footprint::probability<false>(release,signal,scars,image->signalVariance,shortEdge);
    T stand=scars+(release-scars)*aperture;
    T x=2.698f*storm;
    T q=x*(.742f+x*x*(.103f+.032f*x*x));
    T chance=.5f+.5f*q/alluvial::root(1.f+q*q);
    T stormFall=ramp(.5f+(force-chance)/(1.46f*force));
    if constexpr(std::is_same_v<T,F>)if(image)
        stormFall=Footprint::probability<true>(stormFall,storm,force,image->stormVariance,longEdge);
    T loss=force+(stormFall-force)*district;
    T gap=stand+(1.f-stand)*loss;
    // Regeneration favours low, spreading and wind-firm silhouettes.
    // In a wet hollow the same family tends to spread a shade crown.
    T outside=.43f*stress+.43f*ridge+.29f*renew-.52f*gallery-.235f;
    T exposure=2.f*community::unit(.5f+.5f*(outside+1.34f*storm+1.52f*(gap-share)))-1.f;
    T edge=4.f*gap*(1.f-gap);
    if constexpr(std::is_same_v<T,F>)if(image){
        // Integrate p*(1-p) separately for windthrow and local scars.
        // Losing resolution across a small scar need not hide the much
        // longer storm edge. An entirely unresolved cubic ramp contributes
        // 9/70 of its rank width. The undamaged areas multiply.
        F small=mix(scars*(.684f*9.f/70.f),stand*(1.f-stand)*shortEdge,aperture);
        F large=mix(force*(1.46f*9.f/70.f),loss*(1.f-loss)*longEdge,district);
        F margin=small*(1.f-loss)+(1.f-stand)*large-small*large;
        F possible=gap*(1.f-gap);
        edge=4.f*lo(possible,hi(F(0),margin));
        // E[p]*(1-E[p]) - E[p*(1-p)] is the variance of p.
        if(image->unresolved)
            *image->unresolved=sat((possible-margin)/hi(.000001f,possible));
    }
    T damage=community::unit(.18f*stress+.83f*edge+.41f*gap)*stress;
    return {share,gap,stress,rank,exposure*district,damage*district};
}
// warmth: how much more sun of a year the slope gets than flat ground, as a share. It is the rise toward the pole times the tangent of the latitude.
inline Event<float> sample(const Frame& f,float dry,float access,float* warmth=nullptr){
    const auto& n=f.up;
    // Mortality follows the same exposed parent slope as recruitment.
    // The eroded wall can cut across or overturn its original grade.
    auto b=alluvial::foothold(f);
    float a=b.x*n.x+b.y*n.y+b.z*n.z;
    b.x-=a*n.x;b.y-=a*n.y;b.z-=a*n.z;
    constexpr auto k=::ephemeris::polar;
    float wind=b.x*float(k.y*n.z-k.z*n.y)+b.y*float(k.z*n.x-k.x*n.z)+b.z*float(k.x*n.y-k.y*n.x);
    if(warmth){const float up=float(k.x)*n.x+float(k.y)*n.y+float(k.z)*n.z;*warmth=(b.x*float(k.x)+b.y*float(k.y)+b.z*float(k.z))*up/std::max(.03f,1.f-up*up);}
    float h=float(f.scalarHeight*1.e6);
    Anchor q(f.crust.xyz,h);
    return event(q.signal(),h,dry,access,float(f.riverWet),std::sqrt(b.x*b.x+b.y*b.y+b.z*b.z),wind,1.f,q.front(),1.f);
}
inline Event<F> field(const Frame& f,V dp,V n,F h,F dry,F access,F wet,V bed,F support,F* unresolved=nullptr,F* density=nullptr){
    constexpr auto k=::ephemeris::polar;
    V axis(Vec{float(k.x),float(k.y),float(k.z)});
    V slope=bed-n*dot(n,bed);
    F wind=dot(slope,cross(axis,n));
    if(!any(support<2640.f)){
        Footprint image{1.f,1.f,unresolved};
        return event(F(0),h,dry,access,wet,len(slope),wind,F(0),F(0),F(0),&image);
    }
    const auto* p=f.crust.xyz;
    static thread_local Anchor anchor(p,7790.,false);
    if(anchor.x!=p[0]||anchor.y!=p[1]||anchor.z!=p[2])anchor=Anchor(p,7790.,false);
    Shape<F> a(dp.x,dp.y,dp.z,h);
    community::Bands<F> b(dp.x,dp.y,dp.z,h-7790.f);
    // Correlation with the average over the footprint on a slope.
    // The four lengths come from independent plane integrations. At
    // sub-metre support the unsmoothed plant and the field coincide.
    F fetch=anchor.wind.along(V(a.air,a.lee,a.lift));
    a.drift(fetch);
    F gust=anchor.storm.along(V(a.i,a.j,a.k));
    a.disturb(fetch,gust);
    F large=0.f,runs=0.f,edge=0.f;
    F wave=sq(support);
    auto retain=[&](float radius){return sq(F(radius))/(sq(F(radius))+wave);};
    F w0=retain(258.f)*smooth(780.f,415.f,support);
    F w1=retain(62.f)*smooth(208.f,105.f,support);
    F w2=retain(28.f)*smooth(102.f,46.f,support);
    F w3=retain(1320.f);
    if(any(support<780.f))large=anchor.scar.along(V(a.u,a.v,a.w));
    if(any(support<208.f))runs=anchor.run.along(V(b.a,b.b,b.c));
    if(any(support<102.f))edge=anchor.edge.along(V(b.u(),b.v(),b.w()));
    // The run and edge fields are the two meadow samples. Keep their
    // unfiltered values for the grass footprint before the storm filter.
    if(density&&any(support<52.f))*density=community::densityAt(runs,edge,support);
    large=w0*large;runs=w1*runs;edge=w2*edge;
    F signal=large+.522f*runs+.247f*edge;
    Footprint image{sat(1.f-(sq(w0)+.272484f*sq(w1)+.061009f*sq(w2))*(1.f/1.333493f)),sat(1.f-
        (.915849f*sq(w3)+.021316f*sq(w0)+.056169f*sq(w1)+.008281f*sq(w2))*(1.f/1.001615f)),unresolved};
    F storm=front(w3*gust,large,runs,edge);
    return event(signal,h,dry,access,wet,len(slope),wind,
                 smooth(780.f,412.f,support),storm,smooth(2640.f,960.f,support),
                 &image);
}
// A clearing admits a cohort of grasses and herbs between remaining
// trees. Exposed dry scars keep their thin surviving litter. Recovery
// depends on regional seed stock, retained water and recent injury.
template<class T> inline T reseed(T previous,T source,T host,T drought,T gap,T injury){
    T available=community::ramp((source-.007f)*7.42f)*community::ramp((host-.032f)*1.94f);
    T moisture=community::ramp((.704f-drought)*2.136f);
    T regrowth=gap*available*moisture*(.789f-.647f*injury);
    return previous+(1.f-previous)*regrowth;
}
inline float meadow(const Frame& f,ecology::Pools<double> g,float stand,float seeds){
    if(!active()||!(seeds>.007f&&g.tree()>.032))return stand;
    float water=0.f;
    if(f.chart.active||f.riverCover>0.f||f.lakeStage>0.f){
        auto wet=alluvial::at(f);
        if(wet.change()>0.){
            alluvial::substrate(wet,double(alluvial::rooting(f)),f.scalarHeight*1.e6);
            auto reserve=alluvial::establish(g,wet);
            alluvial::assemble(g,reserve);
            water=float(reserve.available);
        }
    }
    float dry=float(ecology::drought(g));
    if(!(dry<.704f))return stand;
    auto q=sample(f,dry,water);
    return reseed(stand,seeds,float(g.tree()),dry,q.gap,q.damage);
}
inline F density(const ecology::Field& g,F area,F opening,F h,F latitude,F recruit){
    F dry=ecology::drought(g);
    F alpine=ease(sat((h-8110.f)*(1.f/1580.f)+.78f*absF(latitude)-.19f));
    auto form=timber::habit(ecology::reserve(g),dry,smooth(.117f,.732f,g.tree()),alpine,F(1));
    F w=alluvial::occupiedWidth(form.width,recruit);
    return sat((1.146f/.858f)*area*(1.f+.569f*(opening-.437f)))/sq(w);
}
inline F project(F c,F scale){
    // Thin or thicken the same optical depth before view projection.
    F roots=scale*(1.f-.5f*c);
    F gaps=(1.f-scale)*((1.f-c)+sq(c)*(2.f-scale)*(1.f/12.f));
    return sel((scale>1.f)|(scale<1.f),sat(c*roots/hi(.00001f,roots+gaps)),c);
}
inline F mixedArea(F c,F ratioMean,F population,const Event<F>& event,F unresolved,F support){
    // Loss is bounded by the undisturbed and the fully disturbed stand.
    // Quadrature on those two states and the local mean matches both
    // moments of recruitment. Areas must be averaged after overlap.
    F here=project(c,ratioMean);
    if(!any(support>7.8f))return here;
    F mature=project(c,ratio(population,event.share,F(0)));
    F scar=project(c,ratio(population,event.share,F(1)));
    F endpoints=mix(mature,scar,event.gap);
    return mix(here,endpoints,unresolved*smooth(7.8f,21.3f,support));
}
}
