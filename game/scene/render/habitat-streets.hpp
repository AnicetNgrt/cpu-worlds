#pragma once
#include "habitat-fleet.hpp"
namespace peri::metropolis {
struct Streets:Fleet {
    // The local lift well is fixed in the street plan. Occupancy comes
    // from the sampled simulation, so all stripe workers put the moving
    // floor exactly beneath the same pair of boots.
    struct Lift {
        Axes ground;
        double height=-1,ceiling=12.;
    };
    std::vector<Lift> lifts;
    void seaside(Pt eye,double time){
        for(auto& q:civic::haven::platforms){
            const auto v=metres(civic::haven::stops[q.low].p);
            if((eye-v).size()<420.)lifts.push_back({Axes{v},-1.,19.-v.y});
        }
        ship::foreground(*this,eye,time);
    }
    void rider(const Actor& actor){
        if(actor.kind!=civic::Kind::Person)return;
        Pt p=metres(actor.p);
        for(auto& lift:lifts){
            Pt r=p-lift.ground.base;
            if(r.y<.028||r.y>lift.ceiling+.01||r.x*r.x+r.z*r.z>.702*.702)continue;
            lift.height=std::max(lift.height,std::min(r.y,lift.ceiling));
        }
    }
    void cages(){
        for(auto& car:lifts){
            auto a=car.ground.shift({0,std::max(0.,car.height),0});
            box(a,iron,{0,-.126,0},{2.153,.243,2.117});
            box(a,footway,{0,-.026,0},{2.01,.052,2.029});
            box(a,bronze,{0,.017,-.968},{2.018,.034,.084});
            box(a,basalt,{0,2.484,0},{2.122,.158,2.172});
            box(a,warm,{0,2.394,0},{1.285,.027,1.392});
            for(double x:{-1.,1.}){
                shaft(a,iron,{x*.977,-.109,.924},{x*.977,2.38,.924},.049);
                shaft(a,bronze,{x*.994,.882,.944},{x*.994,.882,-.924},.032);
                shaft(a,gunmetal,{x*1.058,-.192,.21},{x*1.058,2.491,.21},.062);
            }
            shaft(a,bronze,{-.961,.891,.941},{.961,.891,.941},.028);
        }
    }

    // At walking distances the pressure seals, transport furniture and
    // service gaskets are real solids. The large building remains unchanged.
    void arcade(Key i,double range){
        const auto& q=site::areas[i];
        if(q.district>=8)return;
        const auto& design=site::details[i];
        const auto& g=site::districts[q.district];
        const auto ground=districtAxes(metres(q.centre),g.yaw+(design.face<0?tau*.5:0));
        const auto front=ground.shift({0,0,.5*q.depth});
        const bool living=q.use==Use::Home||q.use==Use::Hotel;
        identity=61+seed(i,15)%131;
        const int cap=design.style%3==0?limestone:design.style%3==1?iron:bronze;
        const double w=q.width,d=q.depth,h=q.height;
        if(range<194.){
            Legend word=q.use==Use::Shop?market:q.use==Use::Clinic?clinic:
                         living?entry:q.use==Use::Office?exchange:q.use==Use::School?hall:
                         g.character==3?freight:service;
            hatch(front,word,living);
            // Slotted drainage channel and tactile clearance strip in front of the seal.
            box(front,iron,{0,.016,1.56},{7.26,.031,.173});
            box(front,paving,{0,.014,2.1},{4.78,.036,.473});
            if(q.use==Use::Garden){
                for(double s:{-1.,1.}){
                    bench(front.shift({s*6,0,1.46}));
                    box(front,limestone,{s*11.21,.437,.76},{3.74,.896,.881});
                    box(front,moss,{s*11.21,.968,.76},{3.41,.217,.694});
                }
                return;
            }
            if(g.character==3)return;
            int n=std::max(3,int(w/7.42));
            for(int j=0;j<=n;j++){
                double x=(j/double(n)-.5)*(w-2.21);
                if(std::abs(x)<2.)continue;
                box(front,cap,{x,2.561,.163},{.28,5.12,.748});
                box(front,iron,{x,.58,.21},{.391,1.124,.835});
                box(front,enameled,{x,4.939,.272},{.8,.687,.944});
                if(range<94.){
                    shaft(front,bronze,{x+.161,1.126,.223},{x+.161,4.72,.223},.049);
                    box(front,cool,{x,3.682,.596},{.06,1.7,.071});
                }
            }
            box(front,iron,{0,.276,0},{w,.552,.21});
            box(front,bronze,{0,4.791,.36},{w-.51,.149,.21});
            if(!living){
                for(int s:{-1,1}){
                    const double x=w*.265*s;
                    sign(front,(i+s)%3?market:coffee,{x,3.517,.563},5.04,.783);
                    box(front,iron,{x,4.091,.621},{6.393,.16,2.37});
                    box(front,warm,{x,3.976,1.771},{5.981,.079,.081});
                }
            }else{
                sign(front,static_cast<Legend>(gate01+(i%4)),{3.71,2.29,.138},1.881,.485);
                box(front,gunmetal,{-2.601,.873,.44},{.33,1.737,.292});
                box(front,cool,{-2.601,1.136,.604},{.17,.142,.037});
            }
            if(range<81.){
                for(double s:{-1.,1.}){
                    auto flank=ground.shift({s*.5*w,0,0}).yaw(s*tau*.25);
                    int n=std::max(2,int(d/4.4));
                    for(int j=0;j<=n;j++){
                        double x=(j/double(n)-.5)*(d-.88);
                        box(flank,iron,{x,2.532,-.21},{.163,5.16,.482});
                        box(flank,bronze,{x,2.532,.051},{.077,5.096,.046});
                    }
                    box(flank,gunmetal,{0,.491,-.059},{d,.981,.281});
                    box(flank,bronze,{0,.983,.121},{d,.069,.061});
                    box(flank,iron,{0,4.276,.116},{d,.182,.763});
                    box(flank,cool,{0,4.144,.437},{d,.034,.037});
                }
            }
        }
        if(range>779||q.use==Use::Garden||g.character>=3)return;
        double pitch=living?3.3:4.2;
        const int style=design.style;
        const int layer=(style%3==0?3:2);
        // Fire-break terraces terminate the rainscreen. Their projection
        // follows the same floor pitch as the interior and structural core.
        auto facades=[&](Axes a,double width,double H,int variant){
            bool stepped=H>67.;
            int pattern=variant%6;
            double width0=width-.9,d0=d-.9;
            double width1=stepped?.78*width0:width0,d1=stepped?.87*d0:d0;
            double dx=stepped?(variant&1?.43:-.43)*(width0-width1):0.;
            double dz=stepped?-.41*(d0-d1):0.;
            double split=5.4+pitch*std::floor((H-5.4)*(.48+.056*pattern)/pitch);
            for(int floor=1;5.4+floor*pitch<H-.4;floor++){
                const double level=5.4+floor*pitch;
                bool top=stepped&&level>=split-.01;
                auto piece=top?a.shift({dx,0,dz}):a;
                const double horizontal=top?width1:width0,depth=top?d1:d0;
                if(living&&floor%layer==1){
                    double x=(variant&1?-.169:.169)*horizontal;
                    double w=horizontal*.53;
                    box(piece,limestone,{x,level,.5*depth+.537},{w,.277,1.28});
                    box(piece,waterglass,{x,level+.59,.5*depth+1.14},{w,.962,.095});
                    box(piece,bronze,{x,level+1.103,.5*depth+1.14},{w,.081,.132});
                    if(range<221.){
                        for(int k=-3;k<=3;k++)
                            box(piece,enameled,{x+w*k/7.,level+.534,.5*depth+1.14},{.073,1.101,.142});
                    }
                }else if(!living&&floor%4==0){
                    box(piece,cap,{0,level,0},{horizontal+.89,.38,depth+.72});
                    box(piece,iron,{0,level-.31,0},{horizontal+.46,.257,depth+.46});
                }
                if(range<177.){
                    box(piece,cap,{0,level+.047,-.5*depth},{horizontal+.11,.283,.473});
                    if(variant%4==0)box(piece,cap,{0,level+.047,.5*depth},{horizontal+.11,.283,.394});
                }
            }
            auto beam=[&](double boxWidth,double boxDepth,Axes main,double y,double high){
                if(high-y<.43)return;
                int steps=std::max(2,int(boxWidth/7.7));
                double center=.5*(high+y);
                if(variant%3!=1)for(int k=0;k<=steps;k++){
                    double x=(k/double(steps)-.5)*(boxWidth-1.42);
                    box(main,cap,{x,center,.5*boxDepth+.193},{.374,high-y,.613});
                    if(range<137.)box(main,bronze,{x,center,.5*boxDepth+.529},{.177,high-y,.168});
                }
                if(variant%2==0){
                    for(double x:{-.5*boxWidth,.5*boxWidth}){
                        for(int j=-1;j<=1;j++)
                            box(main,cap,{x,center,j*boxDepth*.37},{.753,high-y,.383});
                    }
                }
            };
            beam(width0,d0,a,5.51,stepped?split:H);
            if(stepped)beam(width1,d1,a.shift({dx,0,dz}),split,H);
        };
        if((style==2||style==5||style==10)&&w>42){
            facades(ground.shift({-.25*w,0,0}),.471*w,h,style);
            double split=5.4+pitch*std::max(1.,std::floor(.72*(h-5.4)/pitch));
            facades(ground.shift({.25*w,0,0}),.471*w,split,(style+1)%12);
        }else facades(ground,w,h,style);
    }
    void arterial(const site::Road& segment,double range){
        auto a=street(segment.u,segment.v);
        const double l=(where(segment.v)-where(segment.u)).size();
        identity=17+seed(segment.u,3)%91;
        for(double side:{-1.,1.}){
            box(a,limestone,{side*5.87,.059,l*.5},{.38,.127,l-24.});
            box(a,gunmetal,{side*5.66,.018,l*.5},{.212,.019,l-24.});
            auto post=a.shift({side*6.86,0,13.43});
            if(range<159.){
                shaft(post,iron,{0,0,0},{0,4.76,0},.081);
                shaft(post,enameled,{0,.2,0},{0,1.12,0},.116);
                box(post,gunmetal,{0,3.98,0},{.53,1.416,.41});
                auto glass=post.yaw(side<0?0:tau*.5);
                for(int s=-1;s<=1;s++){
                    auto led=glass.shift({0,3.996+.397*s,.25});
                    axial(led,seal,-.043,.061,.163);
                    axial(led,s==1?stop:visor,.057,.089,.129);
                }
            }
            for(int j=0;j<3;j++){
                if(side<0&&j!=1)continue;
                double z=18.41+j*(l-36.)*.5;
                auto p=a.shift({side*7.766,0,z});
                shaft(p,gunmetal,{0,0,0},{0,1.02,0},.146);
                shaft(p,iron,{0,1.02,0},{0,6.987,0},.091);
                Pt end{-side*2.35,7.88,0};
                shaft(p,limestone,{0,6.743,0},end,.078);
                box(p,iron,end,{1.27,.31,.397});
                box(p,warm,{end.x,7.72,0},{1.17,.071,.32});
                if(range<137.){
                    box(p,iron,{side*.523,5.171,0},{1.03,2.127,.102});
                    box(p,side>0?patina:brick,{side*.52,5.169,.067},{.968,2.023,.047});
                    box(p,enameled,{side*.52,5.8,.124},{.97,.16,.029});
                    sign(p,segment.district>3?storage:tramway,{side*.52,5.41,.148},.89,.279);
                }
            }
            if(range<144.){
                for(int k=0;k<8;k++){
                    auto curb=a.shift({side*6.74,0,20.78+k*(l-39.)/7});
                    shaft(curb,iron,{0,0,0},{0,.897,0},.093);
                    shaft(curb,saffron,{0,.623,0},{0,.781,0},.098);
                    shaft(curb,enameled,{0,.89,0},{0,.941,0},.098);
                }
            }
        }
    }
    void surroundings(Pt eye,double time){
        for(Key i=0;i<std::size(site::areas);i++){
            const auto& q=site::areas[i];
            Pt r=metres(q.centre)-eye;
            r.y+=.5*q.height;
            r.y=std::max(0.,std::abs(r.y)-q.height*.5);
            if(r.dp(r)>780.*780.)continue;
            arcade(i,r.size());
        }
        for(const auto& edge:site::roads){
            Pt r=(where(edge.u)+where(edge.v))*.5-eye;
            if(r.dp(r)<275.*275.)arterial(edge,r.size());
        }
        for(auto& k:site::platforms){
            Pt at=where(k.track);
            if((at-eye).size()>164.)continue;
            for(int side:{-1,1}){
                auto p=districtAxes(at,site::districts[k.district].yaw+(side<0?.5*tau:0.));
                // The departure signs and seats now belong to the solid
                // platform in Corpus. Only the paving is drawn up close.
                box(p,saffron,{0,.013,3.65},{37.864,.022,.248});
                for(int j=0;j<80;j++)box(p,brick,{.447*(j-40),.018,3.65},{.042,.022,.261});
                auto lift=p.shift({9.6*side,-12.,9.6});
                lifts.push_back({lift});
                for(double y:{2.71,14.71}){
                    sign(lift,metropolis::lift,{0,y,-1.514},1.42,.271);
                    box(lift,gunmetal,{1.44,y-1.534,-1.509},{.233,.561,.097});
                    box(lift,cool,{1.44,y-1.517,-1.572},{.102,.097,.038});
                }
                for(double x:{-1.38,1.38})shaft(lift,bronze,{x,0,1.145},{x,15.31,1.145},.048);
            }
        }
    }
};
}
