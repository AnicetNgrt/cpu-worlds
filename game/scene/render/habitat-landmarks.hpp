#pragma once
#include "habitat-buildings.hpp"

// The major load paths survive every detail change. Places of work,
// pitched roofs, enclosed passages and plant decks follow a stable
// structural bay. Geometry remains in lot coordinates measured in metres.
namespace peri::metropolis::architecture {
inline bool Builder::distinct(double base,double top){
    const double H=top-base,shorter=std::min(w,d);
    if(shorter<8.4||H<8.5)return false;
    const auto p=palette;
    const int hand=(pick(1530)&1)?1:-1;
    const bool tall=H>47.&&H>shorter*1.38;
    const int accent=p.accent;
    const int glass=program==1?residence:p.glass;
    const unsigned dialect=(style+pick(1551)%3)%9;
    const unsigned n=(pick(1552)+dialect*7)%16;
    // Keep a neighborhood family but vary the use and the structural
    // span. Studios, public terraces and transfer halls have low rises.
    const int type=tall?int(n):int(n%9);
    const double pier=std::min(1.429,.088*shorter);
    auto angle=[&](int mat,Pt first,Pt last,double x,double z){
        Pt delta=last-first;
        if(std::min({x,z,delta.size()})<.03)return;
        Pt vertical=delta.unit();
        Pt side=vertical.cp(std::abs(vertical.z)<.88?Pt{0,0,1}:Pt{1,0,0}).unit();
        Axes frame{a.at((first+last)*.5),a.dir(side),a.dir(vertical),a.dir(side.cp(vertical))};
        out.box(frame,mat,{0,0,0},{x,delta.size(),z});tag();
    };
    // Retracted thresholds, scuppers and corner trim follow the same
    // physical terrace slab at every distance. The parapet is 1.18m.
    auto sill=[&](double x,double y,double z,double X,double Z,bool ledge=true){
        const double slab=std::min(.524,.082*H);
        // Cap strip above the roof panel and below the finished
        // walking surface. Keep their two boundary planes distinct.
        block(p.edge,x,y-slab,z,X,slab+.034,Z);
        if(level<2||!ledge||std::min(X,Z)<2.6)return;
        for(int s:{-1,1}){
            double lip=z+s*(Z*.5-.11);
            block(p.spine,x,y,lip,X,.232,.149);
            block(p.shell,x,y+.233,lip,X,.818,.068);
            block(accent,x,y+1.058,lip,X,.127,.144);
            if(level>=3){
                int spans=std::clamp(int(X/2.95+.78),2,18);
                for(int j=0;j<=spans;j++)
                    block(iron,x+(X-.23)*(double(j)/spans-.5),y,lip,.078,1.176,.176);
            }
        }
        if(level>=3){
            for(int s:{-1,1})block(p.edge,x+s*(.5*X-.11),y,z,.149,1.175,Z);
            block(footway,x,y,z,X-.372,.059,Z-.378);
        }
    };
    auto mullions=[&](double x,double y,double z,double X,double Y,double Z,int pattern,int mat){
        if(level<2)return;
        double span=program==1?3.77:pattern==2?7.34:5.82;
        int n=std::clamp(int(X/span+.247),1,11);
        double thick=std::min(.253,X*.027);
        for(int i=0;i<=n;i++){
            double u=x+(X-.31)*(double(i)/n-.5);
            for(int s:{-1,1}){
                if(s==-1&&i>0&&i<n&&level<3)continue;
                double length=pattern==1?.596:pattern==2?.21:.343;
                block(i%3==0?mat:p.edge,u,y,z+s*.5*Z,thick,Y,length);
                if(level>=3&&pattern==1){
                    block(p.spine,u,y,z+s*(.5*Z+length*.5),.087,Y,.064);
                    block(accent,u-.078,y,z+s*(.5*Z+length*.5),.169,Y,.034);
                }
            }
        }
        int levels=std::clamp(int(Y/(storey*(2+pattern))+.5),1,9);
        if(level>=3)for(int j=1;j<levels;j++)
            block(mat,x,y+Y*double(j)/levels,z,X+.258,pattern==0?.196:.42,Z+.371);
    };
    // A cross-braced residential or office stack. Horizontal transfer
    // floors leave deep outdoor winter gardens between occupied groups.
    if(tall&&(type==0||type==1||type==2)){
        const double x=hand*w*.253,z=d*.019;
        const double W=w*(.73+.142*unit(1532)),D=d*(.641+.139*unit(1533));
        int levels=std::clamp(int(H/(23.+27.*unit(1534))),2,5);
        const double pitch=H/levels;
        double gap=std::min(2.03*storey,pitch*.262);
        block(p.spine,x,base,z,.224*w,H,.792*D);
        block(p.shell,x+hand*.121*w,base,z-.195*D,.088*w,H-.061,D*.477);
        for(int i=0;i<levels;i++){
            double y=base+i*pitch,upper=y+pitch;
            double X=W*(i==0?.99:.877+.122*unit(1600+i));
            double dx=hand*(W-X)*.42;
            double lower=y+(i?gap:0);
            block(i==1?waterglass:glass,dx,lower,z,X,upper-lower,D);
            mullions(dx,lower,z,X,upper-lower,D,i%3,p.shell);
            if(level||i)sill(dx,upper,z,X+.713,D+.628,i+1<levels);
            if(!i)continue;
            double beam=std::min(1.227,gap*.205);
            block(p.edge,dx,lower-beam,z,X+.312,beam,D+.341);
            for(int s:{-1,1}){
                double a=z+D*.424*s;
                angle(p.shell,{-hand*X*.281+dx,y,a},{-hand*X*.407+dx,lower,a},pier*.503,pier*.736);
                if(level>=2)angle(accent,{x,y,a},{-hand*X*.241+dx,lower,a},pier*.284,pier*.312);
                if(level>=3){
                    block(warm,-hand*.166*w,lower-beam-.048,a,W*.34,.069,.112);
                    block(p.spine,-hand*.146*w,y+.051,z+D*.231*s,.287*W,.744,.822);
                    block(moss,-hand*.146*w,y+.711,z+D*.231*s,.281*W,.499,.771);
                }
            }
        }
        crown(x,z,.277*w,D*.684,top);
        return true;
    }
    // A load-bearing spine with three shoulders. Service risers remain
    // visible where one wing terminates and the next carries the crown.
    if(tall&&(type==3||type==4)){
        const double X=.332*w,Z=.322*d;
        extrusion(p.edge,{0,0,base,X,Z,H},.83,.347);
        for(int j=0;j<3;j++){
            double phase=hand*circle*j/3.+.24;
            double x=.253*w*std::cos(phase),z=.284*d*std::sin(phase);
            double Y=H*(.927-.183*j+.051*unit(1554+j));
            double W=.354*w,L=.328*d;
            extrusion(j==2?p.shell:glass,{x,z,base,W,L,Y},.716,.278);
            if(level){
                extrusion(p.edge,{x,z,base+Y-.713,W*.77,L*.77,.729},1.,.276);
                if(level>=2){
                    for(int s:{-1,1}){
                        Pt a{x+W*.289*s,base,z+.5*L},b{x+W*.211*s,base+Y,z+.358*L};
                        pipe(accent,a,b,std::min(.267,.014*W));
                    }
                }
            }
        }
        drum(p.spine,0,top-.69,0,.094*w,.103*d,level>=2||overlap()>0?h-.036:h);
        if(level>=2)drum(stop,0,h-.19,0,.206,.206,h);
        return true;
    }
    // Twin cores leave a full-depth light well. Enclosed galleries
    // connect transfer floors between them rather than filling the gap.
    if((type==7||(!tall&&type==1))&&w>=16.7&&H>=17.5){
        const double X=.322*w,Z=.692*d,c=.276*w;
        double low=H*(.773+.173*unit(1665));
        for(int s:{-1,1}){
            double x=s*c,high=s==hand?H:low,z=.054*s*d;
            block(glass,x,base,z,X,high,Z);
            block(p.spine,x,base,z-.396*Z,X*.617,high-.072,Z*.239);
            block(p.shell,x+s*.384*X,base,z-.302*Z,.216*X,high-.034,.462*Z);
            mullions(x,base,z,X,high,Z,(s==hand)?1:0,accent);
            if(level)sill(x,base+high,z,X+.371,Z+.533,false);
            if(s==hand)crown(x,z,X*.977,Z*.761,top);
            else if(level)block(p.edge,x,base+high,z,.779*X,.941,.439*Z);
        }
        int count=1+(H>84.)+(H>164.);
        double gap=2*c-X;
        double G=std::min(low*.317,storey*(low>37?1.86:1.04));
        double L=std::min(Z*.512,11.);
        for(int i=0;i<count;i++){
            double y=base+(low-G)*(1-.69*i/count)-.454;
            double z=Z*.115*(i%2?1:-1);
            block(office,0,y,z,gap+.08,G,L);
            block(p.edge,0,y-.348,z,gap+.418,.394,L+.416);
            if(!level)continue;
            block(p.edge,0,y+G-.148,z,gap+.65,.32,L+.321);
            for(int s:{-1,1}){
                angle(accent,{-.502*gap,y,z+s*L*.507},{.502*gap,y+G,z+s*L*.507},pier*.297,pier*.212);
                if(level>1)angle(p.edge,{-.502*gap,y+G,z+s*L*.519},{.502*gap,y,z+s*L*.519},pier*.154,pier*.161);
            }
            if(level>=3)block(warm,0,y-.359,z,gap*.973,.027,.159);
        }
        return true;
    }
    // Slip-form core, cantilevered precast decks, a different viewing
    // angle on each group of apartments. The swept corner of every
    // slab remains inside a circle of radius .487 of the narrow axis.
    if((tall&&type==8)||(!tall&&type==2&&H>21.3&&shorter>13.)){
        const double X=shorter*.709,Z=shorter*.507;
        double radius=shorter*.174;
        int pods=std::clamp(int(H/(storey*4.77)+.796),3,9);
        double pitch=H/pods,cap=std::min(.89,pitch*.102);
        drum(p.spine,0,base,0,radius,radius,top);
        double yaw=hand*(.453+.706*unit(1698));
        for(int j=0;j<pods;j++){
            auto axis=a.shift({0,base+j*pitch,0}).yaw(yaw*(double(j)/(pods-1)-.5));
            auto item=[&](int mat,Pt pos,Pt size){out.box(axis,mat,pos,size);tag();};
            item(glass,{0,(pitch-cap)*.5,0},{X,pitch-cap+.018,Z});
            item(p.edge,{0,pitch-cap*.5,0},{X*1.094,cap,Z*1.138});
            if(!level)continue;
            item(p.shell,{-.371*X, .439*pitch,0},{X*.164,.878*pitch,Z*1.014});
            if(level>=2)for(int s:{-1,1}){
                item(accent,{.194*X,pitch-.519*cap,s*.565*Z},{.617*X,.211*cap,.014*Z});
                int m=std::clamp(int(X/4.83),2,7);
                for(int k=0;k<=m;k++){
                    double x=(double(k)/m-.5)*.969*X;
                    item(p.shell,{x,(pitch-cap)*.5,s*.51*Z},{.137,pitch-cap,.044*Z});
                }
                if(level>=3){
                    int f=std::clamp(int(pitch/storey+.26),1,6);
                    for(int i=1;i<f;i++)item(p.edge,{0,i*pitch/f,s*.517*Z},{X*1.025,.186,.058*Z});
                }
            }
        }
        drum(p.edge,0,top-.084,0,radius*1.216,radius*1.216,h-.242);
        drum(vent,0,h-.291,0,radius*1.106,radius*1.106,h);
        return true;
    }
    // Tapered weather screen. The cable-facing flanks lean inwards;
    // a separate segmented stair and service bank reaches the crown.
    if(tall&&(type==9||type==10)){
        const double x=hand*.052*w,z=.016*d;
        double X=.683*w,Z=.75*d,dx=-hand*.136*w,dz=.074*d;
        double ratio=.602+.173*unit(1699);
        Axes axis{a.at({x,base,z}),a.x,a.z*(-1),a.y};
        out.loft(axis,glass,{0,0,0,.5*X,.5*Z,.216},{H,dx,-dz,.5*ratio*X,.5*ratio*Z,.179});tag();
        double spine=-hand*.31*w;
        block(p.spine,spine,base,0,w*.155,H,.352*d);
        block(p.shell,spine,base,-.143*d,w*.196,H+.056,.158*d);
        if(level){
            int bands=std::clamp(int(H/27.),2,11);
            for(int i=1;i<=bands;i++){
                double q=double(i)/bands,k=1+(ratio-1)*q;
                extrusion(i%2?p.shell:p.edge,{x+dx*q,z+dz*q,base+H*q-.55,X*k+.247,Z*k+.28,.56},1.,.207);
            }
            for(int s:{-1,1}){
                for(int i:{-1,1})pipe(accent,{x+i*.338*X,base,z+s*.501*Z},
                    {x+dx+i*.338*X*ratio,top,z+dz+s*.501*Z*ratio},.148);
                if(level>=2){
                    for(int i=0;i<=6;i++){
                        double u=(i-3)*.116;
                        angle(i==3?accent:p.shell,{x+u*X,base,z+s*.501*Z},
                            {x+dx+u*X*ratio,top,z+dz+s*.501*Z*ratio},.118,.336);
                    }
                }
            }
        }
        crown(x+dx,z+dz,X*ratio*.95,Z*ratio*.918,top);
        return true;
    }
    // Hillside maisonettes over a north-south covered street. Step the
    // actual floor plates back from the sunniest public terrace.
    if(type==5||type==6||(!tall&&type==0)){
        const double X=w*(.714+.11*unit(1711)),Z=.825*d;
        int steps=std::clamp(int(H/(storey*(tall?5.4:2.99))+.817),2,tall?6:4);
        const double pitch=H/steps;
        double dx=hand*w*.036,side=-hand*.291*w;
        block(p.spine,side,base,-.18*d,.194*w,H,.424*d);
        block(p.shell,side-hand*.084*w,base,-.206*d,.082*w,H+.056,.337*d);
        for(int i=0;i<steps;i++){
            double ratio=double(i)/steps;
            double u=dx-hand*.119*X*ratio,z=-.269*Z*ratio;
            double W=X*(1-.238*ratio),L=Z*(1-.539*ratio),y=base+pitch*i;
            block(glass,u,y,z,W,pitch,L);
            mullions(u,y,z,W,pitch,L,i%2==0?1:0,p.shell);
            if(level||i+1<steps)sill(u,y+pitch,z,W+.416,L+.52,i+1<steps);
            if(level>1&&i+1<steps){
                double lip=z+.5*L-.561;
                for(int j:{-1,1}){
                    block(p.edge,u+j*W*.27,y+pitch,lip,.284*W,.586,.536);
                    block(moss,u+j*W*.27,y+pitch+.454,lip,.276*W,.483+.327*unit(1773+i),.502);
                }
            }
            if(i+1==steps)crown(u,z,W*.841,L*.818,top);
        }
        return true;
    }
    // Public hall. Clerestories are real tilted glass planes over
    // dropped beams, with an infill wall below each raised saw tooth.
    if(!tall&&(type==3||type==4)&&w>14.1&&d>11.2){
        const double X=w*.825,Z=d*.806;
        int count=std::clamp(int(X/10.2+.63),2,6);
        double pitch=X/count,arch=std::min(.26*H,.386*pitch);
        double eave=top-arch;
        block(glass,0,base,0,X,eave-base,Z);
        block(p.shell,0,base,-.368*Z,X+.116,eave-base+.071,.292*Z);
        for(int i=0;i<count;i++){
            double c=(i+.5-.5*count)*pitch;
            double x=c-.497*hand*pitch,x1=c+.493*hand*pitch;
            block(p.spine,x,base,0,.262,eave-base+arch,Z+.462);
            angle(i%2?skylight:waterglass,{x,eave+arch,0},{x1,eave,0},.351,Z+.236);
            if(!level)continue;
            block(p.edge,x,top-.144,0,.538,.237,Z+.394);
            block(galleria,x-.124*hand,eave,0,.131,arch-.102,Z-.073);
            if(level>1)for(int s:{-1,1}){
                double z=s*.512*Z;
                angle(p.edge,{x,top,z},{x1,eave,z},.357,.228);
                block(accent,x,base,z,.133,eave-base,.138);
                block(p.shell,c,eave-.27,z,pitch,.29,.221);
            }
            if(level>2){
                for(int j=1;j<=4;j++){
                    double q=j*.196;
                    block(iron,x+(x1-x)*q,top-q*arch,0,.087,.237,Z+.339);
                }
            }
        }
        block(p.spine,-.367*w,base,-.315*d,.157*w,h-base-.058,.184*d);
        block(p.edge,-.367*w,h-.396,-.315*d,.219*w,.396,.211*d);
        return true;
    }
    return false;
}
}
