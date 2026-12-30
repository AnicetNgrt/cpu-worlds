#pragma once
#include "habitat-planting.hpp"
#include "habitat-demand.hpp"

namespace peri::yard::gardens {
// A swale has a settling end, a sequence of root islands and a dry side
// for maintenance. The bowl and the stems use the very same soil datum.
// Surface and solar sweeps may use different page origins and detail.
struct Basin {
    Kit& out;
    Axes a;
    double X,Z,H;
    uint64_t seed;
    unsigned level;
    double water;
    unsigned draw(unsigned n)const{return metropolis::architecture::choice(seed,n);}
    double u(unsigned n)const{return metropolis::tenancy::Demand::draw(seed,n);}
    double sway(unsigned n)const{return 2.*u(n)-1.;}
    int rind()const{
        return u(42)<.28?metropolis::brick:u(43)<.51?metropolis::basalt:metropolis::limestone;
    }
    void coping(unsigned k)const{
        // Expose the aggregate on a cut bank. Joints and the change
        // in moisture are tied to the same parent stone in the stand.
        unsigned tone=21739u+(draw(k)%39173u);
        out.parts.back().origin=float(0x560000u|tone);
    }
    void pond(const Axes& b,double x,double z,double h,unsigned k)const{
        int rim=u(k+7)<.43?metropolis::patina:metropolis::bronze;
        out.profile(b,rind(),{0,-.021,0},{0,h-.022,0},x,z,.921,1.,.049);
        coping(k+6);
        out.profile(b,metropolis::obsidian,{0,h-.112,0},{0,h,0},.926*x,.893*z,.973,1.,.038);
        out.parts.back().origin=float(0x560000u|(draw(k+9)&65535u))+.5f;
        // A small raised sill roots the reeds. Its base passes through
        // the settling pool into the filter, opposite the wooden access.
        if(x*z>7.23&&u(k+52)<.779){
            double side=u(k+53)<.5?-1.:1.;
            double cx=side*x*(.1+.246*u(k+54));
            double rx=.417*x,rz=.296*z;
            double top=h+.109+.114*u(k+51);
            auto reed=b.shift({cx,0,-.416*z});
            out.profile(reed,metropolis::moss,{0,.063,0},{0,top,0},rx,rz,1.,.823,.118);
            out.parts.back().origin=arboretum::RootZone::ground(draw(k+71),.907);
            auto stage=reed.shift({0,top,0});
            double head=std::min(H-top-.057,.42+1.26*water+.51*u(k+48));
            arboretum::Copse iris{out,stage,.601*rx,head,.438*rz,
                                 draw(k+91),std::max(0,int(level)-1),.931,.419,0.};
            if(level>1)iris.marsh();
            double rise=.231*head;
            iris.crown({0,rise,.0},{.576*rx,rise,.396*rz},
                       31,.563+.267*u(k+47),.0,.0,true);
        }
        if(!level)return;
        out.profile(b,rim,{0,h-.139,0},{0,h-.009,0},.981*x,.973*z,.966,1.,.074);
        if(level<2)return;
        // A timber shelf steps over the settling well from the rim.
        // Driven posts land under its bearing lines, through the pool.
        double width=std::min(5.3,.81*x);
        double length=std::min(2.94,.822*z);
        for(int dir:{-1,1}){
            double dx=dir*.37*width;
            out.box(b,rim,{dx,.5*h+.039,.492*z},{.093,h+.121,.169});
            out.box(b,rim,{dx,h+.103,.492*z},{.087,.119,length});
        }
        int count=std::clamp(int(4.*length),3,9);
        double step=length/count;
        for(int j=0;j<count;j++){
            double dz=(j+.5-.5*count)*step;
            out.box(b,metropolis::heartwood,{0,h+.179,.492*z+dz},
                    {width,.062,step-.016});
        }
    }
    // Plants spread in overlapping mats from the two humid edges.
    // The topsoil continues below every root, including the hidden
    // part of a low frond's support, inside the filter shoulder.
    void margin(const Axes& bed,double x,double z,double h,unsigned k,
                double feed,double salt)const{
        if(level<2||std::min(x,z)<.71)return;
        double side=u(k+292)<.5?-1.:1.;
        int length=std::clamp(int(1.47+.234*x),1,4);
        int n=(level==2?1:2)*length;
        for(int i=0;i<n;++i){
            unsigned j=k+3761+181*i;
            double a=side*(i<length?-1.:1.);
            double t=(2.*(i%length)+1.-length+.683*sway(j+1))/length;
            double cx=.691*t;
            double cz=a*std::sqrt(1.-cx*cx)*(.611+.192*u(j+2));
            double rx=std::min({2.91,x*(.962-std::abs(cx)),x*(.478+.432*u(j+3))/length});
            double rz=std::min(1.78,z*(.971-std::abs(cz)));
            double limit=std::min(h,.531+.716*feed+.704*u(j+4));
            if(std::min({rx,rz,limit})<.074)continue;
            auto at=bed.shift({x*cx,0,z*cz});
            arboretum::Copse edge{out,at,rx,limit,rz,draw(j+5),0,feed,salt,.319};
            double rad=std::min(.337*limit,.101+.204*feed+.138*u(j+7));
            edge.crown({0,rad,0},{.931*rx,rad,.978*rz},1,
                       .207+.247*feed+.327*u(j+6),0.,0.,true);
            if(level<3||u(j+8)<.137)continue;
            if(u(j+9)<.077+.231*feed){
                // Inflorescences stay small even in a very wide mat.
                // Lean the outer stems towards the trunk and stagger
                // their heights so adjacent heads open above the leaves.
                int count=level>3?2+int(u(j+23)>.339):1;
                for(int q=0;q<count;++q){
                    unsigned c=j+741+47*q;
                    double part=q==0?0.:q==1?.47:.87;
                    double x=(cx>0.?-1.:1.)*.463*rx*part;
                    double z=-a*.414*rz*part;
                    double head=std::min({.169+.207*u(c+1),.491*rx,.524*rz,.31*limit});
                    double rise=std::min(limit-.744*head,rad*(1.72+.453*u(c+2))+.11+.173*u(c+3));
                    Pt root{x,0,z};
                    Pt bud{x+.162*rx*sway(c+4),rise,z+.132*rz*sway(c+5)};
                    edge.stem(root,bud,.011+.006*u(c+6),.501,27+q);
                    edge.shoot(bud,head,head*.862,3,41+4*q,.214*sway(c+7));
                }
                continue;
            }
            unsigned family=salt>.53?2u:u(j+10)<feed?0u:1u;
            double width=std::min({rx,rz,limit})*(1.17+.811*u(j+12));
            edge.shoot({0,0,0},width,.893*limit,family,3,.229*sway(j+13));
            if(level<4)continue;
            // A second, lower whorl opens towards the parent tree
            // from a separate neck in the same patch of substrate.
            Pt neck{(cx>0.?-.296:.296)*rx,0,-.183*a*rz};
            edge.shoot(neck,.764*width,(.471+.336*u(j+11))*limit,
                       family==0?2u:0u,11,.391*sway(j+14));
        }
    }
    void hummock(const Axes& b,double x,double z,double depth,unsigned k,bool high)const{
        double soil=depth+.036;
        if(u(k+31)<.417){
            Axes frame{b.base,b.x,b.z,b.y};
            out.loft(frame,rind(),{-.024,.0,.0,.841*x,.803*z,.271},
                                   {depth,.0,.0,x,z,.416+.263*u(k+1)});
            coping(k+3);
            out.loft(frame,metropolis::moss,
                      {depth-.041,.0,.0,.957*x,.917*z,.428},
                      {soil,.0,.0,.926*x,.893*z,.519});
        }else{
            out.profile(b,rind(),{0,-.024,0},{0,depth,0},x,z,.811+.116*u(k+1),1.,.04);
            coping(k+3);
            out.profile(b,metropolis::moss,{0,depth-.037,0},{0,soil,0},.946*x,.937*z,1.,.966,.044);
        }
        out.parts.back().origin=arboretum::RootZone::ground(draw(k+2),water);
        auto bed=b.shift({0,soil,0});
        // Root volume limits the growing height. In a dry stand, a large
        // crown draws from a connected cell beneath the whole earthwork.
        double salt=.271*u(k+5)+.529*(1.-water)+.2*std::abs(a.x.z);
        auto zone=arboretum::RootZone::section(soil,1.08+.34*Z/z,.31,salt,water);
        double volume=2.57*x*z*zone.medium,feed=zone.supply;
        double room=std::min(H-soil-.041,1.31+1.86*std::cbrt(volume)*(.69+.4*feed));
        double w=.713*x,d=.574*z;
        unsigned address=draw(k+39);
        int detail=std::min(3,int(level));
        if(high){
            double h=room*(.697+.285*u(k+8));
            // An unbroken stem and its upper silhouette survive even
            // when only the district massing is drawn.
            arboretum::Copse tree{out,bed,w,h,d,address,detail,feed,salt,0.};
            double kind=u(k+12)+.241*salt;
            if(kind>.932)tree.train(0,w,h,feed,sway(k+7),17,true);
            else if(kind>.61)tree.fork(0,w,h,feed,sway(k+7),17,feed>.621?2:1);
            else if(kind>.27)tree.thicket(0,w,h,feed,sway(k+7),17);
            else tree.fork(0,w,h,feed,sway(k+7),17,0);
        }
        if(!high||level||x*z>52.){
            double h=std::min(room*.741,.943+water*.994);
            arboretum::Copse low{out,bed,w,h,d,draw(k+41),std::max(0,detail-1),feed,salt,0.};
            if(feed>.556&&u(k+47)>.394&&x*z<19.)low.marsh();
            else{
                int n=std::clamp(int(1.36+w*.327),1,3);
                for(int j=0;j<n;++j){
                    unsigned p=51+19*j;
                    double radius=w/n;
                    double xc=(j*2.+1.-n)*radius;
                    double zc=d*(j%2?.349:-.247)+.117*d*sway(k+p);
                    // A mat rises from its own bottom tangent. Reserve
                    // both radii here so fitting the ellipsoid cannot
                    // shorten it above a bare gap at the root.
                    double rise=std::min(room*.34,h*(.218+.277*u(k+p+1)));
                    Pt bud{xc,rise,zc};
                    low.crown(bud,{radius*.976,rise,.513*d},p,.317+.497*u(k+p+3),0.,0.,h<1.53);
                    if(level>1){
                        double spread=std::min({1.27,radius*.873,d*.81});
                        auto base=Pt{xc+.122*radius,0,zc+.137*d};
                        auto tip=base+Pt{0,.211*spread,0};
                        low.stem(base,tip,.017,.521,p+1);
                        low.shoot(tip,spread,.817*spread,water>.61?0:2,p+2,.173*sway(k+p+5));
                    }
                }
            }
        }
        // A broad island holds a small stand beside the dominant
        // leader. Deliberately offset the understorey left or right.
        if(x*z>48.&&std::min(x,z)>3.27){
            double side=u(k+129)<.5?-1.:1.;
            double edge=.441*side*x;
            double radius=.317*x,height=room*(.489+.416*u(k+117));
            auto at=bed.shift({edge,0,.243*z});
            arboretum::Copse toe{out,at,radius,height,.366*z,
                                draw(k+151),std::max(0,detail-1),feed,salt,0.};
            if(salt>.553)toe.train(0,radius,height,feed,sway(k+7),271,true);
            else toe.thicket(0,radius,height,feed,sway(k+17),271);
        }
        margin(bed,x,z,room,k,feed,salt);
        if(level>1){
            auto metal=water>.533?metropolis::patina:metropolis::bronze;
            out.profile(b,metal,{0,depth-.134,0},{0,depth-.062,0},
                        .996*x,.996*z,.991,1.,.031);
            // The roots sit above a drain pen. Its accessible throat
            // and stopcock terminate outside the planted ellipse.
            double width=std::min(1.7,.571*x);
            out.box(b,metal,{0,depth-.5*zone.tank-.047,.951*z},{width,zone.tank,.083*z});
            if(level>2){
                for(int j=-3;j<=3;++j)out.box(b,metropolis::iron,
                    {j*.117*width,depth-.5*zone.tank-.047,.984*z},{.031*width,.917*zone.tank,.018*z});
            }
        }
    }
    // Feed the high islands through the side of a common header.
    // The open part slopes towards a screened collection chamber. Its
    // trough passes continuously beneath the mounds and the pond rim.
    void header(double floor,double sign)const{
        if(X<9.3||Z<3.96||u(101)<.187)return;
        Axes frame{a.base,a.z,a.y,a.x};
        double flank=u(102)>.5?1.:-1.;
        double left=-.889*X,right=.897*X;
        double z1=Z*flank*(.375+.211*u(103));
        double z2=Z*flank*(.397+.224*u(104));
        double crest=floor+.038;
        double h1=crest+.043*(1.-sign),h2=crest+.043*(1.+sign);
        double w=std::min(.122*Z,.216+.363*water);
        int metal=water>.531?metropolis::patina:metropolis::bronze;
        out.loft(frame,metal,{left,z1,.5*crest-.009,w,.5*crest,.179},
                             {right,z2,.5*crest-.009,.883*w,.5*crest,.191});
        out.loft(frame,metropolis::obsidian,{left+.058,z1,h1-.061,.691*w,.064,.13},
                             {right-.058,z2,h2-.061,.609*w,.064,.131});
        // The channel is swept along the long axis unlike a pond.
        // Store the normalised bank drift in the otherwise spare
        // address so the waterline can meet both tapered sides.
        double shift=(z2-z1)/(.691*w*2.+std::abs(z2-z1));
        unsigned path=unsigned(4095.*(1.+shift)+.5);
        out.parts.back().origin=float(0x560000u|((draw(105)&7u)<<13)|path)+.5f;
        if(level<2)return;
        for(int bank:{-1,1}){
            double lip=std::min(.071,.145*w);
            out.loft(frame,metal,{left+.024,z1+bank*.841*w,h1-.015,lip,.076,.073},
                          {right-.024,z2+bank*.756*w,h2-.015,.918*lip,.076,.073});
        }
    }
    void build()const{
        // On wide ground the winding centreline carries several arms.
        // The narrow end becomes a gathering place by a single weir.
        int n=std::clamp(int(.6+.181*X+.567*u(11)),1,H>6.?5:3);
        double pitch=X/n;
        double sign=u(13)<.5?-1.:1.;
        double drift=.311*sway(14),curve=.313*sway(15);
        // A continuous bed beneath the higher islands feeds all the
        // drains. Shape the lower bank to follow the shared centreline.
        if(n>1){
            double head=.161+.073*water;
            double wide=.926*X,deep=.731*Z,z=.18*curve*Z;
            Axes frame{a.base,a.x,a.z,a.y};
            double cut=.231+.476*u(34);
            out.loft(frame,rind(),{-.019,.0,.0,.911*wide,.971*deep,.183},
                                  {head,.0,z,wide,deep,cut});
            coping(49);
            out.loft(frame,metropolis::moss,{head-.041,.0,z,.983*wide,.986*deep,cut},
                     {head+.026,.0,z,.946*wide,.959*deep,cut+.031});
            out.parts.back().origin=arboretum::RootZone::ground(draw(31),.117+.799*water);
            header(head,sign);
        }
        for(int j=0;j<n;++j){
            unsigned k=91+149*j;
            double t=(2.*j+1.-n)/n;
            double centre=t*X+pitch*.136*sway(k);
            double bend=std::clamp(drift*t+curve*(1.-2.*t*t)+.227*sway(k+17),-.433,.433);
            double dx=std::min((.883+.311*u(k+18))*pitch,X-std::abs(centre)-.069);
            double dz=std::min((.672+.294*u(k+19))*Z,Z*(1.-std::abs(bend))-.073);
            double soil=.412+.372*u(k+23)+.171*water;
            bool high=j==n/2||u(k+28)<.371+.472*water;
            bool reservoir=n>1&&(sign>0?j==0:j==n-1)&&u(17)<.317+.533*water;
            auto cell=a.shift({centre,0,bend*Z});
            if(reservoir)pond(cell,dx,dz,.277+.131*u(k+27),k);
            else hummock(cell,dx,dz,soil,k,high);
        }
    }
};
}
