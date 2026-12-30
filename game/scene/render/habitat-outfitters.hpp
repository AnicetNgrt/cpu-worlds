#pragma once
// Included after Room inside the tenancy namespace. The outer wall is
// the pressure boundary. Stock, seals and handles in the exchange bay
// must survive a vacuum and be operable with a suited hand.
struct Outfitter {
    Room& room;
    Booth& b;
    const unsigned level;
    const Booth::Stock trade;
    const double hand,width,front,depth,head;
    const int trim,shell,wear;
    // The hatch lane continues behind this equipment. Put the cargo
    // stream on the hatch side of a busy dock, but let a residential
    // fitting room collect small returns there instead.
    static double delivery(const Room& r,Booth::Stock use){
        const auto& q=r.b;
        double bulk=use==Booth::carriers?q.fill:use==Booth::winches?q.supply:
                    use==Booth::filters?q.density:use==Booth::coolant?.633:.287;
        return q.unit(7288)<bulk?-r.hand:r.hand;
    }
    // On a quay the flat-fronted exchange hatch is shallower than
    // a staffed bay. Its sliding drawers end at the outer weather seal.
    static bool hatch(const Room& r){return r.d<1.6&&!r.b.detached;}
    explicit Outfitter(Room& r):
        room(r),b(r.b),level(b.level),trade(b.stock()),hand(delivery(r,trade)),
        width(std::min(6.72,r.workW-(hatch(r)?.126:.213))),
        front(hatch(r)?-.108-.059*r.u(2370):-.175-.218*r.u(2370)),
        depth(std::min(r.d+front-(hatch(r)?.318:.42),1.43+.4*r.u(2371))),
        head(std::min(1.988,r.soffit-.601)),
        trim(b.supply>.473?saffron:r.u(2372)<.5?patina:rust),
        shell(b.means>.549?enameled:r.u(2373)<.66?tiles:b.clad),
        wear(r.u(2374)<.523?bronze:iron){}
    // The work axis runs from the stock bed to the hand-over pad.
    // Increased depth lets the service return reach farther back.
    double x(double f)const{return room.work+hand*width*(f-.5);}
    double z(double f)const{return front-depth*f;}
    double draw(unsigned k)const{return b.unit(7321+k);}
    static constexpr double bed=Room::floor-.008;
    struct Stand {double x,y,z,w,d;};
    Stand stand(double l,double r,double apron,double back,double top,int mat,unsigned key){
        Stand p{x(.5*(l+r)),top,z(.5*(apron+back)),width*(r-l),depth*(back-apron)};
        // Stock already bears directly on the carcass at the
        // district tier. The fine overhanging lid is a wear face.
        double y=top-.003;
        b.relief(mat,p.x,.5*(bed+y),z(apron)-.045,p.w-.055,y-bed,p.d-.057,.18,.968);
        b.board(240+key);
        // The rail sockets seat in the overhanging face beyond the
        // bevel. Keep this lid whenever the hanger is standing.
        if(level<3&&key!=4)return p;
        room.box(key==2?enameled:wear,p.x,top-.041,p.z,p.w,.082,p.d);
        b.board(270+key);
        if(level>3&&top>.48){
            double h=top-.236;
            int leaf=key==2?b.primary:draw(624)<b.means?tiles:patina;
            b.relief(leaf,p.x,.51*top,z(apron)-.023,p.w-.133,h,.087,.122,.988);
            b.board(300+key);
            room.box(key==2?enameled:trim,p.x,.63*top,z(apron)-.012,.72*p.w,.048,.042);
        }
        return p;
    }
    void exchange(double start,bool longSide=false){
        if(trade==Booth::coolant||trade==Booth::gas){
            // A cast pump cabinet carries a pressure head. Its round
            // dial and hand lever remain reachable in thick gloves.
            bool cold=trade==Booth::coolant;
            auto p=stand(start,.983,cold?.241:.052,.853,cold?.716:.807,cold?patina:shell,7);
            if(level<3)return;
            double radius=std::min(.219,.319*p.w);
            double u=p.x-hand*.117*p.w,v=p.z+.163*p.d;
            double y=p.y+.223+radius;
            room.turned(cold?bronze:iron,u,p.z,p.y-.021,y,.493*radius,1.,.564,.142);
            b.ovalFace(cold?patina:trim,u,y,v,2.*radius,2.*radius,.28*p.d,.867);
            if(level<4)return;
            b.ovalFace(tiles,u,y,v+.016,1.53*radius,1.53*radius,.033,.985);
            double da=2.69*(draw(601)-.5);
            room.rod(obsidian,{u,y,v+.021},
                     {u+radius*.634*std::sin(da),y+radius*.634*std::cos(da),v+.021},.011);
            double lever=p.x+hand*.288*p.w;
            room.rod(wear,{lever,p.y-.014,v},{lever,y-.067,v},.027);
            b.oval(trim,{lever,y-.061,v},{.081,.117,.081});
            return;
        }
        if(trade==Booth::carriers){
            // Gravity roller bed for transfer from the pallet stack.
            auto p=stand(start,.991,.107,.812,.498+.24*(1.-b.fill),gunmetal,7);
            if(level<4)return;
            double r=std::min(.074,.116*p.w);
            int n=std::clamp(int(p.w/(2.3*r)),2,6);
            for(int j=0;j<n;++j){
                double u=p.x+p.w*((j+.5)/n-.5),h=p.y+.681*r;
                room.rod(j&1?trim:piston,{u,h,p.z-.392*p.d},{u,h,p.z+.391*p.d},r);
                b.board(630+j);
            }
            return;
        }
        // The pad for soft goods projects forward for inspection.
        // Set the measuring bench back to allow the drum to turn.
        double apron=trade==Booth::winches?.318:trade==Booth::filters?.173:.009;
        double top=trade==Booth::winches?.773:trade==Booth::suits?.923:.872+.124*b.comfort;
        auto p=stand(start,.995,apron,longSide?.938:.881,top,shell,7);
        if(level<4)return;
        if(trade==Booth::suits){
            // Fresh thermal rolls accompany a returned pack. Twin
            // straps hold each bundle shut on the work surface.
            double width=std::min(p.w*.846,1.143);
            double radius=std::min({.124,.137*p.d,.235*width});
            for(int j=0;j<2;++j){
                double v=p.z+p.d*(j?.223:-.207);
                double y=p.y+.813*radius;
                room.rod(j?shell:trim,{p.x-.5*width,y,v},{p.x+.5*width,y,v},radius);
                for(double side:{-.284,.284}){
                    double x=p.x+width*side;
                    room.rod(wear,{x-.026,y,v},{x+.026,y,v},radius*1.086);
                }
            }
            return;
        }
        double w=std::min(.648,.799*p.w);
        double h=.266+.154*b.means;
        double d=std::min(.297,.48*p.d);
        double u=p.x+hand*.367*(p.w-w),v=p.z-.147*p.d;
        double lip=v+.5*d;
        // The narrow edge keys into the top without overhanging
        // the passage. The tilted control faces the operator.
        b.fold(trim,{p.y-.014,u,v,.5*w,.5*d,.144},
                    {p.y+h,u,v-.161*d,.433*w,.383*d,.259});
        b.fold(obsidian,{p.y+.196*h,u,lip-.072*d,.398*w,.125*d,.078},
                        {p.y+.837*h,u,lip-.213*d,.365*w,.122*d,.117});
        room.box(tiles,u-hand*.086*w,p.y+.439*h,lip-.042*d,.435*w,.027,.039);
        room.box(iron,p.x,p.y+.017,p.z+.263*p.d,.916*p.w,.041,.201*p.d);
    }

    // Pallets use independent levels and corner latches. Loading depth
    // follows the turning space and empty returns keep a free top face.
    void freight(){
        double split=width>3.9?.737:.642;
        auto p=stand(.008,split-.008,.193,.948,.239,b.primary,0);
        exchange(split+.008,true);
        int n=std::clamp(int(p.w/1.014+.47),1,3);
        double pitch=p.w/n;
        for(int i=0;i<n;++i){
            unsigned key=17*i;
            int layers=1+int(draw(key)<.44+.43*b.fill)+int(draw(key+1)<.25*b.density);
            double H=std::min((head-p.y-.124)/layers,.362+.186*draw(key+2));
            double W=pitch*(.801+.138*draw(key+3));
            double D=std::min(.871,p.d*(.729+.173*draw(key+4)));
            double u=p.x+hand*pitch*(i+.5-.5*n),v=p.z+.36*(p.d-D)*(draw(key+5)-.28);
            for(int j=0;j<layers;++j){
                double y=p.y+j*H,center=v+(j&1?.011:-.008);
                int mat=draw(key+6+j)<.32?trim:j&1?b.clad:shell;
                b.relief(mat,u,y+.463*H,center+.5*D,W,1.008*H,D,.163,.961);
                b.board(371+4*i+j);
                if(level<3)continue;
                room.box(wear,u,y+H-.036,center,W+.013,.072,D+.023);
                b.board(391+4*i+j);
                if(level>=4){
                    room.box(b.dark,u,y+.527*H,center+.493*D,.371*W,.096,.041);
                    room.box(tiles,u,y+.551*H,center+.548*D-.014,.282*W,.039,.079);
                }
            }
            if(level>=4){
                double top=p.y+H*layers;
                for(int s:{-1,1})
                    room.box(i&1?b.primary:trim,u+s*.337*W,.5*(top+p.y),v,
                             .051,top-p.y+.026,D+.041);
            }
        }
    }

    // The transverse cable drum turns on a shaft carried at each end.
    // The exposed line sits between metal flanges.
    void winch(){
        const double split=width>3.45?.714:.632;
        auto p=stand(.018,split-.018,.064,.973,.446,iron,1);
        exchange(split+.006);
        auto r=std::min({.443*p.d,.618,.455*p.w});
        auto y=p.y+r+.044;
        double span=.931*p.w;
        auto shaft=[&](int mat,double u,double len,double radius){
            room.rod(mat,{u-.5*len,y,p.z},{u+.5*len,y,p.z},radius);
        };
        for(int s:{-1,1}){
            double u=p.x+.455*s*span;
            b.neck(trim,{u,p.y-.016,p.z},{u,y+.051,p.z},.048,.394*p.d,1.,.34,.097);
        }
        shaft(iron,p.x,span,.136*r);
        int n=std::clamp(int(span/1.203+.51),1,3);
        double pitch=.802*span/n;
        for(int j=0;j<n;++j){
            double u=p.x+pitch*(j+.5-.5*n);
            double R=r*(.607+.252*draw(141+j));
            shaft(j==0?b.primary:j==1?patina:rust,u,pitch*.923,R);
            b.board(485+j);
            for(int s:{-1,1})shaft(j&1?shell:trim,u+s*.438*pitch,.077*pitch,r);
            if(level<4)continue;
            for(int k=-1;k<=1;++k)
                shaft(wear,u+.242*k*pitch,.021,R+.009);
        }
        if(level>=4){
            double u=p.x+.494*span;
            shaft(piston,u,.12,.246*r);
            room.rod(bronze,{u,y,p.z},{u,y-.34*r,p.z+.19*r},.038);
            room.rod(b.dark,{u-.073,y-.34*r,p.z+.19*r},{u+.036,y-.34*r,p.z+.19*r},.033);
        }
    }

    // A tool lending window returns drill heads through a balancing
    // jib. A narrower bay carries the same travel on a shorter pivot.
    void toolBench(){
        double split=width>3.8?.717:.961;
        auto p=stand(.009,split-.003,.077,.937,.698+.101*draw(51),shell,2);
        if(split<.9)exchange(split+.017,true);
        double v=p.z-.084*p.d;
        double u=p.x-hand*.318*p.w;
        double high=head-.072;
        double target=p.x+hand*.181*p.w;
        double k=std::min(.121,.122*p.w);
        double r=std::min({.316*p.d,.178*p.w,.326});
        room.turned(enameled,u,v,p.y-.023,high,k,1.,.693,.092);
        if(level>=3)room.turned(trim,u,v,p.y-.019,p.y+.147,1.36*k,.978,.818,.116);
        Pt arm{u,high-.166,v},pin{p.x+.013*hand*p.w,high-.041,v-.028*p.d};
        Pt end{target,high-.122,v+.163*p.d};
        room.rod(trim,arm,pin,.069);
        room.rod(trim,pin,end,.061);
        b.oval(piston,pin,{.172,.198,.177});
        double point=p.y+.333;
        room.rod(wear,end,{end.x,point,end.z},.062);
        room.turned(tiles,end.x,end.z,point-.069,point+.266,.136,.722,1.,.114);
        if(level<3)return;
        double z0=v+.193*p.d;
        room.box(iron,target,p.y+.043,z0,2.1*r,.103,1.68*r);
        room.turned(bronze,target,z0,p.y+.078,p.y+.193,.763*r);
        room.rod(piston,{end.x,point-.051,end.z},{end.x,point-.132,end.z},.032);
        if(level>=4){
            // Tools returned to the rack have a stepped socket and
            // different shank lengths. The jig stays free to swivel.
            if(p.w>1.91&&p.d>.73){
                double a=p.x-hand*.221*p.w,b0=p.z+.296*p.d;
                room.box(wear,a,p.y+.038,b0,.323*p.w,.093,.162);
                int n=std::clamp(int(1.71*p.w),3,5);
                for(int j=0;j<n;++j){
                    double x0=a+hand*.292*p.w*((j+.5)/n-.5);
                    double rise=.168+.143*draw(354+j);
                    room.turned(j&1?trim:enameled,x0,b0,p.y+.056,p.y+rise,.053,.795,1.,.102);
                }
            }
            room.rod(iron,{u,high-.319,v},{pin.x,high-.092,pin.z},.031);
            room.rod(piston,{pin.x,high-.09,pin.z},{end.x,high-.206,end.z},.027);
            for(Pt c:{arm,end})
                room.rod(piston,c-Pt{0,0,.063},c+Pt{0,0,.086},.082);
            for(int s:{-1,1})
                room.box(trim,target+s*.869*r,p.y+.102,z0,.233*r,.127,1.243*r);
        }
    }

    // Retaining hoop, cylinder and regulator share a rigid socket.
    // Each gas bottle connects through a valve to a single rail.
    void manifold(){
        double split=width>3.42?.701:.613;
        auto p=stand(.009,split-.019,.286,.968,.214,iron,3);
        exchange(split+.007);
        int n=std::clamp(int(p.w/.627+.311),1,4);
        double pitch=p.w/n;
        double R=std::min({pitch*.409,p.d*.348,.344});
        double y=p.y;
        double top=std::min(head-.219,room.soffit-1.071);
        double rail=p.z-.354*p.d;
        if(level>=3)for(int s:{-1,1}){
            double u=p.x+s*(.5*p.w-.064);
            room.rod(iron,{u,y-.021,rail},{u,top+.128,rail},.048);
        }
        if(level>=3)room.rod(wear,{p.x-.5*p.w,top+.096,rail},{p.x+.5*p.w,top+.096,rail},.056);
        for(int j=0;j<n;++j){
            double u=p.x+(j+.5-.5*n)*pitch,v=p.z+.083*p.d;
            double h=top-y;
            double radius=R*(.852+.128*draw(236+j));
            int mat=j==1||draw(257+j)<.241?trim:shell;
            room.turned(mat,u,v,y-.012,y+.943*h,radius,.931,.613,.276);
            b.board(590+j);
            if(level<3)continue;
            room.turned(iron,u,v,y+.901*h,y+h,radius*.691,.986,.662,.069);
            room.rod(bronze,{u,top-.047,v},{u,top+.096,rail},.035);
            if(level>=4){
                double band=y+.693*h;
                room.turned(patina,u,v,band,band+.082,radius,.976,.941,.059);
                double cap=y+.931*h;
                room.rod(bronze,{u,cap,v},{u,cap,v+radius+.006},.041);
                room.rod(piston,{u-.071,cap,v+radius},{u+.071,cap,v+radius},.026);
            }
        }
    }

    // Raked particulate cartridges slide out of a gasketed base. A
    // mesh panel sits behind the ribs. Shorter cassettes can leave
    // the frame independently, without crossing the delivery pad.
    void cartridges(){
        double split=width>3.82?.756:.629;
        auto p=stand(.009,split-.019,.191,.924,.487,gunmetal,6);
        exchange(split+.011,true);
        int n=std::clamp(int(p.w/.786+.33),1,4);
        double pitch=p.w/n;
        double w=pitch*.438,d=std::min(.337,p.d*.286);
        double cap=std::min(head-.143,room.soffit-.984);
        for(int j=0;j<n;++j){
            double u=p.x+(j+.5-.5*n)*pitch;
            double y=p.y,h=(cap-y)*(.751+.247*draw(258+j));
            double back=p.z-.136*p.d,lip=p.z+.162*p.d;
            int frame=draw(j+211)<.624?trim:patina;
            b.fold(frame,{y-.014,u,lip,w,d,.19},{y+h,u,back,.927*w,.837*d,.23});
            b.board(540+j);
            b.fold(shell,{y+.064,u,lip+.951*d,.802*w,.139*d,.09},
                         {y+h-.06,u,back+.904*d,.733*w,.13*d,.11});
            b.board(552+j);
            if(level<3)continue;
            room.box(wear,u,y+h-.014,back,1.996*w,.092,1.786*d);
            b.board(567+j);
            if(level<4)continue;
            for(int k=-1;k<=1;++k){
                double x0=u+k*.382*w;
                b.fold(iron,{y+.05,x0,lip+1.084*d,.027,.054,.03},
                            {y+h-.04,x0,back+1.04*d,.027,.053,.03});
            }
            room.box(piston,u,y+h+.063,back+.219*d,1.11*w,.082,.122);
        }
    }

    // Folded thermal packs are retained by a hanging rail under the
    // pressure shell. The flared shoulder and waist buckles are sized
    // for a human torso. The side counter leaves the outer door free.
    void outfitting(){
        double split=width>3.23?.721:.604;
        auto p=stand(.008,split-.015,.257,.967,.352,b.dark,4);
        exchange(split+.008,true);
        double rail=std::min(head-.143,room.soffit-.967);
        double v=p.z-.056*p.d;
        for(int s:{-1,1}){
            double u=p.x+s*(.5*p.w-.062);
            room.rod(wear,{u,p.y-.018,v},{u,rail+.019,v},.046);
        }
        room.rod(iron,{p.x-.5*p.w,rail,v},{p.x+.5*p.w,rail,v},.061);
        int n=std::clamp(int((p.w-.241)/.699+.49),1,4);
        double pitch=(p.w-.223)/n;
        for(int j=0;j<n;++j){
            double u=p.x+pitch*(j+.5-.5*n);
            double r=std::min(.334,.411*pitch)*(.832+.168*draw(311+j));
            double d=std::min(.213,.339*p.d);
            double y=rail-.153-.106*draw(314+j);
            double low=y-.688-.187*draw(341+j);
            int mat=draw(352+j)<.473?trim:shell;
            room.rod(bronze,{u,y-.012,v},{u,rail,v},.065);
            b.neck(mat,{u,low,v},{u,y+.018,v},r,d,.673,.929,.413);
            b.board(670+j);
            if(level>=4){
                double belt=low+.229;
                b.neck(iron,{u,belt,v},{u,belt+.111,v},r,d,.917,.951,.083);
                b.ovalFace(patina,u,y-.157,v+1.011*d,1.231*r,.198,.151,.856);
                for(int s:{-1,1})
                    room.rod(mat==trim?tiles:trim,{u+.421*s*r,low+.298,v+.918*d},
                             {u+.561*s*r,y-.062,v+.743*d},.038);
                room.box(bronze,u,belt+.049,v+1.016*d,.134,.093,.067);
            }
        }
    }
    void chiller(){
        // A horizontal insulated accumulator in twin saddles. A dry
        // bay puts its service valve on the door side of the vessel.
        const double split=width>3.92?.746:.664;
        auto p=stand(.024,split-.009,.121,.94,.399,iron,5);
        exchange(split+.019);
        double radius=std::min({.388*p.d,.267*p.w,.551});
        double length=std::min(.873*p.w,2.813);
        double u=p.x,v=p.z;
        double y=p.y+radius+.139;
        for(int s:{-1,1}){
            double a=u+s*.271*length;
            room.box(trim,a,p.y+.427*radius,v,.114,1.052*radius,1.62*radius);
        }
        Axes a{b.a.base,b.a.y,b.a.x,b.a.z};
        b.kit.profile(a,shell,{y,u-.5*length,v},{y,u+.5*length,v},
                      radius,radius,.584,.584,.657);
        b.tag();
        if(level<3)return;
        for(int s:{-1,1}){
            double x0=u+s*.255*length;
            room.rod(wear,{x0-.047,y,v},{x0+.047,y,v},radius*.988);
        }
        double x0=u+.488*hand*length;
        double y1=y+.76*radius;
        room.rod(iron,{x0,y,v},{x0,y1,v},.071);
        room.rod(bronze,{x0,y1,v},{x0,y1,v+.723*radius},.041);
        room.rod(trim,{x0,y1,v+.676*radius},{x0,y1,v+.788*radius},.129);
        if(level>=4){
            for(int j=-1;j<=1;++j){
                double x1=u+j*.137*length;
                room.rod(patina,{x1-.011,y,v},{x1+.011,y,v},1.032*radius);
            }
            room.rod(piston,{x0,y1,v+.751*radius},{x0,y1,v+.934*radius},.046);
        }
    }
    void fit(){
        if(width<.927||depth<.571){
            room.shelf();
            return;
        }
        switch(trade){
        case Booth::carriers:freight();break;
        case Booth::winches:winch();break;
        case Booth::tools:toolBench();break;
        case Booth::suits:outfitting();break;
        case Booth::filters:cartridges();break;
        case Booth::gas:manifold();break;
        case Booth::coolant:chiller();break;
        }
    }
};
inline void Room::transfer(){Outfitter(*this).fit();}
