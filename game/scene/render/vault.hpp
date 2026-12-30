#pragma once
// Included once inside peri::geo after Stratum. All local offsets use
// metres in the geocentric tangent neighbourhood of Frame.
namespace vault {
inline bool enabled(){
    static const bool active=[](){
        auto s="1";
        return s&&s[0]=='1'&&s[1]==0;
    }();
    return active;
}
struct Split {
    F gap=0,coverage=0,open=0;
    V rise=V(0);
};
// Interior depth traces return one packed register. Derivatives
// and projected radiance occupy storage only in their consumers.
struct Height { F height=0; };
struct Differential: Height { V rise=V(0); };
struct Response: Differential {
    Split thermal[2];
    F glow=0,lip=0,bowl=0,chip=0,shadow=0;
};
struct Root {
    Vec phase;
    uint32_t hash;
    void set(int id,int k,double x,double y,double z){
        auto& b=basis[k];
        double w=wavelength[k];
        auto project=[&](int a){return (b[a]*x+b[a+1]*y+b[a+2]*z)/w;};
        double u=project(0),v=project(3),t=project(6);
        double i=std::floor(u),j=std::floor(v),l=std::floor(t);
        phase=Vec{float(u-i),float(v-j),float(t-l)};
        hash=uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(l))*pitchZ+
             uint32_t(int(planets[id][3])+k*231)*0x29184e6du+(id==3&&k<=12?0x382abaa3u:0x9b21bd43u);
    }
};
struct Rock {
    Root roots[5];
    bool live=false;
    float height=0;
    // The local contact is a carved height field. Fine occlusion,
    // support of a hot floor and bright ejecta use that same profile.
    template<int body,bool grad,bool color>
    __attribute__((noinline)) auto read(const Stratum* layers,V p,F width,V light=V(0),F elevation=1)const{
        std::conditional_t<color,Response,std::conditional_t<grad,Differential,Height>> out;
        for(int k=body==2?11:10;k<=14;k++){
            if(body==3&&k==11)continue;
            const auto& layer=layers[k];
            const Root& root=roots[k-10];
            F diameter=width*layer.scale;
            if(!any(diameter<(body==3&&k==10?.032f:.169f)))break;
            float metres=layer.wavelengthMeters;
            F u=dot(V(layer.axisU),p)+root.phase.x;
            F v=dot(V(layer.axisV),p)+root.phase.y;
            F w=dot(V(layer.axisW),p)+root.phase.z;
            F a=floorF(u),b=floorF(v),c=floorF(w);
            F x=u-a,y=v-b,z=w-c;
            I address=addi(addi(muli(toI(a),pitchX),muli(toI(b),pitchY)),addi(muli(toI(c),pitchZ),ivec(int32_t(root.hash))));
            V derivative(0);
            if constexpr(body==3){
                // The two dominant vertices of a cooling plate trade
                // rank at its edge. Carve this very same surface under
                // the liquid aperture used for radiance, including its
                // normal, to keep wall, floor and hot centre coincident.
                if(k<=12){
                    float band=k==10?.042f:.056f;
                    F alpha=smooth(.74f*band,.084f*band,diameter);
                    if(!any(alpha>0.f))continue;
                    I tx=addi(address,ivec(pitchX));
                    I ty=addi(address,ivec(pitchY));
                    I tz=addi(address,ivec(pitchZ));
                    F px=corner(tx),py=corner(ty),pz=corner(tz);
                    F xy=corner(addi(tx,ivec(pitchY)));
                    F xz=corner(addi(tx,ivec(pitchZ)));
                    F yz=corner(addi(ty,ivec(pitchZ)));
                    F m=corner(address),n=corner(addi(tz,ivec(pitchX+pitchY)));
                    F e=sel(x>y,sel(x>z,px,pz),sel(y>z,py,pz));
                    F f=sel(x>y,sel(y>z,xy,xz),sel(x>z,xy,yz));
                    F low=lo(lo(x,y),z),high=hi(hi(x,y),z);
                    F mid=x+y+z-high-low;
                    F a=1.f-high,b=high-mid,c=mid-low,d=low;
                    // Rock density bends a cooling face. This compact
                    // cubic stress is C1 across period boundaries and
                    // the barycentric carrier is shared on adjacent
                    // faces. The profile stays rooted during approach.
                    F carrier=a*m+b*e+c*f+d*n;
                    F q=2.f*frac(carrier*6.f+.5f)-1.f;
                    F magnitude=absF(q);
                    F coefficient=.728f+.124f*q*sq(1.f-magnitude);
                    F change=(12.f*.124f)*(1.f-magnitude)*(1.f-3.f*magnitude);
                    F w0=a*(1.f+coefficient*m),w1=b*(1.f+coefficient*e);
                    F w2=c*(1.f+coefficient*f),w3=d*(1.f+coefficient*n);
                    F s=hi(w0,w1),r=hi(w2,w3);
                    F best=hi(s,r),next=hi(lo(s,r),hi(lo(w0,w1),lo(w2,w3)));
                    F gap=best-next;
                    if constexpr(!color){
                        // The smooth lip ends at 1.901 times the band.
                        // Leave a margin for float rounding and reject
                        // only packets where every floor is sealed.
                        if(!any((gap<2.f*band)&(alpha>0.f)))continue;
                    }
                    auto sign=[&](F w){return sel(w<best,sel(w<next,0.f,-1.f),1.f);};
                    F d0=sign(w0)*(1.f+coefficient*m),d1=sign(w1)*(1.f+coefficient*e);
                    F d2=sign(w2)*(1.f+coefficient*f),d3=sign(w3)*(1.f+coefficient*n);
                    auto rank=[&](F h){return sel(h<high,sel(h>low,d2-d1,d3-d2),d1-d0);};
                    auto grade=[&](F h){return sel(h<high,sel(h>low,f-e,n-f),e-m);};
                    F slope=change*(sign(w0)*a*m+sign(w1)*b*e+sign(w2)*c*f+sign(w3)*d*n);
                    V carrierRise=V(grade(x),grade(y),grade(z));
                    V plane=V(rank(x),rank(y),rank(z))+carrierRise*slope;
                    F phi=gap*(1.f/band);
                    F hole=hi(0.f,1.f-sq(phi));
                    F rim=phi-1.09f;
                    F edge=hi(0.f,1.f-sq(rim)*(1.f/(.811f*.811f)));
                    F age=sat(.534f+.829f*carrier);
                    F fresh=.175f+.825f*sq(age)*(3.f-2.f*age);
                    float depth=k==10?.088f:.143f;
                    F scale=alpha*(band*depth);
                    F contour=.131f*sq(edge)-sq(hole);
                    out.height=out.height+scale*metres*fresh*contour;
                    if constexpr(grad){
                        F slope=scale*fresh*(4.f/band)*(phi*hole-.131f*rim*edge*(1.f/(.811f*.811f)));
                        F scour=scale*contour*((6.f*.829f*.825f)*age*(1.f-age));
                        derivative=plane*slope+carrierRise*scour;
                    }
                    if constexpr(color){
                        auto& band=out.thermal[k==10?0:1];
                        band.gap=gap;
                        band.coverage=alpha;
                        band.open=fresh;
                        band.rise=(V(layer.axisU)*plane.x+V(layer.axisV)*plane.y+V(layer.axisW)*plane.z)*metres;
                        out.glow=hi(out.glow,sq(hole)*alpha*fresh);
                        out.lip=hi(out.lip,sq(edge)*alpha*fresh);
                    }
                }
            }
            if(body==2||k>=13){
                // Compact, anisotropic impact excavation on Cinder and
                // a smaller vesicle cut by the solid skin on Vesper.
                // Ejecta occupy an annulus outside the cavity. Support
                // vanishes before the cell boundary in every direction.
                F f=corner(addi(address,ivec(0x19215e7b)));
                F g=corner(addi(address,ivec(0x233d21e9)));
                F h=corner(addi(address,ivec(0x01c513ab)));
                F amber=corner(addi(address,ivec(0x2d0bff13)));
                F size=(body==2?(k>=13?.227f:.149f):.146f)+.041f*amber;
                F age=corner(addi(address,ivec(0x67bdfe12)));
                F fresh=smooth(k>=13?-.78f:-.521f,.395f,age);
                if(body==2&&!any(fresh>0.f))continue;
                F a=x-.5f-.131f*f,b=y-.5f-.124f*g,c=z-.5f-.128f*h;
                F tilt=.147f*h;
                F bend=1.04f*g,fold=.694f*f;
                F X=a+tilt*b+bend*b*c,Y=b+fold*sq(c);
                F sy=1.f+.136f*f,sz=1.f+.175f*g;
                F d2=(sq(X)+sy*sq(Y)+sz*sq(c))/sq(size);
                if(any(d2<1.72f)){
                    F alpha=smooth(.169f,.032f,diameter)*(body==2?fresh:.217f+.783f*fresh);
                    if(body==2&&k>=13){
                        // Below the small-crater layers the same cells
                        // hold fractured chips. A quartic p-norm gives
                        // finite shoulders and a sharp feldspar face.
                        F X2=sq(X)/sq(size),Y2=sy*sq(Y)/sq(size),Z2=sz*sq(c)/sq(size);
                        F amount=hi(0.f,1.f-.458f*d2-.542f*(sq(X2)+sq(Y2)+sq(Z2)));
                        // Fines bury loose chips on the floor of a
                        // deep impact. Differentiate the compacted bed
                        // before adding the exposed mineral surface.
                        F silt=sat(1.f+out.height*(1.f/.041f));
                        F open=.298f+.702f*ease(silt);
                        F scale=alpha*(.281f+.079f*g)*size;
                        F grain=metres*scale*sq(amount);
                        out.height=out.height+open*grain;
                        if constexpr(grad){
                            out.rise=out.rise*(1.f+grain*(.702f*6.f/.041f)*silt*(1.f-silt));
                            F slope=(-4.f)*scale*open*amount/sq(size);
                            F dx=X*(.458f+1.084f*X2);
                            F dy=sy*Y*(.458f+1.084f*Y2);
                            F dz=sz*c*(.458f+1.084f*Z2);
                            derivative=V(dx,(tilt+bend*c)*dx+dy,dz+bend*b*dx+2.f*fold*c*dy)*slope;
                        }
                        if constexpr(color)
                            out.chip=hi(out.chip,amount*alpha*open*(.57f+.43f*b));
                    }else{
                        F bowl=hi(0.f,1.f-d2);
                        F q=d2-1.04f;
                        F rim=hi(0.f,1.f-sq(q)*(1.f/(.65f*.65f)));
                        float depth=body==2?(k==11?.258f:.381f):.432f;
                        float lip=body==2?.142f:.109f;
                        F scale=alpha*depth*size;
                        out.height=out.height+scale*metres*(lip*sq(rim)-sq(bowl));
                        if constexpr(grad){
                            F slope=scale*4.f*(bowl-lip*2.f*q*rim*(1.f/(.65f*.65f)))/sq(size);
                            derivative=derivative+V(X,(tilt+bend*c)*X+sy*Y,sz*c+bend*b*X+2.f*fold*c*sy*Y)*slope;
                        }
                        if constexpr(color){
                            out.bowl=hi(out.bowl,sq(bowl)*alpha);
                            out.lip=hi(out.lip,sq(rim)*alpha);
                            if constexpr(body==2){
                                // Trace the directional emitter to the far
                                // crest in the same sheared cavity. Ejecta
                                // can hide one wall while leaving the other
                                // wall and outward slope in direct light.
                                F i=metres*dot(light,V(layer.axisU));
                                F j=metres*dot(light,V(layer.axisV));
                                F k=metres*dot(light,V(layer.axisW));
                                F A=i+(tilt+bend*c)*j+bend*b*k;
                                F B=j+2.f*fold*c*k;
                                F speed=hi(.00001f,sq(A)+sy*sq(B)+sz*sq(k));
                                F along=X*A+sy*Y*B+sz*c*k;
                                F span=hi(0.f,(1.04f-d2)*sq(size));
                                F exit=(sqrtF(sq(along)+speed*span)-along)/speed;
                                F drop=scale*(lip*(1.f-sq(rim))+sq(bowl));
                                F depthToSun=drop-exit*elevation;
                                F edge=.045f*exit+.51f*diameter+.004f*size;
                                F occluded=smooth(-1.f,1.f,depthToSun/edge)*smooth(1.02f,.815f,d2);
                                out.shadow=hi(out.shadow,occluded*alpha);
                            }
                        }
                    }
                }
            }
            if constexpr(grad)
                out.rise=out.rise+(V(layer.axisU)*derivative.x+V(layer.axisV)*derivative.y+V(layer.axisW)*derivative.z)*metres;
        }
        return out;
    }
    inline double init(int id,double x,double y,double z,const Stratum* layers,double clearance){
        height=0;
        live=(id==2||id==3)&&enabled();
        if(!live)return 0;
        for(int k=id==2?11:10;k<=14;k++)roots[k-10].set(id,k,x,y,z);
        // A camera's datum can remain on the host bed when high
        // enough. Never subtract centimetres from kilometre-scale
        // offsets to cancel an already unresolved height.
        if(clearance>=2.)return 0.;
        F h=id==2?read<2,false,false>(layers,V(0),0).height:read<3,false,false>(layers,V(0),0).height;
        std::memcpy(&height,&h,sizeof(float));
        double t=std::clamp(2.-clearance,0.,1.);
        height*=float(t*t*(3.-2.*t));
        if(id==2)height*=float(1.-survey::Preserve::at(x,y,z).old);
        return double(height);
    }
    template<int body,bool shading>
    inline void apply(const Stratum* layers,V p,F footprint,F& layer,V& gradient,const survey::Band& saved)const{
        if(!live)return;
        if(!any(footprint<.313f)){
            layer=layer-height;
            return;
        }
        auto a=read<body,shading,false>(layers,p,footprint);
        if constexpr(body==2){
            // Preserve the historic survey through Ravel's apron.
            // Differentiate the product once in its shoulder.
            if constexpr(shading)a.rise=a.rise*(1.f-saved.old)-saved.gradient*a.height;
            a.height=a.height*(1.f-saved.old);
        }
        layer=layer+(a.height-height);
        if constexpr(shading)gradient=gradient+a.rise;
    }
};
} // namespace vault
