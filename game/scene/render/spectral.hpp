#pragma once
#include "volcanism.hpp"
// Solar and volcanic illumination in a spherical atmosphere. Distances
// are in scene units. Gas and dust opacities are vertical optical depths
// at the reference geoid. Runtime integration follows each camera ray.
// The only shared table is a hemispherical integral over secondary paths.
namespace peri::spectral {
inline V root(V a){return V(sqrtF(a.x),sqrtF(a.y),sqrtF(a.z));}
inline V inverse(V a){return V(1.f/a.x,1.f/a.y,1.f/a.z);}
inline F decay(F tau){
    // [2/2] Pade at one eighth of the path, followed by three squarings.
    F t=lo(17.f,hi(0.f,tau))*.125f;
    F p=1.f+sq(t)*(1.f/12.f);
    return sq(sq(sq((p-.5f*t)/(p+.5f*t))));
}
inline V decay(V t){return V(decay(t.x),decay(t.y),decay(t.z));}
inline F hg(F mu,float g){
    F q=hi(.00001f,1+g*g-2*g*mu);
    return (1-g*g)/(q*sqrtF(q));
}
inline F peak(F x){
    // Approximate integral from 0 to infinity of exp(-x u - u*u/2).
    // Only the nonnegative half is used. Leading terms give 1/x.
    return (7.15214202f+x*(4.23840056f+x))/
        (5.7062811f+x*(7.94166012f+x*(4.24900818f+x)));
}
inline float peakScalar(float x){
    return (7.15214202f+x*(4.23840056f+x))/
        (5.7062811f+x*(7.94166012f+x*(4.24900818f+x)));
}
struct Mixture {
    V gas,dust,gasScatter,hazeScatter,dustScatter;
    F heat;
};
template<int id> struct Dome {
    static constexpr bool ice=id==4;
    static constexpr float R=world[id].radius;
    static constexpr float datum=ice?.00741f:.00772f;
    static constexpr float surface=R+datum;
    static constexpr float roof=R+.143f;
    static constexpr float gasH=ice?.00928f:.01123f;
    static constexpr float dustH=ice?.00463f:.00418f;
    static constexpr float extinction[]={.149f,.259f,.484f};
    static constexpr float dustOmega[]={.909f,.624f,.532f};
    static constexpr float rayleigh[]={.069f,.136f,.299f};
    static constexpr float absorption[]={.013f,.058f,.151f};
    static constexpr float hazeOmega[]={.948f,.882f,.718f};
    static constexpr float solarPower[]={.296f,.147f,.221f};
    static constexpr float terrain[]={.155f,.091f,.059f};
    template<class P> static V vec(P q){return V(q[0],q[1],q[2]);}
    static Mixture mixture(const volcanism::Sheet& cell){
        F soot=680.f*cell.ash;
        F veil=.047f+3174.f*cell.haze;
        V a=vec(rayleigh),b=vec(extinction);
        V h=V(.876f,1,1.116f)*veil,s=V(.947f,1,1.073f)*soot;
        F heat=(.061f+.713f*cell.discharge())*smooth(1250.f,1502.f,cell.liquid);
        return {a+vec(absorption)+h,b+s,a,h*vec(hazeOmega),(b+s)*vec(dustOmega),heat};
    }
    static F slant(F height,F cosine,float scale){
        // Chapman integral on a locally parabolic chord. The hidden
        // hemisphere follows by reflecting the ray at its tangent.
        F radius=surface+height;
        F z=hi(.00001f,1.f-sq(cosine));
        F k=sqrtF(radius/(scale*z));
        F a=k*peak(absF(cosine)*k)*decay(height/scale);
        if(any(cosine<0)){
            F drop=radius*sq(cosine)/(1+sqrtF(z));
            F b=2.50662827f*sqrtF((radius-drop)/scale)*decay((height-drop)/scale)-a;
            a=sel(cosine<0,b,a);
        }
        return hi(0,a);
    }
    static V sunlight(const Mixture& m,F altitude,F mu){
        F edge=mu+sqrtF(hi(0,altitude)*(2*surface+altitude))/(surface+altitude);
        F visible=smooth(-.00564f,.00564f,edge);
        // The entire apparent disc is below the local horizon.
        if(!any(visible>0.f))return V(0);
        F path=slant(altitude,mu,gasH);
        F other=slant(altitude,mu,dustH);
        return decay(m.gas*path+m.dust*other)*visible;
    }
    // Incoming diffuse energy for higher scattering orders. Integrate
    // single scattering and a unit isotropic source over both hemispheres.
    // The local escape fraction closes the later-order geometric series.
    struct Hemisphere {
        static constexpr int width=57,height=39;
        uint32_t table[width*height]{};
        float firstLit=float(width);
        // Preserve the quantized irradiance samples and horizontal
        // subtraction exactly. Differing rows still use the general gather.
        struct Edge {Vec low,delta;};
        Edge edge[width*height]{};
        static float altitude(int j){
            float a=float(j)/(height-1);
            return (roof-surface)*a*a;
        }
        static float cosine(int i){
            float u=float(i)/float(width-1);
            return u<.25f?-.19f*sq0(1-4*u):sq0((u-.25f)*(4.f/3));
        }
        static float sq0(float t){return t*t;}
        static float phase(float mu,float g){
            float p=1+g*g-2*g*mu;
            return (1-g*g)/(p*std::sqrt(p));
        }
        static float path(float h,float mu,float scale){
            float z=std::max(.00001f,1.f-mu*mu),r=surface+h;
            float k=std::sqrt(r/(z*scale)),x=std::abs(mu)*k;
            float v=peakScalar(x)*k*std::exp(-h/scale);
            float drop=r*mu*mu/(1.f+std::sqrt(z));
            return mu<0?std::max(0.f,2.50662827f*std::sqrt((r-drop)/scale)*std::exp(std::min(0.f,(drop-h)/scale))-v):v;
        }
        uint32_t row(int i,int j)const{
            float h=altitude(j),s=cosine(i);
            float r=surface+h,c=std::sqrt(std::max(0.f,1.f-s*s));
            float horizon=-std::sqrt(h*(r+surface))/r;
            constexpr int N=6,K=7,M=10;
            double single[3]{},feedback[3]{};
            float aloft=ice?.034f:.071f;
            float G[3],A[3],B[3],C[3];
            for(int k=0;k<3;++k){
                G[k]=rayleigh[k]+absorption[k]+aloft;
                A[k]=extinction[k]+(ice?.031f:.092f);
                B[k]=aloft*hazeOmega[k];
                C[k]=A[k]*dustOmega[k];
            }
            // Sample ground and open sky separately, with identical
            // azimuthal quadrature in both. The first-escape distance
            // is solved against the appropriate sphere.
            for(int l=0;l<2*N;++l){
                bool ground=l<N;
                float lo=ground?-1.f:horizon,hi=ground?horizon:1.f;
                float u=lo+(hi-lo)*((l%N)+.5f)/N;
                float sh=r*u;
                float dist=ground?-sh-std::sqrt(std::max(0.f,sh*sh-h*(surface+r))):
                    -sh+std::sqrt(sh*sh+(roof-r)*(roof+r));
                double weight=double(hi-lo)/double(2*N*K);
                for(int az=0;az<K;++az){
                    float mu=u*s+std::sqrt(1.f-u*u)*c*std::cos((az+.5f)*(3.14159265359f/K));
                    float pr=.75f*(1+mu*mu);
                    float pd=.857f*phase(mu,.637f)+.143f*phase(mu,-.182f);
                    float ph=phase(mu,.541f);
                    float t[3]{1,1,1};
                    for(int m=0;m<M;++m){
                        float x=(m+.5f)/M;
                        float pos=dist*(ground?(2-x)*x:x*x);
                        float ds=2.f*dist*(ground?1-x:x)/M;
                        float dr=pos*(2*sh+pos);
                        float radius=std::sqrt(r*r+dr);
                        float z=std::max(0.f,h+dr/(r+radius));
                        float a=(r*s+mu*pos)/radius;
                        bool lit=a>=0||a*a*radius*radius<z*(surface+radius);
                        float g=ds/gasH*std::exp(-z/gasH);
                        float b=ds/dustH*std::exp(-z/dustH);
                        float am=lit?path(z,a,gasH):0.f;
                        float ab=lit?path(z,a,dustH):0.f;
                        for(int k=0;k<3;k++){
                            float tau=g*G[k]+b*A[k];
                            if(tau<1.e-8f)continue;
                            float pass=std::exp(-tau);
                            double w=weight*t[k]*(1.f-pass)/tau;
                            if(lit){
                                float source=g*(rayleigh[k]*pr+B[k]*ph)+b*C[k]*pd;
                                single[k]+=w*source*std::exp(-am*G[k]-ab*A[k]);
                            }
                            feedback[k]+=w*(g*(rayleigh[k]+B[k])+b*C[k]);
                            t[k]*=pass;
                        }
                    }
                    if(ground){
                        float a=std::max(0.f,(r*s+mu*dist)/surface);
                        float am=path(0,a,gasH),ab=path(0,a,dustH);
                        for(int k=0;k<3;k++){
                            single[k]+=weight*t[k]*4.f*terrain[k]*a*std::exp(-am*G[k]-ab*A[k]);
                            feedback[k]+=weight*t[k]*terrain[k];
                        }
                    }
                }
            }
            uint32_t packed=0;
            for(int k=0;k<3;k++){
                double q=single[k]/std::max(.08,1.-feedback[k]);
                unsigned c=unsigned(1023.*std::sqrt(std::min(1.,q))+.5);
                packed|=c<<(k*10);
            }
            return packed;
        }
        Hemisphere(){
            for(int j=0;j<height;j++)for(int i=0;i<width;i++)
                table[j*width+i]=row(i,j);
            for(int j=0;j<height;j++)for(int i=0;i<width;i++)
                if(table[j*width+i])firstLit=std::min(firstLit,float(i));
            auto value=[&](int i,int shift){
                float x=float((table[i]>>shift)&1023u)*(1.f/1023.f);
                return x*x;
            };
            for(int j=0;j<height;j++)for(int i=0;i<width-1;i++){
                int k=j*width+i;
                auto& p=edge[k];
                p.low={value(k,0),value(k,10),value(k,20)};
                p.delta={value(k+1,0)-p.low.x,value(k+1,10)-p.low.y,value(k+1,20)-p.low.z};
            }
        }
        V light(F h,F mu)const{
            F x=(width-1)*(.25f+sel(mu<0,-.25f*sqrtF(sat(-mu*(1/.19f))),.75f*sqrtF(sat(mu))));
            // Left of the first non-black column, both neighbours are dark.
            if(!any(x>firstLit-1.f))return V(0);
            F y=(height-1)*sqrtF(sat(h*(1/(roof-surface))));
            F i=lo(width-2,floorF(x)),j=lo(height-2,floorF(y));
            I index=addi(toI(i),muli(toI(j),width));
            const int first=int(i.v[0])+width*int(j.v[0]);
            if(all(absF(toF(index)-F(first))<.5f)){
                auto row=[&](int k){
                    const auto& p=edge[first+k];
                    return V(p.low)+V(p.delta)*(x-i);
                };
                return mix(row(0),row(width),y-j);
            }
            auto tap=[&](int k){
                I w=met::word(table+k,index);
                V a=V(toF(w&ivec(1023)),toF(shr(w,10)&ivec(1023)),toF(shr(w,20)))*(1.f/1023.f);
                return a*a;
            };
            auto line=[&](int k){return mix(tap(k),tap(k+1),x-i);};
            return mix(line(0),line(width),y-j);
        }
    };
    static const Hemisphere& ambient(){
        static const Hemisphere map;
        return map;
    }
    static V effective(V pos,V dir,F peak,F start,F end){
        // A grazing ray can touch a dozen distinct volcanic provinces.
        // Its closest solar tangent can also be millions of metres past
        // the first scatter, producing compressed horizontal bands.
        // Find the extinction-weighted geographical centroid first.
        F weight=0,range=0,tr=1;
        V o=pos+dir*peak;
        F r2=dot(o,o),cosine=dot(o,dir);
        auto half=[&](F extent,bool inbound){
            if(!any(extent>0.f))return;
            constexpr float node[]={.0181607088f,.09985774312f,.254870793f,.5003485623f,.8478934084f};
            constexpr float mass[]={.0471641395f,.1178046685f,.1938032981f,.305814551f,.3354133429f};
            F left=inbound?-extent:F(0);
            for(int j=0;j<5;++j){
                int k=inbound?4-j:j;
                F ds=mass[k]*extent;
                F u=(inbound?-extent:extent)*node[k];
                F h=hi(0,sqrtF(r2+u*(2*cosine+u))-surface);
                F optical=ds*(decay(h/gasH)*(.249f/gasH)+decay(h/dustH)*(.347f/dustH));
                // Intercept of a homogeneous interval, including those
                // which are optically thick at the lower end.
                F z=sq(optical);
                F t=optical/(12+z/(5+z/(28+z/(9+z/44))));
                F center=left+ds*(.5f-lo(.499f,t));
                F loss=tr*(1-decay(optical));
                weight=weight+loss;
                range=range+loss*center;
                tr=tr-loss;
                left=left+ds;
            }
        };
        half(peak-start,true);
        half(hi(0,end-peak),false);
        return o+dir*(range/hi(.00001f,weight));
    }
};
using Vesper=Dome<3>;
}
