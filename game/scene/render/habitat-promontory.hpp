#pragma once
#include "habitat-planting.hpp"
#include "habitat-terraces.hpp"

namespace peri::metropolis::architecture {
    // Grow on the actual upper surface of an occupied room. A service
    // path runs along the inner face. The outer fifteen percent is clear
    // below the rim so vines can descend without growing through a wall.
    inline void BlockPlan::garden(double x,double z,double y,double w,double d,double air,
                                  unsigned key,double trail) {
        static const bool enabled=[](){
            const char* e="1";
            return !e||std::atoi(e)>0;
        }();
        w=std::min({w,X-std::abs(x)-.042,23.72});
        d=std::min({d,Z-std::abs(z)-.042,6.17});
        double room=std::min(air,H-y-.036);
        if(!enabled||w<.44||d<.33||room<.62)return;
        double drop=std::min({trail,y-.121,7.83});
        double floor=y+std::min({.82,.149*room,.259+.27*d});
        double lip=z+(drop>.17?.7:.97)*d;
        C top{x,.5*(lip+z-d),floor,w,.5*(lip-z+d)};
        C foot{x,top.z,y-.137,w*.887,top.rz*.897};
        if(sealed){
            cut(clay,foot,top,.158);
            if(b.level>=2){
                box(trim,x,lip-.071,floor-.083,.823*w,.113,floor-.015);
                if(w>1.3)
                    box(shade,x,lip-.15-.066*d,y-.05,.719*w,.183+.057*d,y+.022);
            }
            // Exterior soil cannot survive on the other worlds. Air and
            // water reclamation beds occupy insulated light collectors.
            double cap=floor+std::min({room-(floor-y),.531+1.12*d,4.14});
            C pod{x,top.z,floor-.053,.911*w,.831*top.rz};
            bulb(skylight,pod,at(pod,cap),1.,.139,.464);
            if(b.level>1){
                double r=std::min(.12,.109*top.rz);
                box(trim,x,top.z,cap-.111,.115*w,r,cap+.022);
            }
            return;
        }
        // Each run has a working section between the upstand and its
        // overflow. Water first settles in the lowest uncovered cell.
        // Narrow shoulders have one shared porous core. A broader garden
        // grows from split ledges at different elevations on that core.
        double middle=.5*(z-d+lip),deep=.5*(lip-z+d);
        double side=u(key+11)<.5?-1.:1.;
        double stock=.24*use.residents+.17*use.service+.27*wet+.31*u(key+2);
        double rise=floor-y;
        unsigned level=b.level;
        auto& kit=b.out;
        bool divide=w>2.91&&deep>.581&&stock>.36;
        unsigned count=divide?(w>9.6&&u(key+3)>.447?3:2):1;
        double cap=std::min({room,.913+4.16*d,2.4+5.9*wet+1.73*u(key)+
                             std::min(7.14,.347*w+.533*d)});
        if(count>1){
            // A single load-bearing service main joins the root cells
            // above the roof membrane. Return and flow are separated.
            double bore=std::min(.122,.196*rise);
            box(iron,x,middle-.343*deep,y-.084,.831*w,bore,y+.307*rise);
            if(level>1)box(trim,x,middle-.343*deep+.942*bore,y+.071*rise,
                               .891*w,.273*bore,y+.261*rise);
        }
        double cursor=-w;
        for(unsigned j=0;j<count;++j){
            unsigned k=key+293*j;
            double end=j+1==count?w:w*((2.*(j+1)-count+.227*vary(k+7))/count);
            double radius=.5*(end-cursor)-.028;
            double axis=x+side*.5*(cursor+end);
            cursor=end;
            bool intake=count>1&&j==0&&wet>.318&&u(key+4)>.36;
            bool rounded=intake||(!trail&&u(k+28)>.376)||(j+1<count&&u(k+18)>.442);
            double soil=y+rise*(intake?.372:j+1==count?1.:.565+.349*u(k+6));
            double r=deep*(rounded?.824+.121*u(k+8):.921+.079*u(k+9));
            double centre=lip-r;
            double clearance=cap-(soil-y)-.051;
            if(rounded){
                kit.profile(b.a,intake?trim:clay,{axis,y-.097,centre},{axis,soil,centre},
                            radius,r,.771+.196*u(k+22),1.,.092);
            }else{
                cut(clay,{axis,centre,y-.117,radius*(.769+.181*u(k+3)),r*.802},
                         {axis,centre,soil,radius,r},.176+.097*u(k+5));
            }
            if(intake){
                kit.profile(b.a,obsidian,{axis,soil-.071,centre},{axis,soil+.021,centre},
                            .883*radius,.862*r,.92,1.,.043);
                kit.parts.back().origin=float(0x560000u|(b.pick(k)&65535u))+.5f;
                if(level){
                    auto bed=b.a.shift({axis-.451*side*radius,soil+.008,centre});
                    kit.profile(bed,moss,{0,-.061,0},{0,.017,0},.386*radius,.594*r,.981,1.,.059);
                    kit.parts.back().origin=yard::arboretum::RootZone::ground(b.pick(k+31),.93);
                    yard::arboretum::plant(kit,bed.shift({0,.014,0}),
                        {.561*radius,std::min(1.54,clearance),.694*r},b.pick(k+23),
                        std::max(0,int(level)-2),wet,use.exposed,0.,yard::arboretum::Habitat::tide);
                }
                continue;
            }
            if(level){
                kit.profile(b.a,moss,{axis,soil-.027,centre},{axis,soil+.023,centre},
                            .938*radius,.919*r,.981,.957,.043);
                kit.parts.back().origin=yard::arboretum::RootZone::ground(b.pick(k+19),wet);
                if(level>=2&&!rounded){
                    box(trim,axis,lip-.058,soil-.084,.873*radius,.081,soil-.022);
                    box(trim,axis,centre-.93*r,y-.038,.921*radius,
                        std::min(.091,.123*r),soil+.037);
                }
            }
            // Leave all terminal leaders in the cut. The hanging portion
            // is measured from the real outward edge, never from a box
            // behind the gutter. A circular basin keeps its full coping.
            double edge=rounded?0.:std::max(0.,drop-.063);
            double depth=rounded?.531*r:edge>.17?r/.85:.921*r;
            double width=rounded?.68*radius:.892*radius;
            double z0=edge>.17?lip-.7*depth:centre;
            if(clearance<.123||width<.116||depth<.102)continue;
            auto zone=yard::arboretum::RootZone::section(soil-y,deep/std::max(r,.1),
                                    use.service,use.exposed,wet);
            auto at=b.a.shift({axis,soil,z0});
            yard::arboretum::Copse crop{kit,at,width,clearance,depth,b.pick(k),int(level),
                                         zone.supply,use.exposed,edge};
            crop.orchard(zone.medium,stock>.726?2:0);
        }
    }
    // At the foot of a large return the ground-floor shops share a
    // second address above the door. Deep reading bays face the street.
    // The projected reveal follows the realised grade and shear of the
    // pier, so a balcony here cannot obstruct the entrance below.
    inline void BlockPlan::veranda(C a,C c,double side,unsigned key){
        double height=std::min(c.y-a.y-.284,step+.269);
        if(height<2.82)return;
        C top=mix(a,c,height/(c.y-a.y));
        double face=std::max(a.z+a.rz,top.z+top.rz);
        // Successive returns have distinct street projections.
        // Leave the depth of a complete cap and its drip bead.
        double room=Z-face-.181-.047*bearing;
        double width=std::min(a.rx,top.rx)*.731-.5*std::abs(a.x-top.x);
        if(width<1.38||room<.263)return;
        double span=.5*(a.x+top.x);
        int n=std::clamp(int(width/4.83+.591),1,7);
        double w=width/n-.172;
        // Sit each veranda above its own support plate. At a
        // stepped intersection the two sill returns remain separate.
        double foot=base+.171+.016*bearing;
        // Recess the room behind the vertical return. The daylight
        // bank may be 13.9 percent narrower, and its bevel takes a
        // further bite from the corner at the end of the sill.
        double back=std::min(a.z+.741*a.rz,top.z+.741*top.rz)-.414;
        for(int i=0;i<n;++i){
            double x=span+side*width*((2.*i+1.)/n-1.);
            double edge=face+std::min(room,.68+1.836*u(key+5*i+2));
            double z=.5*(edge+back),d=.5*(edge-back);
            double high=top.y-.311*u(key+5*i+3);
            // A wide lintel becomes an outdoor landing. Occasional
            // planting gets its own soil depth and clearance overhead.
            box(use.shift>.4?meeting:residence,x,z,foot,w,d,high);
            if(b.level<2)continue;
            box(clay,x,z,foot-.137,w+.079,d+.079,foot+.116);
            box(trim,x,z,high-.155,w+.107,d+.089,high+.057);
            if((i==n/2||i%3==2)&&high< H-1.6&&edge-face>1.09){
                double r=.46*(edge-face);
                garden(x,edge-.7*r,high+.05,w*.783,r,4.73,key+371+i,1.64);
            }
            if(b.level<3)continue;
            if(edge-face>.417)downlight(x,edge-.117,foot-.137,.84*w);
            double rail=foot+1.032;
            if(w>2.317){
                box(railing,x,edge+.017,foot+.071,w,.023,rail);
                box(trim,x,edge+.045,rail-.026,w+.04,.057,rail+.023);
            }
            int panes=std::clamp(int(1.34*w+.4),2,8);
            for(int j=0;j<=panes;++j){
                double k=x+w*(2.*j/panes-1.);
                bool end=j==0||j==panes;
                double reach=end?.137:.074;
                box(end?clay:shade,k,edge,foot+.097,end?.102:.039,reach,high-.087);
                if(b.level==4&&end)
                    box(trim,k,edge+reach-.006,foot+.169,.071,.024,high-.201);
            }
            if(b.level<4)continue;
            double head=high-.843;
            box(shade,x,edge,head,w+.042,.085,head+.067);
            if(u(key+5*i+4)<.423){
                double k=x+side*.678*w;
                for(int l=1;l<6;++l){
                    double y=blend(head+.107,high-.149,l/6.);
                    box(trim,k,edge,y-.019,.291*w,.114,y+.019);
                }
            }
        }
    }
struct Promontory:BlockPlan {
    using BlockPlan::BlockPlan;
#include "habitat-conservatory.hpp"
    void furniture(double x,double z,double y,double w,double d,unsigned key){
        if(b.level<3||w<1.38||d<.74||H-y<1.49)return;
        // A 440 mm seat at the sheltered edge of the path. Timber is
        // exposed only outdoors on the habitable world.
        double length=std::min(.86*w,1.08+u(key)*.641);
        box(shade,x,z-.038,y-.064,length*.83,.179,y+.369);
        box(sealed?clay:heartwood,x,z,y+.368,length,.26,y+.447);
        box(sealed?clay:heartwood,x,z-.197,y+.439,length-.021,.059,y+.837);
        if(b.level<4)return;
        for(int s:{-1,1}){
            double j=x+s*(length-.092);
            box(trim,j,z,y+.432,.043,.194,y+.629);
            box(trim,j,z+.031,y+.621,.051,.23,y+.664);
        }
        downlight(x,z+.202,y+.368,length*.687);
    }
    // A leeward garden and outlook occupy the terrace left by a setback.
    // The guard follows the straight chord between the chamfered corners.
    void outlook(C t,double room,double side,unsigned key,double drop=0.) {
        if(room<1.08||t.rx<1.3||t.rz<.954)return;
        double x=t.x-side*t.rx*.183;
        double w=t.rx*(.537+.164*u(key+9));
        double d=std::min(t.rz*(.324+.207*wet),5.961);
        double lip=t.z+.917*t.rz;
        double z=lip-d*(drop>.17?.7:1.);
        garden(x,z,t.y,w,d,room,key,drop);
        if(t.rz>2.42*d+1.57)
            furniture(x,lip-2*d-1.21,t.y,w,1.,key+13);
        if(b.level<2||H-t.y<1.12)return;
        double rail=.712*t.rx;
        // A metal nosing with a shoulder-height glass windbreak. Both
        // stand on the glazed room below the outlook.
        const double inner=z-d-.083;
        box(railing,x,inner,t.y-.131,rail,.019,t.y+.982);
        box(trim,x,inner,t.y+.976,rail+.019,.047,t.y+1.047);
        if(b.level>=3){
            int n=std::clamp(int(1.91*rail/2.63),2,11);
            for(int i=0;i<=n;++i)
                box(trim,x+rail*(2.*i/n-1.),inner,t.y-.091,.021,.045,t.y+.99);
        }
    }
    // An inhabited forward room carries a garden. Its sloping outer
    // walls follow the retaining section and its rear wall abuts the
    // principal house. The garden occupies only the exposed front.
    void forecourt(C a,C c,double side,unsigned key,int glass=-1){
        fit(a,c);
        if(c.y<=a.y+.32)return;
        wing(a,c,side,key+31,glass<0?galleria:glass,clay,.058);
        outlook(c,H-c.y,side,key,.369*(c.y-a.y));
    }
    // Common rooms push through the outer skin at transfers between
    // service zones. They are deep enough to occupy. The orchard above
    // the glazing sits in direct contact with its host, even at level 0.
    void orchard(C wall,double side,unsigned key,double air=18.){
        double w=std::min({.796*wall.rx,23.6,X-std::abs(wall.x)-.27});
        double front=wall.z+.897*wall.rz;
        double outside=std::min(Z-.267,front+std::min(16.32,.561*wall.rz+3.18));
        double path=outside-front;
        double room=std::min(H-wall.y,air);
        double height=std::min(wall.y-base,(1.+std::floor(.47+path*.168))*step);
        if(w<1.78||path<2.34||height<2.66||room<2.54)return;
        double deep=std::min(.39*wall.rz+1.7,8.17);
        double tail=front-deep;
        double z=.5*(tail+outside),d=.5*(outside-tail);
        double x=wall.x-side*w*.039;
        // Bridge the room to its host with a recessed threshold.
        // The entire garden and its seat remain on the same roof.
        C top{x,z,wall.y-.193,w,d};
        C foot{x+side*.07*w,z-.236*d,std::max(base+.207,wall.y-height),.831*w,.82*d};
        fit(foot,top);
        double chord=.893*top.rx;
        // The lower edge falls further back than the canopy. Its deep
        // chamfer leaves an occupied overlook along the open flank.
        cut(residence,foot,top,.174);
        double delta=std::min(.83,.103*height);
        C sill=mix(foot,top,.36*delta/height);
        if(b.level>=2)
            cut(clay,{foot.x,foot.z,foot.y-.08,foot.rx,foot.rz},
                     {sill.x,sill.z,sill.y,1.012*sill.rx,sill.rz+.087},.171);
        C heel=mix(foot,top,.089),end=top;
        heel.x+=side*.793*heel.rx;end.x+=side*.793*end.rx;
        heel.rx*=.236;end.rx*=.236;
        heel.rz*=1.061;end.rz*=1.061;
        end.y-=.097;
        cut(shell,heel,end,.239);
        double length=std::min(6.11,.424*path);
        double edge=top.z+top.rz;
        double seat=top.x-side*.151*chord;
        garden(seat,edge-.7*length,top.y,.734*chord,length,room,key,.681*height);
        if(b.level>=2){
            double lip=top.y-.12;
            box(trim,seat,edge-.071,lip,chord*.874,.19,top.y+.034);
            downlight(seat,edge+.059,lip,chord*.719);
            double guard=edge-1.7*length-.11;
            box(railing,seat,guard,top.y-.006,.858*chord,.026,top.y+.997);
            box(trim,seat,guard,top.y+.969,.859*chord,.049,top.y+1.047);
            if(b.level>=3&&path>3.74){
                furniture(seat,edge-1.7*length-.641,top.y,.826*chord,.972,key+16);
                reveal(foot,top,side,key+23);
            }
        }
    }
    // Slopes meet over an offset daylight opening. The opening is real
    // air, maintained from page zero through the glass and light passes.
    // The outer edges are apartments, the reveals are winter gardens.
    void aperture(){
        double s=hand;
        double sill=floor(.131+.103*u(45));
        double shoulder=floor(.668+.127*u(46));
        double mid=blend(sill,shoulder,.398+.203*u(47));
        double gap=.244+.167*fold;
        double drift=.127*vary(48);
        double depth=.493+.183*district(6);
        forecourt(lot(0,-.013,base,.89,.837),lot(0,.021,sill,.81,.851),s,2041);
        for(int i:{-1,1}){
            double dir=s*i;
            double offset=dir*.042;
            double width=.249+.052*u(54+i);
            double bend=mid+i*(shoulder-sill)*.092*fold;
            C a=lot(dir*.431+drift,-.074,sill-.122,.367,depth);
            C k=lot(dir*(gap+width)+.341*drift,offset,bend,width,depth*.894);
            C r=lot(dir*.257-drift,-.061,shoulder,.274,.83*depth);
            wing(a,k,dir,2181+61*i,pane,i>0?shell:clay);
            wing(at(k,k.y-.093),r,dir,2319+61*i,vertical,i>0?shell:clay);
            if(i>0||span>86.)orchard(k,dir,7840+i*131,(shoulder-k.y)*.761);
            // Outer shoulders vary independently in height. Their oblique
            // return closes the pressure envelope seen from the harbour.
            double high=i>0?floor(.892):blend(mid,shoulder,.193+.483*u(57));
            C foot=lot(dir*.674,-.28,base,.216,.639);
            C tip=lot(dir*(.529+.11*u(65+i)),-.237,high,.104,.329);
            riser(i>0?shell:trim,foot,tip,.337,dir,18199+i);
            if(b.level){
                C q=foot,p=tip;
                q.x+=dir*.136*X;p.x+=dir*.051*X;
                q.rx*=.351;p.rx*=.37;
                q.rz*=.949;p.rz*=.781;
                cut(vertical,q,p,.086,.061,.084);
            }
        }
        // The two halves converge into one wind-scooped ridge above
        // the opening. The top has a lower sunward lip and a tall prow.
        C a=lot(-drift,-.075,shoulder-.19,.573,.531);
        double ridge=.76+.13*fold;
        C k=lot(s*.102,-.17,blend(shoulder,H,ridge),.441,.434);
        wing(a,k,s,2401,meeting);
        // The top storeys leave a garden on the lee side of the crown.
        C foot=lot(s*.259,-.236,k.y-.11,.259,.372);
        C tip=lot(s*.291,-.307,H,.173,.261);
        riser(shell,foot,tip,.231,s,18293);
        C light=lot(-s*.076,-.131,k.y-.143,.172,.274);
        bulb(atrium,light,lot(-.124*s,-.168,blend(k.y,H,.676),0,0),.971,.217,.163);
        if(H>94.)orchard(k,s,7885);
    }
    // A chain of swept wings faces the prevailing wind. Each wing is
    // independently grounded. Shorter inhabited buttresses leave tall
    // vertical fissures, visible with the sun behind the building.
    void headland(){
        double s=hand;
        double ridge=.207+.287*u(129);
        double lean=.159+.163*fold;
        double height=floor(.573+.112*u(120));
        C a=lot(s*.268,-.149,base,.591,.712);
        C c=lot(s*(ridge-.11),-.213,height,.383,.63);
        C tip=lot(s*ridge,-.384,H,.114,.203);
        wing(a,c,s,3031,vertical);
        wing(at(c,height-.174),tip,s,3071,atrium,clay);
        orchard(c,s,8119,span*.217);
        // Heel and prow travel in different directions. The dwelling
        // between them has its own recessed front and maintenance walk.
        C root=lot(-s*.483,-.103,base,.407,.624);
        C peak=lot(s*(lean-.159),-.324,floor(.669+.182*u(125)),.133,.399);
        if(std::abs(peak.y-height)<.112)peak.y-=.214;
        wing(root,peak,-s,3119);
        if(H>81.)orchard(mix(root,peak,.73),-s,8133);
        C fang=lot(s*.728,-.29,base,.171,.621);
        C brink=lot(s*(ridge+.14),-.183,floor(.826),.057,.196);
        riser(shell,fang,brink,.261,s,18437);
        if(b.level>0){
            fang.x+=.057*s*X;brink.x+=.022*s*X;
            fang.rx*=.261;brink.rx*=.56;
            fang.z+=.17*Z;brink.z+=.07*Z;
            cut(trim,fang,brink,.124,.092,.147);
        }
        auto fore=lot(-.01*s,.559,base,.715,.391);
        auto top=lot(-.113*s,.587,floor(.17+.134*u(155)),.613,.319);
        forecourt(fore,top,-s,3263,meeting);
        if(H>73.&&X>12.){
            C lo=lot(-s*.541,.141,base,.353,.579);
            C hi=lot(-s*.399,.193,floor(.374+.126*fold),.264,.393);
            forecourt(lo,hi,-s,3377,residence);
        }
    }
    // Fit a rear reading room to the exact pressure curve. The section
    // of a profile at t is an ellipse with both radii scaled by the
    // square root of its normalised quadratic. The transfer at the waist
    // has a deep outlook facing away from the principal street.
    void lantern(C spine,C tip,double bulge,double side){
        if(span<11.38||spine.rx<3.36)return;
        const auto before=b.a;
        b.a=b.a.yaw(Builder::pi);
        const double lo=.97*.97,hi=.113*.113;
        auto curve=[&](double t){return blend(lo,hi,t)+4.*bulge*t*(1.-t);};
        const double peak=curve(std::clamp(.5+(hi-lo)/(8.*bulge),0.,1.));
        auto room=[&](double t,double turn){
            double r=std::sqrt(curve(t)/peak);
            C p=mix(spine,tip,t);
            double x=-p.x+side*turn*r*spine.rx;
            double z=-p.z+.831*r*spine.rz;
            return C{x,z,p.y,.518*r*spine.rx,.319*r*spine.rz};
        };
        C a=room(.039,.072),m=room(.419+.117*u(77),-.203);
        C c=room(.866+.047*fold,.161);
        if(span>38.){
            wing(a,m,side,3513,meeting,trim);
            wing(at(m,m.y-.146),c,-side,3757,vertical,clay);
            orchard(m,side,8532,.793*(c.y-m.y));
        }else{
            cut(residence,a,m,.271);
            cut(meeting,at(m,m.y-.091),c,.314);
        }
        b.a=before;
    }
    // A curving atrium is enclosed by pressure shells at unequal heights.
    // They split vertically, forming a sheltered cleft on the inner side.
    void conservatory(){
        double s=hand;
        double u0=.311+.142*fold;
        double head=floor(.61+.211*u(81));
        double knee=blend(base,head,.43+.198*u(82));
        double bend=.067+.171*u(83);
        C spine=lot(s*.121,-.362,base,.617,.526);
        C tip=lot(s*(u0-.119),-.159,H,.137,.2);
        double bulge=.262+.273*fold;
        bulb(shell,spine,tip,.97,.113,bulge);
        lantern(spine,tip,bulge,s);
        C glass=lot(-s*.193,-.014,base,.641,.687);
        C high=lot(-s*.089,-.159,floor(.896),.169,.223);
        bulb(atrium,glass,high,.756,.323,.431);
        for(int i:{-1,1}){
            double dir=s*i;
            double h=i>0?floor(.937):head;
            if(std::abs(h-high.y)<.141)h-=.223;
            double x=dir*(.519+.101*u(98+i));
            double z=i>0?-.062:-.207;
            C a=lot(x,z,base,.357,.667);
            C c=lot(dir*(.384+.109*u(93+i)),z-bend,h,0,0);
            bulb(i>0?clay:shell,a,c,.936,.18+.29*u(90+i),.183+.29*fold);
            C p=lot(x-dir*.063,z+.118,base,.279,.651);
            C q=lot(c.x/X-dir*.036,z-.023,blend(base,h,.893),0,0);
            bulb(i>0?pane:lounge,p,q,.93,.49,.263);
            if(h-base>22.){
                C perch=mix(p,q,i>0?.671:.487);
                perch.rx=p.rx;perch.rz=p.rz*.84;
                orchard(perch,dir,8575+i*113);
            }
            if(b.level){
                C foot=lot(x+dir*.196,z+.049,base+.073,.137,.537);
                C brow=lot(c.x/X+dir*.073,c.z/Z+.043,h-.13,0,0);
                bulb(trim,foot,brow,.881,.23,.179);
            }
            if(span>29.&&X>7.23){
                // A slender common stair lights the otherwise blind flank.
                // Its sill rises from the workshops beneath the dwelling.
                C heel=lot(x+dir*.154,z-.131,base+.181,.216,.447);
                C crest=lot(c.x/X+dir*.047,c.z/Z-.071,blend(base,h,.93),0,0);
                bulb(i>0?meeting:vertical,heel,crest,.891,.217,.289);
            }
            C foot=lot(dir*.436,.497,base,.383,.386);
            C lip=lot(dir*.372,.552,i>0?knee:blend(base,knee,.597),.337,.352);
            forecourt(foot,lip,dir,4017+67*i);
        }
    }
    // Two steep inhabited escarpments step away from a central square.
    // On the narrow flank the court is open all the way to the sky.
    void court(){
        double s=hand;
        double gap=.176+.174*district(34);
        double ridge=floor(.734+.139*u(300));
        C root=lot(.037*s,-.487,base,.821,.419);
        C crest=lot(.128*s,-.558,ridge,.626,.341);
        wing(root,crest,-s,4375,meeting);
        for(int i:{-1,1}){
            double dir=s*i;
            double w=(.924-gap)*.5;
            double x=dir*(gap+w);
            double h=i>0?H:floor(.416+.271*u(371));
            // Opposite wings step down toward the light. The low roof
            // still needs its own storey when two rounded heights meet.
            if(i<0&&h==ridge)h-=step;
            C a=lot(x,.082,base,w,.631);
            C k=lot(x-dir*.124,-.18,h,w*(.491+.311*fold),.34);
            wing(a,k,dir,4534+61*i,i>0?pane:residence,i>0?shell:clay);
            if(h-base>41.&&i>0)orchard(mix(a,k,.741),dir,8293);
            if(h-base>4.67){
                double height=blend(base,h,.325+.129*u(392+i));
                C lo=lot(x,.482,base,.953*w,.471);
                C hi=lot(x-dir*.033,.551,height,.81*w,.351);
                forecourt(lo,hi,dir,4691+113*i,pane);
            }
        }
        double space=.5*(street+.039*Z);
        double d=std::min(.24*Z,.521*space);
        garden(0,space,base,.829*gap*X,d,std::min(ridge-base,11.3),4829);
        if(space>d+1.64)furniture(0,space-d-.72,base,.781*gap*X,.77,4879);
        // In the absence of an atmosphere the atrium is sealed, with a
        // glazed shell covering the public machinery at its lower end.
        if(sealed){
            C p=lot(0,.231,base,gap+.078,.441);
            bulb(atrium,p,lot(0,-.031,blend(base,ridge,.637),0,0),.987,.363,.24);
        }
    }
    // A village steps diagonally across the lot. Every terrace is the
    // usable top of the dwelling immediately below it. A clear path runs
    // across each landing between the continuous side core and the homes.
    void hillside(){
        const double s=hand;
        int n=std::clamp(int(span/(step*(1.63+1.64*district(11)))+.67),2,5);
        n=std::min(n,std::max(2,int(1.27*Z/2.91)));
        double end=.754+.126*u(565),retreat=.879+.282*u(221);
        double core=.627+.106*u(193);
        C heel=lot(s*core,-.213,base,.209,.631);
        C summit=lot(s*(core-.196),-.447,H,.116,.281);
        riser(shell,heel,summit,.287,s,18511);
        C neck=lot(s*(core-.118),-.143,base,.112,.643);
        bulb(vertical,neck,lot(s*(core-.21),-.386,base+.97*span,0,0),.929,.401,.092);
        double centre=-s*.131;
        for(int i=0;i<n;++i){
            double t=double(i)/n,r=double(i+1)/n;
            double y=base+t*span,h=base+r*span;
            if(i+1==n)h-=std::min(.361*(h-y),.147*span);
            double edge=end-t*retreat;
            double land=-.849+.137*t;
            double x=centre+.256*s*t+.071*vary(239+i);
            double w=.737-.183*t;
            C a=lot(x,.5*(edge+land),i?y-.181:y,w,.5*(edge-land));
            C c=lot(x+.035*s,.5*(edge+land)-.014,h,.957*w,.493*(edge-land));
            fit(a,c);
            wing(a,c,(i&1)?s:-s,5501+i*251,i%3?pane:residence,i%3?shell:clay);
            double free=std::min(.38*c.rz,.429*Z*retreat/n);
            double z=c.z+.915*c.rz-.7*free;
            if(i<2||i+1==n){
                double shift=.183*s+.116*std::sin(5.41*t+u(251));
                garden(c.x+shift*c.rx,z,h,.477*c.rx,free,H-h,5702+i*239,
                       std::min(h-y,.687*step));
            }
            if(b.level>=2&&H-h>1.17){
                double rim=(i<2||i+1==n)?z-free-.082:c.z+.893*c.rz;
                box(railing,c.x,rim,h-.132,.77*c.rx,.027,h+.911);
                box(trim,c.x,rim,h+.899,.77*c.rx+.033,.047,h+.984);
                if(b.level>=3&&free>1.39)
                    furniture(c.x-.427*s*c.rx,rim-.881,h,.191*c.rx,.78,6000+i);
            }
            if(i+1==n){
                C l=lot(x,-.499,h-.143,w*.769,.206);
                C p=lot(x+.149*s,-.548,H,w*.302,.137);
                riser(trim,l,p,.31,s,18631,0.,.174);
            }
        }
    }
    // Workshops, packing houses and assembly halls have two working
    // elevations. The deep, enclosed end carries the stair, access
    // bridge and filtered intakes. Daylight enters through high monitors
    // over the work areas. The low wet edge is a shared recovery bed.
#include "habitat-manufactory.hpp"
    void precinct(){
        if(manufactory())return;
        const double s=hand;
        const double sun=b.a.x.z>.0?1.:-1.;
        const double weather=.41*district(317)+.376*use.exposed+.214*u(274);
        const double spacing=10.4+5.73*district(16)+6.1*use.shift;
        int n=std::clamp(int(1.87*X/spacing+.673),1,4);
        double width=.917*X/n;
        double rear=.344+.073*fold;
        C a=lot(0.,-.897+rear,base,.909,rear);
        C c=lot(.109*s,-.584,H,.683+.111*wet,.211+.071*u(321));
        wing(a,c,s,6327,use.shift>.44?vertical:meeting);
        // All heads use the same working floor and solar orientation,
        // with different monitor sections for crops, kilns and workshops.
        for(int i=0;i<n;++i){
            unsigned key=65413+137*i;
            double x=(2.*i+1.-n)*width;
            double reach=.613+.146*u(key+1);
            double z=(.083+.093*vary(key+2))*Z;
            double d=reach*Z;
            double w=.93*width;
            double high=base+span*(.667+.219*u(key+3));
            double room=high-base;
            double hood=std::min(room*(.327+.126*use.exposed),3.72+.123*w);
            double beam=high-hood;
            double start=base+.038+.017*i;
            bool circle=(sealed&&u(key+4)<.721)||weather<.284;
            C floor{x,z,start,w,d};
            C sill{x+s*.031*w,z-.117*d,beam,.93*w,.947*d};
            C footing=at(floor,base-.027-.013*i);
            int glass=i==n-1?galleria:use.shift>.491?vertical:meeting;
            // Keep the glazed workrooms seated in the common plinth.
            cut(glass,footing,sill,.191);
            C lip=at(sill,beam+.117);
            lip.rx*=1.059;lip.rz*=1.047;
            C heel=at(sill,beam-.173);
            heel.rx*=1.032;heel.rz*=1.021;
            cut(i%2?clay:trim,heel,lip,.172);
            double end=high-.183;
            double roof=sill.z+.073*d;
            double shift=sun*(.364+.238*weather);
            if(circle){
                // The internal pressure sleeve returns into a continuous
                // ring on the roof. A glazed oculus caps the vessel.
                C round{x,roof,beam+.039,.877*w,.81*d};
                C peak{x+.161*s*w,roof-.087*d,end,0,0};
                bulb(i%2?clay:shell,round,peak,.933,.638,.126);
                C window{x+.161*s*w,roof-.087*d,end-.117,.51*w,.504*d};
                bulb(skylight,window,at(window,high),.976,.694,.072);
            }else{
                // Opposed wall pitches leave the high face open to
                // indirect light. The screen at its foot drains toward
                // the collector. No outside beam supports a loose roof.
                C skirt{x,roof,beam+.061,.846*w,.826*d};
                C fold{x+shift*w,roof-.083*d,end,.239*w,.722*d};
                cut(i%2?shell:clay,skirt,fold,.131);
                C glass0=skirt,glass1=fold;
                glass0.x+=sun*.346*w;glass0.rx=.554*w;
                glass1.x+=sun*.112*w;glass1.rx=.179*w;
                glass0.rz*=.763;glass1.rz*=.733;
                glass0.y+=.023;glass1.y-=.051;
                cut(skylight,glass0,glass1,.091);
                C spine=at(fold,end-.062);
                spine.rx*=1.141;spine.rz*=1.031;
                C hat=at(fold,high);
                hat.rx*=.911;hat.rz*=.973;
                cut(trim,spine,hat,.229);
                if(b.level>1){
                    int screens=std::clamp(int(1.43*d/(3.14+u(key+6))),2,9);
                    for(int j=0;j<=screens;++j){
                        double t=(2.*j/screens-1.)*.931;
                        C lo=glass0,hi=glass1;
                        lo.z+=t*lo.rz;hi.z+=t*hi.rz;
                        lo.x+=sun*lo.rx;hi.x+=sun*hi.rx;
                        lo.rz=hi.rz=.077;
                        lo.rx=.174;hi.rx=.102;
                        lo.y-=.048;hi.y+=.061;
                        cut(j==0||j==screens?trim:shade,lo,hi,.19);
                    }
                }
            }
            // A low public projection draws circulation out of the
            // process aisle. Its roof carries a real water reserve.
            double counter=std::min(beam-.193,base+.443*room);
            C loading{x,.643*Z,base+.116+.017*i,.813*w,.289*Z};
            C landing{x-s*.089*w,.676*Z,counter,.717*w,.227*Z};
            if(counter>loading.y+.457){
                cut(i==0?galleria:pane,loading,landing,.19);
                if(i==0||i+1==n)
                    garden(landing.x,.824*Z,counter,.621*w,.094*Z,
                           high-counter-.156,key+37,.346*(counter-base));
                if(b.level>1){
                    C top=landing;top.rx+=.093;top.rz+=.172;
                    cut(trim,at(top,counter-.173),at(top,counter+.043),.183);
                    if(b.level>2)downlight(landing.x,.903*Z+.071,counter-.173,.512*w);
                }
            }
            if(!b.level)continue;
            double sillWidth=std::min(.081*w,.541);
            C pier{x-s*.799*w,z,base+.108+.011*i,sillWidth,.946*d};
            C top{x-s*.731*w,sill.z,beam-.04,sillWidth*.881,.963*d};
            cut(i%2?trim:clay,pier,top,.114);
            if(b.level>1){
                double length=.644*d;
                double sign=circle?s:sun;
                C gutter{x-sign*.81*w,roof,beam+.074,.107*w,length};
                C trough=at(gutter,beam+.251);
                trough.rx*=.883;
                cut(shade,gutter,trough,.143);
                if(b.level>2){
                    for(int j:{-1,1}){
                        double end=gutter.z+j*.817*length;
                        box(trim,gutter.x,end,beam+.177,.093*w,.053,beam+.283);
                    }
                }
            }
        }
    }

    // On very small plots the upper floor is a pair of rooms around a
    // winter garden or an offset maisonette with a private front yard.
    // A raised ridge frees the low side for daylight and water storage.
    void row(){
        double s=hand;
        double edge=.18+.239*fold;
        double z=.5*(edge-.884),d=.5*(edge+.884);
        double lower=blend(base,H,.537+.159*u(411));
        if(u(347)<.43){
            C a=lot(s*.143,z,base,.773,d);
            C t=lot(s*.215,z-.097,H,.497,.381);
            wing(a,t,s,7267);
            C j=lot(-s*.473,-.136,base,.397,.669);
            bulb(clay,j,lot(-s*.327,-.237,blend(lower,H,.67),0,0),.968,.649,.178);
        }else{
            C l=lot(-s*.114,z,base,.77,d);
            C h=lot(s*.009,z-.114,H,.593,.59*d);
            wing(l,h,-s,7307);
            C j=lot(s*.622,-.187,base,.271,.674);
            C k=lot(s*.497,-.326,blend(lower,H,.64),.134,.539);
            cut(clay,j,k,.203);
        }
        double x=.112*vary(454);
        C bottom=lot(x,.469,base,.691,.411);
        C top=lot(x-s*.062,.494,lower,.592,.347);
        forecourt(bottom,top,-s,7447,residence);
    }
    // Change the chart for one wing. Fit the full oriented rectangle
    // inside the parcel before any details are laid out. Local and city
    // pages therefore cut the same diagonal even at a shared boundary.
    template<class Build>
    void angled(double x,double z,double w,double d,double turn,Build build){
        double width=w*X,depth=d*Z;
        double c=std::abs(std::cos(turn)),s=std::abs(std::sin(turn));
        double scale=std::min({1.,X*(1.-std::abs(x))/(c*width+s*depth),
                                  Z*(1.-std::abs(z))/(s*width+c*depth)});
        const auto before=b.a;
        double fullX=X,fullZ=Z;
        b.a=b.a.shift({x*X,0.,z*Z}).yaw(turn);
        X=b.X=width*scale;Z=b.Z=depth*scale;
        build();
        X=b.X=fullX;Z=b.Z=fullZ;b.a=before;
    }
    // A public staircase in plan. The two houses turn their long walls
    // toward a common lane, closing only at the upwind end. Slow changes
    // in the valley width make alternating pockets of trees and light.
    void fan(){
        double s=hand;
        double swing=.207+.311*fold;
        double spine=floor(.576+.263*u(851));
        C core=lot(.05*s,-.491,base,.736,.434);
        C top=lot(.181*s,-.559,spine,.541,.287);
        wing(core,top,-s,9011,vertical);
        for(int i:{-1,1}){
            double dir=s*i;
            double high=i>0?H:floor(.532+.261*u(833));
            if(std::abs(high-spine)<.112)high-=.216;
            double theta=dir*swing*(.713+.421*u(861+i));
            double x=dir*(.393+.051*vary(869+i));
            angled(x,.023,.386,.929,theta,[&](){
                C a=lot(0,-.02,base,.939,.88);
                C knee=lot(-dir*.049,.135,blend(base,high,.541+.211*u(835+i)),.827,.737);
                C tip=lot(dir*.21,-.117,high,.522,.617);
                wing(a,knee,dir,9113+71*i,pane,i>0?shell:clay);
                wing(at(knee,knee.y-.181),tip,dir,9321+67*i,meeting,i>0?clay:shell);
                if(knee.y-base>8.6){
                    C fore=mix(a,knee,.872);
                    fore.z-=.21*Z;
                    orchard(fore,dir,9519+89*i);
                }else if(i<0)outlook(tip,H-tip.y,dir,9641);
            });
        }
        // At the toe of the lane the protected side opens into a
        // communal orchard. The centre of the passage stays unobstructed.
        double d=std::min(.2*Z,.241*(street+.16*Z));
        garden(-.071*s*X,street-d,base,.177*X,d,spine-base,9781);
        furniture(.075*s*X,street-2.41*d,base,.151*X,.84,9813);
    }
    // Alternating neighbourhoods wrap an inhabited stair. Each arc of
    // the turn is an entire house with an undercut heel and a broad
    // sunny shoulder. The next contains a sheltered pocket on its roof.
    void spiral(){
        double s=hand;
        double freedom=std::min(1.,1.31*std::min(X/Z,Z/X));
        double phase=.714*freedom*vary(1011);
        double turn=(.621+.363*district(73))*freedom;
        double shoulder=floor(.80+.116*u(1077));
        C core=lot(-s*.041,-.164,base,.657,.693);
        C summit=lot(s*.113,-.217,H,.299,.341);
        wing(core,summit,s,9971,meeting);
        C low=lot(-s*.326,-.137,base,.327,.61);
        C high=lot(-s*.173,-.243,blend(shoulder,H,.687),0,0);
        bulb(vertical,low,high,.987,.526,.144);
        int n=std::clamp(int(1.79+span/(step*7.7)),2,6);
        auto landing=[&](int i){
            double t=double(i)/n;
            if(i&&i<n)t+=.179*vary(1121+i)/n;
            return blend(base,shoulder,t);
        };
        for(int i=0;i<n;++i){
            double t=double(i)/n;
            double phi=phase+s*(t-.333)*turn*3.22;
            double y=landing(i);
            double h=landing(i+1);
            double orbit=.214+.094*std::sin(3.14159265359*t);
            double x=orbit*std::sin(phi),z=orbit*std::cos(phi);
            double width=.913-.174*t,depth=.798-.116*t;
            angled(x,z,width,depth,phi,[&](){
                C heel=lot(-s*.137,-.127,i?y-.089:y,.861,.819);
                C lip=lot(s*.057,.091,h,.901,.827);
                int coat=(i%3)==1?clay:shell;
                if(i&&(i+b.program)%3==0){
                    C curved=lot(-s*.151,-.11,heel.y,.831,.79);
                    bulb(residence,curved,lip,.72,.993,.197);
                    C jamb=lot(s*.621,-.266,heel.y,.247,.611);
                    C peak=lot(.639*s,.11,h,.163,.481);
                    riser(coat,jamb,peak,.281,s,19197+i,.036,.13);
                }else wing(heel,lip,s,10201+257*i,i%2?meeting:residence,coat);
                if(i==0||i==n-1||(n>3&&i==2)){
                    double avail=i==n-1?H-h:h-y;
                    double d=std::min({.18*Z,5.63,.402*avail});
                    double end=.824*Z;
                    garden(-s*.096*X,end-.7*d,h,.482*X,d,avail,10543+251*i,.521*(h-y));
                }
            });
        }
        // The tall side of the final stair shields a broad observatory.
        C seed=lot(.063*s,-.027,shoulder-.484,.521,.478);
        C peak=lot(.191*s,-.113,blend(shoulder,H,.74),0,0);
        bulb(atrium,seed,peak,.799,.739,.24);
    }
    void grow(){
        plinth();
        if(yard::planting::Survey::possible(b.lot)){
            auto& gardens=yard::planting::Survey::get(b.lot,&use);
            if(gardens.count){
                // Reserve the entire garden before solving even the
                // oblique wings. No later form can fill the clear walk.
                double full=Z,face=street,rear=back;
                auto initial=b.a;
                double inset=.5*gardens.setback;
                Z=b.Z=full-inset;
                b.a=b.a.shift({0,0,-inset});
                street=std::min(.951*Z,street+inset);
                back+=inset;
                house();
                Z=b.Z=full;street=face;back=rear;b.a=initial;
                conservatory(gardens);
                return;
            }
        }
        house();
    }
    // A leeward pair. The two houses have different service heights.
    // Shared floors meet in the saddle, leaving a continuous air path
    // above the street hall and a second one above the public garden.
    // All the links are inside one owner's bearing and pressure boundary.
    void saddle(){
        double s=hand;
        double lower=floor(.124+.116*u(12143));
        double ridge=floor(.683+.192*district(136));
        double waist=floor(.391+.116*u(12151));
        double air=.147+.128*use.exposed+.067*u(12162);
        double run=.401+.131*district(161);
        double crossing=blend(lower,waist,.478);
        for(int i:{-1,1}){
            double side=i*s;
            bool high=i>0;
            double shoulder=high?floor(.802+.084*fold):ridge;
            double spread=(.936-air)*.5;
            double forward=high?-.163:.081;
            double fall=high?.087:.243;
            C a=lot(side*.458,forward,base,.434,.721);
            C k=lot(side*(spread+air),forward+.073,waist,spread,.628);
            C p=lot(side*(.619-fall),forward-.096,shoulder,.289,.421);
            wing(a,k,side,12247+31*i,high?meeting:pane,high?shell:clay);
            wing(at(k,waist-.131),p,side,12311+29*i,high?vertical:lounge,trim);
            // The higher lift continues to the windward crown. At the
            // low end a winter room and its water store share the roof.
            if(high){
                C c=lot(s*.487,-.087,H,.203,.287);
                riser(clay,at(p,shoulder-.211),c,.377,s,12677);
                C heel=lot(s*.401,.138,shoulder-.276,.216,.233);
                C tip=lot(s*.526,.018,blend(shoulder,H,.768),0,0);
                bulb(atrium,heel,tip,.817,.517,.312);
            }else{
                double rise=std::min({(H-shoulder)*.627,6.*step,.81*p.rx});
                C seed{p.x+.074*side*p.rx,p.z-.176*p.rz,p.y-.133,.813*p.rx,.708*p.rz};
                if(rise>1.46)bulb(skylight,seed,at(seed,shoulder+rise),.958,.347,.218);
                if(H-shoulder>4.18)orchard(p,side,12603);
            }
            // Unequal buttresses at the ends. Their outer walls face
            // the morning and evening sun across the neighbouring lots.
            C west=lot(side*.674,forward-.31,base,.229,.339);
            C east=lot(side*.668,forward-.237,blend(crossing,shoulder,run),.129,.241);
            riser(trim,west,east,.232,side,12817+32*i,.207,.138);
        }
        C a=lot(.019*s,-.013,base,.864,.874);
        C k=lot(-.033*s,-.043,lower,.789,.747);
        forecourt(a,k,-s,13021,galleria);
        // The crossover carries a street face on both sides. One
        // elevation goes out to a planted terrace, the other recesses
        // into a two-storey reading room behind the solar cut-off.
        auto link=[&](double centre,double width,double side,int rank,unsigned key){
            double rise=std::min(.126*span,(1.+rank)*step);
            double f=centre+.43*rise;
            double l=centre-.57*rise;
            double chord=.691+.081*use.exchange;
            C root=lot(-side*.087,-.071,l,chord*.786,width*.741);
            C sill=lot(-side*.016,.021,l+rise*.229,chord,width*.917);
            C top=lot(side*.024,.089,f,chord*.966,width);
            cut(clay,root,sill,.281);
            cut(rank>1?atrium:galleria,at(sill,sill.y-.139),top,.178);
            double d=std::min(5.32,.419*top.rz);
            double w=std::min(.859*air*X,17.92);
            double axis=top.x+.069*w*side;
            double edge=top.z+.958*top.rz;
            if(d>.531&&w>.81&&rise>3.32)
                garden(axis,edge-.731*d,f,w,d,std::min(.137*span,H-f),key,.681*rise);
            if(!b.level)return;
            C rim=top;
            rim.rz+=.229;rim.rx+=.109;
            cut(trim,at(rim,f-.372),at(rim,f-.041),.13);
            if(b.level>1){
                reveal(at(sill,sill.y+.064),at(top,f-.057),side,key+112);
                double outer=root.z+.811*root.rz;
                double length=.626*root.rx;
                downlight(root.x,outer,l,length);
                if(d>1.346&&w>1.411){
                    double end=edge-1.771*d;
                    box(railing,axis,end,f-.013,w*.939,.021,f+.983);
                    box(trim,axis,end,f+.941,w*.957,.068,f+1.018);
                }
            }
        };
        link(waist,.421+.079*district(128),s,2,13107);
        if(span>142.&&ridge-waist>46.&&u(13146)<.61)
            link(blend(waist,ridge,.698),.274,-s,1,13241);
    }

    // A sheltered harbour grows around a pressure trunk. Closed stacks
    // use short equalisation floors, wet stacks open onto a cistern.
    // The two radii are governed by a continuous quadratic skin. Each
    // change in diameter is carried by the throat of the next collar.
    void calyx(){
        double s=hand;
        double height=span/step,wetness=sealed?0.:wet;
        int n=std::clamp(int(1.717+height/(7.3+4.1*district(144))),2,6);
        double crown=floor(.76+.103*u(13801));
        int courses=std::max(n,int(std::round((crown-base)/step)));
        auto landing=[&](int i){
            if(i<=0)return base;
            if(i>=n)return crown;
            return base+step*std::round(courses*(i+.128*vary(13861+i))/n);
        };
        // One closed vertical route carries the pressure doors and
        // keeps the galleries in contact down to the transfer slab.
        C root=lot(.163*s,-.183,base,.468,.535);
        C top=lot(.147*s,-.189,blend(crown,H,.721),0,0);
        bulb(vertical,root,top,.913,.483,.246);
        C wall=lot(.536*s,-.247,base,.235,.414);
        C head=lot(.41*s,-.093,blend(crown,H,.461),.184,.293);
        riser(shell,wall,head,.325,s,14111,.146);
        double lean=.153*vary(13984);
        double dial=1.167+1.513*district(141);
        for(int i=0;i<n;++i){
            unsigned key=14671+157*i;
            double t=double(i)/n;
            double angle=dial*(1.71*t-.489)+lean;
            double sweep=.16+.041*wetness;
            double x=-s*(.077+sweep*std::cos(angle));
            double z=-.029+sweep*std::sin(angle);
            double y=landing(i),h=landing(i+1);
            double height=h-y;
            double heel=std::min(.211*height,.617*step);
            double neck=std::min(.179*height,.492*step);
            double w=.942-.249*t-.079*u(key+5);
            double d=.931-.117*t-.088*u(key+7);
            double swell=.227+.142*fold+.113*u(key+11);
            double shift=.026+.073*std::sin(angle);
            C bottom=lot(x,z,i?y-.181:y+.108,w,d);
            C brow=lot(x+shift,z-.063,h-neck,0,0);
            fit(bottom,brow);
            C heel0=bottom;
            heel0.y=y+heel;
            int panel=i==0?galleria:sealed?meeting:i%2?residence:waterglass;
            bulb(panel,heel0,brow,.73+.107*u(key+4),.789+.141*u(key+91),swell);
            // The broad suspended floor fits inside the curved glass.
            // Deep stepped returns shade the lower winter rooms.
            C t0=at(bottom,y+heel+.237);
            bulb(i%2?clay:trim,bottom,t0,.559,.869,.117);
            C cap={brow.x,brow.z,h-neck-.11,.936*bottom.rx,.936*bottom.rz};
            C high=at(cap,h);
            bulb(i%2?trim:clay,cap,high,.987,.757,.111);
            // The side court closes back onto the pressure trunk.
            C a=lot(.31*s,.13,y+.221,.226,.423);
            C c=lot(.416*s,.237,h-.189,.231,.341);
            if(i==0||i+1==n)cut(pane,a,c,.314,.048,.077);
            if(!b.level)continue;
            double over=std::min(.259,.143*height);
            C lower=at(heel0,heel0.y-.057);
            lower.rx*=.911;lower.rz*=.911;
            bulb(trim,lower,at(lower,lower.y+over),.866,.949,.103);
            if(b.level<2)continue;
            // Each rib follows the same centre displacement as the
            // glazed course. Its chord cuts the opening near the poles.
            int seams=std::clamp(int(2.121+std::min(bottom.rx,bottom.rz)/3.917),3,9);
            for(int j=0;j<seams;j++){
                double a=(j+.281+lean)*2.*Builder::pi/seams;
                double x=.847*bottom.rx*std::cos(a),z=.847*bottom.rz*std::sin(a);
                double r=std::min(.513,.131+.373*fold);
                C heel={heel0.x+x*.893,heel0.z+z*.893,heel0.y-.112,r,r};
                C peak={brow.x+x*.946,brow.z+z*.946,brow.y+.117,r,r};
                cut(j%3?trim:shell,heel,peak,.37);
            }
            if(b.level>2&&height>14.26){
                C ring=mix(heel0,brow,.443);
                ring.rx=bottom.rx;ring.rz=bottom.rz;
                bulb(shade,ring,at(ring,ring.y+.191),.994,.986,.103);
            }
        }
        // At the last collar the pressure trunk broadens into the sky
        // room. A separate service chamber sits low on the lee side.
        C lip=lot(.071*s,-.132,crown-.133,.519,.587);
        C crest=lot(.167*s,-.284,H,0,0);
        bulb(atrium,lip,crest,.763,.319,.394);
        double lower=floor(.224+.129*use.exchange);
        C front=lot(-.097*s,.463,base,.721,.438);
        C sill=lot(-.171*s,.527,lower,.667,.336);
        forecourt(front,sill,-s,15797,lounge);
    }

    // Two-sided courtyard housing. Every housing group has a sunny
    // terrace, with a second smaller group facing the opposite street.
    // Rain runs down the protected shear wall to the working garden.
    void rainCourt(){
        double s=hand;
        double leave=.211+.132*fold;
        double reach=.429+.133*use.residents;
        double shaft=.629+.097*use.service;
        double crest=floor(.681+.17*u(17219));
        C a=lot(s*shaft,-.117,base,.233,.621);
        C t=lot(s*(shaft-.152),-.196,H,.207,.381);
        riser(shell,a,t,.327,s,17101,.21);
        C low=lot(s*(shaft-.191),-.073,base,.236,.718);
        C high=lot(s*(shaft-.162),-.143,blend(crest,H,.591),.196,.517);
        bulb(vertical,low,high,.943,.661,.143);
        double width=.696+.082*district(144);
        int n=std::clamp(int(1.569+span/(step*(2.84+2.25*district(147)))),2,5);
        auto ledge=[&](int i){
            if(i<=0)return base;
            if(i>=n)return crest;
            return blend(base,crest,(i+.131*vary(17321+i))/n);
        };
        auto outward=[&](int j){return .91-leave*(double(j)/n);};
        auto along=[&](int j,double weight){
            double edge=outward(j);
            double bright=weight>0?.926:reach;
            return bright*edge;
        };
        for(int i=0;i<n;++i){
            unsigned key=17431+137*i;
            double aspect=(i&1)?-1.:1.;
            double front=along(i,aspect);
            double rear=-along(i,-aspect);
            double y=ledge(i),h=ledge(i+1);
            double zone=(h-y);
            double skirt=std::min(.246*zone,.931);
            double x=-s*(.147-.093*i/n+.047*vary(key));
            double f=width*(1.-.089*i/n),z=.5*(front+rear),d=.5*(front-rear);
            C lip=lot(x,z,h,f,d);
            C floor0=lot(x+.041*s,z-.109*aspect*d,i?y-.139:y+.177,
                         f*(.826+.063*u(key+9)),.857*d);
            C toe=mix(floor0,lip,.117);
            C brow=at(lip,h-skirt);
            toe.y=y+.527*skirt;
            cut(i%2?clay:trim,floor0,toe,.192);
            cut(i==0?galleria:residence,at(toe,toe.y-.127),at(brow,brow.y+.083),.217);
            cut(i%2?trim:clay,brow,lip,.136);
            // The broad half of this roof is beyond the edge of the
            // next occupied volume. Grow opposite faces along their own
            // surveyed soil frames, returning to the street frame after.
            double reserve=along(i,1.)-along(i+1,-1.);
            double gardenDepth=std::min(5.61,.426*Z*reserve);
            double centre=aspect*lip.x-.123*lip.rx;
            double end=aspect*lip.z+lip.rz;
            auto before=b.a;
            if(aspect<0)b.a=b.a.yaw(Builder::pi);
            double soil=std::min(.529*lip.rx,17.26);
            double edge=end-.123;
            if((i==0||i+1==n||fold>.527)&&gardenDepth>.61){
                garden(centre,edge-.711*gardenDepth,h,soil,gardenDepth,
                       std::min(H-h,zone*1.713),key+59,.72*zone);
            }
            if(b.level){
                box(trim,centre,end-.067,h-.194,soil*1.133,.118,h-.058);
                if(b.level>=2&&gardenDepth>.671){
                    double x=centre+.081*soil,r=edge-1.812*gardenDepth;
                    box(railing,x,r,h-.031,.921*soil,.039,h+.962);
                    box(trim,x,r,h+.934,.945*soil,.049,h+1.013);
                }
            }
            b.a=before;
            if(b.level<1)continue;
            // Each shaded end admits a north light. Align the return
            // with the inside edge of its own room and cast sill.
            auto wall=[&](C p){
                p.x-=s*.839*p.rx;
                p.rx*=.179;p.rz*=.616;
                return p;
            };
            cut(shell,wall(at(floor0,floor0.y+.077)),wall(at(lip,h-.104)),.299);
            if(b.level<2)continue;
            if(aspect>0)reveal(at(toe,toe.y+.134),at(brow,brow.y-.122),s,key+119);
            else{
                b.a=b.a.yaw(Builder::pi);
                auto turn=[](C p){p.x=-p.x;p.z=-p.z;return p;};
                reveal(turn(at(toe,toe.y+.154)),turn(at(brow,brow.y-.133)),-s,key+119);
                b.a=before;
            }
        }
        C reading=lot(s*.147,-s*.029,crest-.214,.39,.39);
        C raised=lot(s*.314,-.093,H-.167,.203,.273);
        cut(meeting,reading,raised,.266);
        // The narrow shop-side threshold grows back into the spine
        // rather than projecting a detached cap beyond the top floor.
        C porch=lot(-s*.427,.439,base,.428,.431);
        C corner=lot(-s*.538,.573,blend(base,crest,.436),.319,.277);
        forecourt(porch,corner,-s,18037,galleria);
    }

    void house(){
        // District cooperatives share one building method. Individual
        // plots depart from it as their sun, wind, frontage and intended
        // occupancy change. The rare tall landmarks share a lift system
        // with ordinary streets while keeping different silhouettes.
        if(span>17.61&&X>8.83&&Z>7.74){
            const double local=district(213);
            double season=.693*local+.307*u(19011);
            double water=.51*wet+.33*use.residents+.16*district(219);
            double shortAxis=std::min(X,Z);
            bool high=span>56.5&&span>1.82*shortAxis;
            const double choose=u(19123);
            if(high&&X>13.07&&Z>9.37&&season<.403+.106*use.exposed&&choose<.673){
                saddle();
                return;
            }
            if(span>31.8&&season>.593-.108*sealed&&choose<(high?.701:.487)){
                calyx();
                return;
            }
            if(!high&&water>.312&&choose<.414+.136*district(144)){
                rainCourt();
                return;
            }
        }
        // Spatial grammar. Shared streets favour a family of sections,
        // industrial use favours deep workrooms, and exposure moves the
        // daylight opening toward the lee face. Local site dimensions
        // determine which volume can actually enclose the requested use.
        bool narrow=X<6.36||Z<6.14;
        bool shortPlot=span<6.3;
        bool tower=span>64.||span>2.55*std::sqrt(X*Z);
        double civic=.33*use.exchange+.26*use.capital+.21*use.service+.2*district(43);
        double choice=.661*u(827)+.339*district(44);
        if(shortPlot||(narrow&&span<11.36)){
            if(X>12.8&&choice<.33+.36*use.shift)precinct();
            else row();
        }else if(tower){
            double clear=.037+.251*civic;
            if(X>41.&&Z>19.&&span>177.)clear+=.096;
            if(X>10.9&&Z>8.6&&span>29.&&choice<clear)aperture();
            else if(choice<.293&&X>5.4)conservatory();
            else if(choice<.466||narrow)headland();
            else if(choice<.654)spiral();
            else if(choice<.772)fan();
            else if(X>Z*1.39)court();
            else hillside();
        }else if(use.shift>.34&&choice<.719)precinct();
        else if(use.constrained>.58&&choice<.381)row();
        else if(choice<.117&&X>10.93&&span>23.)aperture();
        else if(choice<.286)conservatory();
        else if(choice<.377&&span>13.)spiral();
        else if(choice<.581)hillside();
        else if(choice<.752&&X>7.6&&span>11.)fan();
        else if(X>6.27)court();
        else headland();
    }
};
}
