// Included in peri::geo::brook. Convert the measured precipitation
// column at the *receiver* into specific discharge. No observer altitude,
// footprint, weather near the eye or time since landing enters the model.
namespace tributary {
struct Water {
    F speed=1,depth=1,load=1,turbid=0,runoff=0;
};
inline Water convey(F runoff,F fines){
    // One nominal 128 m contributing cell per runoff unit. Rain is in
    // mm/h, so m³/s per cell = mm/h * cell area / 3,600,000. The local
    // geometric law has Q/q = .283 + .032 sqrt(q). Use its value for
    // q=46 to normalize this event excess over perennial discharge.
    F rate=hi(0.f,runoff);
    F extra=rate*(16384.f/(3600000.f*.5f));
    // Wide overbank flooding is outside the optical layer's domain.
    // Remaining overflow spreads into storage without lifting collision.
    F load=1.f+extra/(1.f+extra*.84f);
    // For same width, Q=WHu, H=u²/g at the hydraulic control. One
    // doubly-refined cubic Newton solve maps Q/Q0 to u/u0 and H/H0.
    F x=1.f+(load-1.f)/(2.f+load);
    x=(2.f*x+load/(x*x))*(1.f/3);
    x=(2.f*x+load/(x*x))*(1.f/3);
    F turbid=rate/(rate+3.68f)*(.52f+.48f*fines);
    return {x,x*x,load,turbid,rate};
}
inline Water inflow(F rain,F snow,F celsius,F fines){
    // The compressed S4 rain and snow fields are fallout in mm/h.
    // Fresh flakes contribute liquid only while heat is available.
    // Frozen storage is deferred until the pressure model supplies it.
    F input=rain+lo(snow,.139f*hi(0.f,celsius));
    // Green–Ampt capacity, local storm approximation. Use a wetting
    // front integrated over the response time with 5 mm antecedent
    // water. Fine sediment seals the bed. The exposed fraction of
    // bedrock passes direct runoff even before loose soil ponds.
    F wetting=5.f+input*.536f;
    F conductivity=5.81f-4.64f*fines;
    F capacity=conductivity*(1.f+(9.1f+7.f*fines)/wetting);
    F direct=.18f+.13f*fines;
    F runoff=input-(1.f-direct)*lo(input,capacity);
    return convey(runoff,fines);
}
inline Water at(V radial,F sediment,F level,double t){
    F rain,snow;
    if(nimbus::water()){
        auto q=nimbus::deposit(radial,t);
        rain=q.c;snow=q.d;
    }else if(maritime::available()){
        auto q=maritime::surface(radial,t);
        rain=q.rain*(6.1f*3.6f);snow=q.snow*(1.26f*3.6f);
    }else return {};
    if(!any((rain+snow)>0.f))return {};
    F temp=0;
    if(any(snow>0.f)){
        if(nimbus::synopticWind())temp=nimbus::state(0,nimbus::uv(radial),t).d;
        else{
            temp=ecology::temperature(biosphere::latitude(radial),level);
        }
    }
    return inflow(rain,snow,temp,sat(sediment*(1.f/64)));
}
}
