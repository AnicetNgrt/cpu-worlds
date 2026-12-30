#pragma once
// Inside peri::geo after ecology.hpp. Both a particular seed and the
// unresolved stand inherit the same archived ecological fractions.
namespace regionalHerbs {
inline bool enabled(){
    static const bool on=[](){auto* p="1";return p&&p[0]=='1';}();
    return on;
}
inline float response(float v){float t=std::clamp(v,0.f,1.f);return t*t*(3.f-2.f*t);}
inline F response(F x){return ease(sat(x));}
// Level ground retains a gravity response. At a steep shoulder the
// shoot leans downhill far enough to clear the upslope margins.
template<class T> inline T inclination(T slope2){
    return T(.42f)+T(.342f)*response((slope2-T(.01f))*T(5.35f));
}
// An enduring colony occupies sheltered folds of the hillside. A warm
// rim receives flowers together, with the older clumps behind the front.
// The same low knots and dye mixture govern both the living shoot and
// its integral over a finite detector. No chart origin or frame number.
template<class T> struct Phase {
    T colonized,bloom,flush,alignment;
};
template<class T> inline Phase<T> pockets(T province,T bank,T line,T clone,T seam){
    T room=response(.52f+1.763f*bank+.87f*province-.437f*line);
    T zone=response(.492f+1.86f*seam+.841f*clone+.43f*bank);
    T height=response(.319f+.574f*room+.32f*clone+.418f*seam);
    T edge=response(.119f+1.12f*room+.808f*line-.52f*height);
    T bloom=response(.129f+.76f*edge+.667f*clone+.283f*seam+.853f*line);
    T fraction=.073f+(.231f+.666f*room)*(.14f+.86f*zone);
    return {fraction,bloom,height,.631f*province+.131f*clone+.519f*bank};
}
template<class T,class Point,class Lookup>
inline Phase<T> phase(const Point& n,T height,T clone,T seam,T fade,T lineWeight,Lookup sample){
    // Flatten the coherent group in one horizontal direction and
    // bend the drainage strip along elevation contours. At 10 Mm the
    // parent folds are hundreds of metres long and the front is tens.
    T longAxis=.692f*n.x+.216f*n.y-.688f*n.z;
    T slope=(height-7790.f)*.00237f;
    T x=n.x-.489f*longAxis,y=n.y-.153f*longAxis,z=n.z+.486f*longAxis;
    T province=sample(x,y,z,48913.f,0x459acf81u,fade);
    T shape=slope+1.537f*province;
    T bank=sample(x+.0000161f*shape,y-.0000259f*shape,z+.0000093f*shape,
                  135079.f,0x4ab1cd0bu,lineWeight);
    T line=sample(n.z+.0000061f*bank,n.y,n.x-.0000097f*bank,
                  365163.f,0x8c1f37f3u,lineWeight);
    return pockets<T>(province,bank,line,clone,seam);
}
template<class T> struct Distribution {
    T cushion,vent,fan,canal;
};
template<class T>
inline Distribution<T> distribution(const ecology::Pools<T>& p,T latitude){
    // A dense cushion needs tundra, not cold bare rock. A saturated
    // sedge bed favours ventilation. The upright fan competes in
    // exposed dry meadows and loses its advantage under tree cover.
    T cushion=ecology::ease1(T(4.7)*p.tundra+T(1.4)*latitude*latitude-T(.975));
    T wet=ecology::ease1(T(4.31)*p.sedges-T(.19));
    T vent=(T(1)-cushion)*wet;
    T steppe=ecology::ease1(T(1.6)*p.grass+T(2.4)*p.scrub-T(1.2)*p.tree()-T(.32));
    T terrace=ecology::ease1(T(2.29)*p.humid+T(1.71)*p.deciduous+T(.36)*p.conifer-
                            T(.63)*ecology::drought(p)-T(.207));
    T room=T(1)-cushion-vent;
    return {cushion,vent,room*steppe,room*(T(1)-steppe)*terrace};
}
}
