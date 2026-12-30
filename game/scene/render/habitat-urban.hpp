#pragma once
#include "parts.hpp"
#include "habitat-craft.hpp"
#include "habitat-material.hpp"
#include "habitat-signs.hpp"
#include "habitat-shadow.hpp"
#include "habitat-parallax.hpp"
#include "habitat-rays.hpp"
#include "habitat-sight.hpp"
#include "habitat-causeway.hpp"
#include "habitat-street.hpp"
namespace peri::metropolis {
using colonies::Pt;
using yard::Kit;
using yard::Axes;
using colonies::alongX;
using colonies::alongY;
using colonies::alongZ;
using colonies::Form;
using civic::Point;
using civic::Key;
using civic::Use;
namespace site=civic::solenne;
constexpr double tau=yard::tau;
inline Pt metres(Point p){return {p.x,p.y,p.z};}
inline Pt where(Key i){return metres(site::stops[i].p);}
inline Axes districtAxes(Pt pos,double angle=0){return Axes{pos}.yaw(angle);}
inline Axes street(Key from,Key to){return Axes::from(where(from),where(to)-where(from),alongY);}
inline Axes settlement(int id){return districtAxes(metres(site::districts[id].centre),site::districts[id].yaw);}
inline int seed(unsigned i,unsigned k=0){
    unsigned q=(i+1)*1140071481u+(k+84)*2654435761u;
    q^=q>>16;q*=0x7feb352du;q^=q>>15;q*=0x846ca68bu;q^=q>>16;
    return q&0x7fffffff;
}
// Street dimensions and doorway origins come from the same layout that
// supplies the replicated traffic solver. Construction layers are retained
// as real oriented distance fields down to the extent of the handrails.
struct Corpus:Kit {
    void industrial(const colonies::Workshop& kit){
        static constexpr int metal[]={
            enameled,limestone,basalt,bronze,vertical,warm,cool,waterglass,iron,
            tarmac,paving,brick,patina,skylight,roof,iron,enameled,saffron,tiles,obsidian
        };
        static_assert(std::size(metal)==colonies::h_rubber+1);
        for(auto q:kit.objects){
            q.skin=metal[q.skin]+64*91;
            parts.push_back(q);
        }
    }
    void connect(int m,Pt p,Pt q,double width,double height){
        auto axis=Axes::from((p+q)*.5,q-p,alongY);
        box(axis,m,{0,0,0},{width,height,(q-p).size()});
    }
    void chamfer(const Axes& a,int m,double l,double h,double width,double depth,
                 double fraction=.21,double sx=.98,double sz=.98,double dx=0.,double dz=0.){
        loft({a.base,a.x,a.z,a.y},m,{l,0,0,width*.5,depth*.5,fraction},
                                    {h,dx,dz,width*.5*sx,depth*.5*sz,fraction});
    }
    void drum(const Axes& a,int m,double y,double h,double rx,double rz){
        put(1,m,a,{0,y,0},{2*rx,h,2*rz});
    }
    void strut(const Axes& a,int m,Pt p,Pt q,double depth,double width){
        Pt delta=q-p,axis=delta.unit(),normal=(std::abs(axis.y)<.8?alongY:alongZ);
        auto base=Axes::from(a.at((p+q)*.5),a.dir(axis),a.dir(normal));
        box(base,m,{0,0,0},{width,depth,delta.size()});
    }
    void matrix(const site::Block& b){
        const auto& g=site::districts[b.district];
        auto a=districtAxes(metres(b.centre),g.yaw);
        double w=g.dx,d=g.dz;
        const int r=seed(b.ix+71*b.iz,b.district);
        identity=r%48;
        box(a,footway,{0,-2.36,0},{w+.004,4.72,d+.004});
        box(a,iron,{0,-11.2,0},{w-.24,13.1,d-.24});
        box(a,bronze,{0,-18.5,0},{w+.23,1.58,d+.23});
        box(a,vertical,{0,-24.3,0},{w-3,10.2,d-3});
        box(a,gunmetal,{0,-31,0},{w+.2,3.8,d+.2});
        double off=(r%6)*3.2;
        chamfer(a,basalt,-55-off,-32,w*.76,d*.76,.29,1.27,1.27);
        if((b.ix+b.iz)%3==0){
            drum(a,iron,-63-off,23,.311*w,.31*d);
            drum(a,bronze,-76-off,3,.274*w,.277*d);
            drum(a,vent,-79-off,3,.237*w,.241*d);
            drum(a,buried,-83-off,6,.178*w,.18*d);
        }
    }
    void suspension(int i){
        const auto& s=site::districts[i];
        auto a=settlement(i);
        const double w=s.nx*s.dx,d=s.nz*s.dz,peak=(i==0?385.:i==1?280.:204.);
        identity=4*i;
        // Segmented lift hull, girders and a serviceable thrust spine.
        // Taper and centre offsets follow the built load on each plate.
        for(int bank=-1;bank<=1;bank+=2){
            const auto keel=a.shift({bank*.149*w,0,bank*.041*d});
            chamfer(keel,iron,-peak*.44,-47,.254*w,.437*d,.36,1.96,1.63);
            chamfer(keel,enameled,-peak*.55,-peak*.44,.2*w,.383*d,.36,1.27,1.16);
            chamfer(keel,basalt,-peak*.63,-peak*.55,.18*w,.34*d,.36,1.12,1.14);
            for(int j:{-1,1}){
                const auto engine=keel.shift({0,0,j*.102*d});
                drum(engine,iron,-peak*.711,.201*peak,.072*w,.067*d);
                drum(engine,bronze,-peak*.822,4.1,.07*w,.068*d);
                drum(engine,piston,-peak*.862,.078*peak,.051*w,.049*d);
                drum(engine,obsidian,-peak*.921,.041*peak,.047*w,.045*d);
                drum(engine,vertical,-peak*.931,.031*peak,.041*w,.041*d);
                for(int l=0;l<7;l++){
                    auto corset=engine.yaw(l*tau/7.);
                    shaft(corset,enameled,{0,-peak*.885,.046*d},{0,-peak*.611,.078*d},.004*w);
                }
            }
        }
        for(int end:{-1,1})for(int n=-2;n<=2;n++){
            double x=n*.107*w;
            strut(a,enameled,{x*.22,-peak*.482,end*.109*d},{x,-34,end*.457*d},8.,14.);
            strut(a,iron,{x*.25,-peak*.476,end*.108*d},{x*.62,-30,end*.453*d},6,4.);
        }
        drum(a,iron,-peak*.79,.491*peak,w*.033,w*.033);
        drum(a,bronze,-peak*1.03,.024*peak,w*.041,w*.041);
        drum(a,piston,-peak*1.114,.144*peak,w*.018,w*.018);
        drum(a,basalt,-peak*1.258,.156*peak,w*.009,w*.009);
        drum(a,stop,-peak*1.34,.009*peak,w*.009,w*.009);
    }
    void infrastructure(){
        identity=0;
        for(auto& q:site::roads){
            auto a=street(q.u,q.v);
            double length=(where(q.u)-where(q.v)).size();
            box(a,highway,{0,-.496,.5*length},{12,1.,length+1});
        }
        for(auto& q:site::spans){
            auto a=street(q.u,q.v);
            double l=(where(q.u)-where(q.v)).size();
            // Bury the low end 1.5 m in its street. End the climbing end at
            // the node, or the deck stands above the upper street as a lip.
            const double climb=where(q.v).y<where(q.u).y?-1.:1.;
            box(a,highway,{0,-1,l*.5-.75*climb},{12.,2.,l+1.5});
            box(a,basalt,{0,-6.14,l*.5},{19.5,8.4,l+4});
            connect(footway,where(q.w)-alongY,where(q.x)-alongY,5.6,2.);
            for(double f:{-9.,9.}){
                box(a,enameled,{f,-10.7,l*.5},{2.1,3.6,l});
                box(a,bronze,{f,-19,l*.5},{1.6,2.7,l});
                box(a,railing,{f+1.6,1.02,l*.5},{.22,.19,l});
                const int cells=int(l/31);
                for(int n=0;n<cells;n++){
                    strut(a,iron,{f,n%2?-11.:-19.,n*l/cells},{f,n%2?-19.:-11.,(n+1)*l/cells},1.6,1.1);
                }
            }
        }
        for(auto& q:site::tracks){
            auto a=street(q.u,q.v);
            double l=(where(q.v)-where(q.u)).size();
            box(a,track,{0,-1.314,l*.5},{7.4,1.427,l+.28});
            for(double v:{-3.63,3.63})box(a,limestone,{v,-1.27,l*.5},{.41,1.73,l+.28});
            if(q.span){
                box(a,iron,{0,-5.24,l*.5},{6.6,6.6,l+.88});
                continue;
            }
            for(double z:{.25*l,.75*l}){
                for(double s:{-1.,1.}){
                    strut(a,limestone,{s*6.87,-12.1,z},{s*6.27,-4,z},1.63,1.41);
                    strut(a,limestone,{s*6.29,-4,z},{s*1.8,-1.81,z},1.27,1.81);
                }
            }
        }
        for(auto& q:site::platforms){
            auto a=districtAxes(where(q.track),site::districts[q.district].yaw);
            for(double side:{-1.,1.}){
                const auto p=side>0?a:a.yaw(tau*.5);
                box(p,footway,{0,-.4,5.805},{39,.8,5.45});
                box(p,basalt,{0,-1.2,5.805},{39.7,.76,5.47});
                box(p,bronze,{0,-.196,3.073},{38.86,.323,.078});
                for(double x:{-15.,-4.33,4.33,15.}){
                    waiting(p,x,7.967,5.68,-1,limestone,x<0?tramway:side>0?linesNorth:linesSouth);
                }
                // A through lift at each footway. The clear 2.0 m service
                // well remains open at street height and at platform height.
                // Its lower centre coincides with the existing kerb node.
                const auto lift=p.shift({9.6*side,-12.,9.6});
                box(lift,waterglass,{0,7.105,1.359},{3.47,8.35,.2});
                box(lift,enameled,{0,15.77,0},{3.76,.66,3.5});
                box(lift,vent,{0,16.3,0},{3.016,.501,2.834});
                for(double sign:{-1.,1.}){
                    box(lift,iron,{sign*1.65,7.85,1.295},{.214,15.7,.26});
                    box(lift,iron,{sign*1.65,7.85,-1.365},{.234,15.7,.24});
                    box(lift,iron,{sign*1.206,7.85,.21},{.18,15.7,.219});
                    box(lift,waterglass,{sign*1.62,7.155,-.05},{.17,8.2,2.71});
                    box(lift,footway,{sign*1.83,11.704,.248},{1.294,.592,2.82});
                }
                box(lift,basalt,{0,11.726,1.646},{4.957,.52,.561});
                for(double y:{2.727,14.735}){
                    box(lift,bronze,{0,y,-1.284},{3.604,.326,.398});
                    box(lift,warm,{0,y-.139,-1.473},{2.92,.048,.045});
                }
            }
        }
    }
    void wing(const Axes& a,double w,double d,double h,int cladding,int cap,int style,int base){
        const int shape=style%6;
        const double lower=5.4,lip=1.2;
        if(h<=lower+.15)return;
        // A stepped envelope leaves the same ground frontage in place. The
        // mechanical row is kept at a real storey boundary aligned in metres.
        const bool spire=h>67.;
        double w0=w-.9,d0=d-.9;
        double w1=spire?.78*w0:w0,d1=spire?.87*d0:d0;
        double dx=spire?(style&1?.43:-.43)*(w0-w1):0.;
        double dz=spire?-.41*(d0-d1):0.;
        double head=h;
        const double pitch=cladding==residence?3.3:4.2;
        const double step=lower+pitch*std::floor((h-lower)*(.48+.056*shape)/pitch);
        if(spire){
            box(a,cladding,{0,.5*(step+lower),0},{w0,step-lower,d0});
            box(a,iron,{0,step-.58,0},{w0+.48,1.22,d0+.6});
            box(a,bronze,{0,step+.122,0},{w0+.31,.28,d0+.32});
            box(a,cladding,{dx,.5*(step+h),dz},{w1,h-step,d1});
        }else box(a,cladding,{0,.5*(h+lower),0},{w0,h-lower,d0});
        auto top=a.shift({dx,0,dz});
        // Closed stair towers meet the deck independently of the walls.
        const double coreX=(style&1?-.213:.232)*w1;
        if(shape==1||shape==4||spire){
            double x=dx+coreX;
            box(a,cap,{x,.5*(h+5.1),-.394*d0},{w1*.173,h+5.1,.221*d0});
            box(a,vertical,{x+.047*w1,.5*(h+4.92),-.502*d0},{.057*w1,h+4.92,.47});
            box(a,iron,{x,h+5.3,-.395*d0},{w1*.18,.62,.23*d0});
        }
        // The break at the roof is visible against the sky even at range.
        box(top,cap,{0,head-.33,0},{w1+1.31,1.17,d1+1.42});
        box(top,roof,{0,head+.23,0},{w1+.73,.29,d1+.81});
        if(shape!=0||spire){
            const auto plant=top.shift({-.024*w1,head,0});
            box(plant,vent,{0,1.61,.062*d1},{w1*.57,2.52,d1*.46});
            box(plant,cap,{0,2.983,.062*d1},{w1*.59,.36,d1*.483});
            if(shape==3||shape==5)box(plant,skylight,{0,3.54,.064*d1},{.431*w1,.81,.21*d1});
        }else box(top,meeting,{0,head+1.47,0},{w1*.484,2.1,d1*.53});
        if(style&2){
            for(double s:{-1.,1.}){
                const double x=w0*.473*s;
                box(a,cap,{x,(lower+step)*.5,.493*d0},{w*.053,std::max(lip,step-lower),.81});
                if(spire)box(top,cap,{s*w1*.476,(step+h)*.5,.493*d1},{w1*.053,h-step,.82});
            }
        }
        if(spire){
            const auto mast=top.shift({w1*.266,head+1.,-.28*d1});
            double height=h>201.?290.-head:5.7+(style%4)*2.1;
            drum(mast,iron,2.4,4.7,1.21,1.21);
            shaft(mast,limestone,{0,4.37,0},{0,height,0},.196);
            shaft(mast,stop,{0,height,0},{0,height+.77,0},.272);
            if(height>16){
                for(int s:{-1,1})shaft(mast,bronze,{s*3.6,0,1.4},{0,.8*height,0},.107);
                for(double y=8.;y<height-4;y+=6.3)drum(mast,gunmetal,y,.21,.9,.9);
            }
        }
        if((base%11)==3)box(top,vent,{w1*.417,h+1.17,0},{.119*w1,1.57,.733*d1});
    }
    void plant(const Axes& a,double w,double d,double h,int style,Use role){
        const bool farm=role==Use::Farm;
        const int coat=farm?patina:style%3==0?rust:style%3==1?iron:limestone;
        box(a,vertical,{0,.47*h,0},{w,.92*h,d});
        box(a,coat,{0,.945*h,0},{w*1.013,1.24,d*1.03});
        box(a,roof,{0,h-.51,0},{w-.4,1.21,d-.3});
        for(int i=0;i<4;i++){
            double x=(i-1.5)*.242*w;
            auto upper=a.shift({x,h+.213,0});
            if(farm)put(1,skylight,upper.pitch(tau*.25),{0,0,0},{.209*w,.953*d,.39*h});
            else{
                box(upper,vent,{0,2.1,0},{w*.184,4.21,.657*d});
                box(upper,coat,{0,4.36,0},{w*.187,.39,.666*d});
            }
        }
        for(int i=-2;i<=2;i++)box(a,coat,{i*.234*w,.477*h,d*.5},{2.36,h*.94,.81});
        box(a,basalt,{0,3.3,d*.5},{6.98,6.6,.47});
        box(a,saffron,{0,7.27,d*.5},{9.24,1.34,.54});
        if(role==Use::Refinery||role==Use::Power){
            for(double s:{-1.,1.}){
                auto k=a.shift({s*.34*w,h,-d*.28});
                drum(k,iron,13.4,26.8,4.96,4.96);
                drum(k,limestone,32.6,11.8,3.49,3.49);
                drum(k,rust,39.2,2.61,3.75,3.75);
                drum(k,stop,40.5,.32,3.19,3.19);
            }
        }
    }
    void develop(Key id){
        const auto& q=site::areas[id];
        const auto& st=site::details[id];
        if(q.district>=8)return;
        const auto& g=site::districts[q.district];
        auto a=districtAxes(metres(q.centre),g.yaw+(st.face<0?tau*.5:0));
        const int value=seed(id,3),style=st.style;
        identity=1+value%1024;
        const double w=q.width,d=q.depth,h=q.height;
        if(q.use==Use::Garden){
            box(a,iron,{0,.35,0},{w,.67,d});
            box(a,atrium,{0,1.94,0},{w-1.2,2.7,d-1.4});
            for(int i=0;i<3;i++){
                auto bay=a.shift({(i-1)*.321*w,3.12,0});
                put(1,skylight,bay.pitch(tau*.25),{0,0,0},{.315*w,.899*d,.682*d});
            }
            return;
        }
        if(g.character==3||q.use==Use::Farm||q.use==Use::Power||q.use==Use::Warehouse){
            plant(a,w,d,h,style,q.use);return;
        }
        bool living=q.use==Use::Home||q.use==Use::Hotel;
        int cap=style==3?brick:style==8?patina:style%5==1?bronze:style%3==0?enameled:limestone;
        int face=living?residence:style%3?office:lounge;
        if(g.character==1&&style%4==0)cap=iron;
        if(g.character==2&&style%2==0)cap=bronze;
        box(a,galleria,{0,2.68,0},{w-.8,5.36,d-.4});
        box(a,iron,{0,5.31,0},{w,.392,d});
        box(a,cap,{0,5.63,0},{w+.18,.409,d+.32});
        box(a,cap,{0,4.17,.54*d},{w*(living?.31:.81),.42,3.92});
        box(a,obsidian,{0,1.72,d*.5},{2.96,3.44,.32});
        box(a,warm,{0,3.66,d*.5},{3.47,.245,.37});
        if((style==2||style==5||style==10)&&w>42){
            const double b=.471*w;
            const double pitch=living?3.3:4.2;
            wing(a.shift({-.25*w,0,0}),b,d,h,face,cap,style,id);
            double split=5.4+pitch*std::max(1.,std::floor(.72*(h-5.4)/pitch));
            wing(a.shift({.25*w,0,0}),b,d,split,living?face:lounge,cap,(style+1)%12,id+1);
            if(h>38)box(a,waterglass,{0,.738*split,0},{.141*w,3.49,.212*d});
        }else wing(a,w,d,h,face,cap,style,id);
    }
    void sign(const Axes& axes,Legend which,Pt at,double width,double height){
        auto panel=axes.shift(at);
        box(panel,gunmetal,{0,0,-.074},{width+.077,height+.093,.162});
        box(panel,letter,{0,0,.026},{width,height,.061});
        parts.back().origin=int(which);
        box(panel,bronze,{0,.5*height+.016,.069},{width+.058,.036,.12});
    }
    void bench(const Axes& a){
        box(a,iron,{0,.291,0},{3.56,.126,.184});
        for(int i=0;i<6;i++){
            const double x=.612*(i-2.5);
            auto seat=a.shift({x,0,0});
            int m=(i%3)==1?patina:brick;
            box(seat,m,{0,.421,0},{.543,.097,.482});
            box(seat.pitch(-.12),m,{0,.732,-.184},{.54,.532,.097});
            box(seat,enameled,{.289,.623,0},{.032,.036,.392});
            shaft(seat,iron,{.289,.32,-.087},{.289,.623,-.087},.016);
        }
        for(double x:{-1.42,1.42}){
            box(a,iron,{x,.17,0},{.094,.313,.163});
            box(a,gunmetal,{x,.024,0},{.344,.062,.46});
        }
    }
    void boardwalk(const Axes& a,int count,double step){
        double width=step*count;
        for(int i=0;i<=count;i++){
            double x=(i-.5*count)*step;
            box(a,enameled,{x,.534,0},{.075,1.07,.116});
            box(a,iron,{x,.089,0},{.14,.178,.21});
        }
        for(double h:{.206,.534,.859}){
            shaft(a,iron,{-.5*width,h,0},{.5*width,h,0},.017);
        }
        shaft(a,bronze,{-.5*width,1.07,0},{.5*width,1.07,0},.044);
        box(a,iron,{0,.072,0},{width,.128,.09});
    }
    void hatch(const Axes& doorway,Legend title,bool small=false){
        double w=small?1.27:2.41,h=small?2.36:2.81;
        auto a=doorway;
        box(a,iron,{0,h*.5,.06},{w+.63,h+.29,.38});
        box(a,obsidian,{0,h*.5,.261},{w+.21,h+.03,.11});
        for(double side:{-1.,1.}){
            const auto leaf=a.shift({w*.251*side,0,.338});
            box(leaf,enameled,{0,.5*h,0},{.48*w,h-.066,.071});
            box(leaf,waterglass,{0,.618*h,.045},{.435*w,.591*h,.046});
            box(leaf,gunmetal,{0,.16,.054},{.439*w,.169,.041});
            box(leaf,saffron,{0,.973,.079},{.443*w,.066,.021});
            double x=-side*(.21*w-.04);
            shaft(leaf,bronze,{x,.94,.142},{x,1.61,.142},.022);
            box(leaf,gunmetal,{x,1.274,.101},{.062,.081,.087});
            box(a,iron,{side*(.5*w+.22),1.085,.333},{.174,.284,.141});
            box(a,cool,{side*(.5*w+.22),1.121,.411},{.135,.059,.02});
            box(a,warm,{side*(.5*w+.118),.5*h,.326},{.024,h-.058,.049});
        }
        sign(a,title,{0,h+.393,.302},w+.47,.456);
        box(a,gunmetal,{0,.018,.59},{w+.74,.036,.881});
        box(a,bronze,{0,.041,.72},{w+.01,.013,.112});
    }
    // A public waiting and dispatch area. Solid wind screens rise out of
    // the backrest. No overhead parts obstruct the boarding silhouette.
    void waiting(const Axes& p,double x,double z,double width,int facing,int trim,Legend place){
        const auto cut=p.shift({x,0,z});
        const auto seat=facing>0?cut:cut.yaw(.5*tau);
        const double r=width*.5;
        double fx=.118*width;
        Axes sweep{seat.base,seat.z,seat.y,seat.x};
        loft(sweep,basalt,{-r,-.046,.36,.241,.374,.219},{r,-.046,.36,.241,.374,.219});
        loft(sweep,iron,{-r,-.088,1.21,.167,1.162,.237},{-fx,-.105,1.272,.162,1.231,.253});
        loft(sweep,iron,{-fx,-.105,1.272,.162,1.231,.253},{r,-.112,.936,.154,.932,.114});
        box(seat,trim,{0,.442,.271},{width-.14,.134,.461});
        box(seat,warm,{0,.336,.167},{width-.174,.029,.03});
        box(seat,waterglass,{-.123*r,1.318,.067},{width*.757,1.028,.116});
        box(seat,gunmetal,{-.154*r,1.704,.146},{width*.723,.396,.063});
        sign(seat,place,{-.154*r,1.704,.185},width*.633,.271);
        for(double q:{-.83,-.317,.305,.83}){
            box(seat,trim,{q*r,.542,.328},{.042,.277,.303});
            box(seat,iron,{q*r,.664,.343},{.068,.06,.36});
        }
    }
    // A sweep is a solid, occupied slice through different storeys of
    // the same building. The 256 tag orders the aperture chart along X.
    void gallery(const Axes& a,int mat,double x,double y,double z,
                 double h,double d,double x1,double y1,double z1,double h1,double d1,
                 double rounding,unsigned address){
        const int before=identity;
        identity=65536+int(address&65535u);
        loft({a.base,a.z,a.y,a.x},mat,{x,z,y,d*.5,h*.5,rounding},
                                     {x1,z1,y1,d1*.5,h1*.5,rounding});
        parts.back().origin=float(0x400000u|((address*17u&127u)<<12)|(3<<9)|256|236);
        identity=before;
    }
    void dispatchCourt(const Axes& a,int side){
        // Eight joined occupied clerestory bays. All rise from the same
        // stepped pressure bulkhead. Their alternating terrace setbacks
        // keep the existing three doors and centre walk unobstructed.
        double hand=double(side);
        for(int i=0;i<8;i++){
            const double x=hand*(6.55+i*10.24),x1=x+hand*10.24;
            const double arc=.43+1.63*(side>0);
            auto crown=[&](double k){return 9.31+4.42*std::cos(.586*k+arc)+
                         6.39*std::sin(3.14159265358979*(k+.3)/8.71);};
            const double p=crown(i),q=crown(i+1);
            // Public counter and secure gallery above the ticket desks.
            gallery(a,waterglass,x,2.38,-28.94,4.81,31.9,x1,2.38,-28.94,4.81,31.9,.05,4874+side);
            gallery(a,iron,x,4.797,-28.89,.333,32.426,x1,4.797,-28.89,.333,32.426,.032,4875);
            gallery(a,i%3==0?limestone:meeting,x,4.78+.5*p,-30.33-.124*p,p,30.77,
                              x1,4.78+.5*q,-30.33-.124*q,q,30.77,.174,2681+(i/3)+side);
            gallery(a,gunmetal,x,4.91+p,-30.33-.124*p,.578,30.827,
                              x1,4.91+q,-30.33-.124*q,.578,30.827,.112,2810+side);
            gallery(a,iron,x,5.08+p,-30.345-.124*p,.332,28.49,
                         x1,5.08+q,-30.345-.124*q,.332,28.49,.051,2810+side);
            if(i%3==2){
                auto duct=a.shift({(x+x1)*.5,0,-34});
                double y=4.83+.5*(p+q);
                chamfer(duct,gunmetal,y-2.57,y+1.644,6.1,10.15,.42,.841,.92);
                for(double s:{-1.,1.})drum(duct.shift({s*1.391,0,0}),vent,y+1.54,.777,1.24,2.247);
            }
        }
        // Cut stone wayfinding pylons stand on the plaza, aligned to
        // the adjacent ticket offices. The 7 m crosswalk is left open.
        for(int j:{0,1,2}){
            const auto directory=a.shift({side*(12.5+j*28.),0,10.61});
            double w=j==0?6.7:3.37;
            chamfer(directory,basalt,-.032,4.819,w,1.75,.24,.897,.54);
            box(directory,gunmetal,{0,2.989,.667},{w*.904,2.76,.234});
            sign(directory,j==0?quay:side<0?gate01:gate03,{0,3.719,.802},w*.81,.714);
            sign(directory,j==0?arrivals:departures,{0,2.517,.805},w*.72,.491);
            box(directory,warm,{0,4.19,.792},{w*.778,.032,.048});
            box(directory,iron,{0,.512,.81},{w*.94,.331,.197});
            for(double f:{-1.,1.})box(directory,iron,{w*.461*f,3.307,.615},{.087,2.131,.332});
        }
        // Terminal pressure doors occupy the same door stops as the traffic graph.
        for(int x:{24,51,83}){
            auto lock=a.shift({side*double(x),0,-13.07});
            hatch(lock,x==24?market:x==51?departures:coffee);
        }
        for(double x:{14.,35.,62.,73.}){
            auto waiting=a.shift({x*side,0,3.18});
            bench(waiting);bench(waiting.shift({0,0,-1.23}).yaw(.5*tau));
            auto glass=waiting.shift({0,0,-.596});
            box(glass,gunmetal,{0,.51,0},{4.24,1.02,.131});
            box(glass,bronze,{0,1.064,0},{4.38,.096,.17});
        }
        // Long-range transit ticketing. Recessed scanner, glowing panel,
        // standing-height shelf, curb and shielded cable trunk.
        for(double x:{27.,47.,69.})for(int j=0;j<3;j++){
            auto desk=a.shift({x*side+(j-1)*1.23,0,-7.2});
            box(desk,iron,{0,.109,0},{.728,.218,.574});
            box(desk,enameled,{0,.612,0},{.565,1.,.352});
            box(desk,gunmetal,{0,.722,.179},{.36,.097,.061});
            box(desk,saffron,{0,.301,.214},{.574,.086,.091});
            box(desk,iron,{0,1.085,.083},{.648,.067,.513});
            auto screen=desk.shift({0,1.377,0}).pitch(-.234);
            box(screen,gunmetal,{0,0,0},{.636,.474,.119});
            box(screen,waterglass,{0,0,.064},{.556,.392,.019});
            sign(screen,transit,{0,.067,.084},.479,.108);
            box(screen,cool,{0,-.043,.089},{.367,.017,.024});
            box(screen,warm,{.064,-.127,.089},{.248,.012,.018});
        }
    }
    void terminal(){
        identity=17;
        const auto a=districtAxes({0,0,234});
        box(a,footway,{0,-3.501,31},{232,7.,125});
        box(a,gunmetal,{0,-11.,31},{226,8.3,124});
        chamfer(a.shift({0,0,31}),iron,-41,-15,181,96,.214,1.22,1.21);
        box(a,footway,{0,-1.521,-89},{21,3.04,133});
        box(a,highway,{-16,-1.511,-109},{12,3,84});
        box(a,enameled,{-8,-6.11,-96},{33,6.41,128});
        for(int s:{-1,1}){
            box(a,railing,{s*10.4,1.06,-89},{.115,.1,133.});
        }
        for(int s:{-1,1}){
            dispatchCourt(a,s);
            auto deck=a.shift({s*62.,0,52});
            for(int j=0;j<3;j++){
                auto unit=deck.shift({s*17.*j,0,0});
                box(unit,gunmetal,{0,.142,0},{11.91,.263,2.4});
                box(unit,limestone,{0,.661,0},{11.63,.93,2.19});
                box(unit,iron,{0,1.3,0},{11.43,.34,2.03});
                box(unit,atrium,{0,2.36,0},{11.1,1.912,1.97});
                box(unit,enameled,{0,3.407,0},{11.543,.176,2.23});
                for(double x:{-5.,-2.5,0.,2.5,5.})box(unit,iron,{x,2.413,0},{.108,2.16,2.058});
            }
            boardwalk(a.shift({s*55.101,0,93.05}),48,2.262);
        }
        // Faint floor terminals and boardwalks align each boarding line.
        for(int i=0;i<2;i++){
            int side=i?1:-1;
            for(double x:{3.51,4.21})
                box(a,bronze,{side*x,.006,24},{.124,.016,55});
            for(int j=0;j<7;j++){
                double z=j*4.29+18.74;
                box(a,saffron,{side*3.86,.017,z},{.479,.026,1.93});
                box(a,bronze,{side*3.86,.017,z+.976},{.479,.023,.34});
            }
        }
        for(auto& q:site::apron){
            const auto h=districtAxes(metres(q.at));
            box(h,footway,{0,-2.4,0},{64,4.8,64});
            chamfer(h,basalt,-21.,-4.8,50,53,.28,1.24,1.17);
            drum(h,tarmac,.015,.03,24,24);
            for(int j=0;j<20;j++){
                double x=25.3*std::cos(j*tau/20),z=25.3*std::sin(j*tau/20);
                box(h,(j%5)?cool:warm,{x,.183,z},{.18,.357,.18});
            }
            drum(h,bronze,-21.6,1.4,19.,19.);
            drum(h,iron,-23.7,3.9,17.,17.);
        }
    }
};
}
#include "habitat-haven.hpp"
#include "habitat-complex.hpp"
namespace peri::metropolis {
struct City:Waterfront {
    yard::SunField broad;
    yard::umbra::Table occult;
    yard::paths::Tree mesh;
    Causeway avenue;
    colonies::sight::Index visible;
    IN_TOWN explicit City(bool coast=false,int world=1)
#ifdef PART_TOWN
    {
        if(world==2){
            frontier::Ravel kit;
            kit.build();
            parts=std::move(kit.parts);
            if(::ephemeris::enabled()){avenue.install(*this,world);mesh.build(parts,true);visible.build(parts);return;}
            broad.light=colonies::lotLocal(world,Pt{-.82,.34,-.085}.unit());
            broad.a=alongY.cp(broad.light).unit();broad.b=broad.light.cp(broad.a);
            if(yard::paths::active())mesh.build(parts,true);
            if(yard::umbra::active())occult.build(parts,{broad.a,broad.b,broad.light,{0,0,0}},1856,1.96,2.4);
            else broad.build(parts,{0,0,0},3072,.93);
            for(unsigned j=0;j<broad.rows.size();j++)broad.batch(parts,j);
            return;
        }
        if(coast){
            parts.reserve(35400);
            harbor();
            if(::ephemeris::enabled()){avenue.install(*this,world);mesh.build(parts,true);visible.build(parts);return;}
            broad.light=colonies::coastLocal(Pt{-.82,.34,-.085}.unit());
            broad.a=alongY.cp(broad.light).unit();broad.b=broad.light.cp(broad.a);
            if(yard::paths::active())mesh.build(parts,true);
            if(yard::umbra::active())occult.build(parts,{broad.a,broad.b,broad.light,{-192,0,-184}},1856,1.856,2.4);
            else broad.build(parts,{-192,0,-184},3072,1.22);
            for(unsigned j=0;j<broad.rows.size();j++)broad.batch(parts,j);
            return;
        }
        parts.reserve(31200);
        for(auto& q:site::blocks)matrix(q);
        for(int i=0;i<8;i++)suspension(i);
        infrastructure();
        for(Key k=0;k<std::size(site::areas);k++)develop(k);
        terminal();
        colonies::Workshop industry;
        industry.fixed();
        industrial(industry);
        if(::ephemeris::enabled()){avenue.install(*this,world);mesh.build(parts,true);visible.build(parts);return;}
        broad.light=colonies::local(Pt{-.82,.34,-.085}.unit());
        broad.a=alongY.cp(broad.light).unit();broad.b=broad.light.cp(broad.a);
        if(yard::paths::active())mesh.build(parts,true);
        if(yard::umbra::active())occult.build(parts,{broad.a,broad.b,broad.light,{0,0,-521}},2192,3.54,3.75);
        else broad.build(parts,{0,0,-521},3072,.435);
        for(unsigned j=0;j<broad.rows.size();j++)broad.batch(parts,j);
    }
#else
    ;
#endif
    static const City& get(bool coast=false,int world=1){
        if(world==2){static const City c(false,2);return c;}
        if(coast){static const City h(true,0);return h;}
        static const City c;return c;
    }
};
}
