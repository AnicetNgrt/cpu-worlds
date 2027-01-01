#pragma once
// How much of the light on a leaf the rest of its own crown can take away: of the open sky and of a star. The inside of a
// crown and its far side are dark, as in a real tree, where a leaf behind others gets a fifth of the light at most.
inline constexpr float crownSky=.55f,crownStar=.80f;

// The directional crown bank and its regional integral use the same
// visible cuticle, angular openness and pole as the actual branch draw.
namespace bladeSense {
// Square-root reflectance of a mature and a flushing leaf by habit.
inline constexpr Vec dark[]={{.024f,.087f,.063f},{.052f,.111f,.067f},{.032f,.121f,.082f},{.223f,.103f,.042f}};
inline constexpr Vec bright[]={{.164f,.415f,.266f},{.351f,.574f,.183f},{.243f,.524f,.323f},{.628f,.351f,.105f}};
inline constexpr float packing[8]={.64f,.62f,.64f,.58f,.61f,.63f,.66f,.71f};
struct Branch {float sky,pole,mean,linear,square;};
struct Tissue {
    Vec rms{},contrast{};
};
struct Appearance {
    // At a fixed age every leaf amplitude is affine in inherited
    // absorption. Holding absorption fixed, it is affine in age.
    // In each axis three values therefore determine all reflected
    // power, including that of a two-tone folded blade.
    struct Moments {Vec first{},second{};};
    Moments tissue[3][3]{};
    Branch branch{};
    static float interpolate(float x,float low,float mid,float high){
        return low+x*((4.f*mid-3.f*low-high)+x*(2.f*(low+high-2.f*mid)));
    }
    Tissue at(float tint,Vec dye)const{
        auto channel=[&](float Vec::*axis,float pigment,float& rms,float& contrast){
            auto coeff=[&](Vec Moments::*part){
                auto row=[&](int i){
                    const auto* t=tissue[i];
                    return interpolate(pigment,(t[0].*part).*axis,(t[1].*part).*axis,(t[2].*part).*axis);
                };
                return interpolate(tint,row(0),row(1),row(2));
            };
            const float m=coeff(&Moments::first),power=coeff(&Moments::second);
            rms=std::sqrt(std::max(0.f,power));
            contrast=std::sqrt(std::max(0.f,12.f*(power-m*m)));
        };
        Tissue q;
        channel(&Vec::x,dye.x,q.rms.x,q.contrast.x);
        channel(&Vec::y,dye.y,q.rms.y,q.contrast.y);
        channel(&Vec::z,dye.z,q.rms.z,q.contrast.z);
        return q;
    }
};
IN_TREES const Appearance& observe(int form);
struct Branches {
    const Branch& operator[](int k)const{return observe(k).branch;}
};
inline constexpr Branches types{};
inline Tissue terminal(int k,float hue,uint8_t family) {
    const float tint=.1695f+.661f*hue;
    const Vec dye=crownPopulation::adapt(crownPopulation::pigment(k,tint),k,family);
    return observe(k).at(tint,dye);
}
inline Vec paint(int k,float hue,float dry,uint8_t family) {
    return crownPopulation::senesce(terminal(k,hue,family).rms,dry);
}
struct Optics {
    F open=.63f,pole=.65f,mean=.84f,linear=-.04f,square=-.02f;
    F direct(F sun)const{return lo(1.f/(1.f-crownSky),hi(1.f-crownStar,mean+sun*(linear+sun*square)));}
};
struct Spectrum {
    Vec base{},linear{},square{};
    void init(int form,int family) {
        constexpr int count=32;
        for(int i=0;i<count;i++){
            float hue=(i+.5f)/count;
            auto a=paint(form,hue,0.f,family|128),b=paint(form,hue,1.f,family|128);
            auto add=[&](float x,float y,float& c,float& d,float& e){
                c+=x*x/count;d+=2.f*x*(y-x)/count;e+=(y-x)*(y-x)/count;
            };
            add(a.x,b.x,base.x,linear.x,square.x);
            add(a.y,b.y,base.y,linear.y,square.y);
            add(a.z,b.z,base.z,linear.z,square.z);
        }
    }
    V at(F drought)const{return V(base)+drought*(V(linear)+V(square)*drought);}
};
struct Coat {
    Spectrum color[8];
    explicit Coat(int family){for(int k=0;k<8;k++)color[k].init(k,family);}
};
// No crown inventory is built before the world is installed.
struct Spectra {
    const Coat& operator[](int family)const{
        static const std::array<Coat,crownPopulation::families+1> value=[](){
            return build(std::make_index_sequence<crownPopulation::families+1>{});
        }();
        return value[family];
    }
    template<std::size_t... I> static std::array<Coat,sizeof...(I)> build(std::index_sequence<I...>){
        return {Coat(int(I))...};
    }
};
inline constexpr Spectra pigment{};

}
