#pragma once
namespace peri::metropolis::tenancy {

// A slot is local to the public mouth of a single room. Its solid back
// is at -d. xDoor and desk are disjoint, so even the narrowest food stall
// has a path from the street to the rear service door.
struct Room {
    Booth& b;
    double w,d,h,soffit;
    double hand,left,right,centre,span,door,doorW,work,workW;
    double rear,table,counter,breadth;
    int plaster,joinery;
    bool lock,industry,deep,balcony,round;
    static constexpr double floor=.054;
    unsigned level;
    double u(unsigned i)const{return b.unit(i+910);}
    Room(Booth& shop,double width,double depth,double height,bool platform=false):
        b(shop),w(width),d(depth),h(height),level(b.level){
        lock=b.sealed||b.use==domestic;
        industry=b.use==repair||b.use==dispatch;
        deep=d>=2.62;
        hand=(platform||(b.draw(12)&1))?1.:-1.;
        plaster=lock?b.clad:b.use==medicine?tiles:u(144)>.48?limestone:enameled;
        joinery=industry||b.sealed?b.primary:heartwood;
        soffit=std::min(h-.353,2.38+.431*u(15)+(industry?.31:.09));
        left =std::min(.14*w,.311+.638*u(4));
        right=platform?.524:std::min(.14*w,.353+.711*u(5));
        span=w-left-right;
        balcony=!b.sealed&&d>1.91&&span>3.74&&h-soffit>.671&&
            (b.use==cafe||b.use==medicine||b.use==domestic||u(56)<.271);
        round=b.use==survey||b.use==medicine||b.use==domestic;
        centre=.5*(left-right);
        double lane=platform?1.844:std::min(.483*span,1.26+.54*u(9)+.52*(b.use==station));
        doorW=lane-.154;
        door=centre+.5*hand*(span-lane);
        work=centre-.5*hand*lane;
        workW=span-lane-.126;
        rear=-d+.146;
        table=(b.use==marketHall?.644:b.use==repair?.774:b.use==station?.942:.873)+floor;
        breadth=std::min(.766,.334*d);
        counter=deep?-(.836+.243*u(48)):-.183*d;
        if(seats()){
            // Reserve a working aisle at least .927 m wide between
            // the stock shelf and the back of a staffed coffee counter.
            counter=std::max(counter,1.792-d);
            breadth=std::min(breadth,d+counter-1.43);
        }
    }
    void box(int mat,double x,double y,double z,double X,double Y,double Z){
        b.box(mat,{x,y,z},{X,Y,Z});
    }
    void turned(int mat,double x,double z,double lo,double hi,double r,double low=1.,double high=.88,double belly=.19){
        b.neck(mat,{x,lo,z},{x,hi,z},r,r,low,high,belly);
    }
    void rod(int mat,Pt p,Pt q,double radius){
        if((p-q).dp(p-q)<.000001)return;
        b.kit.shaft(b.a,mat,p,q,radius);b.tag();
    }
    // Both the mesh and the live occupant use these seat axes. Keep
    // typical elbows apart and keep the doorway outside the stool row.
    static constexpr double barTop=.661;
    int seats()const {
        return !b.sealed&&deep&&b.use==cafe&&workW>=1.6?
            std::clamp(int(workW/1.49),1,3):0;
    }
    struct Help {
        double axis=0.,span=0.;
    };
    Help assistance()const{
        if(b.use!=station||!hood.span||d<3.444)return {};
        double bench=std::min(workW*.936,4.76);
        double clear=.5*(workW-bench);
        if(clear<2.367)return {};
        return {work-hand*(.5*bench+.5*clear),std::min(clear-.641,3.713)};
    }
    void information(Help help){
        // A staffed room has a continuous accessible counter,
        // outside the door swing and the seated waiting group. The
        // working aisle continues behind the curved service wall.
        const double x=help.axis,w=help.span,z=counter-.469*breadth;
        int ceramic=b.primary==brick?tiles:enameled;
        b.fold(gunmetal,{floor-.009,x,z,w*.397,breadth*.319,.187},
                        {floor+.213,x,z,w*.453,breadth*.407,.221});
        b.fold(ceramic,{floor+.173,x,z,w*.431,breadth*.347,.247},
                       {table-.013,x,z,w*.487,breadth*.411,.317});
        b.fold(bronze,{table-.079,x,z,w*.484,breadth*.443,.259},
                      {table+.024,x,z,w*.498,breadth*.513,.236});
        double letterHeight=std::min(.383,w*.156),y=soffit-.391;
        b.relief(gunmetal,x,y,rear+.147,w,.546,.189,.127,.993);
        b.imprint(assist,x,y,rear+.163,w-.117,letterHeight);
        b.box(gunmetal,{x,soffit-.003,z-.158},{.651*w+.083,.073,.254});
        b.box(warm,{x,soffit-.041,z-.158},{.651*w,.049,.186});
        b.kit.parts.back().origin=5925363.f;
        if(level<3)return;
        // The clerk's sloped screen rests in the raised part of
        // the countertop, leaving a broad clear serving edge.
        double leaf=x+.267*hand*w,f=z+.086;
        b.fold(gunmetal,{table,leaf,f,.312,.138,.143},
                        {table+.416,leaf,f+.094,.238,.063,.193});
        b.relief(patina,leaf,table+.218,f+.201,.483,.287,.087,.116,.957);
        b.imprint(hand>0?platformA:platformB,leaf,table+.237,f+.217,.406,.163);
        if(level<4)return;
        b.relief(bronze,x,.583,counter-.009,w*.773,.153,.143,.192,.968);
        b.box(heartwood,{x,.533,counter+.027},{w*.629,.049,.076});
        b.board(681);
        b.box(gunmetal,{x-.147*hand*w,table+.053,z+.18},{.489,.067,.267});
        b.box(bronze,{x-.147*hand*w,table+.086,z+.167},{.448,.014,.249});
    }
    bool staffed()const{
        if(assistance().span)return true;
        if(!deep||b.detached||b.sealed||b.use>=survey)return false;
        double near=counter-breadth,far=rear+.357;
        if(seats())return near-far>.92;
        return near-far>1.003&&workW>1.26&&b.unit(801)<.447+.633*b.density;
    }
    // Bit 8 transposes an extruded wall's optical chart. A shop pane
    // uses only the low occupancy bit for its live crew reservation.
    void pane(bool occupied){
        auto& tag=b.kit.parts.back().origin;
        tag=float((unsigned(tag)&~1u)|unsigned(occupied));
    }
    Pt stool(int j)const{
        double x=work+std::min(workW,4.)*((j+.5)/seats()-.5);
        return {x,floor,counter+.505+.067*u(92+j)};
    }
    // Both ends of a standalone kiosk are public elevations. Fit the
    // radiator and service panel in the masonry of the return itself
    // while leaving the street and bridge rail clearance unchanged.
    void outside(int side,double lip){
        if(!b.detached||level<2)return;
        double depth=d+lip-.223;
        if(depth<.493)return;
        Booth end=b;
        end.a=b.a.shift({side*(.5*w-.006),0.,.5*(lip-d+.019)}).yaw(side*.5*pi);
        double w0=std::min(depth*.864,1.477);
        double sill=.439+u(515+side)*.387;
        double h0=std::min(soffit-.364-sill,1.147+.449*u(517+side));
        double centre0=sill+.5*h0;
        end.relief(b.primary,0,centre0,-.045,w0,h0,.127,.211,.97);
        if(level<3)return;
        bool motor=industry||b.sealed||side==hand;
        end.relief(motor?vent:waterglass,0,centre0,-.028,.821*w0,h0-.184,.046,
                   motor?.109:.347,.957);
        end.box(bronze,{0,sill-.022,-.048},{.941*w0,.074,.089});
        if(level<4)return;
        if(motor){
            for(double s:{-.361,.361})
                end.box(iron,{s*w0,centre0,-.031},{.043,h0-.123,.049});
            end.box(b.lit,{0,sill+.197,-.017},{.21*w0,.035,.023});
        }else if(depth>.677){
            end.sign(0,centre0,-.011,.738*w0,
                     std::min(.228,.738*w0*21./labelAdvance(text[b.name()])),b.name());
        }
    }
    // The two public faces share a real window. The side elevation
    // and the shop wall use these same returns in room coordinates.
    int hatch=0;
    struct Hatch {
        double rear=0,front=0,sill=0,head=0,wall=0;
        bool open()const{return front-rear>1.17&&head-sill>.87;}
    };
    Hatch crossing()const{
        if(!hatch||b.sealed||d<2.22)return {};
        double f=-std::min(.41*d,.108+.61*u(41+hatch));
        return {rear+.345,f-.186,std::clamp(table,.791,.973),
                std::min(2.216,soffit-.259),hatch<0?left:right};
    }
    void flank(int mat,double x,double f,double top,double side,Hatch p){
        // The inner liner turns into the window recess. Its two cheeks
        // land on the curb. The pressed upper wall bears on both.
        double z=-d+.063,back=p.rear,front=p.front;
        b.relief(mat,x,.5*(top+p.head),f,side-.01,top-p.head,f-z,.143,.967);
        b.relief(mat,x,.5*(p.sill+.012),f-.024,side-.016,p.sill-.018,f-z-.039,.108,.953);
        b.relief(mat,x,.5*(top+.031),back,side-.037,top-.069,back-z+.017,.069,.947);
        b.relief(mat,x,.5*(top+.053),f+.017,side-.026,top-.101,f+.017-front,.107,.984);
    }
    struct Hood {
        double axis=0.,span=0.,projection=0.;
    } hood;
    void floorSlab(){
        box(b.moon?paving:footway,0,.5*floor,-.5*d,w-.012,floor,d-.012);
    }
    // A cross section of each earthen return has a different spring
    // height. The broad haunch splays inward from a full-depth side wall.
    // The soffit, work light and transom share the same upper datum.
    double lintelFront()const{return balcony?-.551:-.127-.117*u(28);}
    void envelope(){
        floorSlab();
        // Keep the full floor as the load-bearing datum. The
        // plaster and door rebates stop inside its depth.
        box(industry?iron:plaster,0,.5*(h+.009),-d+.073,w-.02,h-.033,.146);
        double front=lintelFront();
        double rise=h-soffit;
        b.relief(round?plaster:b.primary,0,h-.5*rise,front,w-.022,rise,d+front-.076,
                 industry?.044:.217,.992);
        for(int s:{-1,1}){
            double side=s<0?left:right;
            double x=s*.5*(w-side);
            double f=-std::min(.41*d,.108+.61*u(41+s));
            // Where a return meets the soffit, leave a small shadow
            // joint instead of two claddings at the same depth.
            if(std::abs(f-front)<.012)f=front-.019;
            double top=h-.019;
            double reveal=b.detached?.073:0.;
            auto opening=crossing();
            if(s==hatch&&opening.open())
                flank(s==hand?b.clad:b.primary,x,f,top,side,opening);
            else b.relief(s==hand?b.clad:b.primary,x-.5*s*reveal,.5*top,f,
                          side-.01-reveal,top,d+f-.063,
                          industry?.028:.165,.969);
            outside(s,f);
            if(level<2)continue;
            double x0=s*(.5*w-side);
            double z0=.5*(-d+f);
            double lift=soffit-(industry?.346:.594+.31*u(761+s));
            double halfD=.5*(d+f)-.077;
            double r=std::min(.925*side,.19*span);
            Axes section{b.a.base,b.a.x,b.a.z,b.a.y};
            b.kit.loft(section,s==hand?b.clad:b.primary,
                       {lift,x0,z0,.049,halfD,.17},
                       {soffit+.137,x0,z0,r,halfD+.041,.055});
            b.tag();
            if(level>=3&&(!industry||s!=hand)){
                // Fluted ceramic roll. Curvature joins the jamb to the
                // opening and the heavier lower section meets the floor.
                double rz=std::min(.166,.54*(-f));
                double lower=round?.53:1.,upper=round?1.:.63;
                double arm=std::min(.293*d,.383);
                if(round)rz=std::min(.937*arm,-f-.011);
                b.neck(s==-hand?b.clad:joinery,{x,floor-.006,f},{x,soffit+.11,f-.031},
                       .437*side,rz,lower,upper,round?.216:.401);
            }
            if(level==4&&s==hand){
                if(industry){
                    // Hose and guard on the service side. The coupling
                    // is recessed behind the weather face.
                    double radius=std::min(.071,.23*side);
                    rod(bronze,{x,.13,f},{x,soffit+.047,f},radius);
                    for(double y:{.253,.457,soffit-.22})
                        turned(iron,x,f,y,y+.056,radius*1.21,.917,.917,.04);
                }else if(deep&&!(s==hatch&&opening.open())){
                    double z=std::min(-std::min(.35*d,.71),f-.129);
                    double x1=x0-s*.017;
                    box(round||lock?b.primary:heartwood,x1,1.282,z,.181,1.976,.197);
                    box(bronze,x1-s*.105,1.282,z,.087,1.863,.133);
                }
            }
        }
        // The small glass panel is one layer back, in the stock room.
        // The entire floor in front of it is empty ray-traceable space.
        double high=std::min(soffit-.206,2.11+.17*u(234));
        double base=lock?.67:.51;
        if(round)b.ovalFace(porch,work,.5*(base+high),rear+.061,workW,high-base,.086,.99);
        else b.relief(porch,work,.5*(base+high),rear+.061,workW,high-base,.079,
                      industry?.031:.117,.971);
        // The staffed room beyond a pressure hatch handles the
        // same parts as the outside bench. Reuse its sterile or
        // industrial interior, preserving tenant and hour of service.
        if(b.sealed&&(b.use==cafe||b.use==marketHall)){
            auto kit=b.stock();
            unsigned use=kit==Booth::filters||kit==Booth::suits||kit==Booth::gas?medicine:
                         kit==Booth::carriers?dispatch:repair;
            auto& address=b.kit.parts.back().origin;
            address=float((unsigned(address)&~(7u<<9))|(use<<9));
        }
        pane(staffed());
        // The hatch is a separate steel leaf, including on the
        // coarsest frontage. Its fired skin identifies the pressure
        // boundary and leaves the metal port and lever exposed.
        const bool coated=b.sealed;
        box(coated?enameled:b.dark,door,1.146,rear+.047,doorW,2.208,.126);
        if(level<2)return;
        double layer=rear+.165;
        b.relief(coated?enameled:(lock?b.primary:joinery),door,1.119,layer,doorW-.11,2.138,.102,
                 lock?.321:.117,.978);
        if(lock){
            b.ovalFace(iron,door,1.57,layer+.029,doorW*.59,.721,.094,.971);
            b.ovalFace(porch,door,1.57,layer+.053,doorW*.51,.638,.091,.979);
            pane(true);
        }
        if(level<3)return;
        if(round){
            box(bronze,work,base,rear+.087,.62*workW,.071,.091);
        }else if(industry){
            // A retracted roller door and its helical drum. One shell
            // encloses the motor along the deeper side of the recess.
            // The hoist rolls down between the bench and the
            // lintel. Keep a recess in front for the sealed workhead.
            double z=b.sealed&&deep?-.954:-std::min(.507*d,.487);
            rod(iron,{work-.48*workW,soffit-.057,z},{work+.48*workW,soffit-.057,z},.132);
            if(level==4){
                int coils=1+int(4*u(544));
                // Each interlocked shutter blade overlaps the one
                // above it and unfurls away from the roller.
                for(int i=0;i<coils;i++)
                    box(i?b.primary:bronze,work,soffit-.155-.063*i,
                        z+.124+.006*i,.931*workW-.007*i,.071,.063);
            }
        }
        if(!lock)b.relief(waterglass,door,1.597,layer+.026,doorW*.525,.72,.061,.17,.97);
        box(bronze,door,.066,rear+.199,doorW+.02,.034,.29);
        double grip=door-hand*.303*doorW;
        box(iron,grip,1.026,layer+.047,.054,.442,.121);
        if(level>=4){
            box(b.clad,door,.253,layer+.014,doorW-.191,.168,.026);
            box(iron,door,2.19,layer+.057,doorW,.106,.133);
            box(b.lit,door,2.181,layer+.129,doorW*.326,.037,.021);
            for(double s:{-.177,.177})
                turned(bronze,grip,layer+.103,1.026+s-.019,1.026+s+.019,.039);
        }
    }
    // The personnel hatch and the work bench have different task
    // planes. The opal face looks into the room from the lintel,
    // away from the street. The cast backplate carries it up into
    // the slab and overlaps the diffuser by four millimetres.
    void pressureLights(){
        const bool clean=b.use==survey||b.use==medicine||b.use==repair;
        auto inner=[&](int mat,double x,double z,double width,double target,double h){
            double y=soffit-.121;
            double aim=std::clamp(std::atan2(y-h,z-target),.426,1.173);
            Booth head=b;
            head.a=b.a.shift({x,y,z}).pitch(-aim);
            head.box(b.primary,{0,0,0},{width+.083,.471,.262});
            head.box(mat,{0,0,-.151},{width,.367,.048});
            b.kit.parts.back().origin=6356996.f;
        };
        // A splayed haunch occupies part of each outer bay. Stop
        // the casing inside its maximum projection at either end.
        auto shoulder=[&](double side){return std::min(.925*(side>0?right:left),.19*span);};
        double wing=shoulder(-hand);
        double length=std::min({.684*workW,workW-wing-.033,2.411});
        double x=work+hand*std::max(.039*workW,wing+.014+.5*(length-workW));
        int task=clean?cool:warm;
        if(deep){
            // Aim at the task plane, in front of the roller barrel.
            // A vertical strip behind the stock lights only its top.
            double target=industry?counter-.24*breadth:-.435*d;
            inner(task,x,-.289-.092*u(28),length,target,industry?table+.31:1.263);
        }else{
            // The roller barrel occupies the leading edge. Place
            // this workhead behind it, clear of the shutter coil.
            double height=std::min(.403,.196*d);
            double minDepth=industry?.71+.5*height:.353+.5*height;
            double z=std::max(rear+.197+.5*height,
                              std::min(-minDepth,counter-.167*breadth));
            box(bronze,x,soffit-.018,z,length+.092,.071,height+.091);
            box(task,x,soffit-.075,z,length,.051,height);
            b.kit.parts.back().origin=task==warm?5925363.f:5925362.f;
        }
        if(level<3)return;
        // At the soffit the folded return loses up to .217 of
        // its half-span in the bevel, plus the narrow outer taper.
        double side=hand>0?right:left;
        double pier=std::max(shoulder(hand),.114*w+.025-side);
        double width=std::clamp(doorW-pier-.071,.233,.811*doorW);
        double shift=std::max(0.,pier+.062+.5*width-.5*(doorW+.154));
        inner(clean?warm:cool,door-hand*shift,-.467-.103*u(28),width,rear+.184,1.11);
    }
    void lights(){
        if(level>=2&&b.sealed&&d>1.46&&doorW>.48&&workW>.86&&soffit>2.42){
            pressureLights();
            return;
        }
        // A physically emitting surface is present by the time the
        // counter is resolved. The light tracer integrates its aperture.
        double z=std::max(rear+.265,counter-.46*breadth);
        double x=work+hand*.14*workW;
        double wLight=std::clamp(.479*workW,.583,2.12);
        double depth=std::min(.218,.16*d);
        box(b.lit,x,soffit-.054,z,wLight,.048,depth);
        // Carry the recessed diffuser on its backing plate at every
        // level with room-scale fixtures. The optical face stays fixed.
        box(bronze,x,soffit-.009,z,wLight+.073,.048,depth+.088);
        if(level<3)return;
        bool shade=deep&&!industry&&!b.sealed&&(b.use==cafe||b.use==marketHall||u(79)<.31);
        if(shade){
            int n=std::clamp(int(workW/1.53),1,3);
            double w0=std::min(workW-1.,4.);
            for(int j=0;j<n;++j){
                double k=(j+.5)/n-.5;
                double x0=work+w0*k;
                double bottom=2.023+.117*u(113+j);
                double r=.14+.092*u(117+j);
                double z0=std::min(counter+.361,lintelFront()-.119);
                rod(iron,{x0,bottom+.153,z0},{x0,soffit+.041,z0},.013);
                turned(j==1?b.clad:b.primary,x0,z0,bottom,bottom+.241,r,.972,.294,.209);
                b.oval(warm,{x0,bottom-.015,z0},{1.46*r,.092,1.46*r});
                if(level>=4)turned(bronze,x0,z0,bottom+.137,bottom+.16,r*.8);
            }
        }else{
            // A vertical, opal service light picks out the threshold.
            double width=std::min(.083,doorW*.096);
            box(b.lit,door-hand*.273*doorW,1.656,rear+.187,width,.454,.032);
        }
    }
    void lettering(){
        unsigned word=b.name();
        double height=std::min(.437+.166*u(32),(h-soffit)*.626);
        double plantSpace=balcony?std::min(2.26,.387*span):0.;
        double available=span-plantSpace;
        double aspect=labelAdvance(text[word])/21.;
        double width=std::min(.883*available,aspect*height);
        height=std::min(height,width*1.27/aspect);
        double x=centre+hand*(.5*plantSpace+.37*(available-width)*(u(7)-.5));
        double y=soffit+.489*(h-soffit);
        // Matte backing and luminous strokes are on distinct planes.
        // Vary the mounting in response to the width of the reveal.
        double face=-.097;
        if(hood.span){
            x=hood.axis;
            y=h-.086;
            face=hood.projection+.203;
            width=std::min(.728*hood.span,.359*aspect);
            height=width/aspect;
            b.relief(gunmetal,x,y,face,width+.178,.431,.271,.194,.973);
        }else if(round){
            b.ovalFace(b.primary,x,y,face-.023,width+.407,height+.131,.478,.974);
            b.relief(bronze,x,y,face,width+.099,height+.063,.118,.123,.983);
        }else{
            b.relief(b.use==cafe?joinery:b.dark,x,y,face,width+.233,height+.134,.494,.155,.981);
        }
        b.sign(x,y,face+.021,width,height,word);
        if(level>2&&balcony){
            // A ceramic trough is built into the transom. Leave an
            // opening above the sill and space for the draping leaves
            // along the wet edge. Keep this out of pressurised ports.
            double px=centre-.5*hand*available;
            double soil=soffit+.199;
            // Reserve the outer 15 percent of the bed for descending
            // stems. Neither the drip edge nor the soil buries them.
            b.relief(b.clad,px,soil-.091,-.117,plantSpace,.207,.587,.17,.981);
            box(bronze,px,soil-.133,-.127,plantSpace*.912,.034,.039);
            box(brick,px,soil,-.344,plantSpace*.883,.063,.47);
            yard::arboretum::plant(b.kit,b.a.shift({px,soil+.021,-.298}),
                {plantSpace*.841,std::min(.679,h-soil-.036),.547},b.draw(2918),
                int(level)-2,.577+.31*b.comfort,.79,std::min(.59,soil-2.017));
        }
        if(level>=4&&!hood.span&&u(32)<.58){
            box(bronze,x,y+.5*height+.016,face+.021,width+.117,.028,.052);
            box(bronze,x,y-.5*height-.016,face+.021,width+.117,.028,.052);
        }
    }
    // Reusable lathed ceramics. An actual foot meets the shelf, neck
    // shrinks to a rim, and individually varied stock belongs to a trade.
    void jug(double x,double y,double z,double h0,double r,int body,int cap){
        turned(body,x,z,y-.004,y+.786*h0,r,.818,.53,.417);
        turned(cap,x,z,y+.728*h0,y+h0,.51*r,.681,.91,.151);
    }
    void wallStock(){
        if(level<3||d<1.46||workW<1.196)return;
        double span0=std::min(4.34,workW*.88);
        int n=industry?1:2;
        for(int j=0;j<n;j++){
            double h0=1.36+j*.478;
            box(joinery,work,h0-.034,rear+.16,span0,.068,.302);
            int count=std::clamp(int(span0/.55),2,7);
            for(int k=0;k<count;k++){
                unsigned t=270+13*k+173*j;
                if(u(t)<.226)continue;
                double x=work+span0*((k+.5)/count-.5);
                double thick=std::min(.34*span0/count,.123);
                double height=.139+.194*u(t+3);
                int color=u(t+6)<.27?b.primary:u(t+6)<.58?tiles:u(t+6)<.81?bronze:rust;
                if(b.use==cafe||b.use==medicine){
                    turned(color,x,rear+.173,h0-.003,h0+height,thick,.891,.813,.035);
                    if(level==4)turned(iron,x,rear+.173,h0+height-.039,h0+height+.016,thick+.003);
                }else{
                    double w0=span0/count*(.411+.428*u(t+2));
                    box(color,x,h0+.5*height,rear+.185,w0,height,.197);
                    if(level==4)box(b.clad,x,h0+.409*height,rear+.289,.42*w0,.052,.025);
                }
            }
        }
    }
    void shelf(){
        double width=std::min(workW,industry?5.33:4.84);
        double z=counter-.5*breadth;
        // A low toe recess leaves space for boots and bent knees. The
        // overhanging drawer face still supports the broad counter.
        bool bar=seats()>0;
        double recess=bar?.198:.055;
        // A shorter drawer over a bar stool leaves the knee free.
        // Standing work benches retain their deep tops and aprons.
        double slab=bar?.044:.09;
        double bottom=bar?.381:floor-.007;
        b.relief(industry?gunmetal:b.primary,work,.5*(table+bottom-.032),counter-recess,
                 width-.113,table-bottom-.032,breadth-recess-.006,industry?.041:.216,.987);
        if(bar)b.relief(b.dark,work,.211,counter-.301,width-.176,.352,breadth-.308,.102,.976);
        // Fired working tops and wipe-clean access panels belong
        // to the repair bench. Keep the load-bearing casting bare.
        box(b.use==repair?enameled:joinery,work,table-.5*slab,z,width,slab,breadth);
        if(joinery==heartwood)b.board(41);
        if(level<3)return;
        if(bar)box(bronze,work,table-.028,counter-.011,width-.088,.022,.035);
        else box(bronze,work,table-.109,counter-.032,width-.088,.049,.097);
        if(level<4)return;
        int n=std::clamp(int(width/.731),1,6);
        for(int j=0;j<n;j++){
            double pitch=(width-.217)/n;
            double x=work+pitch*(j+.5-.5*n);
            double face=counter-recess+.024;
            int facing=b.use==repair?enameled:industry?iron:joinery;
            b.relief(facing,x,bar?.589:table*.493,face,
                     pitch-.024,bar?.38:table*.533,.069,.083,.977);
            // Weathering on cast faces and pulls varies per piece,
            // just as grain does on the timber cabinet.
            b.board(50+j);
            box(b.clad,x,bar?.696:table*.659,face+.012,.278*pitch,.024,.028);
            b.board(61+j);
        }
    }
    // The trade chooses objects with known scales. Equipment stands on
    // its bench. A coarser page retains the same counter and doorway.
    void drinks(){
        double x=work+hand*.21*std::min(workW,4.);
        double z=counter-.542*breadth;
        double r=std::min(.15,.295*breadth);
        turned(bronze,x,z,table-.007,table+.356,r,.966,.873,.054);
        turned(b.clad,x,z,table+.332,table+.434,r,.996,.449,.047);
        if(level<4)return;
        rod(iron,{x,table+.294,z},{x-hand*r*1.41,table+.244,z},.03);
        for(int i=0;i<3;i++){
            double x0=work-hand*(.156*std::min(workW,4.)+(i-1)*.142);
            double zz=z+breadth*(.11+.086*u(54+i));
            turned(tiles,x0,zz,table-.006,table+.119,.054,.78,1.,.04);
            turned(b.dark,x0,zz,table+.115,table+.122,.044);
        }
    }
    // The cold case drains towards the customer. Its solid wedge,
    // porcelain tray, retaining lip and fish all share one slope.
    void fishmonger(bool cured){
        double width=std::min(4.32,.904*workW);
        double depth=.884*breadth,z=counter-.5*breadth;
        double grade=.32+.141*u(535);
        double low=.092,high=low+grade*depth;
        b.kit.loft(b.a,cured?heartwood:iron,
                   {z-.5*depth,work,table+.5*high,.5*width,.5*high,.119},
                   {z+.5*depth,work,table+.5*low,.5*width,.5*low,.194});
        b.tag();if(cured)b.board(81);
        auto cold=b.a.shift({work,table+.5*(high+low),z}).pitch(std::atan(grade));
        double span=depth*std::sqrt(1.+grade*grade);
        b.kit.box(cold,tiles,{0,0,0},{width-.023,.042,span-.021});b.tag();
        b.kit.box(cold,gunmetal,{0,.026,.5*span-.024},{width,.061,.034});b.tag();
        if(level<4)return;
        int n=std::clamp(int(width/.326),1,8);
        double pitch=width/n;
        double rake=(u(547)<.5?-1.:1.)*.245;
        for(int i=0;i<n;++i){
            double x=pitch*(i+.5-.5*n);
            double len=std::min({1.59*pitch,.794*span,.42+.233*u(551+i)});
            double y=.02+.083*len;
            auto a=cold.shift({x,y,(u(587+i)-.5)*.51*(span-len)})
                       .yaw(-.5*pi+rake+.137*(u(574+i)-.5));
            Axes axis{a.base,a.z,a.x,a.y};
            int flank=cured?bronze:enameled,fin=cured?rust:u(579+i)<.5?patina:gunmetal;
            b.kit.profile(axis,flank,{0,-.331*len,0},{0,.49*len,0},
                          .146*len,.107*len,.116,.14,.739);b.tag();
            b.kit.profile(axis,fin,{0,-.489*len,0},{0,-.259*len,0},
                          .147*len,.026*len,.994,.186,.031);b.tag();
            b.kit.profile(axis,fin,{0,-.319*len,0},{.028*len,.43*len,.018*len},
                          .129*len,.103*len,.144,.139,.721);b.tag();
            b.kit.oval(a,obsidian,{.382*len,.067*len,-.039*len},
                       {.048*len,.043*len,.049*len});b.tag();
        }
    }
    void baskets(){
        auto trade=b.name();
        if(trade==fishbar||trade==harborFish){fishmonger(trade==fishbar);return;}
        double w0=std::min(4.32,.904*workW);
        int n=std::clamp(int(w0/.79),1,4);
        double z=counter-.5*breadth;
        for(int j=0;j<n;j++){
            double pitch=w0/n;
            double x=work+pitch*(j+.5-.5*n);
            double r=std::min(.467*pitch,.406);
            double depth=.467*breadth;
            b.neck(heartwood,{x,table-.017,z},{x,table+.129,z},r,depth,.743,.984,.127);
            b.board(81+j);
            b.neck(bronze,{x,table+.101,z},{x,table+.148,z},r,depth,.924,.987,.031);
            int kind=(j+b.draw(926))%3;
            int fruit=kind==1?saffron:kind==2?rust:patina;
            if(level<4)continue;
            for(int k=0;k<6;k++){
                double dx=(k%3-1)*.517*r;
                double dz=(k/3-.5)*.573*depth;
                double size=std::min(.496*r,.532*depth);
                unsigned key=281+j*13+k;
                double height=size*(.81+.397*u(key+93));
                b.oval(k==0?b.clad:fruit,{x+dx,table+.145+.5*height,z+dz},
                       {size,height,size});
            }
        }
    }
    void transfer();
    void workshop(){
        // Drive unit on a repair stand. The spindle rests horizontally
        // in two cut saddles and the tip projects towards the street.
        double x=work-.184*hand*std::min(workW,4.);
        double z=counter-.481*breadth;
        double r=std::min({.258,.209*workW,.407*breadth});
        double w0=1.89*r;
        box(iron,x,table+.266*r,z,w0,.532*r,.771*breadth);
        double y=table+1.39*r;
        double len=.756*breadth;
        rod(bronze,{x,y,z-len*.5},{x,y,z+len*.5},r);
        if(level>=4){
            for(int i:{-1,1}){
                double zz=z+len*.376*i;
                rod(iron,{x,y,zz-.034},{x,y,zz+.034},r*1.039);
            }
            rod(enameled,{x,y,z},{x,y,z+.48*breadth},r*.71);
            rod(piston,{x,y,z},{x,y,z+.563*breadth},r*.438);
        }
        // Keep the inspection head clear of the largest saddle.
        // Set the hinge forward so the real aperture sees the end
        // face of the spindle. Its back is an opaque metal shoe.
        double base=work+.257*hand*std::min(workW,4.);
        double a=table+.339;
        double lift=table+2.43*r+.459+.065*u(329);
        Pt elbow{base-hand*.124,lift,z-.013};
        Pt end{x,lift-.069,std::min(-.166,counter+.223*breadth)};
        turned(b.primary,base,z,table-.004,a,.107);
        rod(bronze,{base,a,z},elbow,.045);
        rod(iron,elbow,end,.036);
        if(level>=4)b.oval(bronze,elbow,{.168,.168,.168});
        double tilt=std::atan2(end.y-y-.585*r,end.z-counter+.197*breadth);
        Booth head=b;
        head.a=b.a.shift(end).yaw(pi).pitch(tilt);
        head.box(gunmetal,{0,0,0},{.328,.175,.094});
        head.box(cool,{0,0,.057},{.285,.129,.028});
        b.kit.parts.back().origin=6356997.f;
    }
    void pharmacy(){
        double w0=std::min(.824*workW,3.376);
        double z=counter-.481*breadth;
        int n=std::clamp(int(w0/.382),2,7);
        box(enameled,work,table+.041,z,w0,.082,.66*breadth);
        for(int j=0;j<n;j++){
            double x=work+w0*((j+.5)/n-.5);
            double r=std::min({.111,.264*breadth,.332*w0/n});
            int m=u(313+j)<.47?tiles:b.primary;
            jug(x,table+.08,z,.211+.179*u(371+j),r,m,iron);
        }
        if(level<4)return;
        double x=work+hand*.251*workW;
        box(iron,x,1.674,rear+.181,.538,.527,.346);
        box(cool,x,1.674,rear+.363,.103,.371,.032);
        box(cool,x,1.674,rear+.369,.362,.101,.029);
    }
    void freight(){
        double w0=std::min(5.3,workW*.89);
        double z=counter-.527*breadth;
        double size=std::min(.778,.765*breadth);
        double foot=floor+.156;
        box(iron,work,foot-.077,z,w0,.156,breadth*.926);
        int n=std::clamp(int(w0/1.11),1,4);
        double pitch=w0/n;
        for(int j=0;j<n;j++){
            double x=work+pitch*(j+.5-.5*n);
            double dz=(u(677+j)-.5)*.049;
            int height=1+int(u(723+j)*1.6);
            double h0=.498+.203*u(783+j);
            // A pair of continuous straps secures the whole stack.
            if(level>=3)for(int s:{-1,1})
                box(iron,x+s*.312*pitch,foot+.5*h0*height,z+dz,.052,h0*height+.013,size+.018);
            for(int i=0;i<height;++i){
                double y=foot+h0*(i+.5);
                int coat=(i+j)%3==1?b.clad:b.primary;
                b.relief(coat,x,y,z+dz+.5*size,pitch-.069,h0,size,.139,.976);
                if(level>=4)
                    box((i||j)?tiles:saffron,x,y+.071,z+dz+.5*size,.281*pitch,.111,.023);
            }
        }
    }
    void orrery(){
        // Articulated tellurion in a survey office. A light instrument,
        // sufficiently clear of the stair, above a sintered stone base.
        double x=work,z=counter-.43*breadth;
        double r=std::min({.433,.348*workW,-z-.034});
        turned(plaster,x,z,floor-.014,.924,r,.884,.588,.088);
        turned(bronze,x,z,.874,.964,r*.793,.714,.986,.07);
        double y=1.09+.51*r;
        double sr=.486*r;
        rod(iron,{x,.95,z},{x,y,z},.037);
        b.oval(b.primary,{x,y,z},{2*sr,2*sr,2*sr});
        if(level<3)return;
        auto frame=b.a.shift({x,y,z}).roll(.151+.58*u(12)).pitch(.29);
        Pt arm=frame.x*r;
        rod(bronze,{x-arm.dp(b.a.x),y-arm.dp(b.a.y),z},{x+arm.dp(b.a.x),y+arm.dp(b.a.y),z},.017);
        b.kit.oval(frame,bronze,{r,0.,0.},{.174,.174,.174});b.tag();
        b.kit.oval(frame,tiles,{-r,0.,0.},{.113,.113,.113});b.tag();
        if(level<4)return;
        for(int j=0;j<12;j++){
            double phase=2.*pi*j/12.;
            auto local=[&](double angle){
                auto p=frame.dir({std::cos(angle)*r,0,std::sin(angle)*r});
                return Pt{x+p.dp(b.a.x),y+p.dp(b.a.y),z+p.dp(b.a.z)};
            };
            rod(bronze,local(phase),local(phase+2.*pi/12.),.012);
        }
    }
    void lounge(){
        auto office=assistance();
        if(office.span)information(office);
        double w0=std::min(workW*.936,4.76);
        double z=counter-.548*breadth;
        double depth=std::min(.65,breadth);
        b.relief(b.primary,work,.236,z+.5*depth-.018,w0-.036,.401,depth-.036,.217,.962);
        box(joinery,work,.455,z,w0,.086,depth);
        b.relief(joinery,work,.752,z-.283*depth,w0,.597,.147,.219,.927);
        if(level<3)return;
        double pitch=w0/std::clamp(int(w0/.771),1,5);
        for(int i=0;i<int(w0/pitch+.5);i++){
            double x=work+pitch*(i+.5-.5*(w0/pitch));
            b.relief(i&1?b.clad:b.primary,x,.671,z-.199*depth,pitch-.028,.344,.128,.267,.927);
        }
        if(level<4)return;
        if(!b.sealed&&deep&&w0>1.724){
            double x=work-.356*w0*hand;
            double front=counter+.446;
            turned(tiles,x,front,floor-.004,.517,.258,.671,.996,.133);
            b.box(brick,{x,.511,front},{.311,.038,.312});
            yard::arboretum::plant(b.kit,b.a.shift({x,.523,front}),{.519,1.011,.527},
                                    b.draw(483),2,.53+.26*b.comfort,.34);
        }else if(b.use==station)
            b.sign(work,1.736,rear+.081,std::min(w0,2.4),.287,departures);
    }
    // The survey that seats a visitor belongs to the room itself.
    // Keep its physical support in both sides of a detail crossfade.
    void stools(){
        for(int j=0;j<seats();j++){
            Pt p=stool(j);
            turned(iron,p.x,p.z,floor-.007,.592,.183,1.,.161,.049);
            turned(bronze,p.x,p.z,floor+.147,floor+.178,.171,.967,.988,.043);
            turned(heartwood,p.x,p.z,.568,barTop,.224,.848,1.,.07);
            b.board(70+j);
        }
    }
    void furnish(){
        envelope();
        if(seats())stools();
        if(level<2)return;
        lights();
        lettering();
        if(b.use==dispatch){freight();return;}
        if(b.use==survey){orrery();return;}
        if(b.use==domestic||b.use==station){lounge();return;}
        if(b.sealed&&(b.use==cafe||b.use==marketHall)){transfer();return;}
        shelf();
        if(level<3)return;
        wallStock();
        if(b.use==cafe)drinks();
        else if(b.use==marketHall)baskets();
        else if(b.use==repair)workshop();
        else pharmacy();
    }
};

#include "habitat-outfitters.hpp"
inline void Booth::suite(double width,double depth,double height){
    if(!level||width<3.19||depth<.89||height<2.71)return;
    Room(*this,width,depth,height).furnish();
}
// Position by the physical counter and shelf faces. The output has no
// dependency on the eye position, broad-phase crop, visitor or clock.
template<class Visitor> inline void attendants(const Parcel& q,Visitor visitor){
    if(q.family>=8||q.world>0)return;
    auto need=Demand::parcel(q);
    auto axes=Axes{q.p}.yaw(q.yaw);
    Kit fixture;
    shopLots(q,need,[&](const ShopLot& unit){
        if(unit.court||unit.d<2.62||unit.use>=survey)return;
        auto a=axes.shift({unit.x,0.,.5*q.depth-unit.setback});
        Booth b(fixture,a,q,unit.key,unit.use,need);
        Room room(b,unit.w,unit.d,unit.h);
        double near=room.counter-room.breadth;
        double far=room.rear+.357;
        if(room.staffed()){
            double x=room.work+.26*std::min(room.workW,3.)*(b.unit(802)-.5);
            Pt p=a.at({x,Room::floor,.5*(near+far)});
            visitor(p,q.yaw+.27*(b.unit(803)-.5),b.draw(9503),b.use,0.);
        }
        for(int j=0;j<room.seats();j++){
            if(b.unit(832+j)>.174+.61*need.activity())continue;
            Pt p=a.at(room.stool(j));
            visitor(p,q.yaw+pi+.279*(b.unit(847+j)-.5),b.draw(9602+j),b.use,
                    Room::barTop-Room::floor);
        }
    });
}

// A break in the street line. A small, open court absorbs the level
// change at the jamb and leaves the rear entry visible between seats.
inline void restCourt(Booth& b,double w,double d,double h){
    if(!b.level)return;
    double side=b.draw(109)&1?1.:-1.;
    double x=side*.19*w;
    double z=-d*.56;
    double r=std::min(.27*w,2.71);
    b.box(paving,{0,.029,-.5*d},{w-.017,.058,d-.012});
    b.box(b.clad,{0,h*.354+.013,-d+.108},{w-.012,.708*h-.026,.213});
    b.neck(b.primary,{x,.039,z},{x,.533,z},r,.29*d,.839,.992,.197);
    if(b.level<2)return;
    b.neck(bronze,{x,.487,z},{x,.551,z},r,.299*d,.951,.978,.07);
    double seat=std::min(.557,.193*d);
    double u=-side*.293*w;
    b.box(b.dark,{u,.241,z},{.264*w,.402,seat});
    b.box(b.sealed?tiles:heartwood,{u,.451,z},{.288*w,.083,seat+.093});
    if(b.sealed){
        b.neck(iron,{x,.52,z},{x,.91,z},r*.781,.239*d,.926,.65,.16);
        b.box(cool,{x,.904,z},{.871*r,.04,.143*d});
    }else{
        b.neck(brick,{x,.501,z},{x,.566,z},r*.893,.244*d,.973,.973,.066);
        yard::arboretum::plant(b.kit,b.a.shift({x,.555,z}),
            {1.38*r,std::min(h-.62,1.28+.72*b.means),.36*d},
            b.draw(117),int(b.level)-1,.461+.416*b.comfort,.51);
    }
    if(b.level>=3)b.sign(u,1.973,-d+.237,.29*w,.246,b.sealed?locks:garden);
}
// A service court at the end of a block faces the cross street. Only a
// detached edge can own this space. The walls meet the actual side of
// the podium, and finish before the larger rooms on its main frontage.
inline void crossStreet(Kit& out,const Parcel& q,const Axes& axes,const Demand& need){
    if(q.detail<2||frontageDepth(q,need)<=0.)return;
    const auto datum=plinthBounds(q,need);
    double run=datum.street-datum.back-.461;
    if(run<5.43)return;
    for(int s:{-1,1}){
        double depth=.5*q.width-(s<0?-datum.l:datum.r);
        if(depth<.401)continue;
        auto face=axes.shift({s*.5*q.width,0,.5*(datum.street+datum.back)}).yaw(s*.5*pi);
        unsigned k=s<0?13293:16397;
        bool freight=q.family==4||q.family==6;
        bool closed=q.world>0;
        int n=std::clamp(int(run/(freight?21.:12.9)+.526),1,6);
        int ahead=int(n*need.unit(k));
        double pitch=run/n;
        double top=std::min(datum.base-.062,3.169+.716*need.capital);
        int glass=closed?meeting:q.family==1?residence:freight?vertical:waterglass;
        for(int i=0;i<n;i++){
            unsigned tag=k+141+19*i;
            auto a=face.shift({(i+.5-.5*n)*pitch,0,0});
            unsigned trade=freight?repair:q.family==1?domestic:need.trade(tag);
            Booth b(out,a,q,tag,trade,need);
            if(i==ahead&&depth>1.167&&run>8.94&&q.width<145.){
                b.suite(std::min(pitch-.046,12.41),depth,top);
                continue;
            }
            double rear=-depth+.111;
            double width=pitch-.078;
            double sill=.41+.416*b.unit(681);
            double reach=.36+.43*b.unit(77);
            double x=b.unit(78)-.5;
            // A long reveal turns into a high stair vent on the next
            // bay. It incorporates a low seat, drain or service cover.
            b.relief(glass,0,.5*(top+sill-.14),rear,width,top-sill-.14,.156,
                     freight?.076:.19,.982);
            b.relief(b.primary,0,.5*sill,rear+.047,width,sill,.149,.061,.996);
            if(q.detail<3)continue;
            double len=std::min(.569*width,6.17);
            double offset=x*(width-len)*.883;
            b.box(b.clad,{offset,top-.12,-depth*.64},{len+.203,.193,depth*.72-.039});
            bool shade=(i+1)%3==0||i==ahead;
            if(shade)b.box(b.lit,{offset,top-.232,-depth*.448},{.691*len,.049,.216*depth});
            // Even on the shallowest setback, keep the service
            // cabinet ahead of the sill and its label above it.
            double z=std::max(rear+.076,-depth*(1.-.5*reach));
            if(freight||closed){
                b.relief(vent,offset,.647,z,len,1.284,.398*depth,.162,.961);
                b.box(iron,{offset,1.302,z-.115*depth},{len,.074,.294*depth});
                if(q.detail>=4){
                    for(int j:{-1,1})b.box(bronze,{offset+j*.327*len,.672,z},{.173,1.269,.177*depth});
                    b.sign(offset,.971,z+.027,std::min(1.81,.41*len),.246,closed?locks:service);
                }
            }else{
                double front=depth*.47;
                double half=.465*len;
                // Side seats and planting bowls bear directly on the
                // shared walk. Only the public shop has a raised sill.
                b.neck(b.primary,{offset,0.,-front},{offset,.46,-front},half,front*.757,.781,.984,.15);
                b.neck(bronze,{offset,.431,-front},{offset,.511,-front},half,front*.801,.932,.986,.051);
                if(shade&&depth>1.14){
                    yard::arboretum::plant(out,a.shift({offset,.504,-front}),
                        {std::min(3.62,1.44*half),1.344,.997*front},
                        b.draw(781),int(q.detail)-2,.686,.387);
                }else if(q.detail==4){
                    b.box(heartwood,{offset,.517,-front},{half*1.52,.083,front*.751});
                    b.box(b.clad,{offset,.733,-1.415*front},{half*1.56,.516,.166*front});
                    // Train hanging greenery over the window seat.
                    // A wall-mounted planter clears the seated head and
                    // has its own distribution of sun and rain.
                    if(depth>1.49&&top>3.1&&b.unit(96)<.793){
                        double length=std::min(4.09,.88*len);
                        double side=std::min(.937,.427*depth),z0=-.566*side;
                        double soil=top-.477;
                        b.box(b.primary,{offset,soil-.088,z0-.111*side},{length,.157,.88*side});
                        b.box(brick,{offset,soil-.016,z0-.133*side},{.947*length,.053,.866*side});
                        for(double u:{-.32,.32})
                            b.box(bronze,{offset+u*length,soil+.148,-.586*depth},
                                  {.117,.398,depth*.758});
                        yard::arboretum::plant(out,a.shift({offset,soil,z0}),
                            {.944*length,.45,.963*side},b.draw(1518),2,.814,.684,
                            std::min(.971,soil-2.051));
                    }
                }
            }
        }
    }
}
inline void frontage(Kit& out,const Parcel& q,const Axes& axes,const Demand& need){
    if(!q.detail&&q.world>0)return;
    shopLots(q,need,[&](const ShopLot& unit){
        if(!q.detail&&(unit.court||unit.d<2.62||unit.use>=survey))return;
        auto a=axes.shift({unit.x,0.,.5*q.depth-unit.setback});
        Booth b(out,a,q,unit.key,unit.use,need);
        if(!q.detail){
            // The massing shell is set back from the shopfront. Keep
            // each staffed room's true floor and seats under its crew.
            Room room(b,unit.w,unit.d,unit.h);
            if(room.staffed()||room.seats())room.floorSlab();
            if(room.seats())room.stools();
            return;
        }
        if(unit.court)restCourt(b,unit.w,unit.d,unit.h);
        else b.suite(unit.w,unit.d,unit.h);
        if(q.detail>=2){
            // Carry every recessed threshold out to the same walking
            // line. The narrow dark slot takes rain at the front edge.
            b.box(footway,{0,.023,.5*unit.setback},{unit.w-.019,.046,unit.setback-.006});
            if(q.detail>=3)b.box(iron,{0,.046,.071},{unit.w-.073,.013,.046});
        }
    });
    crossStreet(out,q,axes,need);
}
}
