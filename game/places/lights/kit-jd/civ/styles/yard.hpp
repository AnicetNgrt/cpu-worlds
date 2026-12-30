#pragma once
// A YARD: how several households form a place. The plan follows from what they shelter from.
//   cold and wind: two rows, ridges along the wind so only gables meet it, a high wall on the wind's side, covered passages from door to door, one shared bathhouse
//   heat and sun:  rooms close round a small court, blind to the outside; deep loggias, a pergola over the middle, the evening is spent on the roofs
// Input: the causes (one Life without a plot), the ground, the middle. Same input, same yard.
#include "climate.hpp"
namespace civ::styles {
struct Yard {
    Site& s;Life c;double cx,cz;Dice d;
    Yard(Site& s_,const Life& causes,double x,double z):s(s_),c(causes),cx(x),cz(z),d(uint64_t(causes.seed)*7919+31){}
    double land(double x,double z)const{return s.r.g.at(cx+x,cz+z);}
    void put(Hearth& h,const char* what,double x,double y,double z,double spin,double hx,double hz,double tall,bool cut){s.stand(h.b,what,{cx+x,y,cz+z},spin,hx,hz,tall,cut);}
    struct Home {double x,z,spin,L,D;int storeys;double age,people,boats;};
    double home(const Home& q,int i){                               // returns its floor
        Life l=c;l.L=q.L;l.D=q.D;l.storeys=q.storeys;l.age=q.age;l.people=q.people;l.boats=q.boats;l.seed=c.seed*16+unsigned(i);l.kind=0;double g[4],top=-1e9;int k=0;for(int b:{-1,1})for(int a:{-1,1}){const P p=Site::turn({a*q.L/2,0,b*q.D/2},q.spin);g[k]=land(q.x+p.x,q.z+p.z);top=std::max(top,g[k++]);}
        const double floor=top+.26;for(k=0;k<4;++k)l.ground[k]=g[k]-floor;l.windFrom=sure::cos(q.spin)>0?c.windFrom:-c.windFrom;Hearth h(s.kit,l.seed);h.home(l);h.footing(l);put(h,"home",q.x,floor,q.z,q.spin,q.L/2+.1,q.D/2+.1,6,true);return floor;
    }
    // A dry wall between two points, following the ground, with a coping of upright stones
    void dry(double x0,double z0,double x1,double z1,double high){
        Hearth h(s.kit,c.seed*31+unsigned(x0*7+z0*3+900));const double l=sure::hypot(x1-x0,z1-z0),y0=land((x0+x1)/2,(z0+z1)/2),a=std::atan2(-(z1-z0),x1-x0);const int n=std::max(1,int(l/1.3));for(int i=0;i<n;++i){const double t=-l/2+l*(i+.5)/n,g=land((x0+x1)/2+(x1-x0)/l*t,(z0+z1)/2+(z1-z0)/l*t)-y0,w=l/n;double y=g-.35;const double top=g+high+d.of(-.08,.08);while(y<top){const double k=d.of(.13,.27),in=.34-.10*std::clamp((y-g)/high,0.,1.);double x=t-w/2;while(x<t+w/2-.02){double e=std::min(t+w/2-x,d.of(.2,.75));if(t+w/2-x-e<.14)e=t+w/2-x;for(int f:{-1,1})h.b.put(Box,{x+e/2,y+k/2,f*(in-.17+d.of(-.03,.03))},{e/2-.007,k/2-.004,.17},Quarry,d.of(-.08,.08));x+=e;}y+=k;}
            for(double x=t-w/2;x<t+w/2;){const double e=d.of(.10,.2);h.b.put(Box,{x+e/2,y+.12,0},{e/2-.004,d.of(.12,.19),.24},Quarry,d.of(-.12,.12));x+=e;}}
        put(h,"wall",(x0+x1)/2,y0,(z0+z1)/2,a,l/2,.4,high,false);
    }
    // Where people walk the snow is cleared or trodden down to the ground, a hand deep; field stones lie in it, set one by one, half grown over at the edges.
    void path(std::vector<P> p,double wide){
        Hearth h(s.kit,c.seed*37+unsigned(p[0].x*5+400));const P m=p[0];const double y0=land(m.x,m.z);for(size_t i=1;i<p.size();++i){const P e=p[i]-p[i-1];const double l=sure::hypot(e.x,e.z);const P u=e*(1/l);const int n=std::max(1,int(std::ceil(l/1.4)));
            for(int k=0;k<n;++k){const double t=l*(k+.5)/n,x=p[i-1].x+u.x*t,z=p[i-1].z+u.z*t,y=land(x,z)-.14;s.q.pads.push_back({cx+x,cz+z,u.x,u.z,l/n/2+.25,wide/2+d.of(-.12,.12),y});
                for(double o=-wide/2+.2;o<wide/2-.1;){const double w=d.of(.26,.5);for(double q=-l/n/2;q<l/n/2;){const double v=d.of(.28,.6);if(!d.odds(std::abs(o+w/2)>wide*.33?.45:.10)){const double cut=d.of(.05,.14),r=std::min(w,v)/2-.015;h.b.loft(y-y0-.22,y-y0+d.of(-.012,.022),{x+u.x*(q+v/2)-u.z*(o+w/2)-m.x,z+u.z*(q+v/2)+u.x*(o+w/2)-m.z,v/2-.015,w/2-.015,std::min(cut+.03,r)},{x+u.x*(q+v/2)-u.z*(o+w/2)-m.x,z+u.z*(q+v/2)+u.x*(o+w/2)-m.z,v/2-.025,w/2-.025,std::min(cut,r)},Quarry,std::atan2(-u.z,u.x)+d.of(-.12,.12));}q+=v;}o+=w;}}}
        put(h,"path",m.x,y0,m.z,0,.1,.1,.1,false);
    }
    void wood(double x,double z,double spin,double l,double high,int fuel=0){      // 0 split logs, 1 cut turf, 2 bundles of brushwood; two stakes, flags on top against the wet
        Hearth h(s.kit,c.seed*41+unsigned(x*3+500));const double y=land(x,z);double k=.10;if(fuel==1)while(k<high){const double t=h.d.of(.09,.12);for(double u=-l/2;u<l/2-.05;){const double w=h.d.of(.24,.34);for(double q:{-.15,.15})h.b.put(Box,{u+w/2,k+t/2,q+h.d.of(-.03,.03)},{w/2-.012,t/2-.006,.14},h.d.odds(.8)?Earth:Bark,h.d.of(-.08,.08));u+=w;}k+=t;}
        else if(fuel==2)while(k<high){for(double u=-l/2+.16;u<l/2;u+=.30){const P m{u+h.d.of(-.03,.03),k+.14,0};for(int i=0;i<16;++i){const double a=h.d.of(0,6.28),r=.13*std::sqrt(h.d.of(0,1));const P o{r*sure::cos(a),r*sure::sin(a),0};h.b.rod(m+o+P{0,0,-.48+h.d.of(-.1,.1)},m+o*h.d.of(.5,1.2)+P{0,0,.48+h.d.of(-.1,.1)},h.d.of(.006,.014),Bark);}for(double z_:{-.25,.25})h.b.put(Cylinder,m+P{0,0,z_},{.14,.012,.14},Wool).v=h.b.turn({0,0,1});}k+=.25;}
        else while(k<high){double u=-l/2;const double r0=d.of(.055,.085);while(u<l/2){const double r=r0*d.of(.8,1.15);h.b.rod({u+r,k+d.of(-.012,.012),-.26+d.of(-.05,.04)},{u+r+d.of(-.02,.02),k,.30},r,d.odds(.7)?Bark:Timber);u+=2*r;}k+=2*r0*.93;}for(int e:{-1,1})h.b.rod({e*(l/2+.05),-.4,0},{e*(l/2+.05),high+.25,0},.045,Bark);for(double u=-l/2;u<l/2;){const double w=d.of(.5,.9);h.b.put(Box,{u+w/2,high+.08,0},{w/2-.01,.025,.42},Quarry,d.of(-.05,.05));u+=w;}
        put(h,"wood",x,y,z,spin,l/2,.4,high,false);
    }
    void passage(double x,double z,double l,double wide,double y){       // a roof from door to door, closed to the weather side only
        Hearth h(s.kit,c.seed*43+unsigned(x*3+500));Life q=c;q.age=140;const Built b=decide(q);const double g=std::min({land(x-l/2,z-1),land(x+l/2,z-1),land(x-l/2,z+1),land(x+l/2,z+1)})-y-.4;for(int e:{-1,1})for(double u=-l/2+.2;u<l/2;u+=std::max(1.2,(l-.4)/2)){h.b.box(u-.2,u+.2,g,.12,e*wide/2-.2,e*wide/2+.2,Quarry);h.b.rod({u,.1,e*wide/2},{u,2.2,e*wide/2},.075,Bark);}
        h.b.rod({-l/2-.2,2.2,-wide/2},{l/2+.2,2.2,-wide/2},.07,Bark);h.b.rod({-l/2-.2,2.2,wide/2},{l/2+.2,2.2,wide/2},.07,Bark);h.roof(b.roof==FlatRoof?Loam:b.roof,l+.7,wide+.2,2.26,b.pitch*.9,.15,0,false,Timber);h.b.box(-l/2-.3,l/2+.3,g,.0,-wide/2,wide/2,Quarry);
        put(h,"passage",x,y,z,0,l/2,wide/2,3,true);
    }
    // ---- cold: the wind runs along x
    void sheltered(){
        const double w=c.windFrom;                                   // +1: it comes from +x
        const Home q[5]={{-w*-6.2,8.6,0,9.6,6.0,1,150,5,0},{-w*5.6,8.9,.02,7.6,5.8,2,45,6,0},{-w*-5.6,-8.4,M_PI+.02,8.6,5.7,1,120,4,0},{-w*5.4,-8.1,M_PI-.03,7.2,5.4,1,80,3,0},{-w*15.2,1.6,.05,7.0,5.2,1,30,4,1}};double f[5];for(int i=0;i<5;++i)f[i]=home(q[i],i);
        passage(-w*.2,9.6,2.9,2.4,std::max(f[0],f[1])-.05);           // between the two houses of the upper row
        dry(w*12.6,-6.6,w*12.9,6.8,2.0);dry(w*12.9,6.8,w*11.6,11.2,1.7);dry(-w*9.6,-10.4,-w*15.5,-7.6,1.1);
        wood(w*11.9,-1.6,M_PI/2,4.6,1.5);wood(-w*8.8,11.4,M_PI/2,2.6,1.2);
        {Life b=c;b.L=4.4;b.D=3.8;b.storeys=1;b.age=200;b.people=1;b.seed=c.seed*16+9;b.boats=0;const double x=-w*14.5,z=-10.8;double g[4];int k=0;double top=-1e9;for(int e:{-1,1})for(int a:{-1,1}){g[k]=land(x+a*2.2,z+e*1.9);top=std::max(top,g[k++]);}for(k=0;k<4;++k)b.ground[k]=g[k]-top-.2;Hearth h(s.kit,b.seed);h.bath(b);h.footing(b);put(h,"bathhouse",x,top+.2,z,0,2.3,2,4,true);}
        path({{-w*.2,0,-13.5},{-w*.0,0,-5},{-w*-3.,0,.4},{-w*1.5,0,1.4},{-w*9.5,0,.2},{-w*13.5,0,-3.4},{-w*14.4,0,-8}},1.3);path({{-w*-6.5,0,4.4},{-w*-4.,0,.6},{-w*-6.,0,-4.2}},1.);path({{-w*4,0,4.6},{-w*1.5,0,1.4},{-w*5.,0,-4.2}},1.);
        {Life r=c;r.L=9;r.D=2.6;r.seed=c.seed+3;const double x=-w*8.6,z=-17.5,y=land(x,z);for(double& g:r.ground)g=0;Hearth h(s.kit,r.seed);h.racks(r);put(h,"racks",x,y,z,.04,4.6,1.5,3.4,false);}
        {Hearth h(s.kit,c.seed+8);h.b.ring(0,0,-.8,.75,.95,.95,.28,Quarry);h.b.drum(0,0,-.8,.12,.7,.7,Dark);for(int e:{-1,1})h.b.rod({e*.9,0,0},{e*.9,2.1,0},.07,Bark);h.b.rod({-1.1,2.05,0},{1.1,2.05,0},.09,Bark);h.b.rod({.2,2.0,0},{.2,1.1,0},.012,Wool);h.b.drum(.2,0,.82,1.1,.15,.15,Timber);put(h,"well",-w*1.6,land(-w*1.6,-.6),-.6,.4,1,1,2,false);}
    }
    // ---- hot: rooms close round a court; every wall that faces out is nearly blind
    void shaded(){
        const Home q[5]={{-6.1,8.4,0,9.4,5.8,1,150,5,0},{3.9,8.6,0,8.0,6.0,2,45,6,0},{-8.6,-1.6,-M_PI/2,9.6,5.0,1,120,4,0},{8.6,-.6,M_PI/2,8.4,5.2,1,80,3,0},{-1.9,-9.4,M_PI,8.0,5.2,1,30,4,0}};for(int i=0;i<5;++i)home(q[i],i);
        dry(2.5,-10.6,6.2,-10.8,2.1);dry(8.2,-10.4,9.8,-5.4,2.1);
        Hearth h(s.kit,c.seed+8);const double y=land(0,0);Dice& e=h.d;for(int a:{-1,0,1})for(int b:{-1,1}){const double x=a*3.2,z=b*2.6;h.b.box(x-.2,x+.2,land(x,z)-y-.4,.35,z-.2,z+.2,Ashlar);h.b.rod({x,.3,z},{x,2.9,z},.075,Timber);}for(int b:{-1,1})h.b.rod({-3.7,2.96,b*2.6},{3.7,2.96,b*2.6},.07,Timber);for(double x=-3.6;x<=3.6;x+=.45)h.b.rod({x,3.06,-3.2},{x+e.of(-.05,.05),3.06,3.2},.035,Bark);for(double z=-3.1;z<3.1;z+=.07)if(e.odds(.72))h.b.rod({-3.7,3.11,z},{e.of(2.2,3.8),3.11,z+e.of(-.05,.05)},.012,e.odds(.5)?Bone:Bark);      // reeds over poles
        for(int a:{-1,1}){Solid& g=h.b.put(Box,{a*5.0,3.0,.3},{1.5,.008,2.5},a>0?Saffron:Wool);const P u=P{1,.10*a,0}.unit();g.u=h.b.turn(u);g.v=h.b.turn(P{0,0,1}.cross(u));}h.b.box(-1.6,1.6,.02,.44,1.4,1.95,Pale);h.b.ring(2.2,-1.2,-.7,.62,.75,.75,.2,Ashlar);h.b.drum(2.2,-1.2,-.7,.25,.56,.56,Dark);h.b.bed(-3.4,-2.6,.2,-1.6,1.6,.7,2.6,.6,.8,false,true);
        for(int i=0;i<9;++i){const double r=e.of(.14,.27);const P p{-3.0+e.of(-.3,.3)+i*.13,0,-3.4+e.of(-.3,.3)};h.b.put(Oval,{p.x,r*1.1,p.z},{r,r*1.25,r},i%3?Clay:Ochre);h.b.drum(p.x,p.z,r*2.1,r*2.6,r*.5,r*.5,Clay);}put(h,"court",0,y,0,0,3.8,3.2,3.2,false);
        path({{5.2,0,-13.5},{4.8,0,-8},{2.5,0,-3.4},{-1,0,-3},{-4.4,0,-1}},1.6);path({{2.5,0,-3.4},{4.4,0,.4},{3.8,0,4.6}},1.2);path({{-1,0,-3},{-3.8,0,4.6}},1.2);
    }
    void make(){const Built b=decide(c);if(b.roof==FlatRoof)shaded();else sheltered();}
};
}
