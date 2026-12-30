#pragma once
// The floor of a walled back yard (kit/civ/town/heart.hpp, yardBlock): one body, x across, z from the house to the shed. Only a look; the same on every machine: + - * / sqrt.
#include "tone-kit.hpp"
namespace building {
inline double near_(double d,double reach){const double t=d/reach;return 1/(1+t*t);}
// at: metres from the middle of the floor, along its own axes. h: half sizes. False: not such a floor.
template<class P> inline bool courtyard(P& colour,double& rough,int mat,unsigned house,P at,P h,double tag,double px,double shade){
    const Site& s=here();if(!s.on||(mat!=civ::Pave&&mat!=civ::Earth)||tag<15.5||tag>19.5||h.x<.5||h.z<.5)return false;
    const int ways=int(tag-15.5);const bool door=ways&1,gate=ways&2;const double x=at.x,z=at.z+h.z,D=2*h.z;const unsigned k=house|1u;
    // where people walk: door - shed, and on to the gate behind. The line wanders a little
    const double bend=.42*(cloud(z/2.1,3.5,k+41u)-.5),shed=gate?h.x*.5:-h.x*.38,aim=std::max(.6,D-2.6);const auto leg=[&](double x0,double z0,double x1,double z1){const double dx=x1-x0,dz=z1-z0,t=fit(((x-bend-x0)*dx+(z-z0)*dz)/(dx*dx+dz*dz)),a=x-bend-x0-dx*t,b=z-z0-dz*t;return std::sqrt(a*a+b*b);};
    const double start=door?0:-h.x+.9,turn=aim*.45;double way=std::min(leg(start,0,start*.4,turn),leg(start*.4,turn,shed,aim));if(gate)way=std::min(way,leg(start*.4,turn,.05,D));
    const double use=near_(way,.40)*near_(way,1.0),wet=s.air?fit(s.rain/1100):0,wall=std::min(h.x-(x<0?-x:x),D-z),old=fit(s.age+.35*(luck(house,83)-.5));
    const double rag=.30*(cloud(x/.5,z/.5,k+43u)-.5)*seen(.5,px),foot=near_(std::max(0.,wall+rag),.34),damp=wet*(.45+.55*fit(shade));
    C c;double joint=0;
    if(mat==civ::Pave){      // flags in rows of uneven width, each its own stone
        const Coat& made=kept(s,building::Pave,house,0,house);c=made.c;const double W=.70,H=.47,fb=z/H,wob=.30;double row=std::floor(fb);const auto line=[&](double j){return j+wob*(cell(int(j),5,k)-.5);};if(fb<line(row))row-=1;else if(fb>=line(row+1))row+=1;
        const double fa=x/W+cell(int(row),7,k);double col=std::floor(fa);const auto post=[&](double i){return i+.42*(cell(int(i),int(row),k+3u)-.5);};if(fa<post(col))col-=1;else if(fa>=post(col+1))col+=1;
        const double da=std::min(fa-post(col),post(col+1)-fa)*W,db=std::min(fb-line(row),line(row+1)-fb)*H,kp=seen(H,px),e=cell(int(col),int(row),k+9u)-.5,g=cell(int(row),int(col),k+11u)-.5;
        const double gap=.015+.012*(cloud(x/.3,z/.3,k+13u)-.5)*seen(.3,px),w=std::max(gap,.7*px);joint=fit(1-std::min(da,db)/w)*std::min(1.,gap/w);
        c=c*(1+.34*e*kp);c={c.x*(1+.10*g*kp),c.y,c.z*(1-.13*g*kp)};c=c*(1+.16*(cloud(x/.045,z/.045,k+15u)-.5)*seen(.045,px)+.20*(cloud(x/.8,z/.8,k+17u)-.5)*seen(.8,px));
        c=c*(.80+.42*use);c=mix(c,soilOf(s)*.8,fit(.62*(cloud(x/1.3,z/1.3,k+37u)-.18))*(1-use)*seen(1.3,px)*(.5+.5*old));      // trodden stones are clean and pale, the others grey with dirt
    }else{c=soilOf(s);c=c*(.72+.55*use+.44*(cloud(x/.9,z/.9,k+17u)-.5)*seen(.9,px)+.34*(cloud(x/.05,z/.05,k+15u)-.5)*seen(.05,px));const double st=cell(int(std::floor(x/.13)),int(std::floor(z/.13)),k+39u),sx=x/.13-std::floor(x/.13)-.5,sz=z/.13-std::floor(z/.13)-.5;c=mix(c,stone(s.rock).skin,.6*(st<.12?fit((.30-std::sqrt(sx*sx+sz*sz))*9):0)*seen(.06,px));      // small stones trodden in
        
        const double chips=fit((cloud(x/.055,z/.021,k+19u)-.70)*7)*near_(std::max(0.,D-2.2-z),1.1)*seen(.03,px);c=mix(c,timber(s.wood).fresh,.7*chips);}      // bark and chips before the fuel
    const C soil=soilOf(s)*.62,moss={.118,.128,.056};const double patch=cloud(x/.34,z/.34,k+21u)*.6+cloud(x/.09,z/.09,k+23u)*.4,grow=damp*(1-.95*use)*fit(.34+1.1*foot);
    c=mix(c,mix(soil,moss,fit(1.25*grow+.5*(patch-.5)*seen(.09,px))),joint*(.92-.35*use));
    const double pad=fit((patch*seen(.09,px)+.5*(1-seen(.09,px))-.72+.80*grow)*4.)*fit(1.7*grow);c=mix(c,moss,.80*pad);      // it creeps out of the joints over the stone
    c=c*(1-(.46*foot+.16*wet*near_(wall,.8))*(s.air?1:.4));                                                         // wet foot of the wall, dust in the corner
    if(mat==civ::Pave&&D>4.8){      // stain round the drain, drawn out from the side the water comes from
        const double q0=x+(2*h.x+.9)*.18,q1=z-D*.52,far=std::sqrt(q0*q0+q1*q1),run=(cloud(x/.16,z/.5,k+25u)-.5)*seen(.16,px);c=c*(1-.34*near_(std::max(0.,far-.20+.18*run),.30)*(s.air?1:.3));}
    if(s.air&&s.wood!=NoWood){      // leaves, blown together in one corner
        const double cx=luck(house,97)<.5?-h.x:h.x,ex=x-cx,ez=z-D*(luck(house,99)<.6?1.:.0),heap=near_(std::sqrt(ex*ex+ez*ez),1.1);const double u=x/.105,v=z/.105;const int i=int(std::floor(u)),j=int(std::floor(v));const double t=cell(i,j,k+27u),a=u-i-.5-.3*(cell(i,j,k+29u)-.5),b=v-j-.5-.3*(cell(j,i,k+31u)-.5),slant=cell(i,j,k+33u)*2-1,m=a+slant*b,n=(b-slant*a)*2.1;
        const double fine=seen(.075,px),leaf=t<.85*heap?fit((.34-std::sqrt(m*m+n*n)/std::sqrt(1+slant*slant))*7):0;const C brown=mix(C{.30,.155,.045},C{.16,.105,.055},cell(j,i,k+35u));c=mix(c,brown,.9*leaf*fine+.26*heap*heap*(1-fine));}
    colour=P{std::clamp(c.x,.02,.86),std::clamp(c.y,.02,.86),std::clamp(c.z,.02,.86)};rough=std::clamp(.93-.16*use,.5,1.);return true;}
}
