#pragma once
// Soil of the moon between the buildings: craters of every size, stones, wheel tracks, trodden dust. It only turns the surface direction and shifts the colour a little; sun and lamps draw the shapes.
// Every shape fades out before it gets finer than three pixels, and its mean direction is straight up: no grain, no jump. PERI_MOON_SOIL=0: smooth plates as before.
#include <algorithm>
#include <cmath>
#include <cstdlib>
namespace moonsoil {
inline bool on(){static const bool k=[]{const char* q=std::getenv("PERI_MOON_SOIL");return !q||*q!='0';}();return k;}
struct Soil {double sx=0,sz=0,tone=1;};      // slope to the east and to the north, factor on the colour
inline double soft(double a,double b,double v){v=std::clamp((v-a)/(b-a),0.,1.);return v*v*(3-2*v);}
inline unsigned mix(int a,int b,unsigned c){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>13;h*=0x297a2d39u;return h^(h>>16);}
inline double part(unsigned& h){h=h*1664525u+1013904223u;return (h>>8)/16777216.;}
// smooth noise with its slope: value 0..1, gx and gz per unit of x and z
inline double wave(double x,double z,unsigned key,double& gx,double& gz){const double fx=std::floor(x),fz=std::floor(z),u=x-fx,v=z-fz;const int i=int(fx),j=int(fz);const auto q=[&](int a,int b){return mix(i+a,j+b,key)/4294967296.;};
    const double a=q(0,0),b=q(1,0),c=q(0,1),d=q(1,1),s=u*u*(3-2*u),t=v*v*(3-2*v),ds=6*u*(1-u),dt=6*v*(1-v),k=a-b-c+d;gx=ds*(b-a+k*t);gz=dt*(c-a+k*s);return a+(b-a)*s+(c-a)*t+k*s*t;}
// x,z: metres in the city's own frame; w: width of the pixel on the ground, metres; used: 0 open land .. 1 yard where people work and drive; calm: 0 as it fell .. 1 levelled beside a road or a wall. It fades every shape as a whole, so no crater is cut in two
inline Soil at(double x,double z,double w,double used,double calm=0){
    Soil r;
    // levelled ground: what the blade and the wheels left, long shallow ridges in two directions, and the scrape of single passes
    if(calm>.02)for(int k=0;k<3;++k){static const double wide[3]={9.5,3.2,.85},along[3]={120,46,19},high[3]={.34,.15,.045},cs[3]={.82,.75,-.41},sn[3]={.57,.66,.91};const double f=soft(3,9,wide[k]/w)*calm;if(!(f>0))continue;const double a=x*cs[k]+z*sn[k],b=-x*sn[k]+z*cs[k];double ga,gb;const double v=wave(a/along[k]+5.3*k,b/wide[k]-2.7*k,1211u+unsigned(k),ga,gb);ga*=f*high[k]/along[k];gb*=f*high[k]/wide[k];r.sx+=ga*cs[k]-gb*sn[k];r.sz+=ga*sn[k]+gb*cs[k];r.tone*=1+f*.10*(v-.5);}
    // banks and hollows
    for(int k=0;k<4;++k){static const double size[4]={74,23,6.5,1.6},high[4]={5.6,1.9,.48,.10};const double f=soft(3,9,size[k]/w)*(1-.55*used)*(1-.6*calm);if(!(f>0))continue;double gx,gz;wave(x/size[k]+17.3*k,z/size[k]-9.1*k,81u+unsigned(k),gx,gz);const double m=f*high[k]/size[k];r.sx+=gx*m;r.sz+=gz*m;}
    // dust of different age lies in patches: 260, 70 and 19 m
    for(int k=0;k<3;++k){static const double size[3]={260,70,19},much[3]={.13,.13,.12};const double f=soft(2,6,size[k]/w);if(!(f>0))continue;double gx,gz;r.tone*=1+f*much[k]*(wave(x/size[k]-3.3*k,z/size[k]+8.7*k,171u+unsigned(k),gx,gz)-.5)*2*(1-.4*used);}
    // craters: one cell holds one at most. Each layer lies turned against the others, so no rows show
    double cx,cz;const double thick=soft(.25,.75,wave(x/330+1.7,z/330-4.1,391u,cx,cz));      // they lie in swarms, with quiet ground between
    for(int k=0;k<7;++k){static const double cell[7]={2.3,7.1,21,66,205,640,1700},cs[7]={.921,.588,.995,.342,.766,.174,.60},sn[7]={.390,.809,-.105,.940,-.643,.985,.80},often[7]={.90,.92,.92,.92,.86,.80,.7};
        const double L=cell[k];if(!(L*.29>1.*w))continue;const double X=(x*cs[k]+z*sn[k])/L,Z=(-x*sn[k]+z*cs[k])/L;const int i=int(std::floor(X)),j=int(std::floor(Z));unsigned h=mix(i,j,601u+unsigned(k));if(part(h)>often[k]*(L<100?.25+.95*thick:1)*(1-.85*used*(L<100)))continue;
        const double q=part(h),R=.045+.09*q*q+.20*std::pow(q,8),m=1.75*R,a=m+(1-2*m)*part(h),b=m+(1-2*m)*part(h),fresh=part(h),f=soft(1.8,5,2*R*L/w)*(1-calm*(L<400?1.:.55));if(!(f>0))continue;const double dx=X-i-a,dz=Z-j-b,t=std::sqrt(dx*dx+dz*dz)/R;if(t>=1.75)continue;
        const double deep=(.20+.62*fresh*fresh)*(L>1000?.35:L>150?.6:1.),slope=deep*(1.7*t*(1-soft(.78,1.06,t))-.75*soft(.98,1.16,t)*(1-soft(1.16,1.75,t))),n=f*slope/std::max(1e-6,t*R);const double gx=dx*n,gz=dz*n;r.sx+=gx*cs[k]-gz*sn[k];r.sz+=gx*sn[k]+gz*cs[k];
        r.tone*=1+f*(.15+.85*fresh)*(.30*soft(.85,1.1,t)*(1-soft(1.1,1.75,t))-.20*(1-soft(.2,.8,t)));}
    // stones, half buried
    for(int k=0;k<3;++k){const double L=k==2?17.:k?1.15:4.7;if(!(L*.16>1.5*w))continue;const double X=x/L+3.7,Z=z/L-1.9;const int i=int(std::floor(X)),j=int(std::floor(Z));unsigned h=mix(i,j,911u+unsigned(k));if(part(h)>.34*(1-.8*used))continue;
        const double q=part(h),R=.05+.12*q*q,a=2*R+(1-4*R)*part(h),b=2*R+(1-4*R)*part(h),turn=6.2832*part(h),wide=.6+.4*part(h),f=soft(3,8,2*R*L/w)*(1-.85*calm);const double dx=X-i-a,dz=Z-j-b,c=std::cos(turn),s=std::sin(turn),u=(dx*c+dz*s)/R,v=(-dx*s+dz*c)/(R*wide),t=std::sqrt(u*u+v*v);if(t>=1.6)continue;
        if(t<1){const double e=-1.15*t*t/std::max(.05,t)*f;const double gu=u*e,gv=v*e/wide;r.sx+=gu*c-gv*s;r.sz+=gu*s+gv*c;r.tone*=1+f*(.22*q-.06);}else r.tone*=1-.30*f*(1-soft(1.,1.6,t));}      // dirt and shade at its foot
    return r;}
}
