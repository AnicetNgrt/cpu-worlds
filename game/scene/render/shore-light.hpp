// Inside peri::geo::littoral, after the common field and lamp APIs.
// The free surface is an interface. Diffuse subsurface radiance, foam,
// sky/scene reflection and glints have distinct incident directions.
// Never place a display-space "moonlight" offset in a diffuse transfer.
inline bool energySea(){
    static const bool allow=[](){auto* v="1";return !v||std::atoi(v)>0;}();
    return allow&&ephemeris::enabled();
}
inline bool localIncident(const Frame& f){
    return f.wind&&f.altitude<11000.f;
}
inline bool lampDepth(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline V monoWater(F value){return V(value,value,value);}
struct Incident {
    V primary=V(0),secondary=V(0),artificial=V(0);
    V sky=V(0),white=V(1),bottom=V(1);
    F coverage=0;
    foliage::GroundWorlds worlds;
    inline V power(V n)const{
        return sky+artificial+primary*sat(dot(n,key()))+secondary*sat(dot(n,sunlight()));
    }
    inline V transfer(V n)const{return root(power(n));}
    // The same shade without the part of the lamps' light that is lost below the surface; `kept` is the part that arrives.
    inline V sunk(V shade,V kept)const{const V q=shade*shade-artificial*(V(1)-kept);return root(V(hi(F(0),q.x),hi(F(0),q.y),hi(F(0),q.z)));}
    inline void receive(const Frame& f,const Intersection& hit,V d,V n,V bed,V wave,F sun,F red,F water,const foliage::Field* illumination,F footprint){
        // Use the common ground model for both sides of a waterline.
        // Fine angular parallax uses the instantaneous tangent. The sky
        // coefficients approach their geodetic value across wide shots.
        auto& reference=foliage::flux;
        F t=hit.t*1.e6f;
        F near=localIncident(f)?smooth(1680.f,270.f,t):F(0);
        auto read=[&](V a,V b){return sel(near<1,mix(b,a,near),a);};
        foliage::Field candidate;
        if(!illumination&&any((near<1)&(water>0)))
            candidate.at(n,7790.f+hit.field.lake,f.now,reference.aperture,footprint);
        auto& geodetic=illumination?*illumination:candidate;
        sky=read(reference.up,geodetic.up);
        if(foliage::localReturn&&foliage::localReturn->cover){
            auto& surrounding=*foliage::localReturn;
            sky=mix(sky,V(surrounding.leaf),surrounding.closure(d*t));
        }
        primary=read(reference.keyLight,geodetic.keyLight)*sun;
        secondary=read(reference.red,geodetic.red)*sel(red<0,sun,red);
        if(metropolis::worldLamps(0)){
            // The world provider owns physical source support. A
            // binocular view can resolve the same wave from far away.
            if(any(water>0.f))
                artificial=sel(water>0.f,metropolis::lampFront(d*t,wave,-d,F(.32f)),V(0));
        }else if(metropolis::pelagosLamps()&&any((t<442.f)&(water>0))){
            artificial=metropolis::lampFront(d*t,wave,-d,F(.32f))*smooth(442.f,365.f,t);
        }
        V sum=power(n);
        white=root(sum);
        worlds.mask=reference.onSite.mask|geodetic.onSite.mask;
        for(unsigned bits=worlds.mask;bits;bits&=bits-1){
            const int i=__builtin_ctz(bits);
            auto part=[&](const foliage::Field& q){foliage::GroundBeam b;if(q.onSite.mask&(1u<<i))b=q.onSite.disc[i];else b.reset();return b;};
            const auto a=part(reference),b=part(geodetic);auto& out=worlds.disc[i];
            out.energy=read(a.energy,b.energy);out.axis=read(a.axis,b.axis);out.variance=sel(near<1,mix(b.variance,a.variance,near),a.variance);
        }
        bottom=transfer(bed);
        coverage=water;
    }
    inline void account(F depth,V n)const{
        auto& state=foliage::flux;
        V a=primary*sat(dot(n,key())),c=secondary*sat(dot(n,sunlight()));
        V b=power(n);
        auto unit=[](F fraction,F total){return sat(fraction/hi(.0000001f,total));};
        state.soil=coverage;
        state.soilDepth=depth;
        state.soilKey=V(unit(a.x,b.x),unit(a.y,b.y),unit(a.z,b.z))*coverage;
        state.soilWarm=V(unit(c.x,b.x),unit(c.y,b.y),unit(c.z,b.z))*coverage;
    }
};
