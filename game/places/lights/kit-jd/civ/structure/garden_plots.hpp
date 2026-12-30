#pragma once
// Gardens on the slopes in front of the terraces: small level plots held by dry stone, one above the other, with beds, a shed, washing lines, water butts and steps from plot to plot.
// Own axes of a plot: x along the slope, y height above the sea, z from the downhill edge (0) into the hill.
#include "quay.hpp"
namespace civ {
struct GardenKit {
    const QuayKit& shore;explicit GardenKit(const QuayKit& q):shore(q){}
    // middle of the downhill edge (x, z north), spin, half length, depth, underside, level of the soil, height of the land behind, use, seed
    // use: 0 vegetables, 1 fruit trees, 2 yard with washing, 3 yard with a shed, 4 vines on wires
    void plot(Build& b,double x,double z,double spin,double half,double deep,double low,double top,double behind,int use,unsigned seed)const{
        const P at=b.at;const double yaw=b.yaw;b.at={x,0,z};b.yaw=spin;Dice d(seed*2654435761ull+41);const double x0=-half,x1=half;
        // Dry stone along the edge and round both ends, a little higher than the soil; the hill side is cut in and held by a low wall too
        shore.rubble(b,d,x0,x1,low,top+.12,0);b.box(x0,x1,low,top+.10,.09,.42,Quarry);for(double a=x0;a<x1-.05;){double l=d.of(.5,1.2);if(x1-a-l<.4)l=x1-a;b.loft(top+.08,top+.17+d.of(-.02,.02),{a+l/2,.19,l/2-.01,.25,.05},{a+l/2,.20,l/2-.02,.21,.07},Quarry);a+=l;}
        for(int s:{-1,1})b.box(s>0?x1-.42:x0,s>0?x1:x0+.42,low,top+.06,.3,deep,Quarry);
        b.box(x0+.1,x1-.1,low,top-.03,.3,deep,Bark);if(behind>top+.25)b.box(x0,x1,top-.2,behind+.05,deep-.34,deep+.1,Quarry);
        const double L=2*half,in=.55,back=deep-.45;
        // Steps down to the next plot at one end: long stones let into the wall
        const double drop=std::min(2.6,top-low-.3);const int side=d.odds(.5)?1:-1;for(double y=top-.18,o=0;y>top-drop;y-=.19,o+=.27){const double c=side*(half-.5-o);if(std::abs(c)>half-.2)break;b.box(c-.17,c+.17,y-.12,y,-.46,.12,Granite);}
        const auto post=[&](double c,double w,double h){b.rod({c,top-.3,w},{c,top+h,w},.035,Timber);};
        const auto butt=[&](double c,double w){b.drum(c,w,top-.03,top+.85,.30,.32,Timber);for(double y:{.16,.66})b.drum(c,w,top+y,top+y+.035,.327,.327,Rust);b.drum(c,w,top+.80,top+.815,.27,.27,Pane);};
        if(use==0){                                                                                     // beds with trodden paths between them, sticks for beans
            const int n=std::max(2,int(std::lround(L/2.1)));const double w=(L-.9)/n;for(int i=0;i<n;++i){const double a=x0+.45+w*i+.2,e=a+w-.4;b.box(a,e,top-.05,top+.10,in,back,Bark);b.bed(a+.05,e-.05,top+.10,in+.05,back-.05,.5,2.2,.8,.95);if(d.odds(.4))for(double q=in+.3;q<back-.3;q+=.55){const double c=(a+e)/2;for(int s:{-1,1})b.rod({c+s*.28,top+.05,q},{c,top+d.of(1.5,1.8),q},.012,Timber);}}
            if(d.odds(.6))butt(x1-.75,back-.1);
        }else if(use==1){                                                                              // a few fruit trees over grass
            b.bed(x0+.5,x1-.5,top-.02,in,back,1.4,1000,.5,.7);if(d.odds(.5)){b.box(-.8,.8,top+.38,top+.45,in+.1,in+.45,Timber);for(int s:{-1,1})b.drum(s*.6,in+.28,top-.1,top+.38,.13,.13,Bark);}
        }else if(use==2){                                                                              // washing on two lines
            const double e=half-.7;for(int k=0;k<2;++k){const double w=in+.5+k*std::min(1.3,(back-in-1)*.8),h=d.of(1.9,2.15);for(int s:{-1,1}){post(s*e,w,h);}b.tube({-e,top+h-.03,w},{0,top+h-.22,w},{e,top+h-.03,w},.006,Wool);
                for(double c=-e+.4;c<e-.5;){const double l=d.of(.35,1.5),t=c/e,y=top+h-.20*(1-t*t)-.05,fall=l>.9?d.of(.9,1.3):d.of(.45,.8);const int mats[7]={White,Cloth,Pale,Indigo,Rose,Saffron,White};if(c+l>e-.3)break;if(d.odds(.8))[&]{const Sec o2_{c+l/2+d.of(-.03,.03),w+d.of(-.05,.05),l/2-.01,.012,.005};const auto o4_=mats[int(d.of(0,6.999))];b.loft(y-fall,y,o2_,{c+l/2,w,l/2,.006,.003},o4_);}();c+=l+d.of(.06,.4);}}
            b.bed(x0+.5,x0+std::min(2.2,L*.3),top-.02,in,back,.4,2.,.6,.8);b.loft(top,top+.26,{e-.3,back-.5,.25,.2,.05},{e-.3,back-.5,.31,.25,.06},Timber);b.put(Oval,{e-.3,top+.28,back-.5},{.24,.09,.18},White);
        }else if(use==3){                                                                              // shed of boards with one pitched roof, tools beside it
            const double w=std::min(1.35,half-.8),dz=std::min(1.0,(back-in)/2),c=(half-w-.5)*(d.odds(.5)?1:-1),m=back-dz,h0=top+1.95,h1=top+2.35;const int wood=d.odds(.6)?int(Timber):d.odds(.5)?int(Hull):int(Coat);
            for(double q=c-w;q<c+w-.01;q+=.16){const double e=std::min(c+w,q+.16);const bool door=q>c-.40&&q<c+.36;b.box(q+.003,e-.003,top-.05,h0,m-dz-(door?.02:0),m-dz+.03,door?int(Timber):wood);b.box(q+.003,e-.003,top-.05,h1,m+dz-.03,m+dz,wood);}
            for(int s:{-1,1})for(double q=m-dz;q<m+dz-.01;q+=.16){const double e=std::min(m+dz,q+.16),y=h0+(h1-h0)*((q+e)/2-(m-dz))/(2*dz);b.box(c+s*w-.015,c+s*w+.015,top-.05,y,q+.003,e-.003,wood);}
            for(double q=c-w-.2;q<c+w+.1;q+=.42)ShoreUse::plank(b,{q,h0-.02,m-dz-.3},{q+.415,h0-.02,m-dz-.3},{q,h1+.03,m+dz+.15},{q+.415,h1+.03,m+dz+.15},.012,d.odds(.8)?int(SheetBare):int(Rust));b.put(Oval,{c+.28,top+1.0,m-dz-.05},{.025,.025,.03},Rust);
            const double o=c>0?-1:1;butt(c+o*(w+.45),m);b.bed(c>0?x0+.5:c+w+1.0,c>0?c-w-1.0:x1-.5,top-.02,in,back,.6,2.4,.7,.9);b.rod({c-o*.9,top,m-dz-.35},{c-o*.8,top+1.45,m-dz-.04},.016,Timber);
        }else{                                                                                         // rows of vines on wires
            for(double w=in+.35;w<back-.3;w+=1.35){for(double c=x0+.7;c<x1-.5;c+=2.2)post(c,w,1.55);for(double y:{.7,1.2})b.rod({x0+.7,top+y,w},{x1-.7,top+y,w},.004,Dark);b.bed(x0+.6,x1-.6,top-.02,w-.22,w+.22,.8,1.9,.6,.8,false,true);}
        }
        if(use!=2&&d.odds(.5)){for(double c=x0+.3;c<x1-.2;c+=d.of(1.3,1.8)){post(c,.24,.85);}b.rod({x0+.3,top+.78,.24},{x1-.3,top+.78,.24},.022,Timber);}
        b.at=at;b.yaw=yaw;
    }
};
}
