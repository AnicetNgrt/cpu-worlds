#pragma once
// A long lens can resolve a crest several weather cells from the eye.
// Keep the two travelling components phase locked to the planet. Their
// amplitudes and the older breaker must use the sea state at the parcel.
struct SeaParcel {
    using Spectrum=swellfield::Spectrum;
    struct Line {F c,s,oldC,oldS;};
    using Wind=swellfield::Components;
    // Weather belongs to the water parcel. Spatial phase alone uses the
    // observer's split origin so centimetre displacements remain precise.
    static inline V course(V n,const Wind& state){
        F cosine=sqrtF(sq(n.x)+sq(n.z)),inv=1.f/hi(cosine,1.e-7f);
        return {(state.east*n.z-state.north*n.x*n.y)*inv,state.north*cosine,
                (-state.east*n.x-state.north*n.z*n.y)*inv};
    }
    static inline F rms(F h){return .25f*h/sqrtF(1.f+sq(h)*.126f);}
    static inline Line resolve(const Spectrum& weather,int i,F forward,F backward){
        const auto& a=weather.phasePair[i];
        return {forward*a.c+backward*a.b,forward*a.s+backward*a.t,
                forward*a.oldC+backward*a.oldB,forward*a.oldS+backward*a.oldT};
    }
    static inline void transport(const Frame& f,V n,const Wind& state,Line* lines){
        // Packet form of Spectrum::carriers. Normalize the two bands
        // separately so short waves never steal long-wave action.
        const V wind=course(n,state);
        const F height=rms(state.significant);
        for(int bank=0;bank<2;bank++){
            F norm=0,forward[6],backward[6];
            for(int j=0;j<6;j++){
                V a(swellfield::modes[bank*6+j].axis);
                F align=dot(wind,a),normal=dot(n,a);
                F energy=hi(0.f,1.f-sq(normal));
                forward[j]=energy*(1.f+align)*(1.f+align);
                backward[j]=energy*(1.f-align)*(1.f-align);
                norm=norm+(sq(forward[j])+sq(backward[j]));
            }
            F fraction=sat(bank?state.shortSea:1.f-state.shortSea);
            F amplitude=height*sqrtF(2.f*fraction/hi(.001f,norm));
            for(int j=0;j<6;j++){
                int i=6*bank+j;
                lines[i]=resolve(f.sea.weather,i,amplitude*forward[j],amplitude*backward[j]);
            }
        }
    }
    // The full open-water modes depend on clock, weather and normal.
    // The subsequent material sample moves on its tangent plane. Retain
    // only those coefficients, never the translated wave phases or slope.
    struct Sheet {
        Line modes[12];
        V normal;
        Wind parcel;
        double clock;
        bool valid;
        const Frame* owner;
        const uint32_t *now,*last;
        uint32_t active,previous;
        float fraction;
        bool pending;
    };
    static Sheet& previous(){static thread_local Sheet sheet{};return sheet;}
    // The contact shifts the tangent point and preserves hit.up.
    // Offer its weather exactly once to the paired material sample.
    // The climate buffers rotate independently of a camera clock.
    static inline const Wind* station(const Frame& f,V n,Wind& fresh){
        auto& sheet=previous();
        if(sheet.pending){
            sheet.pending=false;
            const auto& field=atmosphere::fields[0];
            if(sheet.owner==&f&&sheet.clock==f.sea.epoch&&
               sheet.now==field.current.data()&&sheet.last==field.past.data()&&
               sheet.active==field.active&&sheet.previous==field.previousActive&&
               sheet.fraction==field.preciseFraction(f.sea.epoch)&&
               !std::memcmp(&n,&sheet.normal,sizeof n))
                return &sheet.parcel;
        }
        fresh=swellfield::sample(n,f.sea.epoch);
        return &fresh;
    }
    template<bool contact> static inline const Line* current(
            const Frame& f,V n,const Wind& state,Line* scratch){
        auto& sheet=previous();
        if constexpr(contact){
            transport(f,n,state,sheet.modes);
            sheet.normal=n;
            sheet.parcel=state;
            sheet.clock=f.sea.epoch;
            sheet.valid=true;
            const auto& field=atmosphere::fields[0];
            sheet.owner=&f;
            sheet.now=field.current.data();
            sheet.last=field.past.data();
            sheet.active=field.active;
            sheet.previous=field.previousActive;
            sheet.fraction=field.preciseFraction(f.sea.epoch);
            sheet.pending=true;
            return sheet.modes;
        }
        // Only station() hands out this identity after a complete match.
        if(&state==&sheet.parcel)return sheet.modes;
        if(sheet.valid&&sheet.clock==f.sea.epoch&&
                !std::memcmp(&n,&sheet.normal,sizeof n)&&
                !std::memcmp(&state,&sheet.parcel,sizeof state))
            return sheet.modes;
        transport(f,n,state,scratch);
        return scratch;
    }
};
