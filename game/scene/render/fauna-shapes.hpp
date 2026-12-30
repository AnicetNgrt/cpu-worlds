#pragma once
#include "fauna-pose.hpp"
#include "fauna-stride.hpp"
#include "fauna-envelope.hpp"
namespace peri::fauna {
enum class Tissue : unsigned char {
    skin, hair, pinion, keratin, iris, metal, fin, mantle, quill,
    cheek, nostril, lashes, limb, antler, carapace, inset, facet, spray,
    bladder, ribbon, gill, veil
};
inline bool furred(Tissue t){
    return t==Tissue::hair||t==Tissue::mantle||t==Tissue::cheek||t==Tissue::limb;
}
// One moving chart describes the brow, both orbital rims, throat, nose
// and chin. It follows the animal's own gait and its grazing behaviour.
struct Portrait {
    D nape,skull,facing,side;
    Basis face;
    explicit Portrait(const Pose& a){
        const bool snow=a.kind==Species::snowhoof;
        const double tension=.849+.051*std::sin(.74*a.age)+.014*a.activity+.165*a.alert;
        const double angle=tension-a.feed*(snow?1.70:1.858);
        const double yaw=.356*a.turn;
        facing={std::cos(yaw),0.,std::sin(yaw)};
        const D y{0,1,0};
        side=facing.cross(y);
        nape={.306,.095,0.};
        skull=nape+(facing*std::cos(angle)+y*std::sin(angle))*
              ((snow?.395:.465)*(1.-.065*a.young));
        D aim=facing-y*(.354+.043*std::cos(a.age*.54)+.74*a.feed-.091*a.alert);
        face=Basis::forward(aim,y);
    }
};
struct Hide {
    D coat,soft,deep,signal;
    D ivory{.796,.738,.613},pupil{.067,.073,.064};
    double shade;
    explicit Hide(const Pose& a,const Habitat& environment){
        const auto g=a.genome;
        const double warmth=cap(.57*environment.moisture+.43*g.draw(36));
        switch(a.kind){
        case Species::reedrunner:
            coat=lerp({.587,.406,.271},{.442,.308,.203},warmth);
            coat=lerp(coat,{.461,.244,.124},a.understory);
            soft=lerp({.817,.731,.603},{.882,.797,.671},a.understory);
            deep={.192,.143,.111};signal={.576,.292,.138};break;
        case Species::snowhoof:
            coat=lerp({.779,.751,.704},{.672,.625,.573},warmth);
            soft={.914,.866,.773};deep={.284,.268,.267};signal={.518,.287,.173};break;
        case Species::crucible:
            coat=lerp({.475,.341,.211},{.161,.362,.412},warmth);
            soft={.634,.578,.398};deep={.118,.104,.112};signal={.294,.714,.676};break;
        case Species::basaltback:
            coat=lerp({.445,.164,.057},{.308,.178,.128},warmth);
            soft={.703,.419,.171};deep={.122,.094,.084};signal={.936,.272,.051};break;
        case Species::cloudwhale:
            coat=lerp({.402,.204,.123},{.121,.295,.362},warmth);
            soft={.782,.758,.611};deep={.073,.099,.156};signal={.911,.601,.214};break;
        case Species::tidal:
            coat={.312,.494,.529};soft={.804,.789,.672};deep={.122,.194,.239};
            signal={.653,.638,.352};break;
        case Species::kilnwing:
            {
                double wing=ease((a.size-3.1)/2.33);
                coat=lerp({.567,.321,.204},{.228,.204,.189},wing);
                soft=lerp({.924,.576,.206},{.863,.761,.594},wing);
                deep=lerp({.283,.216,.148},{.164,.132,.102},wing);
                signal=lerp({.876,.466,.156},{.892,.314,.087},wing);
            }
            break;
        case Species::thermal:
            coat={.439,.306,.197};soft={.638,.476,.289};deep={.272,.202,.171};
            signal={.816,.624,.211};break;
        case Species::crest:
            coat={.148,.428,.369};soft={.752,.787,.516};deep={.109,.185,.239};
            signal={.917,.438,.189};break;
        default:
            coat={.624,.704,.708};soft={.888,.851,.772};deep={.152,.183,.232};
            signal=a.kind==Species::shoalwing?D{.291,.568,.627}:D{.849,.561,.271};break;
        }
        shade=.81+.26*g.draw(37);
        coat=lerp(coat,soft,.146*a.young)*shade;
        soft=soft*(.925+.111*g.draw(18));
        deep=deep*shade;
    }
};
// Transport a material chart onto a moving span. This is the inverse
// transform about the current joint. It maps the same locations on both
// sides of a bending joint to the same rest length, even mid-stroke.
struct Flex {
    float c=1,s=0,du=0,dv=0;
    Flex()=default;
    Flex(double angle,double u,double v,double u0,double v0){
        const double a=std::cos(angle),b=std::sin(angle);
        c=float(a);s=float(b);
        du=float(u0-a*u+b*v);dv=float(v0-b*u-a*v);
    }
    bool active()const{return s!=0.f||du!=0.f||dv!=0.f;}
};
struct Shape {
    D center;
    Basis axes;
    D scale,tint;
    Tissue mat;
    Envelope hull{};
    Flex flex{};
};
template<class Writer> struct Anatomy {
    const Pose& a;
    const Home& home;
    Writer& write;
    Hide h;
    const D x{1,0,0},y{0,1,0},z{0,0,1};
    Anatomy(const Pose& p,const Home& context,Writer& w):a(p),home(context),write(w),h(p,context.habitat){}
    // All parts are in a consistent local frame and share a material field.
    // The viewing distance never changes limb count, pose or wing shape.
    void oval(D p,D r,D c,Tissue tissue,D ahead={1,0,0},D up={0,1,0}){
        write(Shape{p,Basis::forward(ahead,up),r,c,tissue});
    }
    void link(D p,D q,double width,double height,D c,Tissue t,D axis={0,1,0},double extend=.012){
        D line=q-p;double length=line.length();
        if(length>1.e-6)oval((p+q)*.5,{length*.5+extend,height,width},c,t,line,axis);
    }
    // Both ends are true rounded sections, continuous through the
    // tapered bridge between them. A narrow or broad muscle can share
    // the same two spherical hinges with its neighbours.
    void tendon(D p,D q,double r0,double r1,D c,Tissue t,D axis={0,1,0},
            double height=1.,double width=1.,Flex flex={}){
        D line=q-p;
        double length=line.length(),r=.5*(r0+r1);
        if(length<=std::abs(r1-r0)+1.e-5){
            double size=std::max(r0,r1);
            oval(r1>r0?q:p,{size,height*size,width*size},c,t);
            return;
        }
        Envelope curve{float(.5*length/r),float((r1-r0)/length)};
        write(Shape{(p+q)*.5,Basis::forward(line,axis),{r,height*r,width*r},c,t,curve,flex});
    }
    void lens(D p,D normal,D longAxis,double iris,double wide,double tall){
        D rim=lerp(h.signal,h.ivory,.13);
        D u=Basis::forward(normal,longAxis).v;
        bool plated=a.kind==Species::crucible||a.kind==Species::basaltback;
        double phase=frac(a.time/(2.21+4.87*a.genome.draw(72))+a.genome.draw(73));
        double open=plated?1.:.023+.977*ease((std::abs(phase-.5)-.007)*70.);
        oval(p,{iris*.65,wide*1.23,tall*1.28},h.deep,Tissue::keratin,normal,u);
        oval(p+normal*(iris*.252),{iris*.54,wide,tall*open},rim,Tissue::iris,normal,u);
        oval(p+normal*(iris*.419),{iris*.46,wide*.617,tall*.478*open},h.pupil,Tissue::iris,normal,u);
    }
    // Both sides inherit one growth habit. Radius decays along absolute
    // arc length and each branch germinates on the parent beam.
    void rack(D skull,const Basis& face,int side,bool snow){
        if(a.young>.35)return;
        if(!snow&&a.genome.draw(41)<.352)return;
        D base=skull+face.v*.087+face.w*(.051*side);
        double maturity=a.genome.draw(47);
        double growth=(.654+.462*maturity)*(1.+.041*a.genome.swing(57+side))*(1.-.41*a.understory);
        double outer=(snow?.319:.236)*growth;
        auto curve=[&](double v){
            double spread=outer*(1.716*v-.527*v*v-.422*v*v*v);
            double rise=growth*((snow?.386:.578)*v-(snow?.271:.329)*v*v+.143*v*v*v);
            double sweep=growth*(snow?(-.575*v+.67*v*v):(-.523*v+.722*v*v)+.109*v*v*v);
            return base+face.xyz(sweep,rise,side*spread);
        };
        auto width=[&](double v){return .0011+growth*.0257*(1.-v)*(.827+.173*(1.-v));};
        auto shade=[&](double v){return lerp(snow?h.soft:h.deep,h.ivory,.071+.803*ease(v));};
        for(int k=0;k<10;k++){
            double u=k/10.,v=(k+1)/10.;
            tendon(curve(u),curve(v),width(u),width(v),shade(v),Tissue::antler,face.u,1.12,.92);
        }
        D baseAxis=(curve(.08)-curve(0)).unit();
        oval(base+baseAxis*.024,{.019,.032,.029},shade(.27),Tissue::antler,baseAxis,face.u);
        int tines=1+int(1.+2.74*maturity-1.48*a.understory);
        for(int k=0;k<tines;k++){
            double t=.21+.541*k/std::max(1,tines-1)+.018*a.genome.swing(87+k);
            D root=curve(t);
            double reach=growth*(.623+.426*std::sin((k+.16)*3.141/tines))*(.635+.473*a.genome.draw(k+63));
            double fore=k?-.037:.079;
            double wrap=snow?.014:-.04;
            auto tine=[&](double u){
                double out=(k?1.:-1.)*(.018*u+(.019+wrap)*u*u);
                double height=(snow?.124:.209)*u;
                return root+face.xyz(u*(fore+.043*u),height,side*out)*reach;
            };
            double r0=.742*width(t);
            tendon(tine(0),tine(.36),r0,r0*.693,shade(t+.06),Tissue::antler,face.u);
            tendon(tine(.36),tine(.75),r0*.693,r0*.392,shade(t+.36),Tissue::antler,face.u);
            tendon(tine(.75),tine(1.),r0*.392,.00135,h.ivory,Tissue::antler,face.u);
        }
    }
    // Orbital rim, cornea and horizontal aperture sit behind two moving
    // lids. The eye's long axis counterrotates to stay parallel to the
    // local ground as the muzzle drops. It never uses the camera frame.
    void gaze(const Portrait& q,int s){
        D side=q.side*double(s);
        double pulse=std::abs(frac(a.time/(3.41+4.781*a.genome.draw(72))+a.genome.draw(73))-.5);
        double opening=ease((pulse-.0045)*67.);
        const double scale=.873+.113*a.young;
        const D normal=(side+q.face.u*.287+q.face.v*.196).unit();
        const D rootUp={a.axes.u.dp(home.axes.v),a.axes.v.dp(home.axes.v),a.axes.w.dp(home.axes.v)};
        const D tangent=rootUp.cross(normal).unit()*double(s);
        const D up=normal.cross(tangent)*double(s);
        D root=q.skull+q.face.xyz(.039,.032,(.090+.008*a.young)*s);
        auto ref=[&](double u,double v,double d){return root+(normal*d+tangent*u+up*v)*scale;};
        D lash{.139,.097,.072},iris{.486,.309,.139},black{.05,.053,.058};
        const double wide=.0231;
        const double open=.0006+.01252*opening;
        oval(ref(0,0,-.0012),D{.006,wide*1.196,.018}*scale,h.deep,Tissue::lashes,normal,tangent);
        oval(ref(0,0,.0013),D{.0063,wide,open}*scale,black,Tissue::iris,normal,tangent);
        oval(ref(.0011,0,.0036),D{.00554,.0187,open*.967}*scale,iris,Tissue::iris,normal,tangent);
        oval(ref(.0017,0,.0063),D{.00337,.0134,open*.346}*scale,black,Tissue::iris,normal,tangent);
        for(int edge:{-1,1}){
            // The lid curves back into the socket at either canthus.
            D prev=ref(-.028,-.001,-.002);
            for(int j=1;j<=4;++j){
                double f=-1.+.5*j,r=1.-f*f;
                double lift=(edge>0.?open*1.043:-open*.95)*r;
                D step=ref(f*.025,lift-.002*f,.013*r-.005);
                tendon(prev,step,.00299,.003,lash,Tissue::lashes,tangent,1.,.75);
                prev=step;
            }
        }
        D tear=ref(.021,-.002,-.003);
        tendon(tear,tear+q.face.xyz(.022,-.005,-.011*s),.006,.0028,h.deep,Tissue::lashes,up,.85,.991);
    }
    void legs(bool many,bool snow){
        const bool rigid=stride::enabled();
        for(int i=0;i<home.legs;i++){
            int side=(i&1)?1:-1;bool fore=i<2;
            D foot=a.foot[i]*(1./a.size);
            foot={a.axes.u.dp(foot),a.axes.v.dp(foot),a.axes.w.dp(foot)};
            auto relative=[&](D d){return D{a.axes.u.dp(d),a.axes.v.dp(d),a.axes.w.dp(d)};};
            D up=relative(a.sole[i].v),toeAxis=relative(a.sole[i].u),across=relative(a.sole[i].w);
            D hip={Home::hip(i,home.legs)*(many?.852:.862),-.012,side*(many?.181:.112)};
            D bend=many?D{.39*(1.-i/2),1.,double(side)}:
                         D{fore?-1.:1.,.04,.22*side};
            if(many){
                // Coxa under the pleural rim, load-bearing femur,
                // recurved tibia, two flexible tarsal pads and claws.
                D lateral=z*double(side),tilt=x*double(1-i/2);
                D socket=hip-y*.063-lateral*.034-tilt*.052;
                D point=foot+up*.091-toeAxis*.043;
                D joint,rise,stifle,tibia;
                if(rigid){
                    joint=hip-y*.004-lateral*.004;
                    stride::collector(i/2,joint,point,lateral,rise,stifle,tibia);
                }else{
                    D hoof=foot+up*.047;
                    D line=hoof-hip,unit=line.unit();
                    D cross=(bend-unit*unit.dp(bend)).unit();
                    double radius=std::sqrt(std::max(.00065,.386*.386-.25*line.sq()));
                    D knee=(hip+hoof)*.5+cross*(radius*.899);
                    joint=hip-y*.112+lateral*.073;
                    rise=lerp(joint,knee,.56)+up*.046;
                    stifle=knee+up*.054+lateral*.027;
                    tibia=lerp(stifle,point,.67)+lateral*.021+up*.019;
                }
                D hard=lerp(h.coat,h.soft,.142);
                D edge=lerp(h.coat,h.soft,.371);
                auto shell=Tissue::carapace;
                auto fold=Tissue::inset;
                tendon(socket,joint,.084,.044,h.deep,fold,x,.899,1.084);
                oval(joint,{.054,.044,.036},h.deep,fold,tilt+x*.03,up);
                tendon(joint,rise,.038,.063,h.coat,shell,x,1.04,.874);
                tendon(rise,stifle,.063,.029,h.coat,shell,x,1.04,.874);
                D reverse=(stifle-rise).unit();
                D cap=stifle+up*.019;
                tendon(rise+up*.05,cap,.023,.013,hard,shell,x,.736,.847);
                tendon(cap,cap+reverse*.041+lateral*.013,.014,.0021,edge,Tissue::keratin,up);
                tendon(stifle+reverse*.004,stifle-up*.054,.029,.035,h.deep,fold,x);
                D tibial=lerp(stifle,tibia,.141);
                tendon(tibial,tibia,.042,.026,h.coat,shell,x,.891,1.042);
                D spine=tibial+lateral*.032;
                tendon(spine,tibia+lateral*.022,.011,.007,hard,shell,x,.947,.712);
                for(int j=0;j<3;j++){
                    D bump=lerp(spine,tibia+lateral*.022,.19+.268*j);
                    D thorn=up*(-.017-.031*(1.-j/3.))+lateral*(.017+.007*(2-j));
                    tendon(bump,bump+thorn,.009,.00136,edge,Tissue::keratin,x,.66,1.);
                }
                tendon(tibia,point,.026,.014,h.deep,fold,x,.934,1.031);
                D pad=foot+up*.041;
                D pivot=pad-toeAxis*.022+up*.021;
                tendon(point,pivot,.019,.026,hard,shell,x,.973,.792);
                tendon(pivot,pad+toeAxis*.016,.028,.034,h.deep,fold,up,.831,1.211);
                oval(pad-toeAxis*.007,{.05,.041,.046},h.deep,fold,toeAxis,up);
                for(int s:{-1,1}){
                    D arc=pad+toeAxis*.041+across*(.027*s);
                    D end=pad+toeAxis*.081+across*(.027*s)-up*.031;
                    tendon(pad-toeAxis*.012,arc,.023,.018,h.coat,shell,up,.839,1.);
                    tendon(arc,end,.016,.005,edge,Tissue::keratin,up,1.12,.742);
                }
            }else{
                // The front elbow flexes backward, the back stifle
                // forward. Resolve the other hinge from the two fixed
                // bone lengths and this animal's planted fetlock.
                D root=hip+x*(fore?.005:.036)+y*(fore?-.021:.043);
                D ankle=foot+up*(snow?.106:.117)-toeAxis*.044;
                double leg=(snow?.867:1.);
                double topLen=(fore?.188:.234)*leg;
                double midLen=(fore?.257:.276)*leg;
                double lowLen=(fore?.212:.221)*leg;
                D socket=root,elbow,hock;
                if(rigid){
                    root=stride::preload(root,ankle,topLen+midLen+lowLen);
                    stride::ungulate(topLen,midLen,lowLen,fore,root,ankle,bend,elbow,hock);
                }else{
                    D lower=ankle-root;
                    double length=std::max(.068,lower.length());
                    D down=lower*(1./length);
                    D sweep=(bend-down*down.dp(bend)).unit();
                    double maxFlex=cap((topLen+midLen+lowLen-length)*8.71);
                    double corner=(fore?.357:.536)+.426*maxFlex;
                    elbow=root+(down*std::cos(corner)+sweep*std::sin(corner))*topLen;
                    D reach=ankle-elbow;
                    double dist=std::max(.088,reach.length());
                    D axis=reach*(1./dist);
                    double joint=.5*(dist+(midLen*midLen-lowLen*lowLen)/dist);
                    double slack=midLen*midLen-joint*joint;
                    // Soft extension avoids flipping the knee at full stride.
                    double arc=std::sqrt(.5*(slack+std::sqrt(slack*slack+.0000037)));
                    if(fore)arc=std::min(.081,arc);
                    D arch=(sweep-axis*axis.dp(sweep)).unit();
                    hock=elbow+axis*joint-arch*arc;
                }
                D muscle=lerp(root,elbow,.382)+x*(fore?-.012:.018);
                D flank=socket+x*(fore?-.097:.021)+y*(fore?.096:.047);
                constexpr auto coat=Tissue::limb;
                D ankleHide=lerp(h.coat,h.deep,snow?.057:.546);
                D midHide=lerp(h.coat,h.soft,snow?.32:.083);
                tendon(flank,muscle,fore?.106:.132,fore?.079:.112,h.coat,coat,x,1.22,.679);
                tendon(root,elbow,fore?.080:.113,fore?.049:.072,h.coat,coat,x,1.063,.697);
                D shaft=lerp(elbow,hock,.64);
                tendon(elbow,shaft,fore?.056:.071,fore?.029:.038,midHide,coat,x,1.23,.697);
                tendon(shaft,hock,fore?.031:.039,fore?.028:.034,midHide,coat,x,1.07,.766);
                D heel=hock-x*(fore?.012:.031)+y*(fore?.007:.026);
                tendon(heel,lerp(hock,ankle,.32),fore?.024:.033,.021,midHide,coat,x,1.09,.724);
                tendon(hock,ankle,snow?.032:.026,snow?.022:.018,ankleHide,coat,x,1.133,.822);
                D pad=foot+up*.046;
                tendon(ankle,pad,.022,.021,ankleHide,coat,x,1.21,1.);
                tendon(ankle-toeAxis*.007,ankle-toeAxis*.022-up*.035,.015,.006,h.deep,Tissue::keratin,up);
                for(int s:{-1,1}){
                    HoofTip tip{pad,toeAxis,across,up,s,snow};
                    D toe=tip.centre;
                    oval(toe,tip.extent,h.deep,Tissue::keratin,tip.grain,up);
                    tendon(tip.heel,tip.tip,.021,.015,lerp(h.deep,h.pupil,.44),
                            Tissue::keratin,up,1.23,.881);
                }
            }
        }
    }
    // Winter coat. The down is a single continuous surface under the
    // shoulders. Long outer hairs form lobes, swept by the same slow
    // rhythm and individual gait, with no gaps exposing the skeleton.
    void fleece(int side,D chest,D rump){
        const double n=side,thickness=.91+.156*a.genome.draw(184);
        const double drift=.011*std::sin(a.age*.436+n)+.031*a.move;
        const D flank=z*n;
        D shoulder=chest+flank*.121-y*.059;
        D hip=rump+flank*.125-y*.061;
        D hem=flank*(.138+drift)-y*(.142*thickness);
        D wool=lerp(h.coat,h.soft,.514);
        constexpr auto cover=Tissue::mantle;
        tendon(shoulder,hip,.118,.123,h.coat,cover,y,1.33,.629);
        tendon(hem+x*.16,hem-x*.21,.086,.084,wool,cover,y,1.26,.513);
        for(int j=0;j<12;j++){
            int key=272+11*j+(side>0?135:0);
            double q=(j+.316*a.genome.swing(key))/11.;
            double root=.112+.035*a.genome.draw(key+1);
            double turn=.286+.752*a.genome.draw(key+2);
            D fold=lerp(shoulder,hip,q)+flank*(.016+.017*a.genome.draw(key+3));
            double billow=.011*std::sin(.524*a.age+q*3.71+n);
            double height=(.151+.062*a.genome.draw(key+4)+billow-.04*(1.-4.*q*(1.-q)))*thickness;
            D twist=fold-y*(height*.71)-x*(.027+turn*.026)+flank*(.035+billow);
            D end=twist-y*(height*.26)-x*(.018+drift)-flank*.013;
            D thread=lerp(h.coat,wool,.121+.296*a.genome.draw(key+5));
            double radius=.406*root;
            tendon(fold,twist,radius,radius*.812,thread,cover,x,1.372,.64);
            tendon(twist,end,radius*.814,radius*.241,thread,cover,x,1.19,.608);
        }
    }
    void browser(){
        const bool snow=a.kind==Species::snowhoof;
        const auto fur=Tissue::hair;
        D chest{.262,.007,0.},rump{-.294,.014,0.};
        double thick=snow?.223:.188;
        double breathe=.007*std::sin(.524*a.age+.387*a.activity);
        auto hide=Tissue::mantle;
        D belly{.026,-.036,0.};
        tendon(rump+y*.053,belly,.157,thick-.021,h.coat,hide,y,1.093,.912);
        tendon(belly,chest,thick-.018,thick+.018,h.coat,hide,y,1.03,.82);
        oval({.012,.013,0.},{.457,thick+.004,.15+breathe*.419},h.coat,hide,x-y*.038);
        oval(chest+x*.068-y*.026,{.168,thick+.007+breathe,.153+breathe},h.coat,hide,x+y*.164);
        oval(rump+y*.024,{.206,thick+.017,.168},h.coat,hide,x-y*.179);
        D back=rump+y*(thick-.026);
        tendon(back,chest+y*(thick-.004),.059,.064,lerp(h.deep,h.coat,.673),hide,y,.712,1.19);
        legs(false,snow);
        Portrait q(a);
        D facing=q.facing,side=q.side;
        D nape=q.nape,skull=q.skull;
        Basis face=q.face;
        auto head=Tissue::cheek;
        D poll=skull-face.u*.038+face.v*.024;
        D throat=skull-face.u*.042-face.v*.055;
        D withers=chest-x*.07+y*.047;
        D bend=lerp(withers,poll,.58)-x*.018+y*.012;
        tendon(withers,bend,snow?.177:.142,snow?.119:.086,h.coat,fur,y,1.071,.856);
        tendon(bend,poll,snow?.118:.086,snow?.081:.069,h.coat,fur,y,1.099,.875);
        tendon(chest+y*.004,throat,snow?.113:.101,.058,lerp(h.coat,h.soft,.42),fur,y,1.054,.849);
        tendon(skull-face.u*.005,skull+face.u*.183,.089,.052,h.coat,head,face.v,1.001,.96);
        oval(skull,{.129,.116+.013*a.young,.097+.009*a.young},h.coat,head,face.u,face.v);
        D bridge=skull+face.u*.056+face.v*.025;
        tendon(bridge,skull+face.u*.167+face.v*.011,.054,.041,h.coat,head,face.v,1.11,1.03);
        double chew=.5+.5*std::sin(2.51*a.age);
        D muzzle=skull+face.u*.201+face.v*.004;
        D velvet{.118,.103,.101};
        oval(muzzle,{.037,.039,.054},velvet,Tissue::nostril,face.u,face.v);
        D jaw=skull+face.u*(.131+.003*chew)-face.v*(.046+.006*chew);
        tendon(skull-face.v*.060,jaw,.062,.032,h.coat,head,face.v,.828,1.);
        D chin=jaw+face.u*.064+face.v*.003;
        tendon(jaw,chin,.043,.028,lerp(h.coat,h.soft,.35),head,face.v,.855,1.34);
        D lip=chin+face.v*.008+face.u*.009;
        tendon(lip-face.w*.029,lip+face.w*.029,.006,.006,velvet,Tissue::nostril,face.v,1.,1.);
        D dock=rump-x*.161+y*.068;
        D tail=dock-x*.121+z*(.077*a.activity)-y*(.121-.092*a.feed-.172*a.alert);
        tendon(dock,tail,.048,.043,h.coat,fur,y,.842,1.001);
        tendon(dock-y*.026,tail-y*.111-z*(.038*a.turn),.032,.019,h.soft,fur,x,.883,1.25);
        tendon(tail,tail-y*.128-z*(.04*a.turn),.045,.007,h.coat,fur,x,.812,1.237);
        for(int s:{-1,1}){
            D nostril=muzzle+face.xyz(.024,.002,.037*s);
            D godet=(face.u+face.v*.203+side*(.856*s)).unit();
            oval(nostril,{.006,.010,.018},h.pupil,Tissue::iris,godet,face.v-face.u*.29);
            D lipEdge=lip+side*(s*.029);
            D crease=jaw+side*(.059*s)+face.v*.021;
            tendon(crease,lipEdge,.0041,.0046,h.deep,Tissue::lashes,face.v,.778,1.076);
            D cheek=skull-face.u*.021-face.v*.014+side*(s*(.061+.009*a.young));
            tendon(cheek,skull+face.xyz(.119,-.031,.053*s),.051,.019,h.coat,head,face.v,1.33,.75);
            gaze(q,s);
            D base=skull-face.u*.062+face.v*.069+side*(.044*s);
            double twitch=std::pow(ease(.61+.402*std::sin(.388*a.age+.873*s)),7.)*std::sin(4.17*a.age);
            D ear=base+face.v*(.122+.036*a.young+.041*twitch+.068*a.alert+.051*a.understory)
                +side*((.143+.041*a.understory)*s)-face.u*(.109+.046*std::sin(.642*a.age+s)-.116*a.alert);
            D spine=lerp(base,ear,.487)+face.v*.016;
            D shell=(face.u+side*(.132*s)).unit();
            D end=lerp(spine,ear,.733)+side*(.004*s);
            tendon(base,spine,.027,.049,h.coat,fur,shell,.448,1.052);
            tendon(spine,end,.047,.029,h.coat,fur,shell,.343,1.012);
            tendon(end,ear,.031,.011,h.deep,fur,shell,.34,.92);
            D root=base+shell*.021,tip=ear+shell*.004;
            D hollow=spine+shell*.018;
            tendon(root,hollow,.017,.041,lerp(h.soft,h.signal,.326),fur,shell,.311,.994);
            tendon(hollow,end+shell*.011,.038,.019,lerp(h.soft,h.signal,.296),fur,shell,.226,1.);
            tendon(end+shell*.011,tip,.016,.005,h.soft,fur,shell,.231,1.);
            rack(skull,face,s,snow);
            for(int j=0;j<6;j++){
                double q=j*.15,t=.017*std::sin(a.age*.051+s+j);
                D root=lerp(nape,skull,q)-facing*.061+side*(.028*s);
                D tip=root-facing*(snow?.189:.122)+y*(.058-.131*q+t)+side*(.037*s);
                tendon(root,tip,.043,.007,lerp(h.coat,h.deep,.43),fur,y,1.07,.72);
            }
            if(snow)fleece(s,chest,rump);
        }
    }
    void shield(){
        const bool ash=a.kind==Species::basaltback;
        auto shell=Tissue::carapace;
        auto fold=Tissue::inset;
        auto rim=Tissue::keratin;
        D hard=lerp(h.coat,h.soft,.074),edge=lerp(h.coat,h.soft,.431);
        D dark=lerp(h.coat,h.deep,.691),cuticle=lerp(h.deep,h.signal,.49);
        // Underbody, pronotum and abdominal shell. The dorsal shields
        // meet in a keyed seam. Lateral overlap follows the taper.
        double vent=.013*std::sin(.451*a.age)+.022*a.feed+.134*a.lift;
        oval({-.014,-.028,0.},{.454,.174,.259},h.deep,fold,x-y*.034);
        D vault={-.14,.066,0};
        oval(vault,{.371,.188,.297},dark,fold,x+y*.092);
        D neck={.288,-.009,0};
        oval(neck,{.194,.197,.246},h.deep,fold,x-y*.14);
        D cape={.266,.072,0};
        oval(cape,{.204,.167,.246},hard,shell,x-y*.241);
        tendon(cape+y*.122+x*.111,cape+y*.187-x*.104,.026,.031,dark,shell,y,.848,1.476);
        legs(true,false);
        for(int s:{-1,1}){
            D out=z*double(s);
            D ridge=vault+out*.134+y*.011;
            D flank=neck+out*.178;
            D carina=vault+out*.054+y*.162;
            oval(ridge,{.388,.176,.179},h.coat,shell,x+y*.114,y+out*.229);
            D keel=carina+y*.012;
            D last=keel-x*.289-y*.107;
            D next=keel-x*.124-y*.019;
            tendon(last,next,.011,.036,hard,shell,y,.78,1.426);
            tendon(next,keel+x*.134+y*.006,.036,.027,hard,shell,y,.78,1.426);
            tendon(keel+x*.134+y*.006,keel+x*.248-y*.057,.027,.014,hard,shell,y,.78,1.412);
            // Polished margin sweeping from the crown onto the shoulder.
            D gusset=cape+x*.149+y*.026+out*.097;
            D side=cape+x*.106-y*.017+out*.189;
            D collar=flank+x*.061+out*.026-y*.069;
            D plate=lerp(h.coat,edge,.316);
            tendon(gusset,side,.062,.047,plate,shell,x,1.056,.849);
            tendon(side,collar,.048,.039,plate,shell,x,1.027,.889);
            tendon(collar,flank-x*.081-y*.097+out*.031,.038,.033,hard,shell,out,.682,1.536);
            D chine=cape+x*.011+y*.123+out*.115;
            D seam=cape-x*.034+y*.089+out*.208;
            tendon(chine,seam,.012,.018,edge,shell,x,1.176,.731);
            tendon(seam,cape-x*.114+y*.042+out*.239,.016,.002,edge,rim,x);
            D spur=flank-x*.089+out*.104+y*.03;
            tendon(cape+out*.11+y*.13,spur,.061,.041,hard,shell,x,1.743,.73);
            tendon(spur,spur-x*.094+out*.041-y*.016,.041,.002,edge,rim,x,1.2,.64);
            for(int j=0;j<6;j++){
                double f=(j+.316)/6.;
                double X=.153-.69*f;
                double arc=std::sqrt(std::max(.069,1.-std::pow((X+.15)/.387,2.)));
                double rho=.014*a.genome.swing(173+j);
                double lobe=.651+.359*a.genome.draw(147+j);
                double spread=.064+.011*std::sin(f*3.141);
                D cuff={X,.04+.046*arc,0};
                D lip=cuff+out*(.274*arc);
                D tip=lip+out*(.061*arc+rho+vent)-x*(.059+rho)+y*(ash?.067:.041);
                D root=cuff+y*(.096*arc)+out*(.131*arc);
                D darkBand=lerp(dark,h.coat,.213+.41*a.genome.draw(62+j));
                tendon(lip,lip-x*.071-y*(.125*arc),spread*.94,spread*.53,darkBand,shell,x,1.341,.64);
                tendon(root,tip,spread,spread*.431,lerp(hard,edge,.419*arc),shell,x,1.35,.716);
                tendon(tip,tip-x*(.084*lobe)+out*(.041*arc),spread*.436,.0017,edge,rim,x,1.237,.821);
                D ventRoot=lip-x*.054-y*.046;
                tendon(ventRoot,ventRoot-x*.058-y*.039,.011,.006,cuticle,fold,out,.648,1.);
                if(ash){
                    // Hollow vanes vent upward on the warm world.
                    D socket=cuff+y*(.107*arc)+out*(.069*arc);
                    D back=socket+out*(.055*arc)+y*(.131*arc*lobe+vent)-x*.024;
                    D arch=back+out*(.045*arc)+y*(.052*arc*lobe)-x*.039;
                    D point=arch-x*(.141*lobe)+y*(.026*arc)+out*.049;
                    D tone=lerp(hard,h.deep,.486-.313*arc);
                    tendon(socket,back,spread*1.152,spread*.799,tone,shell,x,1.19,.679);
                    tendon(back,arch,spread*.831,spread*.456,hard,shell,x,1.14,.582);
                    tendon(arch,point,spread*.456,.0023,edge,rim,x,1.181,.612);
                    D gill=arch-x*(.018*arc)+out*.002;
                    tendon(socket-x*.031+out*.031,gill,.019,.009,h.signal,Tissue::metal,x,.723,.913);
                }else if(j>0&&j<5){
                    // Low flattened sun collectors stay close to the back.
                    D root=cuff+y*(.143*arc)+out*(.021*arc);
                    D arch=root+out*(.134*arc)+y*(.039+vent)-x*.071;
                    D point=arch-x*.105+out*(.073*arc)-y*.056;
                    D scute=lerp(dark,h.coat,.331*arc);
                    tendon(root,arch,spread*1.109,spread*.743,scute,shell,x,1.356,.821);
                    tendon(arch,point,spread*.743,.031,hard,shell,x,1.452,.694);
                    tendon(root+x*.007+y*.048,arch+y*.033,.013,.008,edge,rim,x,.874,.691);
                }
            }
        }
        double response=home.group.trail.period>0.?a.alert:0.;
        D face={.472,-.033-.119*a.feed+(ash?-.026:.046)*response,.033*a.turn};
        Basis head=Basis::forward(x-y*(.291+.018*a.activity+.138*a.feed)+z*(.157*a.turn),y);
        D bow=head.u,up=head.v;
        tendon(neck-y*.071,face,.148,.113,dark,fold,y,.879,1.064);
        oval(face,{.166,.133,.154},hard,shell,bow,up);
        D poll=face+up*.068;
        oval(poll,{.149,.074,.139},h.coat,shell,bow,up);
        D bridge=poll+up*.058;
        D jawbase=face+bow*.113-up*.043;
        tendon(bridge-bow*.048,jawbase+up*.106,.046,.026,hard,shell,up,.548,1.051);
        for(int s:{-1,1}){
            D out=head.w*double(s);
            D eye=face+bow*.059+up*.036+out*.123;
            D look=(out+bow*.69+up*.264).unit();
            D line=(bow+up*.423).unit();
            oval(eye,{.041,.079,.047},dark,fold,look,line);
            oval(eye+look*.016,{.033,.061,.036},lerp(h.deep,h.signal,.421),Tissue::facet,look,line);
            tendon(eye+up*.047-bow*.051,eye+bow*.037+up*.039,.018,.012,hard,shell,look,.774,1.125);
            D jaw=jawbase+out*.069;
            D hook=jaw+bow*.099-up*.027+out*(.023+.019*std::sin(a.beat+.647*a.age));
            D nib=hook+bow*.069-out*.069+up*.021;
            tendon(jaw-bow*.041,hook,.071,.032,edge,shell,up,.718,1.);
            tendon(hook,nib,.036,.005,dark,rim,up,.848,1.);
            tendon(hook-bow*.031,hook-out*.044+bow*.011,.016,.003,h.soft,rim,up,.671,1.);
            D palp=jawbase+bow*.008+out*.052-up*.034;
            tendon(palp,palp+bow*.091+out*.026,.013,.008,edge,rim,up);
            D last=face+up*.097+bow*.039+out*.054;
            double offset=.983*s+1.23*a.genome.draw(183+s);
            double sense=.71*std::sin(a.age*2.19+offset)+.29*std::sin(a.age*1.31+.7*offset);
            D next=last+bow*.031+up*.073+out*.024;
            tendon(last,next,.018,.009,h.coat,shell,up);last=next;
            for(int i=0;i<8;i++){
                double t=.541*a.age+i*.384+offset;
                double protract=.16+.72*a.sample;
                double yaw=.43+protract*(.28+.47*sense)+.12*std::sin(t);
                double pitch=.715-.141*i+.319*std::sin(t)+.297*protract*sense+.116*a.lift;
                if(response>0.)pitch+=(ash?-.257:.386)*response;
                D reach=up*std::sin(pitch)+(bow*std::cos(yaw)+out*std::sin(yaw))*std::cos(pitch);
                D next=last+reach*(.052-.00145*i);
                double r=.0062-.00039*i;
                tendon(last,next,r,r*.788,hard,rim,up);
                last=next;
            }
            tendon(last,last+bow*.034-up*.014+out*.014,.004,.011,edge,shell,up,1.251,.691);
        }
    }

    void glider(){
        const bool raptor=a.kind==Species::thermal,ash=a.kind==Species::kilnwing;
        const double ashSpread=ash?ease((a.size-3.1)/2.33):0.;
        const bool polar=a.kind==Species::shoalwing,forest=a.kind==Species::crest;
        const bool tern=a.kind==Species::scythe;
        constexpr auto down=Tissue::pinion,quill=Tissue::quill,beak=Tissue::keratin;
        double length=forest?.862:polar?.938:ash?1.102:raptor?1.08:1.;
        double robust=raptor?1.09:polar?.794:forest?.978:ash?.937:.881;
        D head={length*.128,.031,.023*a.turn};
        D keel{.017,-.015,0};
        D tailRoot{-.132*length,.005,0};
        tendon(tailRoot,keel,.032*robust,.056*robust,h.coat,down,y,1.08,.91);
        oval(keel+x*.019,{.091*length,.053*robust,.049*robust},h.soft,down,x+y*.119);
        tendon(keel,head,.052*robust,.031*robust,h.coat,down,y,1.117,.931);
        oval(head,{.047,.041*robust,.037*robust},h.deep,down,x-y*.147);
        double b=tern?.109:forest?.048:raptor?.057:polar?.092:.074;
        D bill=head+x*(b+.026)-y*(raptor?.009:.017);
        D chin=bill-y*(raptor?.023:ash?.019:.005);
        double gap=.001+.006*ease(3.5*(std::sin(a.age*.779)-.84));
        D lip=bill-y*gap-x*.009;
        tendon(head+x*.023,bill,raptor?.016:.011,.003,h.signal,beak,y,1.15,.858);
        tendon(head+x*.023-y*.016,lip,.008,.003,lerp(h.signal,h.deep,.38),beak,y,.67,.91);
        if(raptor||ash||forest)tendon(bill,chin,.005,.001,h.signal,beak);
        double stroke=a.beat;
        double power=a.activity;
        double bodyAngle=power*(polar?.446:forest?.811:.756)*std::sin(stroke);
        double upstroke=ease(.248+.777*std::cos(stroke))*power;
        double fold=(forest?.304:.233)*upstroke;
        double sweep=(forest?.091:polar?.118:raptor?.033:.076)+fold;
        double scale=polar?1.067:forest?.813:ash?.882+.126*ashSpread:raptor?.935:.977;
        double chord=polar?.652:forest?1.04:ash?.866+.304*ashSpread:raptor?1.216:.821;
        for(int s:{-1,1}){
            D out=z*double(s);
            D eye=head+x*.014+y*.009+out*(.034*robust);
            lens(eye,(out+x*.357).unit(),x,.0079,.0076,.006);
            D stripe=eye-x*.026+y*.009;
            link(stripe,eye+x*.012+y*.006,.0044,.0032,forest?h.signal:h.soft,down,y,.003);
            if(forest){
                // Understorey males have a swept, paired lacquer crest.
                for(int i=0;i<4;i++){
                    double f=i/3.;
                    D root=head+y*.025+out*(.012*f);
                    D tip=root-x*(.037+.037*f)+y*(.041-.014*f)+out*(.012+.023*f);
                    link(root,tip,.008,.004,lerp(h.signal,h.coat,f*.68),quill,y,.003);
                }
            }
            // Shoulder, elbow, wrist and outer digits drive the same surface.
            // Retraction folds the elbow back while the wrist moves ahead.
            D root={.032,.011,.022*s};
            double a0=bodyAngle+(forest?.233:.152)+.079*s*a.turn;
            double a1=bodyAngle+.284*power*std::sin(stroke-.96)-.245*upstroke+.132;
            double tipAngle=bodyAngle-.074+.362*power*std::sin(stroke-1.11)-.394*upstroke;
            auto span=[&](double v){return y*std::sin(v)+out*std::cos(v);};
            auto lift=[&](double v){return y*std::cos(v)-out*std::sin(v);};
            double humerus=.132*scale,ulna=.168*scale;
            double shoulderSweep=.396+fold*1.35;
            double wristSweep=.56+fold*1.37;
            D elbow=root+(span(a0)*std::cos(shoulderSweep)-x*std::sin(shoulderSweep))*humerus;
            D wrist=elbow+(span(a1)*std::cos(wristSweep)+x*std::sin(wristSweep))*ulna;
            D hand=span(tipAngle);
            D air=lift(tipAngle);
            D digit=wrist+hand*(.117*scale)-x*(.012+.26*sweep);
            tendon(root,elbow,.048*chord,.057*chord,h.coat,down,lift(a0),.49,1.15);
            tendon(elbow,wrist,.054*chord,.032*chord,h.coat,down,lift(a1),.406,1.23);
            tendon(wrist,digit,.044*chord,.014*chord,h.coat,down,air,.39,1.24);
            // Secondary vanes overlap over the elbow and tip downward at
            // the trailing edge. The spanwise change in pitch is washout.
            for(int k=0;k<10;k++){
                double f=k/9.;
                double c=std::min(1.,f*2.),w=std::max(0.,2.*f-1.);
                D q=lerp(root,elbow,c)+(wrist-elbow)*w;
                double wash=power*.147*std::cos(stroke-.527*f)-.13*f;
                double cord=(.123+.049*f-.013*std::cos(f*5.2))*chord;
                D edge=q+span(a0+(a1-a0)*f)*(.043+.046*f)-x*cord+lift(a1)*(cord*wash+.005);
                link(q,edge,.024+.008*chord,.0068,
                    lerp(h.coat,h.deep,.23+.659*f),quill,lift(a0+(a1-a0)*f),.014);
            }
            // The broad pinions are individually articulated around the
            // hand. Outer fingers on the thermal rider separate at speed.
            for(int k=0;k<10;k++){
                double f=k/9.;
                D q=lerp(digit,wrist,f*.784+.106)-x*(.041*f);
                double l=(.168+(.033-.038*f)*std::sin(2.84*f))*scale;
                double slot=raptor?.032*std::cos(5.8*f):ashSpread*.024*std::cos(5.8*f);
                double extension=std::cos(1.465*f+.044)*l*(1.-fold);
                double rake=(std::sin(1.465*f+.044)+sweep)*l*chord;
                D tip=q+hand*(extension+slot)-x*rake+
                      air*(.011*(f-.5)+.028*power*std::sin(stroke-1.7-f)+.011*std::sin(5.*f));
                D pigment=(k==2&&(polar||tern||forest))?h.soft:lerp(h.deep,h.coat,.18*f);
                if(ash&&k<4)pigment=lerp(h.signal,h.deep,.12*k);
                link(q,tip,raptor?.019:.0165,.0048,pigment,quill,air+x*(.093*f),.01);
            }
            link(wrist+hand*.016-x*.034,digit-x*.026,.042,.016,forest?h.signal:h.coat,down,air,.017);
            if(ash){
                // A second independent pair of short mineral-dust sails.
                double aft=bodyAngle*.762+.421*power*std::sin(stroke-.846);
                D arm=tailRoot+x*.066+out*.019;
                D end=arm+span(aft)*(.198+.093*ashSpread)-x*(.046+.023*ashSpread);
                tendon(arm,end,.039,.013,h.coat,down,lift(aft),.48,1.09);
                for(int i=0;i<6;i++){
                    double f=i/5.;
                    D from=lerp(arm,end,f);
                    D to=from+span(aft)*(.051+.039*f)-x*(.119-.039*f)-lift(aft)*.021;
                    link(from,to,.022,.0057,lerp(h.signal,h.deep,f),quill,lift(aft),.01);
                }
            }
            // Tail feathers follow pitch and steering. The shore species
            // has a deeply forked tail. The canopy species carries ribbons.
            for(int i=0;i<5;i++){
                double f=i/4.;
                double span=tern?.082:raptor?.101:forest?.074:.062;
                double steer=(.013+.011*f)*a.turn;
                double draw=(tern?.078+.123*f*f:forest?.125-.043*f:.132-.042*f)*length;
                D tail=tailRoot+D{-draw,-.013-.016*std::sin(stroke*.321),(.007+span*f)*s+steer};
                link(tailRoot+x*.024+out*.008,tail,.022,.0054,i==4?h.soft:h.deep,quill,y,.012);
            }
            if(forest){
                D part=tailRoot+out*.013;
                for(int k=0;k<5;k++){
                    double v=stroke*.461-.618*k;
                    D next=part+D{-.063,.011*std::sin(v)-.015,.009*s+.008*std::cos(v)};
                    tendon(part,next,.0075,.0074,k==4?h.signal:h.coat,quill,y,.417,1.123);
                    part=next;
                }
            }
            D haunch=keel-x*.048+out*.021;
            D ankle=haunch-x*.072-y*.028;
            tendon(haunch,ankle,.012,.005,h.deep,down,y);
            for(int k=0;k<2;k++){
                D claw=ankle-x*.031+out*(.004+k*.011);
                tendon(ankle,claw,.004,.0015,h.signal,beak,y);
            }
        }
    }
    #include "fauna-aeriform.hpp"
    #include "fauna-tidal.hpp"
    void compose(){
        switch(a.kind){
        case Species::crucible:
        case Species::basaltback:shield();break;
        case Species::reedrunner:
        case Species::snowhoof:browser();break;
        case Species::tidal:swimmer();break;
        case Species::cloudwhale:aeriform();break;
        default:glider();break;
        }
    }
};
}
