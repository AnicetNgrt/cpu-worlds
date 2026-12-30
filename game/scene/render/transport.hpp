#pragma once
#include "maps.hpp"
// Finite primary and companion in the same linear irradiance units as
// sunfield.hpp. Pixel integration and eclipses precede sensor development.
namespace peri {
struct LightTransport {
    struct Detector {
        Vec right,up;
        Vec forward{};
        double pitch=0.;
        int width=0,height=0;
        const ephemeris::Light* apparent=nullptr;
        const V* terrain=nullptr;
        const F* relief=nullptr;
        // Project the cone of sight lines that intersect the photosphere
        // into the actual detector plane. A plate away from the principal
        // axis sees an ellipse. Work in double precision near tangency.
        struct Point {double x,y;};
        static double det(Point p,Point q){return p.x*q.y-p.y*q.x;}
        static double dot2(Point p,Point q){return p.x*q.x+p.y*q.y;}
        struct Integral {double area=0.,light=0.;};
        static void edge(Integral& total,Point a,Point b){
            // Green's theorem on the part of this edge inside the unit
            // disc. Outside it, project the edge back to the circular arc.
            const Point step{b.x-a.x,b.y-a.y};
            const double arc=det(a,b),square=dot2(step,step);
            if(!(square>0.))return;
            const double mid=-dot2(a,step)/square;
            const double delta=std::sqrt(std::max(0.,square-arc*arc))/square;
            const double u=std::clamp(mid-delta,0.,1.),v=std::clamp(mid+delta,0.,1.);
            auto at=[&](double j){return Point{a.x+j*step.x,a.y+j*step.y};};
            double angle=0.;
            if(u>0.)angle+=std::atan2(u*arc,dot2(a,at(u)));
            if(v<1.)angle+=std::atan2((1.-v)*arc,dot2(at(v),b));
            total.area+=.5*(angle+arc*(v-u));
            total.light+=angle/3.;
            if(v>u){
                // Surface intensity mu = sqrt(1-r^2). Its radial flux
                // primitive is r*(mu+1/(1+mu))/3. Only this smooth
                // one-dimensional interior integral needs quadrature.
                auto flux=[&](double t){
                    Point p=at(u+(v-u)*t);
                    double mu=std::sqrt(std::max(0.,1.-dot2(p,p)));
                    return mu+1./(1.+mu);
                };
                total.light+=arc*(v-u)*(5.*(flux(.1127016653792583)+
                    flux(.8872983346207417))+8.*flux(.5))/54.;
            }
        }
        // The photosphere and the crest share the same detector.
        // Clip the projected square against the unobstructed half-plane
        // before integrating the limb law over its circular image.
        static double openSquare(Integral& total,const Point (&corner)[4],double dx,double dy,double z){
            const double level[4]{z-.5*(dx+dy),z+.5*(dx-dy),z+.5*(dx+dy),z-.5*(dx-dy)};
            Point open[6];
            int count=0;
            for(int j=0;j<4;++j){
                const int k=(j+1)&3;
                const double u=level[j],v=level[k];
                if(u<=0.)open[count++]=corner[j];
                if((u<0.&&v>0.)||(u>0.&&v<0.)){
                    const double f=u/(u-v);
                    open[count++]={corner[j].x+f*(corner[k].x-corner[j].x),
                                   corner[j].y+f*(corner[k].y-corner[j].y)};
                }
            }
            if(count<3)return 0.;
            double area=0.;
            for(int j=0;j<count;++j){
                const Point a=open[j],b=open[j+1<count?j+1:0];
                area+=det(a,b);
                edge(total,a,b);
            }
            return .5*area;
        }
        __attribute__((noinline)) void resolve(V d,V axis,float radius,F width,F distance,
                                               F& area,F& light,bool amber=false,int sx=-1,int sy=-1)const{
            using D=ephemeris::Vector;
            const auto v=[](Vec q){return D{q.x,q.y,q.z};};
            const D x=v(right),y=v(up),f=v(forward);
            const bool exact=apparent&&sx>=0&&sy>=0&&pitch>0.;
            const D star=exact?(amber?apparent->amber:apparent->key):
                D{axis.x.v[0],axis.y.v[0],axis.z.v[0]}.unit();
            const double cosine=exact?std::cos(amber?apparent->amberAngle:apparent->mainAngle):
                                        1.-.5*double(radius)*radius;
            const double c2=cosine*cosine;
            auto conic=[&](D a,D b){return c2*a.dot(b)-star.dot(a)*star.dot(b);};
            const double xx=conic(x,x),yy=conic(y,y),xy=conic(x,y);
            const double determinant=xx*yy-xy*xy;
            if(!(determinant>0.&&xx>0.))return;
            const double l=std::sqrt(xx),m=xy/l,n=std::sqrt(determinant/xx);
            for(unsigned i=0;i<sizeof(F)/sizeof(float);i++){
                const float step=width.v[i];
                if(std::abs(distance.v[i]-radius)>=step||radius<=.65f*step)continue;
                // The input ray can lose a measurable fraction of a
                // detector at high angular magnification. Form the centre
                // and corners from the actual camera plane in double.
                const D p=exact?f+x*((2.*(sx+i)+1-this->width)*pitch)+
                                  y*((height-2.*sy-1)*pitch):
                                D{d.x.v[i],d.y.v[i],d.z.v[i]};
                const double w=exact?2.*pitch:step;
                const double a=conic(x,p),b=conic(y,p);
                const double cx=(xy*b-yy*a)/determinant,cy=(xy*a-xx*b)/determinant;
                const double k=-conic(p,p)-cx*a-cy*b;
                if(!(k>0.))continue;
                const double scale=1./std::sqrt(k);
                auto corner=[&](double u,double v){
                    double x=u*w-cx,y=v*w-cy;
                    return Point{(l*x+m*y)*scale,n*y*scale};
                };
                const Point A=corner(-.5,-.5),B=corner(.5,-.5),
                            C=corner(.5,.5),D0=corner(-.5,.5);
                Integral total;
                double fraction;
                if(terrain&&(terrain->x.v[i]!=0.f||terrain->y.v[i]!=0.f)){
                    const Point quad[4]{A,B,C,D0};
                    const double open=openSquare(total,quad,terrain->x.v[i],terrain->y.v[i],terrain->z.v[i]);
                    if(!(open>0.))continue;
                    // The silhouette model fades continuously at the
                    // horizon limit and across mixed coastal materials.
                    // Mix both projected area and power on one aperture.
                    if(relief&&relief->v[i]<1.f){
                        Integral uniform;
                        edge(uniform,A,B);edge(uniform,B,C);
                        edge(uniform,C,D0);edge(uniform,D0,A);
                        const double w0=relief->v[i];
                        const double w1=(1.-w0)*open*k/(l*n*w*w);
                        total.area=w0*total.area+w1*uniform.area;
                        total.light=w0*total.light+w1*uniform.light;
                    }
                    fraction=std::clamp(total.area/open,0.,1.);
                }else{
                    edge(total,A,B);edge(total,B,C);edge(total,C,D0);edge(total,D0,A);
                    fraction=std::clamp(total.area*k/(l*n*w*w),0.,1.);
                }
                area.v[i]=float(fraction);
                if(fraction>1.e-9&&total.area>0.){
                    const double mean=std::clamp(total.light/total.area,0.,1.);
                    const float t=std::clamp(4.f*(1.f-std::abs(distance.v[i]-radius)/step),0.f,1.f);
                    const float actual=float((.45+.55*mean)/(1.-.55/3.));
                    light.v[i]+=t*(actual-light.v[i]);
                }
            }
        }
    };
    struct Disk {
        V axis;
        float radius,area,flux,visible;
#ifdef PERI_SOLAR_WING
        // Instrument scatter follows the admitted solar flux. Keep the
        // true radiance and unresolved surface term on their material rays.
        float wingFlux=0;
#endif
        // flux is unobscured, visible includes occultation by the binary.
        Disk(ephemeris::Vector d,double a,double energy,double seen):
            axis(lightVector(d)),radius(float(2*std::sin(.5*a))),
            area(float(.5*ephemeris::tau*std::sin(a)*std::sin(a))),
            flux(float(energy)),visible(float(seen)){
#ifdef PERI_SOLAR_WING
            wingFlux=visible;
#endif
        }
        struct Image {F direct,cover,wing;};
        inline Image sample(V d,F pixel,const Detector* sensor=nullptr,
                            bool amber=false,int sx=-1,int sy=-1)const{
            const V offset=d-axis;
            const F chord2=dot(offset,offset);
            const float reach=std::max(.5f,radius+.025f);
            if(!any(chord2<F(reach*reach)))return {0,0,0};
            // Optical scatter redistributes a fixed fraction of received
            // flux. Each circular wing a² / [pi (a²+r²)²] has unit area.
            auto scatter=[&](float a){
                const float s=a*a+.5f*radius*radius;
                return (.318309886f*s)/sq(s+chord2);
            };
            const F fade=smooth(.25f,.10f,chord2);
            #ifdef PERI_SOLAR_WING
            const float admitted=wingFlux;
#else
            const float admitted=visible;
#endif
            const F wing=(scatter(.003f)*.000118f+scatter(.012f)*.000280f+
                          scatter(.061f)*.000120f+scatter(.155f)*.000024f)*(admitted*fade);
            const F width=hi(1.e-7f,pixel);
            if(!any((chord2<sq(radius+width))|(F(radius)<1.8f*width)))return {0,0,wing};
            const F distance=sqrtF(chord2);
            const F t=smooth(.65f,1.8f,F(radius)/width);
            // Normalized projected photosphere, linear limb law u=.55.
            // The projected mean intensity of (1-u)+u*mu is 1-u/3.
            const F s2=chord2*(1-.25f*chord2)*(3.141592654f/area);
            F limb=(.45f+.55f*sqrtF(1-s2))*(1.f/(1-.55f/3));
            F coverage=ease(sat(.5f+(radius-distance)/width));
            if(sensor&&any((absF(distance-radius)<width)&(t>0.f)))
                sensor->resolve(d,axis,radius,width,distance,coverage,limb,amber,sx,sy);
            // An unresolved photosphere must retain its total flux as
            // angular area tends to zero. A 2-D beta=4 Moffat PSF with
            // radial variance matching the pixel and the stellar radius.
            const F inv=1/(sq(1.46f*width)+1.5f*radius*radius);
            const F point=.954929659f*inv*fade/pow4(1+chord2*inv);
            const F opaque=mix(sat(point*area),coverage,t);
            // An unresolved binary can itself eclipse. Only the resolved
            // surface term still needs geometric clipping by its companion.
            const F direct=coverage*limb*t*(.999458f*flux/area);
            const F unresolved=point*(1-t)*(.999458f*visible);
            return {direct,opaque,wing+unresolved};
        }
    };
    struct Binary {
        Disk main,amber;
        V mid;
        float reach2;
        bool first;
        explicit Binary(const ephemeris::Light& pair):
            main(pair.key,pair.mainAngle,pair.mainFlux,pair.mainFlux),
            amber(pair.amber,pair.amberAngle,pair.amberFlux,pair.amberFlux),
            mid((main.axis+amber.axis)*.5f),first(true){
            const double separation=(pair.key-pair.amber).length();
            const float reach=std::max(.5f,std::max(main.radius,amber.radius)+.025f)+float(.5*separation)+.000001f;
            reach2=reach*reach;
            if(separation>=pair.mainAngle+pair.amberAngle)return;
            // Do not dim the entire rear disc by its uncovered fraction.
            // Recover its unocculted surface brightness from distance,
            // then perform geometric source-over in front-to-back order.
            const double a=ephemeris::r1/std::sin(pair.mainAngle);
            const double b=ephemeris::r2/std::sin(pair.amberAngle);
            first=a<b;
            constexpr double K=2.13*ephemeris::au*ephemeris::au;
            if(first)amber.flux=float(K/(b*b));
            else main.flux=float(K/(a*a));
        }
        inline V linear(V d,F width,V backdrop,const Detector* sensor=nullptr,
                       int sx=-1,int sy=-1)const{
            const V delta=d-mid;
            if(!any(dot(delta,delta)<reach2))return backdrop;
            const auto a=main.sample(d,width,sensor,false,sx,sy);
            const auto b=amber.sample(d,width,sensor,true,sx,sy);
            const F white=first?a.direct:a.direct*(1-b.cover);
            const F copper=first?b.direct*(1-a.cover):b.direct;
            return backdrop*((1-a.cover)*(1-b.cover))+
                   V(1,.944f,.843f)*(white+a.wing)+
                   V(1.33f,.863f,.527f)*(.112f*(copper+b.wing));
        }
        inline V light(V d,F width,V backdrop,const Detector* sensor=nullptr,
                       int sx=-1,int sy=-1)const{
            const V energy=linear(d,width,backdrop,sensor,sx,sy);
            return V(sqrtF(energy.x),sqrtF(energy.y),sqrtF(energy.z));
        }
    };
    static inline V star(V d,F pixel,V backdrop=V(0)){
        return Binary(ephemeris::sun()).light(d,pixel,backdrop);
    }

    static inline V zenith(int id){
        switch(id){
            case 0:return V(.175f,.403f,.735f);
            case 1:return V(.465f,.246f,.180f);
            case 2:return V(.015f,.018f,.04f);
            case 3:return V(.204f,.107f,.19f);
            default:return V(.17f,.453f,.543f);
        }
    }
    static inline V horizon(int id){
        switch(id){
            case 0:return V(.847f,.898f,.953f);
            case 1:return V(1.047f,.718f,.45f);
            case 2:return V(.07f,.093f,.156f);
            case 3:return V(1.094f,.461f,.247f);
            default:return V(.822f,.91f,.93f);
        }
    }
    // Analytic rough-surface environment for the secondary sky ray.
    // The local horizon is curved. Increasing the specular cone width
    // spreads the forward-scattering lobe and preserves integrated energy.
    static inline V reflection(int id,V pos,V outgoing,F roughness){
        const V k=key();
        F h=sat(dot(pos,outgoing)),mu=sat(dot(outgoing,k));
        F elevation=dot(pos,k),day=smooth(-.132f,.075f,elevation);
        F sunset=smooth(.304f,.001f,elevation);
        F width=sq(roughness);
        F forward=.012f/(1.014f+width-mu)+.0023f/(1.002f+width-mu);
        F horizonWeight=.139f/(h+.139f);
        V rim=mix(horizon(id),V(1.08f,.566f,.31f),sunset*(.18f+.70f*mu));
        V base=mix(zenith(id)*(.94f+.147f*sq(mu)),rim,horizonWeight);
        const V sun=mix(V(1.03f,.942f,.813f),V(1.48f,.593f,.192f),sunset);
        return mix(V(.013f,.024f,.049f)+V(.023f,.047f,.087f)*horizonWeight,
                   base+sun*forward,day);
    }
};
}
