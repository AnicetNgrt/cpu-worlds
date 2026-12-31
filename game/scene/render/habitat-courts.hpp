#pragma once
#include "parts.hpp"
#include "habitat-parcel.hpp"
#include "habitat-signs.hpp"
#include "habitat-demand.hpp"
#include "habitat-stalls.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace peri::metropolis {
namespace architecture {
using colonies::Pt;
using yard::Axes;
using yard::Kit;
// Parcel and transfer indexing share the same keyed decisions across VMs.
inline uint32_t choice(uint64_t seed,uint32_t key){
    uint64_t q=seed+0x9e3779b97f4a7c15ull*uint64_t(key+1);
    q=(q^(q>>30))*0xbf58476d1ce4e5b9ull;
    q=(q^(q>>27))*0x94d049bb133111ebull;
    return uint32_t((q^(q>>31))>>32);
}
inline double overlap(){
    static const double width=[](){
        const char* p=std::getenv("PERI_FABRIC_REACH");
        double percent=p?std::atof(p):8.;
        return std::isfinite(percent)?std::clamp(percent*.01,0.,.9):.08;
    }();
    return width;
}
struct Finish {
    int stone,rind,pane,lining,inset;
};
inline Finish materials(const tenancy::Demand& d,unsigned family){
    // Sintered local material reflects trade and exposure. One street
    // inherits a binder, but weathering and tenants vary by address.
    bool lunar=d.terrain==2;
    double stone=.59*d.accent(19)+.41*d.unit(32);
    double metal=.42*d.accent(31)+.35*d.unit(39)+.23*d.shift;
    double prestige=.51*d.capital+.22*d.exchange+.27*d.unit(64);
    int base=lunar?(stone>.82?tiles:stone>.56?basalt:stone>.28?iron:brick):
                   (stone>.89?limestone:stone>.63?brick:stone>.36?gunmetal:basalt);
    int casing=metal>.786?bronze:metal>.59?iron:metal>.42?gunmetal:
                d.exposed>.34&&!lunar?patina:obsidian;
    if(base==casing)casing=base==iron?gunmetal:iron;
    int panel=family==1?residence:d.shift>.57?vertical:prestige>.61?waterglass:
              d.service>.56?meeting:d.exchange>.42?galleria:office;
    int trim=prestige>.633?limestone:metal>.577?brick:stone>.61?iron:tiles;
    if(trim==base)trim=lunar?gunmetal:patina;
    int shadow=metal>.66?basalt:metal>.39?obsidian:iron;
    return {base,casing,panel,trim,shadow};
}
// Dimensions passed to the section methods are metres. Sections join
// by overlap at a physical occupied storey. A structural blade is a
// full inhabited wall or stair volume grounded on another section.
struct Builder {
    Kit& out;
    const Parcel& lot;
    Axes a;
    double X,Z,H,storey;
    unsigned level,program;
    Finish skin;
    tenancy::Demand demand;
    float mark;
    static constexpr double pi=3.14159265358979323846;
    uint32_t pick(unsigned key)const{return choice(lot.seed,key);}
    double value(unsigned k)const{return double(pick(k)>>8)/16777216.;}
    double signedUnit(unsigned k)const{return 2.*value(k)-1.;}
    Builder(Kit& target,const Parcel& q):out(target),lot(q),a(Axes{q.p}.yaw(q.yaw)),
        X(.5*q.width),Z(.5*q.depth),H(q.height),storey(q.family==1?3.26:q.family==7?4.08:3.88),
        level(std::min(q.detail,4u)),program(q.family&7){
        auto style=unsigned(q.style);
        demand=tenancy::Demand::parcel(lot);
        skin=materials(demand,program);
        unsigned fill=unsigned(.5+std::clamp(q.occupancy,0.,1.)*255.);
        mark=float(0x400000u|((style&127u)<<12)|(program<<9)|fill);
    }
    // Tenant addresses belong to a room, including the side of
    // the court it occupies. Quantise the authored coordinates
    // before page translation or physical rebates. This keeps two
    // banks of apartments on the same level from sharing every lamp.
    void tagged(double elevation,double x=0.,double z=0.){
        auto& piece=out.parts.back();
        piece.origin=mark;
        int mat=piece.skin&63;
        if(!((mat>=office&&mat<=atrium)||mat==meeting||mat==skylight))return;
        auto mm=uint32_t(std::llround(1000.*elevation));
        auto plan=uint32_t(std::llround(x*64.))*0xc178a1cdu;
        plan^=uint32_t(std::llround(z*64.))*0x5d463731u;
        auto offset=choice(lot.seed,mm^plan^0x7f21ad43u)&0x7fffu;
        piece.skin^=int(offset<<6);
        // Keep the site's assigned occupancy. The use of a room,
        // however, determines its opening hours. A public transfer
        // follows public hours. Keep the special floor heights of
        // homes and of mixed-use districts across the transfer.
        if((program!=1&&program!=7)&&mark!=float(unsigned(mark))){
            unsigned use=unsigned(program);
            if(mat==galleria)use=elevation<18.?0u:3u;
            else if(mat==atrium&&demand.exchange>.41)use=3;
            else if(mat==vertical&&demand.shift>.39)use=4;
            piece.origin=float((unsigned(mark)&~(7u<<9))|(use<<9))+.5f;
        }
    }

    void tagged(){tagged(out.parts.back().mid.y-lot.p.y);}
    struct Course {double x,z,y,rx,rz;};
    Course fit(Course p)const{
        p.y=std::clamp(p.y,0.,H);
        p.rx=std::max(0.,std::min(p.rx,X-std::abs(p.x)));
        p.rz=std::max(0.,std::min(p.rz,Z-std::abs(p.z)));
        return p;
    }
    void cut(int finish,Course lower,Course upper,double corner=.25,
             double foot=0.,double head=0.){
        auto l=fit(lower),r=fit(upper);
        double roomX=X-std::max(std::abs(l.x),std::abs(r.x));
        double roomZ=Z-std::max(std::abs(l.z),std::abs(r.z));
        l.rx=std::min(roomX,l.rx);r.rx=std::min(roomX,r.rx);
        l.rz=std::min(roomZ,l.rz);r.rz=std::min(roomZ,r.rz);
        if(std::min({l.rx,r.rx,l.rz,r.rz,r.y-l.y})<.004)return;
        const double address=.5*(l.y+r.y),x=.5*(l.x+r.x),z=.5*(l.z+r.z);
        if(foot<0.)l.y=std::max(0.,l.y+foot);
        if(foot>0.||head>0.){
            // Trim the installed flashing into the nominal storey. Keep
            // the unchanged wall slope, tenant address and solar chart.
            double height=r.y-l.y;
            auto at=[&](double v){
                auto lerp=[&](double x,double y){return x+(y-x)*v;};
                return Course{lerp(l.x,r.x),lerp(l.z,r.z),lerp(l.y,r.y),lerp(l.rx,r.rx),lerp(l.rz,r.rz)};
            };
            auto start=at(std::clamp(foot/height,0.,.21));
            r=at(1.-std::min(head/height,.21));
            l=start;
        }
        // A common chart for all ten planes. Shear and taper modify
        // the normals, not the address or day/night cycle of a room.
        Axes section{a.base,a.x,a.z,a.y};
        out.loft(section,finish,{l.y,l.x,l.z,l.rx,l.rz,corner},
                  {r.y,r.x,r.z,r.rx,r.rz,corner});tagged(address,x,z);
    }
    void arc(int mat,double x0,double z0,double y0,double x1,double z1,double y1,
             double rx,double rz,double foot,double brow,double bulge){
        double mx=.5*(x0+x1),mz=.5*(z0+z1),dx=.5*(x1-x0),dz=.5*(z1-z0);
        y0=std::clamp(y0,0.,H);y1=std::clamp(y1,0.,H);
        rx=std::min(rx,X-std::abs(mx)-std::abs(dx));
        rz=std::min(rz,Z-std::abs(mz)-std::abs(dz));
        if(std::min({rx,rz,y1-y0})<.004)return;
        out.profile(a,mat,{x0,y0,z0},{x1,y1,z1},rx,rz,foot,brow,bulge);
        tagged(.5*(y0+y1),mx,mz);
    }
    // A slim illuminated ceramic return wraps a broad opening. All
    // exposed edges terminate against one of the inhabited sections.
    void reveal(int mat,double x,double z,double y,double rx,double rz,double height){
        arc(mat,x,z,y,x,z,y+height,rx,rz,.926,.993,.074);
    }
    double terrace(double t,int floors=1)const{
        double pitch=floors*storey;
        return H>3.1*pitch?std::clamp(pitch*std::round(H*t/pitch),pitch,H):t*H;
    }
    // A winding public ravine is cut through the terraces. Offsetting
    // consecutive courts opens daylight all the way to the low address.
    void ravine(){
        int wings=2+int(pick(91)%2);
        double hand=pick(95)&1?1.:-1.;
        double drift=.074*signedUnit(32);
        for(int i=0;i<wings;i++){
            double t=(i+.5)/wings;
            double z=Z*(1.68*t-.795);
            double bend=drift+.176*std::sin(5.41*t+2.6*value(41));
            for(int j:{-1,1}){
                double k=hand*j;
                double x=X*(k*(.54+.074*std::cos(5.14*t))+bend);
                double l=X*(k*.644+.5*bend);
                double r=Z*(.954/wings+.136);
                double top=i==0&&j==1?H:terrace((.66-.41*t+.095*j+.068*signedUnit(71+i+7*(j+1))));
                top=std::clamp(top,H*.147,H*.96);
                if(i==0&&j==1)top=H;
                arc(i==0&&j==1?skin.stone:skin.pane,x,z,0,l,z-.116*Z,top,
                    X*(.445+.033*value(44+i)),r,1.,.51+.17*value(81+i),.142);
                if(level>=1){
                    double rz=r*.77;
                    arc(i==0&&j==1?skin.pane:skin.lining,x-.19*k*X,z+.054*Z,0,
                        l-.103*k*X,z-.084*Z,top*.791,
                        X*.267,rz,.92,.585,.211);
                }
                if(level>=2)reveal(skin.rind,l,z-.116*Z,top*.942,X*.235,.56*r,top*.051);
                if(level>=3){
                    double y=terrace(.172);
                    double p=.33*X*k+.46*bend*X;
                    arc(skin.pane,p,z,0,p,z-.034*Z,y,.178*X,.864*r,.736,1.,.04);
                    reveal(moss,p,z-.034*Z,y-.08,.175*X,r*.83,.139);
                }
            }
        }
        // Public archives close the narrow end of the rift, leaving a
        // long sightline at grade to the backlit entrance.
        arc(galleria,drift*X,-.63*Z,0,-.08*X,-.66*Z,terrace(.33),.62*X,.33*Z,.94,.66,.09);
    }
    void terraceGate(){
        double side=(pick(17)&1)?1.:-1.;
        double g=.102+.068*value(26),a=.39+.21*value(30);
        int n=std::clamp(int(H/(storey*1.43)),3,6);
        for(int i=0;i<n;i++){
            double f=double(i)/n,k=double(i+1)/n;
            double y=i?terrace(.844*f):0,t=i==n-1?.844*H:terrace(.844*k);
            if(t-y<.1)continue;
            double depth=Z*(.91-.53*f),z=-Z*f*.317;
            for(int j:{-1,1}){
                double ell=.494-.259*f;
                double gap=g*(1.+.87*f);
                double x=X*(side*j*(ell+gap)+.107*signedUnit(20)*f);
                double r=X*ell;
                cut(j==1?skin.stone:(i==0?skin.pane:skin.lining),{x,z,y,r,depth},{x,z-.063*Z,t,.913*r,depth*.929},a);
                if(level>=1){
                    double hh=std::min(2.84,.49*(t-y));
                    cut(skin.pane,{x,z+.034*Z,y,r*.927,.981*depth},
                        {x,z+.032*Z,y+hh,r*.938,.961*depth},a*.96);
                }
                if(level>=2){
                    double crown=std::min(.81,(t-y)*.166);
                    cut(i%2==0?skin.rind:skin.inset,{x,z-.06*Z,t-crown,.954*r,depth*.924},
                         {x,z-.06*Z,t-.044,.976*r,depth*.95},a);
                }
            }
        }
        cut(skin.inset,{0,-.529*Z,0,.49*X,.352*Z},{.1*X,-.416*Z,H*.801,.217*X,.212*Z},.26);
        double x=side*X*(g*1.62+.292);
        cut(skin.pane,{x,-.283*Z,.826*H,.252*X,.37*Z},
                      {x,-.317*Z,H,.119*X,.208*Z},.51);
        if(level>1){
            auto count=std::clamp(int(H*.34),4,14);
            double span=Z*.831/count,height=std::min(.194*count,.117*H)/count;
            for(int i=0;i<count;i++){
                double z=.51*Z-span*i,h=height*(i+1);
                cut(i%4==3?skin.rind:skin.stone,{0,z,0,g*X*.99,span*.501},
                    {0,z,h,g*X*.966,span*.501},.064);
            }
        }
    }
    // A fluted nave grows around a rising public atrium. Its buttressing
    // side chambers are occupied to the ground. The opening is a narrow
    // canyon, not a row of exposed columns.
    void calyx(){
        double s=pick(64)&1?-1.:1.;
        double fold=.15+.193*value(65),peak=.67+.16*value(70);
        arc(skin.pane,0,-.076*Z,0,-.209*s*X,-.231*Z,H,
            .587*X,.72*Z,.844,.22,.314);
        arc(skin.stone,-s*X*.362,-Z*.119,0,-s*X*fold,-.351*Z,.985*H,
            X*.576,Z*.58,1.,.317,.263);
        arc(skin.lining,s*X*.426,-Z*.046,0,s*X*(.609-fold),-.196*Z,peak*H,
            X*.539,Z*.719,1.,.419,.192);
        arc(skin.rind,-.087*s*X,-Z*.541,0,-s*X*.228,-.471*Z,H*.993,
            .361*X,.425*Z,.951,.246,.297);
        if(level>0)for(int j:{-1,1}){
            double t=j==1?peak:1.,dir=j*s;
            arc(skin.pane,dir*X*.631,.145*Z,0,dir*X*.511,-.29*Z,t*H*.81,
                X*.329,Z*.511,.969,.24,.221);
            arc(skin.stone,dir*X*.325,.531*Z,0,dir*X*.235,-Z*.104,t*H*.717,
                X*.27,Z*.37,.972,.331,.115);
        }
        if(level>1)for(int j:{-1,1}){
            double dir=j*s,top=H*(j<0?.783:.598);
            for(int i=0;i<3;i++){
                double step=(i+.5)/3.;
                double x=X*(.26+.489*step),z=Z*(.638-.347*step);
                arc(i==0?skin.rind:skin.lining,dir*x,z,0,
                    dir*X*(.226+.237*step),-.187*Z,top*(1.-.39*step),
                    .085*X,Z*.339,.701,.233,.173);
            }
        }
        if(level>2){
            arc(skin.pane,.013*X,.609*Z,0,0,.421*Z,terrace(.19),.269*X,.248*Z,.994,.726,.074);
            reveal(skin.inset,.013*X,Z*.666,.034,.263*X,.202*Z,.29);
        }
    }
    // A midrise residence is wrapped in continuously rising, occupied
    // corner apartments. The seam rotates around a common service core.
    void nacre(){
        int wraps=std::clamp(int(H/(storey*1.6)+.5),3,8);
        double turn=value(12)*pi,sign=pick(6)&1?1.:-1.;
        double palace=.457+.136*value(27);
        arc(skin.inset,0,-.105*Z,0,.071*X,-.192*Z,H*.991,
            X*palace,Z*.54,.898,.636,.12);
        for(int i=0;i<wraps;i++){
            double f=double(i)/wraps,t=double(i+1)/wraps;
            double y=f*H,h=(t-f)*H;
            double angle=turn+i*sign*(.482+value(25)*.253);
            double off=.153+.154*std::sin(pi*f);
            double x=X*off*std::sin(angle),z=Z*off*std::cos(angle);
            double radius=.882-.102*f;
            double r=X*radius,s=Z*radius;
            double lip=std::min(.648,.217*h);
            arc(program==1?residence:skin.pane,x,z,y,x,z,t*H,r,s,.869,.991,.031);
            if(level>0)arc(i%3==0?skin.rind:skin.stone,x,z,t*H-lip,x,z,t*H-.033,
                         r+.051*X,s+.051*Z,.931,.999,.073);
            if(level>1){
                double px=.387*X*std::sin(angle+.982),pz=.389*Z*std::cos(angle+.982);
                arc(skin.stone,px,pz,y,px*.837,pz*.837,t*H-.089,X*.487,Z*.491,.961,.985,.036);
            }
            if(level>2){
                double px=.535*X*std::sin(angle-.374),pz=.535*Z*std::cos(angle-.374);
                arc(skin.lining,px,pz,y,px,pz,y+.32*h,X*.405,Z*.449,.931,.991,.074);
                reveal(moss,px,pz,y+.32*h-.022,X*.383,Z*.42,.082);
            }
        }
    }
    // Stacked wings taper around a pair of tall split-light galleries.
    // The core remains visible in section. Upper floors are offset along
    // the leeward side and recede at the corner nearest the entrance.
    void keel(){
        double s=pick(10)&1?1.:-1.,b=.07+.14*value(85);
        double shift=.167*s*X;
        cut(skin.inset,{0,-.259*Z,0,.53*X,.511*Z},
                       {shift,-.463*Z,H,.183*X,.186*Z},.362);
        for(int j:{-1,1}){
            double x=j*s,h=H*(j==1?.962:.687+.18*value(74));
            double wing=x*X*.369,tip=shift+x*X*.149;
            cut(j==1?skin.stone:skin.lining,{wing,-.1*Z,0,.581*X,.716*Z},
                         {tip,-.417*Z,h,.136*X,.233*Z},.565);
            cut(skin.pane,{.711*wing,.17*Z,0,.41*X,.716*Z},
                         {tip,-.291*Z,h*.968,.087*X,.343*Z},.636);
            if(level>0){
                cut(skin.rind,{wing*1.443,-.054*Z,0,.119*X,.866*Z},
                       {tip+x*b*X,-.44*Z,h*.89,.066*X,.118*Z},.43);
                arc(skin.pane,wing*1.73,-.026*Z,0,tip*1.493,-.437*Z,h*.83,
                    .328*X,.523*Z,1.,.119,.038);
            }
            if(level>1){
                int n=std::clamp(int(h/(storey*3.1)),2,7);
                for(int i=0;i<n;++i){
                    double f=(i+.461)/n*.909;
                    double z=(.78-1.11*f)*Z;
                    double xx=wing*(.779-f*.689)+tip*f;
                    double rx=.286*X*(1-.831*f);
                    cut(i%2==0?skin.stone:skin.rind,{xx,z,h*f,rx,.256*Z},
                        {xx,z-.06*Z,h*(f+.026),rx*.956,.239*Z},.554);
                }
            }
        }
    }
    // Sintered earthen galleries are placed across the slope. The large
    // lower galleries can house material handling and cooling equipment.
    // Smaller occupied recesses share the same retaining shell.
    void kiln(){
        unsigned n=3+(pick(6)%2);
        double s=pick(40)&1?1.:-1.;
        arc(skin.stone,0,-.061*Z,0,.169*s*X,-.287*Z,H*.728,
            .826*X,.657*Z,1.,.42,.116);
        for(unsigned j=0;j<n;++j){
            double f=double(j)/double(n-1);
            double x=s*X*(f*1.308-.654);
            double z=Z*(.327-.63*std::pow(f-.577,2.));
            double h=H*(j+1==n?1.:.473+.397*f+.079*signedUnit(34+j));
            double r=X*1.28/n,b=Z*(.543+.09*value(54+j));
            double tx=.756*x,tz=Z*(-.415+.21*f);
            arc((j&1)?skin.pane:skin.stone,x,z,0,tx,tz,h,
                r,b,.989,.314+f*.23,.19);
            if(level>0){
                arc(skin.pane,x,z+.174*Z,0,tx,tz+.302*Z,h*.891,
                    r*.711,b*.747,1.,.541,.046);
                reveal(skin.rind,tx,tz,h-.081*h,.462*r,.426*b,.076*h);
            }
            if(level>1){
                for(int l=1;l<4;l++){
                    double t=l*.209;
                    arc((l==2)?skin.rind:skin.inset,x*(1.-t)+tx*t,z*(1.-t)+tz*t,h*t,
                        x*(1.-t)+tx*t,z*(1.-t)+tz*t,h*t+std::min(1.04,h*.031),
                        r*(1.031-.436*t),b*(1.144-.317*t),.975,1.,.04);
                }
            }
        }
        if(level>2)arc(office,.0*X,.531*Z,0,-.048*X,.42*Z,.311*H, .691*X,.377*Z,.892,.886,.09);
    }
    void valley(){
        auto s=(pick(1)&1)?1.:-1.;
        int count=int(pick(7)%3)+3;
        for(int j:{-1,1}){
            double dir=j*s,spin=.338+.119*value(90);
            double high=j==1?H:H*(.632+.19*value(83));
            double g=X*dir;
            arc(skin.stone,g*.362,-Z*.132,0,g*.536,-Z*.338,high,
                X*.427,Z*.611,.91,.625,.128);
            arc(skin.pane,g*.417,Z*.369,0,g*.475,-Z*.276,high*.907,
                X*.39,Z*.513,.738,.717,.216);
            if(level>0)for(int i=0;i<count;i++){
                double t=(i+1.)/(count+1.);
                double k=(t-.5)*2;
                double x=g*(.449+spin*std::cos(k*1.436)),z=Z*k*.879;
                double height=high*(.612-.19*k+.044*std::cos(k*2.7));
                arc((i&1)?skin.lining:skin.rind,x,z,0,g*.533,Z*(.52*k-.186),
                    height,.2*X,.398*Z,1.,.361,.038);
                if(level>2)arc(atrium,x*.946,z+.022*Z,0,g*.514,Z*(.563*k-.142),
                    height*.901,.162*X,.383*Z,1.,.431,.067);
            }
        }
        // Theatre chambers with occupied galleries face the plaza.
        arc(galleria,0,-.416*Z,0,0,-.5*Z,terrace(.31),.492*X,.388*Z,1.,.638,.092);
        if(level>1)arc(skin.rind,0,-.43*Z,0,0,-.47*Z,terrace(.16),.554*X,.473*Z,.883,1.,.158);
    }
    void ambo(){
        double sr=(pick(18)&1)?1.:-1.;
        double r=H*(.426+.176*value(23));
        for(int j:{-1,1}){
            double dx=sr*j*X;
            double y=j>0?r:.793*r;
            arc(skin.stone,dx*.376,.061*Z,0,dx*.511,-.109*Z,y,.471*X,.831*Z,.749,.518,.595);
            arc(skin.pane,dx*.337,.272*Z,0,dx*.523,.119*Z,y*.864,.318*X,.674*Z,.811,.811,.511);
            cut(skin.lining,{dx*.397,-.407*Z,0,.396*X,.546*Z},
                        {dx*.171,-.48*Z,j>0?H:H*.663,.097*X,.237*Z},.51);
            if(level>0)arc(skin.pane,dx*.457,-.292*Z,0,dx*.235,-.457*Z,
                j>0?.936*H:.611*H,.32*X,.343*Z,1.,.182,.082);
            if(level>1){
                int n=std::clamp(int(y/3.61),2,7);
                for(int l=1;l<n;l++){
                    double f=double(l)/n,rr=std::sin(f*pi);
                    double w=dx*(.38+.112*f),z=Z*(.061-.156*f);
                    reveal(l%3?skin.rind:skin.inset,w,z,f*y,X*(.297+rr*.176),
                           Z*(.632+rr*.215),std::min(.727,.166*(y/n)));
                }
            }
        }
    }
    // Stone streets continue through several parcels. Only the end bay
    // of a run exposes a return. A pair of independently generated lots
    // shares these five end conditions in street coordinates: tangent,
    // height, pavement, cornice and occupied depth.
    void cliff(){
        const double seam=std::min(H,3.83);
        const double lh=lot.join&1?std::clamp(lot.west>0?double(lot.west):seam,2.,H):.55*H;
        const double rh=lot.join&2?std::clamp(lot.east>0?double(lot.east):seam,2.,H):.53*H;
        const double phase=double(unsigned(lot.style)&127)*.493;
        const double interval=10.+3.*std::sin(phase);
        const int n=std::clamp(2+int(2*X/interval),4,14);
        const double publicDepth=std::min(5.31,Z*.776);
        auto contour=[&](double x){
            double s=x+lot.datum;
            return Z-1.10-.557*std::sin(phase+s*.143)-.313*std::sin(s*.306-.91*phase);
        };
        auto crest=[&](int i,double x){
            if(i==0)return lh;
            if(i==n)return rh;
            double t=double(i)/n,shift=std::sin(pi*t);
            double swell=.46+.227*std::sin(phase+(x+lot.datum)*.118);
            return std::clamp((lh+t*(rh-lh))*(1.-shift)+swell*shift*H,3.,H);
        };
        Axes street{a.base,a.z,a.y,a.x};
        auto band=[&](double x,double z,double y,double x2,double z2,double y2,
                      double depth,double height,double bevel,int mat){
            if(std::min({x2-x,depth,height})<=.008)return;
            out.loft(street,mat,{x,z-.5*depth,y-.5*height,.5*depth,.5*height,bevel},
                                 {x2,z2-.5*depth,y2-.5*height,.5*depth,.5*height,bevel});
            out.parts.back().origin=mark+256.f;
        };
        for(int i=0;i<n;++i){
            double x0=X*(2.*i/n-1.),x1=X*(2.*(i+1)/n-1.);
            double z0=contour(x0),z1=contour(x1);
            double h0=crest(i,x0),h1=crest(i+1,x1);
            double sag=std::min(h0,h1),jump=std::abs(h0-h1);
            int steps=std::clamp(int(1.+jump/std::max(.572*sag,.1)),1,9);
            int mat=(i==0||i==n-1)?skin.stone:(i%3?skin.pane:skin.lining);
            for(int j=0;j<steps;++j){
                double k=double(j)/steps,g=double(j+1)/steps;
                double x=x0+k*(x1-x0),x2=x0+g*(x1-x0);
                double z=z0+k*(z1-z0),z2=z0+g*(z1-z0);
                double y=h0+k*(h1-h0),y2=h0+g*(h1-h0);
                double height=std::min(y,y2);
                // The lower passage is recessed into a continuous
                // occupied base, with commercial suites at street level.
                double foot=std::min(height,.139+std::abs(y-y2));
                band(x,z-.154,foot,x2,z2-.154,foot,publicDepth-.249,foot,.17,galleria);
                band(x,z,y,x2,z2,y2,publicDepth,height,.21,mat);
            }
            if(level>0)band(x0,z0+.086,h0-.053,x1,z1+.086,h1-.053,
                           .526,std::min(.669,.19*sag),.619,skin.rind);
            if(level>1)band(x0,z0-.307,h0-.062,x1,z1-.307,h1-.062,
                            1.671,std::min(.891,.22*sag),.27,moss);
            if(level>2)band(x0,z0+.111,h0-.314,x1,z1+.111,h1-.314,
                            .197,.076,.13,((i+int(lot.style))%5)?skin.inset:warm);
        }
        // Tall occupied pieces rise behind the stepped street rather
        // than growing independently through its continuous front.
        // The buildable area behind a continuous street inherits its
        // actual depth. Its silhouette follows the occupancy and purpose
        // of the block. The independent strip at the front stays sealed.
        const auto initial=a;
        const double original=Z;
        const double margin=std::min(.445*Z,.5*(publicDepth+.384));
        a=a.shift({0.,0.,-margin});
        Z-=margin;
        if(std::min(X,Z)>2.57&&H>=4.64)mount();
        else{
            double hand=pick(74)&1?-1.:1.;
            cut(skin.stone,{-.062*hand*X,0,0,.901*X,.93*Z},
                           { .071*hand*X,0,H,.811*X,.93*Z},.33);
            cut(skin.pane, { .139*hand*X,0,0,.61*X,.987*Z},
                           {-.031*hand*X,0,.922*H,.76*X,.952*Z},.211);
        }
        Z=original;
        a=initial;
    }
    unsigned language()const{
        return demand.envelope(2.*X,2.*Z);
    }
    bool newSection();
    IN_CROWD void construct(bool ground=true)
#ifdef PART_CROWD
    {
        if(std::min({X,Z,H})<.059||!std::isfinite(X+Z+H+lot.yaw+lot.occupancy))return;
        int previous=out.identity;
        out.identity=int(65536u+(pick(0)&0xffffu));
        if(newSection()){}
        else if((lot.join&3)&&std::min(X,Z)>=3.49&&H>=3.999)cliff();
        else if(std::min(X,Z)<2.57||H<4.64){
            arc(skin.pane,0,.023*Z,0,0,-.083*Z,H,.931*X,.89*Z,1.,.815,.068);
            arc(skin.stone,-.11*X,-.174*Z,0,-.11*X,-.174*Z,H*.98,.876*X,.792*Z,.964,.937,.094);
        }else mount();
        if(ground)tenancy::frontage(out,lot,a,demand);
        out.identity=previous;
    }
#else
    ;
#endif
    void mount(){
        switch(language()){
            case 0:ravine();break;
            case 1:terraceGate();break;
            case 2:calyx();break;
            case 3:nacre();break;
            case 4:keel();break;
            case 5:kiln();break;
            case 6:valley();break;
            case 7:ambo();break;
        }
    }
};
}
inline void developParcel(yard::Kit& out,const Parcel& lot){
    if(std::isfinite(lot.p.x+lot.p.y+lot.p.z+lot.occupancy))architecture::Builder(out,lot).construct();
}
}
#include "habitat-sections.hpp"
