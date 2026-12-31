#pragma once
// Included by watershed.hpp in namespace peri::geo::hydro. How wide a stream is, and where its water may stand. One rule for every stream of Pelagos on
// ground that nobody built on; places keep the rivers that their quays, bridges and mills were made for.
namespace law {
// The law gives a stream its shape, not its life: a stream that has started runs on to its hollow or down to the beach. It holds where a river comes down to the sea; inland, streams stay as they were solved. level: of the water over the sea, metres. It only falls on the way down, so no river changes more than once.
inline double coast(double level){return 1.-fade((level-20.)/40.);}
// Half the width of a bed full to its banks, metres, and the water it then carries, cubic metres a second, from the land that drains into it: width grows with the 0.38th power of the area, water with
// the 0.8th (rivers of all climates: Leopold and Maddock 1953, Bieger and others 2015). flow: cells of 128 m, weighted by their rain.
constexpr double CELL=.016384;      // square kilometres
inline double half(double flow){return 1.6*std::pow(std::max(flow,1.)*CELL,.38);}
inline double water(double flow){return .9*std::pow(std::max(flow,1.)*CELL,.8);}
// The solver starts a bed at 14 cells of rain. A strip of 128 m loses 2.1% of its water in each cell, so it fills up to 48 cells of its own rain and no further; more than 40 comes only where land leads its
// water together. Below that a stream is the brook of its own strip. Above it soon carries the water of eight, for on its way down the brooks beside it join it.
inline double first(double rain){return std::max(14.,40.*rain);}
// Waves close the beach before a brook that has only the water of its own strip: it sinks into the sand behind it and seeps through to the sea. Streams that others have joined keep their mouths open.
// land: height of the ground over the sea, metres. Returns the flow that still runs in the open.
inline double seep(double flow,double first,double land){const double sunk=(1.-fade((land-2.)/2.5))*(1.-fade((flow/first-1.2)/.4));return flow+sunk*(1.-flow);}
inline double gather(double flow,double first){return flow*(8.-7.*std::exp(-std::max(flow-first,0.)/first));}
// The solver's own section is up to seven times as wide and carries a hundred times as much. Its shape stays; these are the shares of it that a true stream has.
inline double narrow(double flow,double first){return half(gather(flow,first))/std::min(21.,1.43+.936*std::sqrt(flow));}
inline double thin(double flow,double first){return water(gather(flow,first))/(flow*(.283+.032*std::sqrt(flow)));}
// Near the sea the tide comes in twice a day and leaves again, and the bed that carries both grows wide like a funnel. level: of the water over the sea, metres.
inline double funnel(double level){return 1.+4.*std::exp(-std::max(level,0.)/.8);}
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
