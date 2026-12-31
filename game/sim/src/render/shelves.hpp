#pragma once
// Inside peri::geo. Pressure ridges and extensional fractures. A split
// into six tetrahedra follows the main diagonal of each cube. All cells
// agree on a shared face. The angular component and the rounded ice field
// interact, so the tip of a fracture dies away into undisturbed ice.
namespace shelves {
template<class T> struct Shape { T height,x,y,z; };
template<class M,class T> inline T pick(M mask,T a,T b){
    if constexpr(std::is_same_v<T,double>)return mask?a:b;
    else return sel(mask,a,b);
}
template<class T> inline T clamp(T a){
    if constexpr(std::is_same_v<T,double>)return std::clamp(a,0.,1.);
    else return sat(a);
}
template<bool grad,class T> inline Shape<T> breakage(int kind,T a,T b,T c,T d,T e,T f,T g,T h,
              T x,T y,T z,T value,T ux,T uy,T uz){
    auto xy=x>y,xz=x>z,yz=y>z;
    T tx=pick(xy,pick(xz,b-a,f-e),pick(xz,d-c,h-g));
    T ty=pick(xy,pick(yz,d-b,h-f),pick(yz,c-a,g-e));
    T tz=pick(xz,pick(yz,h-d,f-b),pick(yz,g-c,e-a));
    T block=a+x*tx+y*ty+z*tz;
    T sharp=kind==-5?T(0.897):kind==-4?T(0.772):T(0.691);
    T q=value+(block-value)*sharp;
    T t=clamp(.476+.197*value+3.127*(block-value));
    T stress=t*t*(3-2*t);
    T height,dq,ds;
    if(kind==-3){
        // Compressive fault. The older plate lifts above the lower
        // face. Gouge deepens under the leeward shoulder.
        T r=clamp(.514+q*4.82);
        T wall=r*r*(3-2*r)-.43;
        T u=(q-.071)*(1./.114),v=(q+.069)*(1./.081);
        T lip=clamp(1-u*u),cut=clamp(1-v*v);
        T scale=.173+.477*stress,depth=.023+.129*stress;
        height=.371*q+scale*wall+.111*lip*lip-depth*cut*cut-.042;
        if constexpr(grad){
            dq=.371+scale*(28.92*r*(1-r))-(.444/.114)*lip*u+(4./.081)*depth*cut*v;
            ds=.477*wall-.129*cut*cut;
        }
    }else if(kind==-4){
        // Buried sill. Two distinct uplifted crests border a split.
        T u=(q-.089)*(1./.113),v=(q+.127)*(1./.136),w=(q-.014)*(1./.079);
        T crest=clamp(1-u*u),rim=clamp(1-v*v),cut=clamp(1-w*w);
        T depth=.062+.523*stress;
        height=.404*q+.149*crest*crest+.121*rim*rim-depth*cut*cut;
        if constexpr(grad){
            dq=.404-(.596/.113)*crest*u-(.484/.136)*rim*v+(4./.079)*depth*cut*w;
            ds=-.523*cut*cut;
        }
    }else{
        // Young, angular rafts part along a non-planar shear zone.
        T r=clamp(.53+q*4.85);
        T slab=r*r*(3-2*r)-.51;
        T u=(q+.072-.147*stress)*(1./.081);
        T rift=clamp(1-u*u);
        T depth=.019+.237*stress;
        height=.466*q+.367*slab-depth*rift*rift;
        if constexpr(grad){
            T power=(4./.081)*depth*rift*u;
            dq=.466+(.367*29.1)*r*(1-r)+power;
            ds=-.237*rift*rift-.147*power;
        }
    }
    if constexpr(!grad)return {height,0.,0.,0.};
    ds=ds*(6*t*(1-t));
    T hard=dq*sharp+ds*3.127;
    T soft=dq*(1-sharp)+ds*(.197-3.127);
    return {height,hard*tx+soft*ux,hard*ty+soft*uy,hard*tz+soft*uz};
}
} // namespace shelves
