#pragma once
#include "parts.hpp"
// World-anchored outcrops. Every piece is bounded by the same planes
// as the flight collision solver. Coordinates
// are planet-centred doubles until after camera subtraction.
namespace peri::geo::strata {
using shadeworld::D;
constexpr double tau=shadeworld::tau;
constexpr int faces=14;
constexpr double spacing[7]={8.25,36.75,171.25,802.5,3.22,.921,.281};
constexpr unsigned lithicSeed[5]={0,0,2081u,9973u,7621u};
constexpr double chance[5][7]={{},{},{.6,.1,0.,0.,.64,.64,.64},{.126,.083,.061,.048,.314,.446,.575},{.111,.087,.068,.054,.116,.169,.241}};
inline uint32_t mixHash(uint32_t s){
    s=(s^(s>>16))*0x7feb352du;
    s=(s^(s>>15))*0x846ca68bu;
    return s^(s>>16);
}
inline double sample01(uint32_t x){return double(mixHash(x)>>8)*(1./16777216.);}
inline double length(D p){return std::sqrt(p.scalar(p));}
inline double satD(double x){return std::max(0.,std::min(1.,x));}
inline double smoothD(double x){x=satD(x);return x*x*(3-2*x);}
// Read the parent material before breaking it into pieces. The octahedral
// differential is tangent to the sphere. Its signed relief gradient gives
// a consistent strike even where the local loose surface is almost flat.
struct Province {
    D gradient{};
    double crust=.5,rupture=.3,ridge=.3,vein=.4,scar=.5,flow=.5;
    void read(int id,D n,double radius){
        const auto* table=paleo::archive(id);
        if(!table)return;
        const double inv=1./(std::abs(n.x)+std::abs(n.y)+std::abs(n.z));
        const double mag=table->n*.5,fold=std::max(0.,-n.y);
        const double sx=n.x<0.?-1.:1.,sy=n.y<0.?-1.:1.,sz=n.z<0.?-1.:1.;
        double u=(n.x+sx*fold)*inv,v=(n.z+sz*fold)*inv;
        double x=(1.+u)*mag+.5,y=(1.+v)*mag+.5;
        int i=int(x),j=int(y),step=table->stride,k=i+j*step;
        double a=x-i,b=y-j;
        const auto* g=table->geometry+k;
        auto at=[&](const uint32_t* q,int bit){
            auto code=[&](int t){return double((q[t]>>bit)&255u);};
            return (((1.-a)*code(0)+a*code(1))*(1.-b)+((1.-a)*code(step)+a*code(step+1))*b)*(1./255.);
        };
        crust=at(g,16);rupture=at(g,24);ridge=at(table->texture+k,8);
        vein=at(table->state+k,id==2?0:24);
        scar=at(table->state+k,16);flow=at(table->state+k,8);
        auto h=[&](int t){return double(g[t]&65535u);};
        double du=(1.-b)*(h(1)-h(0))+b*(h(step+1)-h(step));
        double dv=(1.-a)*(h(step)-h(0))+a*(h(step+1)-h(1));
        D m{sx,sy,sz};
        D gradU=D{1.,n.y<0.?-sx:0.,0.}-m*u;
        D gradV=D{0.,n.y<0.?-sz:0.,1.}-m*v;
        gradient=(gradU*du+gradV*dv)*(mag*.25*inv/radius);
    }
};
inline double substrate(int id,D point,uint32_t key){
    // Memoize the bed, never a camera-relative height or orientation.
    struct Datum { D position; double surface; int id; };
    thread_local auto sites=std::make_unique<Datum[]>(16384);
    auto& e=sites[mixHash(key)&16383];
    if(e.id!=id||e.position.x!=point.x||e.position.y!=point.y||e.position.z!=point.z){
        Frame frame;
        frame.init(id,point.x,point.y,point.z);
        e={point,frame.scalarHeight*1.e6,id};
    }
    return e.surface;
}
// How much of the ground here a young crater of Cinder threw out, 0 to 1.
inline double young(D up,double r){
    const double at[3]={up.x*r,up.y*r,up.z*r};
    const F share=::peri::craters::field(at,V(0.f),V(Vec{float(up.x),float(up.y),float(up.z)}),F(0.f)).fresh;
    return _mm512_cvtss_f32(share.v);
}
struct Site {
    uint32_t hash;
    D up,east{},north;
    double radius,bed,dip=0.,grade=0.,base=0.,damage,facies;
    int count,body,layer,family;
    bool pick(int id,int k,int i,int j,int z,double r){
        body=id;layer=k;
        hash=uint32_t(i)*pitchX+uint32_t(j)*pitchY+uint32_t(z)*pitchZ+(lithicSeed[id]+k*17)*0x4ab127ddu;
        const double draw=sample01(hash),rate=chance[id][k];
        if(draw>rate*(id==4?3.04:1.55))return false;
        const double cell=spacing[k];
        D raw=D{i+.14+.72*sample01(hash+1),j+.14+.72*sample01(hash+2),z+.14+.72*sample01(hash+3)}*cell;
        const double size=length(raw);
        if(std::abs(size-r)>.304*cell)return false;
        double stress=0.;
        if(id==4){
            auto wave=[&](double stride){
                D p=raw*(1./(stride*cell));
                int x=int(std::floor(p.x)),y=int(std::floor(p.y)),z=int(std::floor(p.z));
                uint32_t a=uint32_t(x)*pitchX+uint32_t(y)*pitchY+uint32_t(z)*pitchZ+0x6412b95fu;
                return geo::scalar(0,a,p.x-x,p.y-y,p.z-z).h;
            };
            stress=smoothD((.218-std::abs(wave(5.41)+.176*wave(1.37)))/.183);
            if(draw>rate*(.256+2.78*stress))return false;
        }
        up=raw*(1./size);
        Province p;
        p.read(id,up,r);
        damage=satD(.58*p.rupture+.19*p.ridge+.14*p.vein+.09*p.scar);
        // On Cinder stones lie where a young impact threw them. Small impacts have ground the older ones to dust.
        const double fresh=id==2?young(up,r):0.;
        double density=id==2?.015+1.5*fresh:
                       id==3?.275+1.163*damage+.43*p.flow+.41*p.vein:
                       (.166+2.099*stress)*(.72+.75*damage+.46*p.vein);
        if(id==3){
            // Narrow strips on a fault flank, broad quiet ground between them.
            // A coarse pressure seam carries remnants through multiple levels.
            D p=up*(r/(k==3?4170.:k>=4?40.63:472.8));
            int x=int(std::floor(p.x)),y=int(std::floor(p.y)),z=int(std::floor(p.z));
            uint32_t a=uint32_t(x)*pitchX+uint32_t(y)*pitchY+uint32_t(z)*pitchZ+0x6412b95fu;
            double field=geo::scalar(0,a,p.x-x,p.y-y,p.z-z).h;
            double shear=smoothD((.39-std::abs(field+.152*damage))/.33);
            density*=.46+.931*shear;
        }
        if(draw>rate*density||terrace::weight(id,up.x,up.y,up.z,.83*cell+9.)>.96)return false;
        const double q=sample01(hash+5);
        radius=cell*(k<4?.068+.151*q:.044+.211*q*q);
        bed=satD(.42*p.crust+.21*p.scar+.21*p.flow+.16*sample01(hash+18));
        // An exposure traverses an entire province. The faces of a
        // flow front or a pressure ridge share its conditions even
        // when they belong to neighbouring fracture sites.
        double plate=k==3?6910.:k>=4?103.2:951.;
        D m=up*(r/plate);
        int mx=int(std::floor(m.x)),my=int(std::floor(m.y)),mz=int(std::floor(m.z));
        uint32_t code=uint32_t(mx)*pitchX+uint32_t(my)*pitchY+uint32_t(mz)*pitchZ+0x6412b95fu;
        double fabric=smoothD(.5+.952*geo::scalar(0,code,m.x-mx,m.y-my,m.z-mz).h);
        facies=satD(.138*sample01(hash+42)+.621*fabric+.241*damage);
        const double state=sample01(hash+11),breakup=sample01(hash+12);
        if(id==2){
            family=breakup<.3?2:0;          // loose blocks only: no ledges on a moon ground to dust
        }else if(id==3){
            family=state<(.08+.301*p.flow+.202*p.ridge)*(.198+.921*facies)?3:breakup<.149+.251*damage+.13*p.vein+.177*facies?4:5;
        }else{
            family=state<.136+.367*stress+.347*damage+.159*p.vein+.163*facies?7:breakup<.51+.37*p.crust?6:8;
        }
        if(k>=4){
            // Grains and recent falls retain their parent chemistry.
            if(id==3&&family==3)family=4;
            if(id==4&&state>.56*damage+.33*stress)family=8;
        }
        count=k<4?3+int(4*sample01(hash+6)):1+int((k==4?3.11:2.16)*sample01(hash+6));
        if(id==4&&k<4)count+=int(4.1*stress);
        if(family==3)count+=1+int(1.85*damage);
        // Keep only the parent gradient until a page requests real pieces.
        north=p.gradient;
        return true;
    }
    void prepare(double r){
        D u=(std::abs(up.y)<.934?D{0,1,0}:D{1,0,0}).cross(up).unit();
        D v=up.cross(u);
        D downhill=north*(-1.);
        double az=tau*sample01(hash+4);
        base=r+substrate(body,up,hash+21371u);
        if(layer<4){
            double h=1.27*radius;
            auto slope=[&](D a,uint32_t k){
                return (base-r-substrate(body,(up*r+a*h).unit(),hash+k))/h;
            };
            downhill=downhill*.36+u*slope(u,7101)+v*slope(v,7103);
        }
        grade=length(downhill);
        D fall=downhill+(u*std::cos(az)+v*std::sin(az))*.017;
        east=fall.cross(up).unit();
        north=up.cross(east);
        // At the angle of repose loose clasts give way to rooted ledges.
        if(grade>.71&&family==0&&body!=2)family=1;
        dip=(sample01(hash+8)-.5)*(.133+.481*damage)-std::min(.367,.578*grade);
    }
};
struct Polytope {
    D center,up,east,north;
    D normals[faces];
    double offsets[faces];
    double scale,height,extent;
    D bedding;
    double bed,dip,phase,bevel;
    int family;
    uint32_t hash;
    int count;
    IN_ROCKS void form(const Site& s,int j,double r)
#ifdef PART_ROCKS
    {
        hash=s.hash+uint32_t(j)*0x168492edu+21371u;
        auto at=[&](uint32_t n){return sample01(hash+n);};
        auto whole=[&](uint32_t n){return sample01(s.hash+n);};
        const double t=double(j)/std::max(1,s.count-1);
        const double side=j&1?-1.:1.;
        const double rank=double((j+1)/2);
        family=s.family;
        bed=s.bed;dip=s.dip;
        bedding=(s.up-s.north*dip).unit();
        // x follows strike, z runs downhill. Dimensions are half-lengths
        // in units of the parent radius, converted once below.
        double x=0.,z=0.,turn=0.,lean=0.,rake=-dip;
        double L,W,H,lift,edge;
        bool column=family==3;
        if(family==0){
            // Rockfall. The coarsest detached blocks outrun their fines.
            if(j){
                x=side*(.32+.51*at(2)+.32*t);
                z=.3+1.86*t+.28*(at(1)-.5);
            }
            double d=j?.24+.25*t+.15*at(6):.85+.22*at(6);
            L=d*(.803+.37*at(7));W=d*(.44+.38*at(8));H=d*(.327+.397*at(9));
            turn=(at(3)-.5)*2.1;lean=.54*(at(4)-.5);rake+=.41*(at(5)-.5);
            lift=.22+.19*at(10);edge=.79+.21*at(21);
        }else if(family==1){
            // A retreating sedimentary step. A spine of connected beds
            // sheds angular detritus into one side of the talus apron.
            bool apron=j>=3;
            if(j){
                x=apron?(at(2)-.5)*2.73:side*(1.15+.36*at(1));
                z=apron?.83+.99*at(1):.19*(at(2)-.5);
            }
            double d=apron?.31+.26*at(6):j?.633+.19*at(6):1.;
            L=d*(apron?.812+.301*at(7):1.061+.364*at(7));
            W=d*(.427+.327*at(8));
            H=d*(apron?.31+.376*at(9):.218+.432*whole(27)+.216*at(9));
            turn=(at(3)-.5)*(apron?1.67:.21);
            lean=(at(4)-.5)*(apron?.72:.064);rake+=(at(5)-.5)*(apron?.79:.065);
            lift=apron?.094+.213*at(10):.34+.31*at(10);edge=apron?.81:.251+.216*at(21);
        }else if(family==2||family==8){
            // Fragmentation about the remnant impact block or a buried
            // ice raft. Two uneven lobes and an open lee are intentional.
            if(j){
                double a=(at(1)-.5)*2.42;
                double d=.86+.74*at(2)+.32*t;
                x=side*d*std::cos(a);z=d*std::sin(a)+.21;
            }
            double d=j?.22+.46*at(6):1.;
            L=d*(.771+.4*at(7));W=d*(.448+.473*at(8));H=d*(.389+.59*at(9));
            turn=(at(3)-.5)*1.78;
            lean=.72*(at(4)-.5);rake+=.61*(at(5)-.5);
            lift=.16+.314*at(10);edge=.63+.28*at(21);
            if(family==8){
                H*=.287+.627*at(17);
                rake+=.56*(at(5)-.5);
                edge*=1.477;
            }
        }else if(column){
            // Joint normals are common to one cooling front. The joint
            // spacing and three staggered ranks share a hexagonal basis.
            double pitch=.724+.291*whole(27);
            static constexpr double xx[8]={0.,-1.,1.,-.5,.5,-.5,.5,1.5};
            static constexpr double zz[8]={0.,0.,0.,1.,1.,-1.,-1.,1.};
            double split=whole(39);
            double bend=(whole(40)-.5)*.303;
            double dx=j?(at(1)-.5)*.154:0.;
            double dz=j?(at(2)-.5)*.157:0.;
            x=(xx[j]+dx+zz[j]*bend)*pitch;z=(zz[j]*.866025403784439+dz)*pitch;
            L=W=pitch*(.416+.123*at(7));
            lean=.393*(whole(24)-.5)+.113*(at(31)-.5);
            rake=.398*(whole(25)-.5)-.327*dip+.063*(at(32)-.5);
            double bench=j?.53+.36*at(9)+.132*xx[j]*(split-.5)-zz[j]*.161:1.;
            double margin=.347+.653*s.facies;
            H=(.643+1.446*whole(23))*margin*bench;
            lean+=.212*(split-.5)*zz[j];
            turn=.096*(split-.5)*xx[j];
            lift=.151+.257*margin+.143*at(10);
            edge=.181+.174*at(21);
        }else if(family==4){
            // The quenched face folds outward into a splayed
            // entablature. Short, inclined columns form the scar.
            double spread=.291+.28*whole(23);
            x=side*rank*spread;
            if(j)z=(at(1)-.5)*1.247+.29*t;
            double d=j?.496+.272*at(6):1.;
            double strength=.126+.704*s.facies+.17*whole(22);
            L=d*(.271+.258*at(7));W=d*(.43+.373*at(8));
            H=d*(.349+strength*(.561+.977*at(9)));
            turn=.45*(at(3)-.5)+.19*x;
            lean=.481*x+.699*(at(4)-.5);rake+=.123+.92*(at(5)-.5);
            lift=.114+.241*strength+.162*at(10);edge=.54+.29*at(21);
        }else if(family==5){
            // Inflation clefts on paired lobes, steepest along
            // the raised spine and thin where the toes spill out.
            bool spine=whole(26)<.43+.32*s.facies;
            double turn0=.466*(whole(29)-.5);
            if(j){
                x=side*(.644+.277*at(1)+.143*t);
                z=spine?(rank-1.42)*.721+.193*(at(2)-.5):(at(2)-.43)*2.36;
            }
            double d=j?.481+.272*at(6):1.;
            double rise=.19+.516*s.facies+.294*whole(36);
            L=d*(.585+.185*at(7));W=d*(1.033+.377*at(8));
            H=d*(.126+rise*(.23+.414*at(9)));
            turn=turn0+.396*(at(3)-.5);
            lean=(spine?.467*x:.17*x)+.197*(at(4)-.5);
            rake+=.383*(at(5)-.5);
            lift=.143+.16*whole(30)+.18*at(10);edge=.447+.436*at(21);
        }else if(family==6){

            // The edge of a raft shatters into thinner overlapping
            // shingles. Elevated shards follow the upstream plate.
            if(j){
                x=side*(.416+.184*rank+.178*at(1));
                z=(at(2)-.5)*1.227+.31*t;
            }
            double d=j?.431+.251*at(6):1.;
            double breakage=.331+.488*s.facies+.181*whole(23);
            L=d*(.824+.468*at(7));W=d*(.394+.472*at(8));H=d*(.119+.305*at(9));
            turn=.814*(at(3)-.5);
            lean=breakage*.68*(at(4)-.5);
            rake+=.093+breakage*(.194+.583*(at(5)-.5));
            lift=.077+.197*at(10);edge=.914+.896*at(21);
        }else{
            // Compressive ridging. Paired, splayed keels enclose a
            // pressure seam. The side lobes diminish out toward each end.
            double bank=j&1?1.:-1.;
            x=double((j+2)/4)*(j%4>=2?-1.:1.)*.84;
            z=j?(bank>0?.711:0.)+.19*(at(1)-.5):0.;
            double d=j?.879-.21*std::abs(x)+.132*at(6):1.;
            L=d*(.453+.371*at(7));W=d*(.139+.217*at(8));H=d*(.349+1.736*at(9))*(.428+.572*s.facies);
            turn=.557*(at(3)-.5)+.171*x;
            H*=1.-.206*std::abs(x);
            lean=.762*(at(4)-.5);rake=bank*(.275+.747*at(5))-.31*dip;
            lift=.119+.271*at(10);edge=.712+.617*at(21);
        }
        if(s.layer>=4){
            // Scree loses coherence when breaking free of the joint faces.
            turn+=1.973*(at(51)-.5);
            H*=.324+.486*at(52);
            lift*=.37+.53*at(53);
            edge*=.74;
        }
        D anchor=(x==0.&&z==0.)?s.up:(s.up*r+s.east*(x*s.radius)+s.north*(z*s.radius)).unit();
        double ground=(x==0.&&z==0.)?s.base:r+substrate(s.body,anchor,hash);
        D u=s.east*std::cos(turn)+s.north*std::sin(turn);
        D v=s.up.cross(u);
        up=(anchor+u*lean+v*rake).unit();
        north=up.cross(u).unit();east=north.cross(up);
        L*=s.radius;W*=s.radius;H*=s.radius;
        scale=std::min(s.radius,std::max({L,W,.621*H}));
        height=H;
        count=0;
        auto cap=[&](double x,double y,double z,double d){
            D normal=east*x+north*y+up*z;
            double m=1./length(normal);
            normals[count]=normal*m;offsets[count++]=d*m;
        };
        cap(0,0,-1,H);
        cap(0,0,1,H*(.804+.196*at(11)));
        if(column){
            double outer=1.156*(1.101*L+.033*H);
            extent=std::sqrt(outer*outer+H*H);
            for(int i=0;i<6;i++){
                double x=i==0?1.:i==3?-1.:(i==1||i==5)?.5:-.5;
                double y=i==0||i==3?0.:(i<3?.866025403784439:-.866025403784439);
                cap(x,y,.065*(at(31+i)-.5),L*(.823+.278*at(13+i)));
                double shell=.546+.497*at(23+i);
                cap(.841*x-.34*y,.841*y+.34*x,1,H*shell+L*.367);
            }
        }else{
            double k=s.body==3?.044:s.body==4?.023:.079;
            double tx=(family==7?.251+.456*at(47):.083+.374*at(47))*L/H;
            double ty=(family==7?.119+.313*at(48):.062+.33*at(48))*W/H;
            double e=L+(k+tx)*H,w=W+(k+ty)*H;
            extent=std::sqrt(e*e+w*w+H*H);
            cap(1,0,k+tx,L);cap(-1,0,-k+tx*.76,L*(.81+.19*at(12)));
            cap(0,1,-k+ty,W);cap(0,-1,k+ty*.69,W*(.73+.27*at(13)));
            for(int side=0;side<4;side++){
                double x=(side&1?-.762:.762),y=(side&2?-.648:.648);
                double clip=.459+.431*at(14+side);
                cap(x,y,(at(18+side)-.226)*.421,(.762*L+.648*W)*clip);
            }
            double shear=family==1?.41:family==6?.329:family==7?1.058:family==5?.35:1.;
            cap(.707*shear,.282*shear,1,H*(.241+.568*at(22))+L*.163);
            cap(-.44*shear,.62*shear,1,H*(.223+.559*at(23))+W*.241);
            cap(-.221*shear,-.733*shear,1,H*(.204+.497*at(24))+W*.072);
            cap(.53,-.42,-.616,H*.359+W*(.17+.318*at(25)));
        }
        // A reserve around the exact substrate point survives every
        // admissible spall value, even on steeply tilted thin plates.
        double rise=H*lift;
        for(int i=0;i<faces;i++){
            double c=-normals[i].scalar(anchor);
            if(c>0.)rise=std::min(rise,std::max(0.,offsets[i]-.102*scale)/c);
        }
        double seat=H;
        for(int i=0;i<faces;i++)seat=std::min(seat,offsets[i]+rise*normals[i].scalar(anchor));
        double loss=s.body==4?.06021:s.body==3?.1581:.2721;
        bevel=std::min(edge,.76*seat/(loss*scale));
        center=anchor*(ground+rise);
        phase=(center-s.up*s.base).scalar(bedding);
    }
#else
    ;
#endif
};
} // namespace peri::geo::strata

