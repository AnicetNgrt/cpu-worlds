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
inline constexpr float tissue[8]={.583834f,.584724f,.570516f,.540588f,.590985f,.624587f,.563516f,.578707f};
struct Branch {float sky,pole,mean,linear,square;};
// Integrate the x and z components over uniform branch azimuth. Retain
// the two polar coefficients of SunStudy::evaluate and measured sky.
inline constexpr Branch types[8]={
    {0.574386f,0.630864f,0.7902f,-0.0796f,0.0073f},
    {0.482808f,0.623822f,0.7380f,0.0080f,-0.0300f},
    {0.510647f,0.749259f,0.7470f,-0.0780f,0.0120f},
    {0.502557f,0.731366f,0.7460f,0.0120f,-0.0330f},
    {0.580213f,0.623280f,0.7858f,-0.0274f,-0.0123f},
    {0.475746f,0.612447f,0.7325f,0.0220f,-0.0230f},
    {0.504251f,0.867288f,0.9922f,-0.1569f,-0.2117f},
    {0.499516f,0.369608f,0.6660f,-0.0210f,0.0190f}
};
inline Vec paint(int k,float hue,float dry,uint8_t family) {
    auto color=crownPopulation::adapt(crownPopulation::pigment(k,.1695f+.661f*hue),k,family);
    auto a=dark[k&3],b=bright[k&3];
    float q=tissue[k]+.337f*.661f*(hue-.5f);
    float full=packing[k]*(1.f/.63625f);
    return crownPopulation::senesce({(a.x+(b.x-a.x)*q)*(color.x*full),(a.y+(b.y-a.y)*q)*(color.y*full),
                                    (a.z+(b.z-a.z)*q)*(color.z*full)},dry);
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
inline const Coat pigment[crownPopulation::families+1]={Coat(0),Coat(1),Coat(2),Coat(3),Coat(4),Coat(5),Coat(6),Coat(7)};
}
