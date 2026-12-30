#pragma once
// put-lightlamps.py. The light that really arrives at a point of a world, for each sun: what other bodies leave free of its disc x what comes down through the clouds. 1 = clear sky, nothing in front.
// One function for every place and for the exposure: any point, any thread, no memory of earlier pictures.
namespace peri::arriving {
using D=ephemeris::Vector;
struct Share {double main=1.,second=1.;};
// Clouds, broad cover: the calls and numbers of arriving() in iris.hpp. up, sun: unit, the world's axes. height: 1000 km above the world's radius. seconds: raw world clock.
inline double clouds(int body,D up,D sun,double height,double seconds){
    if(body!=0&&body!=4)return 1.;
    const double mu=up.dot(sun);double day=std::clamp((mu+.059)/.10,0.,1.);day=day*day*(3.-2.*day);if(day<=0.)return 1.;
    const V n(float(up.x),float(up.y),float(up.z)),s(float(sun.x),float(sun.y),float(sun.z));const F h=float(height);
    const F seen=body==0?radiometry::visibility<0>(n,h,s,seconds,nullptr):radiometry::visibility<4>(n,h,s,seconds,nullptr);
    const double pass=std::clamp(double(seen.v[0])/.97,0.,1.);if(pass>=1.)return 1.;
    const double down=foliage::boundary::cloudReturn(F(float(pass)),F(float(mu))).v[0];
    return 1.-day*(1.-pass)*(1.-down);
}
// Other bodies before the suns. at: metres from the world's middle, its own axes.
inline Share bodies(int body,D at,double seconds){
    Share q;const double date=ephemeris::solarTime(seconds);const auto home=ephemeris::positionSolar(body,date);const auto pair=ephemeris::starsSolar(date);
    struct Star {D to;double wide;};
    const auto star=[&](D from,double r){const D way=home.local.inverse(from-home.center)-at;const double d=way.length();return Star{way*(1./d),std::asin(r/d)};};
    const Star a=star(pair.a,ephemeris::r1),b=star(pair.b,ephemeris::r2);
    const auto apart=[](D u,D v){return 2.*std::asin(std::min(1.,.5*(u-v).length()));};
    for(int i=0;i<5;++i){
        if(i==body)continue;
        const D way=home.local.inverse(ephemeris::positionSolar(i,date).center-home.center)-at;const double d=way.length(),r=double(::world[i].radius)*1e6;if(d<=r)continue;
        const D to=way*(1./d);const double wide=std::asin(r/d);
        q.main*=ephemeris::uncovered(a.wide,wide,apart(a.to,to));q.second*=ephemeris::uncovered(b.wide,wide,apart(b.to,to));
    }
    return q;
}
inline Share at(int body,D point,double seconds){
    if(body<0||body>4||!ephemeris::enabled())return {};
    Share q=bodies(body,point,seconds);const double r=point.length(),height=r*1e-6-double(::world[body].radius);const D up=point*(1./r);const auto light=ephemeris::at(body,seconds);
    q.main*=clouds(body,up,light.key,height,seconds);q.second*=clouds(body,up,light.amber,height,seconds);return q;
}
}
