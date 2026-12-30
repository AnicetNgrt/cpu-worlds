// The terrain is shaded before the outcrop shadow pass. Keep the
// light from finite local sources independent of that later star mask.
namespace mineralLight {
struct Deposit {
    F t;
    V power;
};
inline thread_local Deposit bed;
inline void clear(){
    if(metropolis::LampScope::current.body>=2)bed.t=F(-1);
}
inline V delta(V dark,V lit){return foliage::positive(lit*lit-dark*dark);}
inline V add(V dark,V received){
    return sel((received.x+received.y+received.z)>0.f,foliage::display(dark*dark+received),dark);
}
inline V stone(V d,F metres,V n,F rough,V albedo){
    return metropolis::lampFront(d*metres,n,-d,rough)*foliage::saturate(albedo);
}
inline V retain(F t,V dark,V lit){
    bed.t=t;
    bed.power=delta(dark,lit);
    return lit;
}
inline V bedPower(F t){
    return sel((bed.t>0.f)&(absF(t-bed.t)<1.e-12f),bed.power,V(0));
}
inline V under(V seen,V kept){
    return sel((kept.x+kept.y+kept.z)>0.f,foliage::display(seen*seen-kept),seen);
}
inline V filter(V seen,V transmission,V kept){
    // Put back only the portion of local power the solar cut
    // would otherwise remove. Any intervening optical filter can
    // only reduce the power available at this stage.
    V power=seen*seen;
    V valid(lo(power.x,kept.x),lo(power.y,kept.y),lo(power.z,kept.z));
    return add(seen*transmission,valid*(V(1)-transmission*transmission));
}
inline V ice(F joined){
    return mix(V(.076f,.246f,.339f),V(.832f,.921f,.987f),sat(joined));
}
}
