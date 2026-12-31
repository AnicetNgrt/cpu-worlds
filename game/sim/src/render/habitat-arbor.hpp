#pragma once
#include "habitat-arboretum.hpp"

// A co-rotating woody scaffold in bed coordinates. +Y follows gravity
// away from the floor. +Z points into free space over the road or a
// roof edge. The plant owns its branch junctions at every detail level.
namespace peri::yard::arboretum {
struct Tree {
    Kit& out;
    Axes frame;
    unsigned seed;
    int level;
    double width,depth,height,base;
    bool avenue;
    double season=0.;
    static constexpr double pi=3.14159265358979323846;
    double u(unsigned i)const{
        return double(Draw::mix(seed+0x9e3779b9u*i)>>8)*(1./16777216.);
    }
    double signedUnit(unsigned i)const{return 2.*u(i)-1.;}
    // An axial chart keeps grain running past a joint. The five to
    // eight metre leader fits into nine bits at 15.6 mm pitch.
    void wood(Pt a,Pt b,double r0,double r1,double phase,unsigned address)const{
        Pt d=b-a;
        double l=d.size(),r=std::max(r0,r1);
        if(l<.00013||r<.0001)return;
        Pt n=d*(1./l);
        // Parallel on the upright leader, well conditioned on a
        // horizontal spur. All chart coordinates are in real metres.
        Pt x=(std::abs(n.x)<.916?alongX:alongZ);
        x=(x-n*n.dp(x)).unit();
        Axes basis{frame.at(a),frame.dir(x),frame.dir(n),frame.dir(x.cp(n))};
        size_t first=out.parts.size();
        double inset=std::min(.15*l,.233*r);
        // A terminal twig can be finer than the minimum profile
        // radius. Its centreline still feeds a visible cluster.
        if(l<.006||r<.0044)out.shaft(frame,metropolis::moss,a,b,r*.837);
        else out.profile(basis,metropolis::moss,{0.,-inset,0.},{0.,l+inset,0.},
                         r,r*(.969+.029*u(21+address)),r0/r,r1/r,address==0?.014:.017);
        if(out.parts.size()!=first){
            unsigned y=unsigned(std::max(0.,64.*(phase+l*.5)+.5))&511u;
            unsigned family=unsigned(128.*u(893+address/16))&127u;
            out.parts.back().origin=float(0x550000u|(family<<9)|y);
        }
    }
    // Fit each true foliage envelope in the available growing space.
    // Backward pruning toward the facade uses a rotated support box.
    void leaves(Pt p,double span,double h,double side,double spin,double tilt,unsigned bud)const{
        if(std::min({span,h,side})<.03)return;
        auto local=Axes{}.yaw(spin).roll(tilt);
        auto reach=[&](Pt plane){
            return std::abs(plane.dp(local.x))*span+std::abs(plane.dp(local.y))*h+
                   std::abs(plane.dp(local.z))*side;
        };
        double sx=reach(alongX),sy=reach(alongY),sz=reach(alongZ);
        double low=avenue?3.31:0.;
        double fit=std::min({1.,(height-p.y)/sy,(p.y-low)/sy,
            (width-std::abs(p.x))/sx,(depth-std::abs(p.z))/sz});
        if(fit<.145)return;
        auto a=frame.shift(p).yaw(spin).roll(tilt);
        out.oval(a,metropolis::moss,{0,0,0},{span*(2.*fit),h*(2.*fit),side*(2.*fit)});
        unsigned hue=unsigned(std::clamp(.06+.86*season+.114*signedUnit(431+bud),0.,1.)*127.);
        out.parts.back().origin=float(0x540000u|(hue<<9)|(Draw::mix(seed+bud)&511u));
    }
    struct Bud {Pt p; double theta,strength,size;};
    void grow(){
        // Habitat affects the attainable width and apical dominance.
        // The axis bends smoothly under sustained lateral exposure.
        const double dominance=.072+.908*u(18);
        const double cascade=u(13)*u(13);
        // A pollarded head fans out, a dominant leader draws the
        // terminals upwards. Wind load and lower trunk reaction have
        // different signs. The mounting strip is never widened.
        const double fan=1.-dominance;
        const double sweep=signedUnit(2)*std::min(.314*width,.073*height);
        const double drift=signedUnit(3)*std::min(.149*depth,.026*height);
        const double crook=std::copysign(.48+.52*u(61),signedUnit(4))*
                           std::min(.243*width,.041*height);
        const double tilt=signedUnit(5)*std::min(.073*depth,.013*height);
        const double lift=avenue?std::max(3.13,(.397+.147*fan)*height):(.137+.184*fan)*height;
        const double reach=height-lift;
        const double top=height-reach*(.174+.129*(1.-dominance));
        const double spiral=2.*pi*u(1);
        season=u(19);
        auto centre=[&](double y){
            double t=y/height;
            double ease=t*t*(3.-2.*t);
            double bend=t*(1.-t)*4.;
            double x=sweep*ease+crook*bend*(1.71-2.93*t);
            double z=drift*ease+tilt*bend;
            if(avenue)z*=std::clamp((y-3.097)*.472,.0,1.);
            return Pt{x,y,z};
        };
        const int steps=avenue?7:4;
        const int count=avenue?4+int(u(15)*2.999):3+int(u(15)*1.999);
        std::array<Bud,7> buds;
        // A bud grows toward unused light. Competing terminal shoots
        // reprioritize empty sectors. Elliptical normalization accounts
        // for pruning along the building and the neighbouring lamp.
        for(int i=0;i<count;i++){
            int t=i*43+91;
            double s=(i+u(t)*.5)/count;
            double apical=.124+.236*dominance;
            double layer=.237+.201*fan+.136*s+.093*signedUnit(t+1)+apical*s;
            double angle=spiral+2.39996323*i+.34*signedUnit(t+2);
            double radius=(.53+.127*signedUnit(t+3))*(1.-dominance*(.216+.431*s));
            double strength=radius*(1.17-.411*s)*(1.+.133*signedUnit(t+4));
            buds[i]={{radius*std::cos(angle),layer,radius*std::sin(angle)},angle,strength,
                      .381+.168*u(t+5)+.079*(1.-dominance)};
        }
        for(int pass=0;pass<3;++pass){
            for(int i=0;i<count;i++){
                Pt force{};
                for(int j=0;j<count;j++)if(j!=i){
                    Pt d=buds[i].p-buds[j].p;
                    double distance=d.size();
                    if(distance<.679)force=force+d*((.679-distance)/(.039+distance));
                }
                Pt& p=buds[i].p;
                p.x=std::clamp(p.x+force.x*.221,-.639,.639);
                p.z=std::clamp(p.z+force.z*.221,-.617,.617);
                p.y=std::clamp(p.y+force.y*.093,.277,.764);
            }
        }
        // Pipe model. Radial cross-sectional area follows the total
        // terminal demand above a fork, with a retained central leader.
        double load=1.28;
        for(int i=0;i<count;i++)load+=buds[i].strength;
        auto radius=[&](double y){
            double a=1.28;
            for(int i=0;i<count;i++){
                double attach=lift+reach*(.041+.492*i/count);
                a+=buds[i].strength*std::clamp(.5+(attach-y)*3./reach,0.,1.);
            }
            return base*std::sqrt(a/load)*(1.-.431*y/height);
        };
        Pt nodes[10];double roots[10];
        for(int i=0;i<=steps;i++){
            double t=double(std::max(i-1,0))/(steps-1);
            double y=top*(1.71*t-.71*t*t);
            if(i==1)y=std::min(.381,.106*top);
            nodes[i]=centre(y);
            roots[i]=radius(y);
        }
        nodes[0].y=-.022;roots[0]=base*1.364;
        for(int i=0;i<steps;i++)
            wood(nodes[i],nodes[i+1],roots[i],roots[i+1],std::max(0.,nodes[i].y),0);
        auto anchor=[&](double y){
            int k=1;
            while(k<steps&&y>nodes[k].y)++k;
            return nodes[k-1]+(nodes[k]-nodes[k-1])*((y-nodes[k-1].y)/(nodes[k].y-nodes[k-1].y));
        };
        if(level>1&&avenue){
            for(int i=0;i<5;i++){
                double angle=spiral+(i+.17*signedUnit(24+i))*(2.*pi/5.);
                Pt toe{std::cos(angle)*std::min(.29,width*.18),.018,
                       std::sin(angle)*std::min(.052,depth*.04)};
                wood(anchor(.17+.16*u(121+i)),toe,base*.579,base*.19,.01,18+i);
            }
        }
        double crown=std::min(width,reach*.48);
        double head=std::min(height-top,.309*reach);
        leaves(nodes[steps],width*(.417+.122*(1.-dominance)),head,depth*.438,spiral,.073*signedUnit(2),17);
        for(int i=0;i<count;i++){
            const auto& g=buds[i];
            unsigned j=80u+i*29;
            double y=lift+reach*(.041+.492*i/count);
            Pt a=anchor(y);
            double w=std::min((.41+.207*fan)*reach,g.size*width*(.871+.279*fan));
            double h=(.134+.117*dominance+.067*u(j))*reach;
            Pt end{width*g.p.x,lift+reach*g.p.y,depth*g.p.z};
            Pt across=Pt{-g.p.z,0,g.p.x}.unit();
            Pt along{across.z,0,-across.x};
            Pt bend=across*(signedUnit(j+1)*.092*crown);
            Pt split=a+(end-a)*.503+bend+along*(.019*crown);
            split.y-=.047*reach;
            double thick=base*std::sqrt(g.strength/load)*(.96+.128*signedUnit(j+2));
            // A courtyard has a lower fork than a street tree. Its
            // terminal is supported by the same wood at every distance.
            wood(a,split,thick,thick*.731,y,j);
            wood(split,end,thick*.731,thick*.323,y+(split-a).size(),j);
            double spin=-g.theta+.216*signedUnit(j+6);
            double lean=-.05-.389*u(j+3)+.429*cascade;
            leaves(end,w,h,std::min(w,.414*depth),spin,lean,j);
            // The inner crown keeps photoactive shoots in the interstices
            // of adjacent open sectors, not on a single outer shell.
            if(avenue){
                Pt fork=split+(end-split)*.494;
                Pt inner=fork+across*(.174*w*signedUnit(j+7));
                inner.y+=h*(.876-.431*dominance);
                wood(fork,inner,thick*.418,thick*.165,fork.y,j+2);
                leaves(inner,w*.837,h*.924,std::min(w*.882,.378*depth),spin+.143,lean-.134,j+2);
            }
            if(level<2)continue;
            for(int side:{-1,1}){
                unsigned t=j+(side>0?14:7);
                double l=.33+.22*u(t);
                Pt start=split+(end-split)*l;
                Pt point=end+across*(side*(.56+.21*u(t+1))*w)+along*((.19+.23*signedUnit(t+3))*w);
                point.y+=h*(.166+.843*signedUnit(t+3)-cascade*.173);
                point.y=std::clamp(point.y,lift+.071*reach,height-.064*reach);
                point.z=std::clamp(point.z,-depth*.69,depth*.69);
                point.x=std::clamp(point.x,-width*.69,width*.69);
                double q=thick*(.297+.146*u(t+4));
                wood(start,point,q,q*.38,start.y,t);
                leaves(point,.727*w,.813*h,std::min(.697*w,.362*depth),spin+side*.77,
                       lean+.361*signedUnit(t+2),t);
                if(level<3||(!avenue&&side<0))continue;
                Pt knot=start+(point-start)*.68;
                Pt end2=point+along*((.143+.224*u(t+9))*w)+across*(.173*side*w);
                end2.x=std::clamp(end2.x,-width*.79,width*.79);
                end2.z=std::clamp(end2.z,-depth*.79,depth*.79);
                end2.y-=h*(.073+.45*u(t+1)+.894*cascade);
                end2.y=std::max(end2.y,lift+.131*reach);
                wood(knot,end2,q*.56,q*.26,knot.y,t+1);
                leaves(end2,.496*w,(.44+.331*cascade)*h,std::min(.511*w,.227*depth),spin+side*.731,
                       .38*signedUnit(t+5),t+1);
            }
        }
    }
};
}
