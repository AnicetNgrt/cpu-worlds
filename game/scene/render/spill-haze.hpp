// The fine share of a plunge escapes in the recirculating air. Split
// its budget off the drop source in impactSpray before either launch.
// The rising parcel and its radius both live in world coordinates.
void spillMist(const SpillAir& wind,double now,Vec pool,Vec axis,Vec normal,Vec cross,
               float line,float steady,float speed,float span,float weight,float leak,uint32_t key,
               float power,float humidity){
    if(power<=0.f||weight<=0.f)return;
    constexpr float g=9.81f;
    const float head=std::sqrt(2.f*line*speed/g);
    const float rise=.205f*speed;
    // Keep the emission interval and packet age on the hydraulic
    // control. Rain changes the turnover of the air carrying them.
    auto duration=[&](float h){return std::min(2.2f,.37f+.13f*std::sqrt(h)+1.08f*h/(1.f+rise));};
    const float turnover=duration(head);
    const double life=3.62*duration(std::sqrt(2.f*steady*speed/g));
    constexpr int packets=6;
    Dice seed{key^0x46f27151u};
    const double clock=now/life+double(seed());
    for(int k=0;k<packets;k++){
        double launch=clock+double(k)/packets;
        auto generation=int64_t(std::floor(launch));
        float u=float(launch-generation);
        float gate=weight*smooth1(16.f*u)*smooth1(3.21f*(1.f-u));
        if(gate<.0001f)continue;
        Dice birth{mixBits(key+uint32_t(k)*0x878ccab9u+uint32_t(generation)*0xd01de9bdu)};
        float age=u*float(life),t=age/turnover;
        // A dilute packet is transported primarily by air. Radius
        // squared decreases together with its Stokes settling speed.
        // Humidity is a normalized reference from the shared solver.
        float radius=.000024f+.000038f*birth();
        float dry=1.f-.72f*humidity;
        float evaporation=(age*.00000000046f)*dry/(radius*radius);
        if(evaporation>=1.f)continue;
        float settling=1.204e8f*radius*radius;
        float down=settling*age*(1.f-.5f*evaporation);
        // A decaying coherent updraft and lateral impulse entrain
        // the ejected volume. The background winds gain the lost
        // velocity share. Integrate both displacements analytically.
        float lift=rise*(.31f+1.24f*birth());
        float slip=(.039f+.234f*birth())*speed;
        float wide=(birth()-.5f)*.57f*speed;
        Vec initial=step(step(scale(normal,lift),axis,slip),cross,wide);
        float e=std::exp(-t),s=turnover*(1.f-e);
        Vec p=step(step(step(pool,initial,s),wind.flow,(age-s)*leak),normal,-down);
        Vec v=step(step(scale(initial,e),wind.flow,(1.f-e)*leak),normal,-settling*(1.f-evaporation));
        if(wind.changing)v=step(v,wind.acceleration,(age-s)*leak);
        // The same impulse does mechanical and interfacial work. The
        // packet represents its emitting interval and all drops in it.
        float work=.5f*dot3(initial,initial)+.000216f/radius+g*lift*turnover;
        float volume=power*float(life/packets)/work;
        // A fine parcel can use the entraining air over one decay
        // time. Integrate the same normalized source-depth profile as
        // the heavy drops, charging the mean lift from below the pool.
        float origin=lift*turnover;
        float reach=std::min(1.f,origin/head);
        float escape=reach*(1.5f-.5f*reach*reach);
        float centre=reach*(.75f-.375f*reach*reach)/(1.5f-.5f*reach*reach);
        volume*=escape*work/(work+g*head*centre);
        float area=volume*(.75f/radius)*(.243f*gate*(1.f-evaporation));
        // Displacement variance of a velocity with exponential memory.
        // Width grows ballistically, then diffusively after one turn.
        float scale0=.48f*span+.23f*head;
        float spreading=turnover*(.31f+speed*(.051f+.063f*birth()));
        float extent=std::sqrt(scale0*scale0+2.f*spreading*spreading*std::max(0.f,t+e-1.f));
        float opacity=(3.5f/3.14159265f)*area/(extent*extent);
        // Outside air mixes in along the way: a drifting plume widens with
        // the distance it was carried, whatever turns inside it.
        if(bySize()){
            float carried=.55f*std::sqrt(dot3(wind.flow,wind.flow))*float(age-s)*leak;
            float grown=extent*extent+carried*carried;
            opacity*=extent*extent/grown;
            extent=std::sqrt(grown);
        }
        soften(extent,opacity);
        droplet<true,true>(p,v,extent,opacity,1.f,true,true);
    }
}
