#pragma once
// Included by watershed.hpp in namespace peri::geo::hydro. How wide a stream is, and where its water may stand. One rule for every stream of Pelagos on
// ground that nobody built on; places keep the rivers that their quays, bridges and mills were made for.
namespace law {
// Local rain runs over 128 m cells. Keep the contributing runoff before
// transmission losses for the bankfull section and the water left after
// losses for incision. At a confluence the first adds and an existing
// channel continues, even through flats below a steep headwater.
// Power index in km, using a runoff-weighted area and the bed gradient.
// The transition is a model parameter, not a second network at the shore.
constexpr double CELL=.016384;
// Relief below the sea helps choose a receiver but supplies no fall
// to cut a new channel. Average the available head over the same reach.
// The tie-breaking grade on a flat has zero drop and needs no division.
inline double incisionGrade(double grade,double drop,double aboveSea){
    return drop>aboveSea&&drop>0.?grade*std::max(0.,aboveSea)/drop:grade;
}
struct Basin {
    // The local grade acts over the outgoing reach. Its upstream
    // end inherits the incision of the branches that arrive there.
    double rain=0.,channel=0.,entering=channel;
    Basin inlet()const{return {rain,entering};}
    void join(Basin b){
        rain+=b.rain;
        channel=std::max(channel,b.channel);
    }
    void route(double local,double q,double grade){
        entering=channel;
        rain+=local;
        const double power=std::sqrt(CELL*q)*std::min(.05,grade);
        channel=std::max(channel,fade((power-.009)/.007));
    }
};
// Width at bankfull and annual water in the routed bed. A short, steep
// headwater can incise a channel with less drainage area than a plain.
// Only the width at the tidal reach responds to sea level.
struct Bed {double width,discharge,open;};
inline Bed section(double flow,double level,Basin b){
    const double area=CELL*std::max(flow,b.rain);
    const double tide=1.+1.25*std::exp(-std::max(level,0.)/.8);
    const double half=1.6*std::pow(area,.38)*tide;
    const double bank=.9*std::pow(area,.8);
    const double capacity=flow*(.283+.032*std::sqrt(flow));
    return {std::min(1.,half/std::min(21.,1.43+.936*std::sqrt(flow))),
            std::min(1.,bank/std::max(.01,capacity)),1.+(flow-1.)*b.channel};
}
template<class T> inline T most(T a,T b){if constexpr(std::is_same_v<T,F>)return hi(a,b);else return std::max(a,b);}
template<class T> inline T step(T t){if constexpr(std::is_same_v<T,F>)t=sat(t);else t=std::clamp(t,T(0),T(1));return t*t*(3.f-2.f*t);}
// Water lies in the ground. A solved stage that stands over the land beside it would be a canal on a dam, and past the shore there is no river, only the sea.
// Returns the share of the ground that lies in the valley of the river: there the small shapes of the land beside it, up to some metres high, have no place. Else they stood as a wall along the water.
// bed: the land here without the river, metres over the sea. loose: 1 on free ground that is no rock face, where falls leap, and 0 where the solver's stage counts.
template<bool material,class Flow,class T> inline T settle(Flow& flow,T bed,T loose){
    // A large river keeps its level water, also where floods have built it up above the land beside it; from there its bank falls to the land over 80 m, a natural levee.
    const T great=step<T>(flow.main*(1.02f/most(T(.0001f),flow.cover))),capped=loose*(T(1.f)-great*(T(1.f)-step<T>(flow.margin*(1.f/80.f))));
    const T zero(0.f),one(1.f);
    // .45 m under the land in the middle, but not under the sea, except where the tide has scoured the last of the bed: there the sea comes in.
    const T deep=.45f*flow.cover*flow.cover,tide=1.1f*step<T>((1.4f-bed)*(1.f/1.4f))*step<T>((9.f-flow.margin)*(1.f/9.f))*step<T>(2.f*flow.cover);
    const T top=most(zero,deep-most(zero,bed))-deep-tide;
    const T over=most(zero,flow.delta-top)*capped,shore=1.f-loose*step<T>((-.2f-bed)*(1.f/2.2f));
    flow.delta=(flow.delta-over)*shore;
    if constexpr(material){
        T held;if constexpr(std::is_same_v<T,F>)held=sel(over>0.f,1.f-capped,one);else held=over>0.f?1.f-capped:one;      // where the ground sets the level, the ground's slope is the slope
        const T both=held*shore;
        flow.bedD=(flow.cover-(flow.cover-flow.bedD)*held)*shore;
        flow.dx=flow.dx*both;flow.dy=flow.dy*both;flow.dz=flow.dz*both;flow.db=flow.db*both;
        flow.datum=(flow.datum-over)*shore;
        flow.wet=flow.wet*shore;flow.column=flow.column*shore;flow.trunk=flow.trunk*shore;flow.immersed=flow.immersed*shore;flow.impulse=flow.impulse*shore;
        flow.jet=flow.jet*both;flow.plunge=flow.plunge*both;
    }
    // What belongs to the river, its mud, wet stones and bare bank, ends a few metres from its water. The land beside it keeps its own soil, sand and plants down to there.
    // On the beach the waves cover it with their sand before it comes to the sea.
    const T valley=flow.cover*shore;
    flow.cover=valley*(1.f-loose*step<T>((flow.margin-.5f)*(1.f/3.5f)))*(1.f-loose*(one-great)*step<T>((.7f-bed)*(1.f/.9f)));
    return valley;
}
}
