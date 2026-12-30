#pragma once
#include "habitat-buildings.hpp"

// The principal doors face +Z. End lots also need to work where a second
// public street meets the side elevation. Retain a protected service
// entry to the rear, with working clearance to either side of the door.
namespace peri::metropolis::architecture {
inline void Builder::arcade(double top,double back){
    const auto p=palette;
    if(w<8.2||d<8.2||top<3.41){
        block(p.spine,0,0,(back-.462*d)*.5,w*.92,top,back+.462*d);
        return;
    }
    const double inset=std::min(w*.094,2.38),rear=std::min(d*.083,1.86);
    const double A=.5*w-inset,B=.5*d-rear;
    block(p.spine,0,0,(back-B)*.5,2.*A,top,back+B);
    const double soffit=std::min(top-.31,3.363+.727*unit(7781));
    const double sill=.328+.239*unit(7782);
    auto wall=[&](int side,double length,double reach,Axes axis){
        const bool aft=side==0;
        const double depth=std::max(.12,reach-.139);
        auto rect=[&](int mat,double x,double bottom,double z,double X,double Y,double Z){
            double left=std::max(-.5*length,x-.5*X),right=std::min(.5*length,x+.5*X);
            double front=std::min(depth,z+.5*Z),back=std::max(-.195,z-.5*Z);
            double low=std::max(0.,bottom),high=std::min(top+.009,bottom+Y);
            if(right-left<=.005||front-back<=.005||high-low<=.005)return false;
            out.box(axis,mat,{(left+right)*.5,(low+high)*.5,(front+back)*.5},
                            {right-left,high-low,front-back});
            return true;
        };
        // Openings are recessed between real structural piers. A mixed
        // commercial block has independently tenanted bays at ground level.
        unsigned key=pick(7870+side);
        bool works=program==5||(aft&&program!=0);
        const int glass=works?office:program==1?lounge:(key&2)?galleria:waterglass;
        rect(glass,0,.043,.039,length-.201,soffit-.057,.108);
        rect(p.edge,0,soffit,.144,length,top-soffit,.399);
        if(!level)return;
        rect(footway,0,0,depth*.506,length,.048,depth*1.04);
        rect(p.shell,0,.041,.134,length,sill,.185);
        rect(p.accent,0,soffit-.142,.263,length,.142,.118);
        const int shops=std::clamp(int(length/(works?9.25:7.72)+.451),1,6);
        const double pitch=length/shops;
        const double awning=std::min(depth*.898,1.74);
        const double rise=std::min(soffit-.052,3.54);
        if(level>1)for(int j=0;j<=shops;j++){
            const double x=pitch*j-.5*length;
            const double beam=std::min(.316,.068*pitch);
            const double line=depth*.837;
            rect(p.shell,x,.039,line,beam,top,.298);
            rect(p.spine,x,top-.307,line*.508,beam,.309,line);
            if(level>2){
                rect(p.edge,x,0,line,beam+.14,.346,.46);
                rect(iron,x,sill,line+.144,.053,top-sill,.051);
            }
        }
        for(int j=0;j<shops;j++){
            double x=(j+.5-.5*shops)*pitch;
            unsigned programKey=pick(7906+23*side+5*j);
            bool roller=works&&(programKey&7)<3;
            int casing=(programKey&1)?p.shell:p.edge;
            int lamp=(programKey&2)?warm:cool;
            if(level<2)continue;
            double offset=(programKey&4)?-.233:.233;
            double entry=x+offset*pitch;
            if(roller){
                rect(vent,x,.079,.245,pitch*.777,rise-.472,.221);
                rect(p.accent,x,.152,.381,pitch*.793,.257,.081);
                rect(iron,x,rise-.464,.351,pitch*.844,.412,.337);
                if(level>2)for(int k=1;k<11;k++)
                    rect(p.spine,x,.432+(rise-.903)*k/11.,.351,pitch*.748,.029,.052);
                continue;
            }
            if(!aft||shops==1||j==shops/2){
                rect(casing,x,rise-.102,awning*.51,.954*pitch,.149,awning*.988);
                rect(iron,x,rise-.148,awning,.961*pitch,.084,.085);
                if(level>2)rect(lamp,x,rise-.135,awning*.744,.732*pitch,.046,.066);
            }
            if(level<3)continue;
            // Twin glazed doors with a pressure mullion, side light
            // and continuous tactile threshold at 64 mm above grade.
            double width=std::min(1.981,pitch*.37);
            rect((programKey&32)?office:waterglass,entry,.066,.248,width,2.366,.089);
            rect(iron,entry,.054,.324,width+.183,.067,.328);
            rect(casing,entry,2.344,.269,width+.202,.184,.236);
            for(double s:{-1.,1.})
                rect(casing,entry+.52*s*width,.089,.271,.106,2.288,.237);
            double margin=width*.51;
            double signX=x-.133*offset*pitch;
            double signY=rise-.706;
            double signW=std::min(3.13,.657*pitch);
            rect(p.spine,signX,signY,.28,signW,.502,.207);
            static constexpr Legend home[]={lift,quarters,Legend::entry,greenRoom,clinic,assist};
            static constexpr Legend trade[]={coffee,market,tea,lantern,glassware,garden,clinic,pharmacy,inn,silk,stores};
            static constexpr Legend industry[]={service,customs,porter,storage,polarLab,stores,locks};
            Legend words=works?industry[programKey%std::size(industry)]:
                program==1?home[programKey%std::size(home)]:trade[programKey%std::size(trade)];
            if(rect(letter,signX,signY+.044,.392,signW*.927,.413,.023))out.parts.back().origin=float(words);
            if(level<4)continue;
            rect(bronze,entry,.079,.314,.067,2.354,.078);
            rect(iron,entry,1.026,.317,width,.046,.121);
            for(double s:{-1.,1.}){
                rect(piston,entry+s*.14,.869,.421,.037,.511,.047);
                rect(p.edge,x+s*.458*pitch,.036,.128,.159,rise,.248);
            }
            // Narrow barcode reader and illuminated access check.
            double beside=entry+(offset<0?1:-1)*(margin+.19);
            rect(p.spine,beside,1.047,.182,.194,.371,.181);
            rect(waterglass,beside,1.178,.274,.149,.213,.039);
            rect(lamp,beside,1.098,.293,.156,.036,.023);
            if(works||pitch<4.2||depth<1.089)continue;
            double u=x-offset*pitch;
            if(programKey%3){
                double length=std::min(.329*pitch,2.13);
                rect(p.edge,u,.072,.59,length,.478,.747);
                rect(p.spine,u,.501,.59,length+.179,.138,.778);
                rect(moss,u,.612,.59,length*.941,.29,.642);
            }else{
                rect(iron,u,.084,.581,.692,.884,.577);
                rect(bronze,u,.929,.581,.779,.106,.639);
                rect(p.shell,u,1.018,.769,.396,.439,.132);
            }
        }
    };
    double run=back+B;
    for(int s:{-1,1}){
        auto axis=a.shift({s*A,0,(back-B)*.5}).yaw(s*circle*.25);
        wall(s,run,inset,axis);
    }
    wall(0,2.*A,rear,a.shift({0,0,-B}).yaw(circle*.5));
}
}
