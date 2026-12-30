#pragma once
#include "parts.hpp"
#include "habitat-parcel.hpp"
#include "habitat-signs.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace peri::metropolis {
namespace architecture {
using colonies::Pt;
using yard::Axes;
using yard::Kit;
// Stable decisions keyed by design attribute. Adding a lamp or choosing
// a more detailed facade cannot move a floor, column, door or roof.
inline uint32_t choice(uint64_t seed,uint32_t key){
    uint64_t q=seed+0x9e3779b97f4a7c15ull*uint64_t(key+1);
    q=(q^(q>>30))*0xbf58476d1ce4e5b9ull;
    q=(q^(q>>27))*0x94d049bb133111ebull;
    return uint32_t((q^(q>>31))>>32);
}
// Fraction of each screen-space detail interval retained past its
// old cutoff. Keep this immutable for the worker process. Zero restores
// the previous five hard levels, including their roof heights.
inline double overlap(){
    static const double width=[](){
        const char* p=std::getenv("PERI_FABRIC_REACH");
        double percent=p?std::atof(p):8.;
        return std::isfinite(percent)?std::clamp(percent*.01,0.,.9):.08;
    }();
    return width;
}
struct Palette {
    int shell,edge,spine,glass,accent;
};
inline constexpr Palette sample[]{
    {limestone,bronze,basalt,waterglass,patina},
    {brick,enameled,iron,residence,bronze},
    {iron,saffron,gunmetal,office,rust},
    {tiles,patina,obsidian,vertical,enameled},
    {enameled,gunmetal,piston,atrium,bronze},
    {gunmetal,rust,basalt,galleria,saffron},
    {patina,bronze,gunmetal,lounge,limestone},
    {basalt,enameled,iron,waterglass,tiles},
    {limestone,brick,gunmetal,residence,enameled},
    {iron,gunmetal,obsidian,meeting,bronze},
    {enameled,bronze,patina,office,iron},
    {rust,obsidian,iron,vertical,saffron}
};
struct Builder {
    Kit& out;
    const Parcel& lot;
    Axes a;
    double w,d,h,storey;
    unsigned level,program;
    Palette palette;
    uint32_t style,serial;
    float mark;
    static constexpr double circle=6.283185307179586;
    static double clip(double v,double k){return std::clamp(v,-k,k);}
    uint32_t pick(unsigned k)const{return choice(lot.seed,k);}
    double unit(unsigned k)const{return double(pick(k)>>8)/16777216.;}
    explicit Builder(Kit& target,const Parcel& p):out(target),lot(p),
        a(Axes{p.p}.yaw(p.yaw)),w(p.width),d(p.depth),h(p.height),
        storey(p.family==1?3.26:p.family==7?4.08:3.88),level(std::min(4u,p.detail)),
        program(unsigned(p.family)&7u){
        style=uint32_t(p.style);
        serial=65536u+(pick(0)&0xffffu);
        palette=sample[(style*5u+pick(1)%4)%std::size(sample)];
        uint32_t lights=uint32_t(std::clamp(p.occupancy,0.,1.)*255.+.5);
        // Integers below 2^24 are losslessly represented by the material
        // origin field. The low byte records the occupied fraction.
        mark=float(0x400000u|((style&127u)<<12)|(program<<9)|lights);
    }
    void tag(){out.parts.back().origin=mark;}
    // Dimensions are full span, y0 is a contact height. Keep a tiny
    // inset for decorative cuts on very small lots.
    void block(int material,double x,double y0,double z,double X,double Y,double Z){
        double u=std::max(-w*.5,x-X*.5),v=std::min(w*.5,x+X*.5);
        double b=std::max(0.,y0),t=std::min(h,y0+Y);
        double i=std::max(-d*.5,z-Z*.5),j=std::min(d*.5,z+Z*.5);
        if(v-u<.003||t-b<.003||j-i<.003)return;
        out.box(a,material,{(u+v)*.5,(b+t)*.5,(i+j)*.5},{v-u,t-b,j-i});tag();
    }
    void drum(int material,double x,double y0,double z,double rx,double rz,double top){
        rx=std::min(rx,w*.5-std::abs(x));rz=std::min(rz,d*.5-std::abs(z));
        top=std::min(h,top);y0=std::max(0.,y0);
        if(rx<=.003||rz<=.003||top-y0<.003)return;
        out.put(1,material,a,{x,(y0+top)*.5,z},{rx*2,top-y0,rz*2});tag();
    }
    void pipe(int material,Pt x,Pt y,double r){
        r=std::min({r,w*.18,h*.19,d*.18});
        auto fit=[&](Pt p){return Pt{clip(p.x,w*.5-r*1.42),std::clamp(p.y,1.42*r,h-1.42*r),clip(p.z,d*.5-r*1.42)};};
        x=fit(x);y=fit(y);
        if((x-y).size()<=r*.49)return;
        out.shaft(a,material,x,y,r);tag();
    }
    struct Mass {double x,z,y,X,Z,Y;};
    void extrusion(int mat,Mass q,double ratio,double corner){
        auto axis=Axes{a.at({q.x,q.y,q.z}),a.x,a.z*(-1),a.y};
        double x=q.X*.5,z=q.Z*.5;
        out.loft(axis,mat,{0,0,0,x,z,corner},{q.Y,0,0,x*ratio,z*ratio,corner});tag();
    }
    void plate(double x,double y,double z,double X,double Y,int mat,int num,int count){
        // Recessed segment panels read from the public sidewalk.
        static constexpr unsigned glyph[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        block(palette.spine,x,y,z,X,Y,.049);
        double h=.772*Y,b=std::min(.611*h,.779*X/count);
        double t=std::min(.181*b,.089*h),v=y+.50*Y;
        if(t<.006)return;
        for(int i=0;i<count;i++){
            int digit=num%10;
            num/=10;
            // The observer on +Z faces -Z. Screen right is -X.
            double u=x+b*1.178*(i-.5*(count-1));
            unsigned segments=glyph[digit];
            const double advance=.5*(h-t);
            auto across=[&](double centre){block(mat,u,centre-t*.5,z+.029,b-t*1.1,t,.014);};
            auto side=[&](int direction,double low){
                block(mat,u-direction*(b-t)*.5,low+t*.67,z+.029,t,advance-t*1.333,.014);
            };
            if(segments&1u)across(v+advance);
            if(segments&2u)side(1,v);
            if(segments&4u)side(1,v-advance);
            if(segments&8u)across(v-advance);
            if(segments&16u)side(-1,v-advance);
            if(segments&32u)side(-1,v);
            if(segments&64u)across(v);
        }
    }
    void gallery(const Mass& q,double z,double height,double depth,unsigned id){
        const auto p=palette;
        if(level<4||q.X<5.4||depth<.544)return;
        const double edge=z+depth*.881;
        const int fields=std::clamp(int(q.X*.962/2.917+.69),2,17);
        for(int j=1;j<fields;j++){
            double x=q.x+q.X*(double(j)/fields-.5)*.962;
            pipe(iron,{x,height+.119,edge},{x,height+1.062,edge},.031);
        }
        // Secondary rail, toe step and a folded end panel with upper lip.
        block(iron,q.x,height+.514,edge,q.X*.962,.043,.039);
        block(p.edge,q.x,height+.181,edge,q.X*.968,.102,.164);
        if(program!=1||depth<.891)return;
        for(int s:{-1,1}){
            double x=q.x+q.X*.428*s,y=height+.213;
            block(p.spine,x,y,z+.347*depth,.078,1.581,.693*depth);
            block(p.edge,x,y+1.581,z+.351*depth,.113,.063,.732*depth);
        }
        if(q.X<10||pick(id)%3==0)return;
        double x=q.x+(unit(id+1)-.5)*q.X*.52;
        // A two-person balcony seat. Front face is clear of the handrail.
        block(p.shell,x,height+.573,z+.326,1.812,.112,.491);
        block(p.edge,x,height+.644,z+.133,1.763,.459,.084);
        for(int s:{-1,1})block(iron,x+s*.68,height+.226,z+.326,.071,.384,.415);
    }
    void cargo(double x,double face,double height,double pitch,unsigned slot){
        if(level<4||pitch<4.1||height<3.12)return;
        const auto p=palette;
        for(int s:{-1,1}){
            double jamb=x+s*.383*pitch;
            block(iron,jamb,.088,face,.208,1.867,.109);
            block(gunmetal,jamb,.198,face+.08,.261,.913,.203);
            block(p.edge,jamb,1.293,face+.068,.206,.332,.154);
            block(pick(slot*13+s)&1?cool:warm,jamb,1.384,face+.136,.087,.19,.042);
            for(double u:{.363,.588,.813})block(saffron,jamb,u,face+.185,.234,.056,.034);
            pipe(iron,{jamb,height+.267,.417*d},{jamb,height+1.023,.302*d},.038);
        }
        // Leveller pins, traction surface and a fixed bay indication.
        double lip=.437*d;
        for(int i=0;i<5;i++){
            double y=x+.091*pitch*(i-2);
            block(piston,y,.027,lip,.32,.115,.084);
        }
        plate(x,height-.542,.344*d,.734,.44,enameled,int(slot)+1,2);
    }
    void platform(double x,double y,double z,double pitch,unsigned stop,int side){
        const auto p=palette;
        if(level<4||w<12||pitch<3||h<5.8)return;
        double pole=side*w*.389,u=pole-side*std::min(w*.053,1.341);
        // Suspended destination board and twin hanger rods over the bench.
        double board=y+std::min(h*.49,3.83),edge=z+pitch*.37;
        if(stop%2==0){
            block(p.spine,u,board-.732,edge,1.834,.719,.117);
            plate(u,board-.643,edge+.083,1.42,.528,cool,side==1?1:2,1);
            for(int i:{-1,1}){
                double a=u+i*.704;
                pipe(iron,{a,board-.051,edge},{a,h*.791,edge},.025);
                pipe(iron,{a,h*.791,edge},{x,h*.791,edge},.039);
            }
        }
        // Near-field wayfinding, hand rest and service cabinet.
        for(int j:{-1,1}){
            double end=z+j*.918;
            block(iron,side*.341*w,y+.492,end,.488,.218,.048);
            block(p.edge,side*.339*w,y+.658,end,.672,.092,.079);
        }
        if(stop%3==0){
            block(p.edge,pole,y,edge,.737,1.469,.731);
            block(gunmetal,pole,y+1.471,edge,.809,.116,.787);
            block(cool,pole,y+1.231,edge+.371,.319,.087,.043);
        }
    }
    void frontage(double open,double back,double front,double flank,double inset,double top,double bay){
        if(level<3||flank<2.1||inset<1.38)return;
        // A thermal break separates each shop from the public gallery.
        // Leave the entire central aisle clear, including the wall lights.
        const auto p=palette;
        const double wall=back+.738*inset;
        const int steps=std::clamp(int(flank/6.4+.39),1,7);
        const double width=flank/steps;
        const double roof=std::min(top-.25,3.54+.59*unit(1206));
        for(int s:{-1,1}){
            const double spine=s*(open+flank)*.5;
            block(p.edge,spine,.042,wall+.076,flank,.418,.23);
            block(p.spine,spine,roof-.279,wall+.159,flank,.318,.432);
            block(p.accent,spine,roof+.119,wall+.164,flank,.119,.153);
            for(int i=0;i<steps;i++){
                double x=s*(.5*open+width*(i+.5));
                auto key=pick(7201+41*i+17*s);
                int paint=(key&1)?p.shell:p.edge;
                int lamp=(key&4)?warm:cool;

                double valance=std::min(.89,.251*inset);
                double y=roof-.309;
                for(int u:{-1,1}){
                    double jamb=x+u*width*.476;
                    block(p.edge,jamb,.378,wall+.087,.14,roof-.413,.201);
                    if(level==4){
                        block(gunmetal,jamb,.423,wall+.179,.086,roof-.481,.046);
                        block(p.shell,jamb,.129,wall+.137,.241,.389,.297);
                    }
                }
                bool business=program==0||program==2||(program==1&&i==0);
                if(business&&(key%3)!=0){
                    double x0=x-s*width*.349;
                    // Projecting, two-faced sign blade and cantilever.
                    block(iron,x0,y-.167,wall+.422,.079,.087,.862);
                    block(iron,x0,y-.746,wall+.422,.079,.086,.851);
                    block(p.spine,x0,y-.771,wall+.607,.109,.73,.507);
                    block(lamp,x0,y-.669,wall+.632,.128,.471,.354);
                    block(p.edge,x0,y-.731,wall+.826,.142,.69,.067);
                }
                if(level<4)continue;
                // Two pressure doors or an open bank of display panes.
                int modules=std::clamp(int(width/1.53+.25),2,8);
                for(int j=1;j<modules;j++){
                    double cut=x+width*(double(j)/modules-.5);
                    block(iron,cut,.438,wall+.024,.051,roof-.72,.082);
                }
                block(p.edge,x,roof-.797,wall+.049,.974*width,.061,.123);
                block(bronze,x,.998,wall+.064,width*.963,.034,.113);
                double arm=std::min(.836,valance*.947);
                if(key%5==1||program==1){
                    // Metal roll shutter partly deployed over an opening.
                    double drop=std::max(.141,.46*unit(1431+i)*(roof-.66));
                    block(vent,x,y-drop,wall+.139,width*.871,drop,.093);
                    block(p.accent,x,y-drop-.033,wall+.156,width*.889,.061,.124);
                }else{
                    // Rain lip, rods and a narrow luminaire under the hood.
                    block(paint,x,y,wall+arm*.5,width*.93,.132,arm);
                    block(bronze,x,y-.086,wall+arm,width*.941,.149,.061);
                    block(lamp,x,y-.039,wall+arm*.7,width*.786,.047,.053);
                    for(int j:{-1,1}){
                        double x0=x+width*.339*j;
                        pipe(iron,{x0,y+.282,wall+.129},{x0,y+.043,wall+arm*.93},.018);
                    }
                }
                if(!business)continue;
                static constexpr Legend retail[]={coffee,market,clinic,silk,tea,pharmacy,inn,glassware,garden};
                static constexpr Legend civic[]={entry,clinic,assist,service,transit,stores,museum,storage};
                Legend text=program==1?lift:program==2?civic[key%std::size(civic)]:retail[key%std::size(retail)];
                double sign=std::min(2.42,.563*width);
                double rise=std::max(1.42,roof-.894);
                double base=wall+.239;
                block(p.spine,x,rise,base,sign,.464,.233);
                block(p.edge,x,rise+.438,base,sign+.128,.067,.293);
                block(letter,x,rise+.048,base+.118,sign*.937,.36,.035);
                out.parts.back().origin=float(text);
            }
        }
        if(level<4||open<4.2||top<3.12)return;
        // Entry canopy, central vestibule hardware and a monitored
        // directory. The open part remains wider than a double door.
        const double z=std::min(d*.466,front+.336);
        block(p.spine,0,top-.362,z,open+.173,.132,.344);
        block(warm,0,top-.384,z-.05,open*.691,.042,.053);
        for(int s:{-1,1}){
            double x=s*.431*open;
            pipe(iron,{x,top-.072,back+.109},{x,top-.329,z+.062},.027);
            block(iron,x,.413,back+.091,.104,top-.724,.162);
            block(p.edge,s*bay*.27,.057,back+.118,.079,.186,.078);
        }
        const int address=101+pick(2476)%887;
        if(top>3.74)plate(0,top-.742,z+.191,1.187,.508,cool,address,3);
        // Slotted ceiling soffit at 310 mm centres.
        int slots=std::clamp(int((z-back)/.31),3,18);
        for(int i=1;i<slots;i++){
            double centre=back+i*(z-back)/slots;
            block(p.edge,0,top-.048,centre,.747*open,.048,.061);
        }
    }
    // A real recessed floor behind a colonnade. Lobbies can be entered
    // from the street and keep a 2.4 m clear path through the front block.
    void arcade(double top,double back);
    void entrance(double base){
        auto p=palette;
        const double lip=std::min(.39,base*.087);
        const double inset=std::min(5.4,d*.24);
        const double back=.462*d-inset;
        const double open=std::min(.38*w,8.2);
        const double top=base-lip;
        const double front=.457*d;
        arcade(top,back);
        block(p.shell,0,top,0,.965*w,lip,.974*d);
        double flank=.454*w-.5*open;
        for(int s:{-1,1}){
            double x=s*.5*(open+flank);
            block(p.glass,x,.016,back+.369*inset,flank,top-.016,.738*inset);
        }
        if(!level)return;
        block(footway,0,0,back+.51*inset,.978*w,.042,1.16*inset);
        const double clear=std::min(3.21,top-.14),bay=std::min(3.87,open*.78);
        block(office,0,.048,back+.041,bay,clear-.048,.067);
        block(p.edge,0,clear,back+.078,bay+.09,.123,.137);
        for(int s:{-1,1}){
            block(p.edge,s*bay*.5,.05,back+.079,.083,clear-.05,.138);
            block(p.spine,s*open*.5,.042,front-.118,.294,top-.042,.326);
        }
        if(level<2)return;
        // Frontages follow the structural bays. Service cores at each
        // corner protect the clear span in front of the central doors.
        const int bays=std::clamp(int(flank/7.8+.52),1,12);
        for(int s:{-1,1})for(int i=1;i<=bays;i++){
            double x=s*(.5*open+(flank-.21)*i/bays);
            block(p.spine,x,.05,front-.12,.31,top-.05,.28);
            block(p.edge,x,top-.285,front-.1,.482,.285,.46);
        }
        if(level<3)return;
        frontage(open,back,front,flank,inset,top,bay);
        // Recessed entry seals, extrusion overhang, ceiling slots.
        block(iron,0,.052,back+.176,.051,clear-.061,.08);
        for(int s:{-1,1}){
            block(p.accent,s*(bay*.5-.164),.19,back+.124,.051,clear-.233,.033);
            block(iron,s*.163,.81,back+.164,.037,.583,.04);
            block(p.spine,s*open*.5,.046,front-.13,.537,.21,.537);
            block(p.edge,s*open*.5,.261,front-.13,.406,.127,.432);
            block(cool,s*open*.27,top-.048,front-.76,.047,.05,.97);
        }
        block(p.edge,0,top-.293,front+.066,open+.31,.135,.62);
        if(level<4)return;
        // Door plate, call strip, rain channels and shoe grilles.
        block(iron,0,.052,back+.104,bay-.103,.18,.022);
        block(piston,0,.052,back+.214,bay+.17,.01,.111);
        double x=.5*open-.46;
        block(gunmetal,x,1.036,back+.149,.302,.71,.188);
        block(waterglass,x,1.23,back+.252,.221,.40,.026);
        block(cool,x,1.084,back+.252,.135,.042,.015);
        for(int i=0;i<8;i++)block(railing,0,.044,back+.351+.062*i,bay+.208,.014,.025);
        for(int s:{-1,1})for(double y:{.22,1.08,clear-.12}){
            block(piston,s*.5*bay,y,back+.157,.049,.091,.032);
        }
    }
    void crown(double x,double z,double X,double Z,double y){
        const auto p=palette;
        const double H=h-y;
        double later=unit(11)>.5?1:-1;
        switch((style+pick(10))%4){
        case 0:
            block(p.spine,x,y,z,X*.54,H*.79,Z*.62);
            block(p.edge,x,y+.79*H,z,X*.59,H*.21,Z*.68);
            break;
        case 1:
            drum(p.glass,x,y,z,X*.315,Z*.304,h-(level||overlap()>0?std::min(.042,.041*H):0.));
            if(level)drum(p.edge,x,y+.87*H,z,X*.342,Z*.331,h);
            break;
        case 2:
            extrusion(p.edge,{x,z,y,X*.781,Z*.624,H},.543,.34);
            break;
        default:
            block(p.spine,x,y,z,X*.59,H*.38,Z*.59);
            block(p.shell,x+later*X*.116,y+.38*H,z,X*.197,H*.62,Z*.429);
        }
        if(!level)return;
        block(roof,x,y-.02,z,X*.972,.137,Z*.977);
        if(X>6&&Z>5&&H>.79){
            for(int i:{-1,1}){
                const double u=x+i*.384*X;
                block(vent,u,y,z,.114*X,.49*H,.59*Z);
                if(level>=2)for(double j:{-.205,.0,.205}){
                    const double v=z+j*Z,R=std::min({1.7,X*.049,Z*.084});
                    drum(p.edge,u,y+.49*H,v,R,R,y+.49*H+.104);
                    if(level>=3)drum(basalt,u,y+.49*H+.104,v,R*.81,R*.81,y+.49*H+.139);
                }
            }
        }
        if(level<2)return;
        double k=y+std::min(H*.9,1.14);
        double r=std::min(.06,X*.005);
        for(int s:{-1,1}){
            pipe(iron,{x+s*.43*X,y,z-Z*.42},{x+s*.43*X,k,z-Z*.42},r);
            pipe(railing,{x+s*.43*X,k,z-Z*.42},{x+s*.43*X,k,z+Z*.42},r);
        }
        if(level<3||X<6||Z<6)return;
        for(int s:{-1,1}){
            int count=std::clamp(int(Z*.84/3.1),2,18);
            for(int j=1;j<=count;j++)pipe(iron,{x+s*.43*X,y,z+Z*(.84*j/count-.42)},
                {x+s*.43*X,k,z+Z*(.84*j/count-.42)},.026);
            double off=s*Z*.435;
            for(int j:{0,1}){
                double high=y+std::min(.23+j*.239,H*.74);
                double end=x+X*.248;
                pipe(j?cautionColor():piston,{x-X*.294,high,z+off},{end,high,z+off},.068);
                pipe(iron,{end,high,z+off},{end,high,z+off*.54},.068);
            }
        }
    }
    int cautionColor()const{return style%2?rust:saffron;}
    void facade(Mass q,int panel,unsigned key,bool brace){
        const auto p=palette;
        block(panel,q.x,q.y,q.z,q.X,q.Y,q.Z);
        if(!level)return;
        const double top=q.y+q.Y,cap=std::min(.69,q.Y*.23);
        const double z=q.z+.5*q.Z;
        const double bay=program==1?4.21:program==3?6.08:7.8;
        const int floors=std::max(1,int(q.Y/storey+.5));
        const int bays=std::clamp(int(q.X/bay+.46),1,23);
        const double pitch=q.X/bays,slab=q.Y/floors;
        const int period=2+pick(key)%4;
        const double col=std::min(.94,pitch*.146);
        const double depth=std::min(.848,q.Z*.146);
        // The cap flashing must sit above the glass infill. A common
        // plane makes the exposed material depend on the last bit of
        // the eye ray, even when the observer moves a millimetre.
        block(p.edge,q.x,top-cap,q.z,q.X+.347,cap+.043,q.Z+.313);
        if(level<2)return;
        for(int s:{-1,1}){
            double x=q.x+s*(q.X*.5-col*.294);
            for(int j:{-1,1})block(p.spine,x,q.y,q.z+j*(.5*q.Z-.29*depth),col,q.Y,depth);
        }
        if(bays>2){
            for(int i=1;i<bays;i++){
                double x=q.x-.5*q.X+pitch*i;
                block((i+style)%3?p.shell:p.edge,x,q.y,z,col*.53,q.Y-cap,depth*.34);
                if(level>=3)block(p.spine,x,q.y,q.z-.5*q.Z,col*.482,q.Y-cap,depth*.29);
            }
        }
        if(brace){
            int groups=std::clamp(floors/5,1,7);
            for(int j=0;j<groups;j++){
                double low=q.y+q.Y*j/groups,high=q.y+q.Y*(j+1)/groups;
                double a=q.x-q.X*.473,b=q.x+q.X*.473;
                if((j+key)&1)std::swap(a,b);
                for(int s:{-1,1}){
                    double x=q.z+s*(q.Z*.5+.171);
                    pipe(p.edge,{a,low,x},{b,high,x},std::min(.369,col*.338));
                    if(level>=3&&q.X>17.)pipe(p.edge,{b,low,x},{a,high,x},std::min(.267,col*.194));
                }
            }
        }
        const int skip=std::max(1,(floors+13)/14);
        for(int i=skip;i<floors;i+=skip){
            const double b=q.y+slab*i;
            if(level==2&&i%period)continue;
            double deck=(i%period)?0.:std::min(1.397,q.Z*.078);
            block(i%period?p.spine:p.shell,q.x,b-.18,q.z+deck*.23,q.X+.276+.33*deck,
                  (i%period)?.227:.406,q.Z+.282+1.39*deck);
            if(level<3||!deck)continue;
            gallery(q,z,b,deck,unsigned(i*7)+key);
            for(int s:{-1,1}){
                double u=q.x+s*q.X*.481;
                pipe(railing,{u,b,z+deck*.881},{u,b+1.074,z+deck*.881},.048);
            }
            pipe(railing,{q.x-.481*q.X,b+1.074,z+deck*.881},{q.x+.481*q.X,b+1.074,z+deck*.881},.049);
        }
        if(level<3)return;
        for(int i=0;i<bays;i++){
            const double x=q.x-.5*q.X+pitch*(i+.5);
            unsigned random=pick(key+uint32_t(i)+713);
            int steps=std::min(floors,level>=4?8:3);
            // Three lateral seam components, a setback tint panel and
            // an open-frame rain screen over individual occupied bays.
            for(int j=0;j<steps;j++){
                if((i*3+j+style)%4==0)continue;
                double base=q.y+slab*j,eyebrow=base+slab*.82;
                const double over=std::min((random%157)*.003+.29,slab*.21);
                if(program!=1&&((i+j)&1)&&level==3)continue;
                block(j%period?p.edge:p.shell,x,eyebrow,z+.5*over,pitch*.855,.098,over);
                if(level<4)continue;
                for(int s:{-1,1}){
                    block(p.spine,x+s*pitch*.286,base+.113,z+.041,.055,.822*slab,.11);
                    pipe(railing,{x+s*pitch*.34,eyebrow+.374,z+.03},{x+s*pitch*.34,eyebrow,z+over*.92},.021);
                }
                if(unit(key+1154+i*131+j)<lot.occupancy*.67){
                    block((random^j)%2?warm:cool,x,base+.16,z+.023,pitch*.51,.039,.037);
                }
            }
        }
    }
    void terraces(double y,double top){
        const auto p=palette;
        double width=w*(.676+.148*unit(1)),depth=d*(.641+.191*unit(2));
        int blocks=std::clamp(1+int((top-y)/(program==7?31.:19.)),1,4);
        blocks=std::min(blocks,1+int((style+pick(9))%4));
        int ledge=unit(19)>.5?1:-1;
        int shader=program==1?residence:p.glass;
        double x=0,z=0;
        for(int i=0;i<blocks;i++){
            double b=y+(top-y)*double(i)/blocks;
            double h=(top-y)/blocks;
            facade({x,z,b,width,depth,h},shader,41+17*i,program==7&&((style+i)%2==1));
            if(i+1==blocks)break;
            double dx=width*(.145+.088*unit(21+i)),dz=depth*(.105+.071*unit(47+i));
            width-=dx;depth-=dz;
            x+=ledge*.372*dx;z+=(unit(78+i)-.5)*.81*dz;
            if(style%3==0)ledge=-ledge;
        }
        crown(x,z,width,depth,top);
    }
    void courts(double start,double top){
        auto p=palette;
        double H=top-start;
        bool paired=(pick(22)&1)!=0;
        double X=w*(.238+.043*unit(24)),Z=d*(.623+.11*unit(25));
        double span=w*.285;
        int high=(pick(23)&1)?1:-1;
        double lower=H*(.49+.334*unit(26));
        for(int s:{-1,1}){
            double k=s==high?H:lower;
            facade({s*span,-d*.046,start,X,Z,k},program==1?residence:p.glass,s<0?51:78,false);
            if(s==high)crown(s*span,-d*.046,X,Z,top);
        }
        // Preserve the vertical light well between residential wings.
        double bridge=std::min(5.2,lower*.249);
        int n=(paired&&lower>21)?2:1;
        for(int i=0;i<n;i++){
            double y=start+lower*(i?.193:.61);
            double z=i?d*.168:-d*.176;
            block(waterglass,0,y,z,span*2-X+.07,bridge,.163*d);
            if(level){
                block(p.edge,0,y-.103,z,span*2-X+.083,.218,.173*d);
                block(p.spine,0,y+bridge-.13,z,span*2-X+.089,.211,.173*d);
            }
            if(level>1){
                double dx=span-X*.48;
                for(int j:{-1,1})pipe(p.edge,{-dx,y,z+j*.084*d},{dx,y+bridge,z+j*.084*d},.081);
            }
        }
        double t=std::min(.283*H,lower*.8);
        block(p.glass,0,start,-d*.30,span*2-X+.568,t,d*.152);
        if(level>=2){
            for(int s:{-1,1})for(int i=0;i<4;i++){
                double z=d*(.074*i-.137);
                double x=s*(span-X*.5-.17);
                block(p.edge,x,start,z,.33,lower,.223);
            }
        }
    }
    void petals(double y,double top){
        const auto p=palette;
        double H=top-y;
        int n=3+int((pick(16)+style)%4);
        double phase=unit(6)*circle;
        double rx=w*std::clamp(.634/n,.142,.24),rz=d*std::clamp(.647/n,.149,.24);
        for(int i=0;i<n;++i){
            double angle=circle*i/n+phase;
            double x=w*.228*std::cos(angle),z=d*.224*std::sin(angle);
            double b=y+H*(.49+.436*unit(300+i));
            double skirt=std::min(.64,(b-y)*.166);
            drum(i&1?p.glass:waterglass,x,y,z,rx,rz,b);
            if(level){
                drum(p.shell,x,b-skirt,z,rx*1.044,rz*1.044,b+.042);
                drum(p.edge,x,y,z,rx*1.037,rz*1.037,y+skirt);
            }
            if(level<2)continue;
            int k=std::clamp(int((b-y)/(storey*2)),1,9);
            for(int j=1;j<k;j++){
                double v=y+(b-y)*j/k;
                drum(p.edge,x,v-.219,z,rx*1.075,rz*1.075,v+.163);
            }
            if(level<3)continue;
            int flutes=std::clamp(int((rx+rz)*.574),3,18);
            for(int j=0;j<=flutes;j++){
                double phi=angle+(j/double(flutes)-.5)*3.16;
                double u=x+rx*std::cos(phi),v=z+rz*std::sin(phi);
                double r=std::min(.182,.027*(rx+rz));
                pipe(j%3?p.shell:p.edge,{u,y,v},{u,b-.065,v},r);
                if(level>3&&j%3==0){
                    Pt end{x+rx*1.106*std::cos(phi),b-skirt,z+rz*1.106*std::sin(phi)};
                    pipe(p.spine,{u,b-skirt*2.7,v},end,.048);
                }
            }
        }
        // The common stair and riser core stays clear of the upper rim.
        drum(p.spine,0,y,0,w*.167,d*.169,top);
        if(level>1)for(double s:{-.129,.129})block(p.edge,s*w,y,0,.148*w,H-.054,.074*d);
        crown(0,0,w*.292,d*.294,top);
    }
    void spire(double y,double top){
        auto p=palette;
        int folds=2+int((style+pick(64))%3);
        double X=w*(.668+.13*unit(88)),Z=d*(.648+.14*unit(89));
        double layer=(top-y)/folds;
        int count=std::clamp(int(layer/storey),1,16);
        double width=X,depth=Z;
        for(int i=0;i<folds;i++){
            double b=y+layer*i;
            double taper=.729+.169*unit(69+i);
            double cut=.215+.134*unit(64+i);
            extrusion(p.glass,{0,0,b,width,depth,layer},taper,cut);
            if(level){
                double h0=std::min(.738,.213*layer);
                extrusion(p.shell,{0,0,b,width*1.029,depth*1.029,h0},1.,cut);
            }
            if(level>=2)for(int sx:{-1,1})for(int sz:{-1,1}){
                const double x=width*.5*sx,z=depth*.5*sz;
                Pt low{x*(1-cut),b,z},high{x*(1-cut)*taper,b+layer,z*taper};
                pipe(p.edge,low,high,std::min(.461,width*.021));
                if(level>=3){
                    Pt foot{x,b,z*(1-cut)},roof{x*taper,b+layer,z*(1-cut)*taper};
                    pipe(p.edge,foot,roof,std::min(.314,depth*.018));
                    if((style&1)!=0)pipe(p.accent,low,roof,.121);
                }
            }
            if(level>=3)for(int j=1;j<count;j++){
                double f=double(j)/count,weight=1+(taper-1)*f;
                double v=b+f*layer;
                double r=j%3?.071:.214;
                extrusion(p.spine,{0,0,v,width*weight+2*r,depth*weight+2*r,.118+r},1,cut);
            }
            width*=taper;depth*=taper;
        }
        crown(0,0,width,depth,top);
    }
    void train(){
        // Retain a continuous through road along the long axis.
        auto p=palette;
        const double edge=.416*w,ceiling=h*.823,beam=.069*h;
        double width=std::min(.096*w,1.98);
        int bays=std::clamp(int(d/8.1+.5),2,17);
        for(int s:{-1,1}){
            double x=s*edge;
            block(footway,s*w*.345,0,0,.24*w,std::min(1.12,h*.078),d*.993);
            block(p.spine,x,ceiling-beam,0,width,beam,.961*d);
            for(int j=0;j<=bays;j++){
                if(level<1&&j&&j!=bays)continue;
                double z=d*(double(j)/bays-.5)*.903;
                double col=std::min(.77,width);
                block(p.edge,x,0,z,col,ceiling-beam,col);
                if(level>=2){
                    for(int i:{-1,1}){
                        double end=z+i*std::min(d/bays*.39,2.1);
                        pipe(p.spine,{x,ceiling*.735,z},{x,ceiling-beam,end},col*.211);
                    }
                    block(p.spine,x,0,z,col+.304,1.09,col+.374);
                }
            }
        }
        const int facets=7;
        auto point=[&](int j,double z){
            double q=2.*j/facets-1;
            return Pt{q*w*.464,h-.13*h*q*q-.048*h,z};
        };
        double thick=std::min(.341,h*.047);
        for(int j=0;j<facets;j++){
            auto u=point(j,0),v=point(j+1,0);
            auto panel=a.shift((u+v)*.5).roll(std::atan2(v.y-u.y,v.x-u.x));
            out.box(panel,(j==3||((j&1)&&program==5))?skylight:p.shell,{0,0,0},
                    {(v-u).size()+.005,thick,d*.976});tag();
        }
        if(!level)return;
        for(int j=0;j<=bays;++j){
            double z=d*(double(j)/bays-.5)*.903;
            double deck=ceiling-beam*.411;
            pipe(p.edge,{-edge,deck,z},{edge,deck,z},.192);
            if(level<2)continue;
            for(int i=0;i<=facets;i++){
                auto v=point(i,z);
                int step=i>facets/2?-1:1;
                auto u=point(i+step,z);
                pipe(p.spine,{v.x,deck,z},v,.072);
                pipe(p.edge,{v.x,deck,z},u,.069);
            }
        }
        if(level<2)return;
        for(int s:{-1,1}){
            double x=s*.252*w,y=ceiling-beam;
            block(cool,x,y-.133,0,.135,.137,d*.841);
            block(saffron,x,std::min(1.12,h*.078),0,.273,.015,d*.983);
            if(level<3)continue;
            for(int j=0;j<bays;j++){
                double z=d*((j+.5)/bays-.5)*.903;
                double v=std::min(1.12,h*.078);
                block(p.spine,s*.367*w,v,z,.332,1.617,2.16);
                block(p.shell,s*.348*w,v+.408,z,.78,.111,2.6);
                if(level<4)continue;
                platform(x,v,z,d*.903/bays,j,s);
                for(int b:{-1,0,1})block(p.edge,s*.326*w,v+.48,z+b*.734,.487,.027,.68);
            }
        }
    }
    void freight(){
        auto p=palette;
        double e=.39*w, z=.272*d,front=.392*d;
        double ceiling=h*.77;
        int doors=std::clamp(int(w/8.5),1,11);
        double pitch=e*2/doors;
        block(p.shell,0,0,-.076*d,.923*w,ceiling,d*.757);
        block(p.spine,0,ceiling-.043,0,.978*w,.033*h,.941*d);
        // North-light sawteeth retain their glass faces at every scale.
        int rows=std::clamp(int(d/15),1,8);
        for(int r=0;r<rows;r++){
            double pitch=.876*d/rows;
            double z=-d*.437+pitch*(r+.5);
            double rise=h-ceiling-.038*h;
            double theta=std::atan2(-rise,pitch);
            auto vent=a.shift({0,ceiling+.033*h+rise*.475,z}).pitch(theta);
            out.box(vent,p.edge,{0,0,0},{.934*w,std::min(.28,h*.016),std::hypot(pitch,rise)*.983});tag();
            block(skylight,0,ceiling+.013*h,z+pitch*.493,.926*w,rise,.063);
        }
        for(int i=0;i<doors;i++){
            double x=-e+(i+.5)*pitch;
            double y=std::min(ceiling*.673,5.62);
            block(vent,x,.01,.309*d,pitch*.706,y,.069*d);
            if(level<1)continue;
            block(p.edge,x,y,.339*d,pitch*.894,.324,.178*d);
            for(int s:{-1,1}){
                block(p.spine,x+s*.387*pitch,.023,.34*d,.077*pitch,y,.068*d);
                if(level>1){
                    drum(saffron,x+s*.356*pitch,.02,front,.139,.139,1.17);
                    block(i%3==1?warm:cool,x+s*.343*pitch,y+.036,.428*d,.331,.074,.04);
                }
            }
            if(level<3)continue;
            block(iron,x,.012,front,.629*pitch,.18,.093*d);
            if(level<4)continue;
            cargo(x,d*.374,y,pitch,i);
            for(int b=1;b<8;b++){
                block(gunmetal,x,y*b*.12,z+d*.072,.648*pitch,.029,.021);
            }
        }
        if(level<2)return;
        for(int s:{-1,1}){
            int spans=std::clamp(int(d/6.78),2,15);
            for(int j=0;j<=spans;j++){
                double q=d*(.735*j/spans-.437);
                block(p.spine,s*w*.464,0,q,.238,ceiling,.216);
                if(level>=3&&j<spans)pipe(p.edge,{s*w*.472,.14*ceiling,q},{s*w*.472,.7*ceiling,q+.716*d/spans},.061);
            }
        }
    }
    void plant(){
        auto p=palette;
        int n=(pick(31)%3)+2;
        double gap=.792*w/n;
        double rad=std::min(.325*gap,.184*d);
        double z=-d*.189;
        block(paving,0,0,0,w*.962,.12,d*.966);
        block(p.spine,0,.118,z,w*.806,h*.106,d*.424);
        int chief=int(pick(32)%n);
        for(int i=0;i<n;i++){
            double x=(i+.5-.5*n)*gap;
            double top=h*(i==chief?1.:.529+.321*unit(60+i));
            double r=i==chief?rad:.821*rad;
            double shell=top-std::min(r*.417,top*.16);
            drum(i&1?p.edge:p.shell,x,h*.092,z,r,r,shell);
            double arch=top-shell;
            out.oval(a,p.shell,{x,shell,z},{2*r,arch*2,2*r});tag();
            if(level){
                drum(p.spine,x,h*.089,z,r*1.04,r*1.04,.168*h);
                drum(p.edge,x,shell-.414,z,r*1.019,r*1.019,shell+.039);
            }
            if(level<2)continue;
            int k=std::clamp(int(shell/5.24),1,12);
            for(int j=1;j<k;j++){
                double y=h*.136+(shell-h*.136)*j/k;
                const double ring=(j%3)?1.037:1.177;
                drum(piston,x,y,z,r*ring,r*ring,y+.16);
                if(level>=3&&j%3==0)drum(railing,x,y+.94,z,r*ring,r*ring,y+1.02);
            }
            double pipeD=std::min(.203,r*.119);
            for(int s:{-1,1}){
                double u=x+s*r*.47,v=z+r*1.183,b=std::max(.224*h,shell*.78);
                pipe(piston,{u,.072,v},{u,b,v},pipeD);
                pipe(piston,{u,b,v},{u,b,z+r*.727},pipeD);
                if(level>=3){
                    pipe(s<0?saffron:iron,{u,.177*h,v},{u,.177*h,d*.249},pipeD*.81);
                    int rungs=std::clamp(int(b/.742),2,25);
                    if(level==4)for(int j=1;j<rungs;j++){
                        double y=b*j/rungs;
                        drum(iron,u,y,v,pipeD*1.316,pipeD*1.316,y+.071);
                    }
                }
            }
        }
        double t=h*.213;
        block(p.edge,0,.127,d*.272,w*.764,t,d*.235);
        block(vent,0,t,d*.272,w*.774,.371,d*.281);
        if(level>1)for(int s:{-1,1}){
            double y=t+.51;
            pipe(s==1?iron:piston,{-w*.378,y,d*(.285+.032*s)},{w*.378,y,d*(.285+.032*s)},.097);
        }
    }
    bool distinct(double base,double top);
    IN_TOWN void construct(bool ground=true)
#ifdef PART_TOWN
    {
        if(std::min({w,d,h})<.12||!std::isfinite(w+d+h+lot.yaw+lot.occupancy))return;
        int prior=out.identity;
        out.identity=int(serial);
        size_t first=out.parts.size();
        if(std::min(w,d)<6.31||h<5.53){
            block(palette.shell,0,0,0,w*.904,h*.92,d*.899);
            block(palette.spine,0,h*.92,0,w*.944,h*.08,d*.93);
            if(level>1)block(palette.glass,0,.174*h,d*.452,w*.763,.486*h,d*.02);
        }else if(program==3){
            train();
        }else if(program==4){
            freight();
        }else if(program==6){
            plant();
        }else{
            double base=std::max(3.37,std::min(h*.35,(program==2?7.4:5.09)+1.622*unit(4)));
            double finish=h-std::min(h*.129,3.8+1.71*unit(5));
            if(ground)entrance(base);
            if(!distinct(base,finish)){
                unsigned select=(style+pick(2))%6;
                if((program==2||program==5)&&select!=4)petals(base,finish);
                else if(program==7&&select<4)spire(base,finish);
                else if((program==1&&select>=2)||select==4)courts(base,finish);
                else terraces(base,finish);
            }
        }
        for(size_t i=first;i<out.parts.size();i++)if((out.parts[i].skin&63)!=letter)out.parts[i].origin=mark;
        out.identity=prior;
    }
#else
    ;
#endif
};
}
inline void developParcel(yard::Kit& out,const Parcel& lot){
    if(!std::isfinite(lot.occupancy+lot.p.x+lot.p.y+lot.p.z))return;
    architecture::Builder(out,lot).construct();
}
}
#include "habitat-landmarks.hpp"
#include "habitat-shopfronts.hpp"
