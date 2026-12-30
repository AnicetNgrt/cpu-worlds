// Dominant-face coordinates allow horizontally shifted sites to share
// physical samples. Address is shell normal, independent of observer's
// facing, image cuts, resolution, and aperture.
struct Palisade {
    using D=::ephemeris::Vector;
    static constexpr int lanes=sizeof(F)/4;
    static constexpr int width=8,num=width*width,levels=5;
    struct Grid {
        alignas(64) float transmission[num];
        float offsetX,offsetY,reciprocal;
    } tiles[levels];
    Vec normal{};
    float radius=0.f;
    int major=0;
    bool active=false;
    float center=1,focus=0;
    static F at(V p,int d){return d==0?p.x:d==1?p.y:p.z;}
    static D axis(int d){return d==0?D{1,0,0}:d==1?D{0,1,0}:D{0,0,1};}
    static inline F fetch(const float* src,I index){return Shell::fetch(src,index);}
    F sample(V local)const{
        if(!active)return 1.f;
        V offset=(local-V(normal))*radius;
        F x=at(offset,(major+1)%3),y=at(offset,(major+2)%3);
        F spare=1.f,visible=0.f;
        for(int level=0;level<levels;level++){
            const Grid& g=tiles[level];
            F u=x*g.reciprocal+g.offsetX,v=y*g.reciprocal+g.offsetY;
            const F w=spare*smooth(3.f,2.f,hi(absF(x),absF(y))*g.reciprocal);
            if(!any(w>0.f))continue;
            F i=lo(hi(0.f,u),float(width-1)-.0001f),j=lo(hi(0.f,v),float(width-1)-.0001f);
            I q=addi(toI(i),muli(toI(j),width));
            auto bilinear=[&](int row){
                const float* t=g.transmission+row*width;
                return mix(fetch(t,q),fetch(t+1,q),frac(i));
            };
            visible=visible+w*mix(bilinear(0),bilinear(1),frac(j));
            spare=hi(0.f,spare-w);
            if(!any(spare>0.f))break;
        }
        // An observer-level horizon integral corrects only a nearby
        // physical surface. In flight, use the anchored support for
        // receivers even when their point lies below the camera.
        F aperture=sat(visible+spare);
        if(focus<=0.f)return aperture;
        return mix(aperture,F(center),focus*smooth(46.f*46.f,7.f*7.f,x*x+y*y));
    }
    template<class Frame,class Dose>void prepare(const Frame&,const Dose&,float);
    static float soft(float a,float b,float x){
        float w=std::clamp((x-a)/(b-a),0.f,1.f);
        return w*w*(3.f-2.f*w);
    }
};
// Irradiance from a visible angular distribution. The first moment
// fixes the exact difference between opposite Lambertian plates. Its
// covariance supplies the finite transition wherever a ray bundle
// straddles the plate's tangent plane.
struct WorldLobe {
    Vec hue{},axis{},diagonal{},cross{};
    Palisade opening;
    F incidence(V normal)const{
        return sat(dot(normal,V(axis)));
    }
    void project(V n,F residual,F aperture,V& even,V& odd)const{
        if(!any(aperture>0.f))return;
        V E=V(hue)*aperture;
        V d=V(diagonal),c=V(cross);
        F signedCosine=dot(n,V(axis));
        F variance=n.x*(n.x*d.x+n.y*c.x)+n.y*(n.y*d.y+n.z*c.y)+n.z*(n.z*d.z+n.x*c.z);
        F width=sqrtF(hi(1.e-12f,residual+variance));
        F x=absF(signedCosine);
        F edge=hi(0.f,width-x);
        F cone=.5f*x+.25f*edge*(edge/width);
        even=even+E*cone;
        odd=odd+E*(.5f*signedCosine);
    }
};
