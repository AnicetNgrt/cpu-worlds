#pragma once
#include "habitat-craft.hpp"
#include "habitat-material.hpp"

// Planted volumes in local metres. The soil centre is the origin. +X
// follows the bed, +Y is the growing direction and +Z is the exposed
// edge. A positive trail length permits vines to descend over that edge.
// All branching, leaf centres and light gaps belong to the bed. The
// packet containing the observer never participates in their generation.
namespace peri::yard::arboretum {
struct Draw {
    unsigned code;
    static unsigned mix(unsigned i){
        i^=i>>16;i*=0x7feb352du;i^=i>>15;i*=0x846ca68bu;return i^(i>>16);
    }
    unsigned next(){code+=0x9e3779b9u;return mix(code);}
    double unit(){return double(next()>>8)*(1./16777216.);}
    double range(double l,double r){return l+(r-l)*unit();}
    int count(double n){return int(n+unit());}
};
struct Plot {
    Kit& out;
    Axes a;
    Pt span;
    Draw rng;
    double sky,drop;

    void stem(Pt foot,Pt tip,double width,double collar=.54){
        Pt delta=tip-foot;
        if(delta.dp(delta)<.000077)return;
        size_t first=out.parts.size();
        if(width>.005&&delta.y>.068&&std::abs(delta.x)+std::abs(delta.z)<1.9*delta.y){
            out.profile(a,metropolis::rust,foot,tip,width,width*.939,1.,collar,.054);
        }else out.shaft(a,metropolis::rust,foot,tip,width*.858);
        if(first!=out.parts.size())out.parts.back().origin=float(0x550000u|(rng.next()&65535u));
    }
    void tuft(Pt p,double width,double height,double depth,double hue,double lean,bool fine){
        const Axes local=a.shift(p).yaw(rng.unit()*tau).roll(lean);
        out.oval(local,metropolis::moss,{0,0,0},{width,height,depth});
        unsigned tone=unsigned(65535.*std::clamp(hue,0.,1.));
        out.parts.back().origin=float((fine?0x570000u:0x540000u)|tone);
    }
    // Roots for analytic shoots lie at -0.824 in normalized capsule
    // coordinates. Tilt about the physical base, not the shape centre.
    void shoot(Pt foot,int family,double width,double height,double tilt=0.,double cant=0.){
        Axes here=a.shift(foot).yaw(rng.unit()*tau).pitch(tilt).roll(cant);
        out.oval(here,metropolis::moss,{0,height*.412,0},{width,height,width*rng.range(.78,1.008)});
        out.parts.back().origin=float(0x600000u|(unsigned(family)<<14)|(rng.next()&16383u));
    }
    void tree(Pt root,double h,double width,double depth){
        double x=width*rng.range(-.107,.12),z=depth*rng.range(-.083,.081);
        double r=std::min({h*.029,width*.089,depth*.094})*rng.range(.65,.973);
        Pt b=root+Pt{x,.181*h,z},c=b+Pt{-.537*x,.154*h,-.582*z};
        stem(root,b,r*1.231,.598);stem(b,c,r*.806,.67);
        double phase=rng.unit()*tau;
        double pigment=rng.range(.034,.493)+.067*sky;
        int limbs=rng.count(6.32+std::min(4.,.78*width));
        Pt top=root+Pt{x*.35,h*.799,z*.71};
        for(int i=0;i<limbs;i++){
            double angle=phase+i*2.39996323+rng.range(-.11,.124);
            double f=(i+.55)/limbs;
            Pt reach{.346*width*std::cos(angle),0,.344*depth*std::sin(angle)};
            double age=.462+.359*f;
            Pt joint=c*(1.-.56*f)+top*(.56*f);
            Pt tip=root+reach*(1.021-.487*f)+Pt{x*.54,age*h,z*.41};
            double d=.489+.111*rng.unit()-.076*f;
            double radius=std::min(.383*h,d*width);
            double tall=std::min(.311*h,radius*rng.range(.838,1.243));
            Pt elbow=joint*.611+tip*.389+Pt{reach.z*.195,-.036*h,-.197*reach.x};
            double branch=r*rng.range(.281,.483);
            stem(joint,elbow,branch,.753);stem(elbow,tip,branch*.733,.412);
            double lean=rng.range(-.4,.4),
                   tone=pigment+rng.range(-.042,.157),
                   reachZ=std::min(depth*.52,radius)*rng.range(.84,1.1);
            tuft(tip,radius,tall,reachZ,tone,lean,false);
            if(i%3!=2){
                Pt distal=tip*.472+elbow*.528+Pt{-.12*reach.z,.098*h,.167*reach.x};
                stem(elbow,distal,branch*.441,.54);
                double lean=rng.range(-.443,.443),
                       tone=pigment+rng.range(-.03,.168);
                tuft(distal,radius*.839,tall*.711,std::min(.413*depth,.641*radius),tone,lean,false);
            }
        }
        stem(c,top,r*.558,.239);
        tuft(top,std::min(.468*width,.287*h),std::min(.308*h,.582*depth),
             .459*depth,pigment+.127,.13,false);
        // Shade permits small epiphytes in acute branch forks.
        if(sky<.843){
            shoot(c,1,r*6.681,r*4.141,-.51,.61);
            shoot(b,0,r*3.897,r*3.911,.662,-.49);
        }
        // Accreted stem fissures continue into low, visible surface roots.
        for(int i=0;i<3;i++){
            double phi=phase+i*(tau/3.);
            stem(root+Pt{3.24*r*std::cos(phi),.013,3.24*r*std::sin(phi)},
                 root*.611+b*.389,r*.557,.322);
        }
    }
    void vine(double x,double gap,double factor){
        double s=span.z;
        Pt hip{x,.036,.5*s+.049};
        Pt root{x-.053,-.011,.299*s};
        stem(root,hip,.011);
        tuft(root*.43+hip*.57,1.34*gap,.409*gap,.374*s,.31,.12,true);
        Pt p=hip;
        int length=std::clamp(rng.count(factor/.259),2,8);
        double turn=rng.range(0.,tau),hang=std::max(.08,factor-.093)/length;
        for(int j=0;j<length;j++){
            double drift=std::min(.221,gap*.267);
            Pt q{x+drift*std::sin(turn+.79*j),hip.y-hang*(j+1),hip.z+rng.range(.001,.043)};
            double f=double(j)/length;
            stem(p,q,.0057*(1.-f*.593));
            double spread=(1.03-.497*f)*gap*rng.range(.749,1.13);
            double lean=rng.range(-.294,.294),
                   tone=rng.range(.137,.661);
            tuft(p*.381+q*.619,spread,hang*1.937,spread*.68,tone,lean,true);
            if(j%2==0)shoot(q,0,.51*spread,.44*spread,1.349,rng.range(-.54,.54));
            if((j%3)==1&&j<length-1){
                Pt distal=q+Pt{rng.range(-.417,.443)*spread,-.217,.041};
                stem(q,distal,.0037);
                double lean=rng.range(-.771,.871),
                       tone=rng.range(.393,.711);
                tuft(distal,.471*spread,.36,.34*spread,tone,lean,true);
            }
            p=q;
        }
    }
    void ribbon(){
        double w=span.x,h=span.y,d=span.z;
        bool canopy=h>2.17&&w>1.131&&d>.79;
        // An open, overlit strip supports a small spreading tree, deep
        // strips leave gaps for shade-tolerant understorey and epiphytes.
        double trunk=rng.range(-.167,.17)*w;
        if(canopy)tree({trunk,-.019,-.082*d},h*rng.range(.861,.997),
                       std::min(w*.941,h*.931),std::min(d*1.015,h*.823));
        double shrub=std::min({h*.997,d*1.133,canopy?1.45:1.691});
        int groups=std::clamp(rng.count(w/(shrub*1.247+.08)),1,9);
        double pitch=w/groups;
        for(int i=0;i<groups;i++){
            double x=(i+rng.range(.361,.629))*pitch-.5*w;
            double z=d*rng.range(-.278,-.029);
            if(canopy&&std::abs(x-trunk)<.411*shrub)continue;
            double b=shrub*rng.range(.687,1.017);
            double breadth=std::min(1.311*pitch,b*rng.range(.991,1.603));
            Pt root{x,-.009,z},center=root+Pt{.067*b,.427*b,0};
            stem(root,center,.026*b,.58);
            bool fine=breadth<.573;
            double lean=rng.range(-.203,.203),
                   tone=rng.range(.08,.72);
            tuft(center,breadth,.874*b,std::min(d*.61,breadth*.91),tone,lean,fine);
            if(b>.43){
                Pt tip=center+Pt{breadth*rng.range(-.174,.288),.297*b,.099*b};
                stem(center,tip,.013*b,.53);
                tuft(tip,.643*breadth,.51*b,.414*breadth,rng.range(.43,.722),.334,fine);
            }
        }
        int shoots=std::clamp(rng.count(w/std::min(.556,d*.681)+1.),2,18);
        double gap=w/shoots;
        double maxWidth=std::min({gap*2.091,d*.81,1.139});
        double wave=tau*rng.unit();
        for(int i=0;i<shoots;i++){
            double x=(i+rng.range(.291,.709))*gap-.5*w;
            double mix=.5+.5*std::sin(wave+i*.837)+rng.range(-.154,.154);
            double z=(.083+.157*mix)*d;
            double u=maxWidth*rng.range(.686,1.198);
            double v=std::min(h*.905,u*rng.range(.821,1.371));
            int family=mix>.727?1:mix+.539*sky<.488?0:2;
            if(i%4==0)family=0;
            Pt origin{x,-.021,z};
            double cant=rng.range(-.14,.14),
                   tilt=rng.range(-.173,.288);
            shoot(origin,family,u,v,tilt,cant);
            if(d>.33){
                int kind=(family+1)%3;
                double lateral=std::clamp(x+.396*gap,-.426*w,.426*w);
                double roll=rng.range(-.321,.446),
                       pitch=rng.range(-.342,.589);
                shoot({lateral,-.018,.331*d},kind,.607*u,.524*v,pitch,roll);
            }
            if(rng.unit()<.283+.096*sky&&h>.34){
                double spread=std::min(u*.351,.233);
                Pt end=origin+Pt{u*rng.range(-.113,.171),std::min(.804*h,v*.847+.035),.083*u};
                Pt elbow=origin*.58+end*.42+Pt{.058*u,0,.043*u};
                stem(origin,elbow,.0057);stem(elbow,end,.0047);
                shoot(end,3,spread,spread*.665,.156,.13);
            }
        }
        // Ground cover follows multiscale clusters. A patch of broad
        // leaves can interleave smaller shoots in its own penumbra.
        int rows=std::clamp(rng.count(d/.463),1,4);
        for(int j=0;j<rows;j++){
            double shift=rng.unit(),hue=rng.range(.117,.598);
            int steps=std::clamp(rng.count(w/.461),1,16);
            double size=w/steps;
            for(int i=0;i<steps;i++){
                double x=w*((i+rng.range(.18,.82))/steps-.5);
                double z=d*((j+rng.range(.311,.738))/rows-.5);
                double g=std::min(d*.623,size*rng.range(1.351,2.214));
                double b=std::min(h*.481,g*rng.range(.379,.819));
                auto p=Pt{x,.239*b,z};
                double lean=rng.range(-.34,.34),
                       tone=hue+rng.range(-.097,.21);
                tuft(p,1.13*g,b,.891*g,tone,lean,true);
                if((j+2*i)%3||shift>.681){
                    double cant=rng.range(-.351,.313),
                           tilt=rng.range(-.629,.713);
                    shoot({x,-.011,z},i%3==0?1:0,g,b*1.13,tilt,cant);
                }
            }
        }
        if(drop>.229&&w>.317){
            int trails=std::clamp(rng.count(w/.916),1,7);
            double spread=std::min(w/trails,.913);
            for(int i=0;i<trails;i++){
                double fall=drop*rng.range(.428,.972),
                       wide=spread*rng.range(.631,1.188),
                       x=((i+rng.range(.189,.741))/trails-.5)*w;
                vine(x,wide,fall);
            }
        }
    }
};
inline void bed(Kit& out,const Axes& bed,Pt span,unsigned seed,float daylight=1.f,float trail=0.f){
    if(span.x<.144||span.y<.14||span.z<.143)return;
    int sections=std::clamp(int(std::ceil(span.x/6.81)),1,192);
    span.x/=sections;
    for(int i=0;i<sections;i++){
        Axes patch=bed.shift({(i+.5-.5*sections)*span.x,0,0});
        Plot plot{out,patch,span,Draw{Draw::mix(seed+0x9e3779b9u*unsigned(i))},
                  std::clamp(double(daylight),0.,1.),std::clamp(double(trail),0.,4.)};
        plot.ribbon();
    }
}
}
