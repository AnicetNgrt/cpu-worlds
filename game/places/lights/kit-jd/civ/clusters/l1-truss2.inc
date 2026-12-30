    // TRUSS, new from the ground up: no truss any more. An inhabited bridge of rough grey granite over the river: one round arch of 94 m between two smaller ones, and on its back a town of plaster houses that climbs in terraces to two hills.
    // Two bridges stand side by side with a gap of light between them, joined by cross arches. ROUGH FORM.
    inline static std::vector<std::array<double,4>> standTruss,feetTruss;          // its legs, for check.cpp
    // Rough voussoirs round a half circle on one face: big blocks, no two alike in depth, a keystone.
    void ring_(Build& b,Dice& d,double x,double z,int s,double line,double r,double thick){
        const int n=std::max(9,int(M_PI*r/4.2)|1);for(int i=0;i<n;++i){const double a=M_PI*(i+.5)/n,c=std::cos(a),q=std::sin(a),deep=(i==n/2?1.5:d.of(.5,1.1)),t=thick*(i==n/2?1.35:d.of(.9,1.12))/2;
            Solid& o=b.put(Box,{x+c*(r+t),line+q*(r+t),z+s*deep*.5},{M_PI*(r+t)/n/2-.05,t,deep},Granite);o.u={-q,c,0};o.v={c,q,0};o.w={0,0,1};}
    }
    // One arched bay of the bridge, z0 to z1 deep, its walls down to y0.
    void span(Build& b,Dice& d,double x,double half,double r,double y0,double line,double top,double z0,double z1){
        const double zc=(z0+z1)/2,Z=(z1-z0)/2;b.arch(x,zc,line,top,half,Z,r,r,Kit::Round,Granite);for(int s:{-1,1})ring_(b,d,x,s<0?z0:z1,s,line,r,std::min(4.6,r*.12+1.4));
        for(double z=z0+7;z<z1-5;z+=9)for(int e:{-1,1})b.tube({x+e*(r-.2),line-1,z},{x+e*(r-.2),line+r*.98,z},{x,line+r-.2,z},.7,Ashlar);
        for(int e:{-1,1})b.box(x+e*(r-.2)-1,x+e*(r-.2)+1,line-1.3,line-.1,z0-.7,z1+.7,Ashlar);(void)y0;
    }
    // A granite pier in courses of about 1.6 m over a core. One stone only; below `flood` it is dark from high water.
    void hewn(Build& b,double x,double z,double y0,double y1,double h0,double h1,double flood){
        b.loft(y0,y1,{x,z,h0*.96,h0*.96,.6},{x,z,h1*.96,h1*.96,.6},Granite);
        const int n=std::max(1,int((y1-y0)/1.6));
        for(int i=0;i<n;++i){
            const double t0=(i+.02)/n,t1=(i+.98)/n,k=1+.012*((i*7)%5-2);
            const double a=(h0+(h1-h0)*t0)*k,e=(h0+(h1-h0)*t1)*k,y=y0+(y1-y0)*t0;
            b.loft(y,y0+(y1-y0)*t1,{x,z,a,a,.7},{x,z,e,e,.7},y<flood?Cast:Granite);
        }
    }
    // One outer face of the bridge between arches and arcade: hewn courses, damp under the ledge, windows, a gallery with doors and lamps, plants in the seams.
    void spandrels(Build& b,Dice& d,int s,double face_){
        const Side f{0,s,face_};
        const double spin=s<0?0:M_PI;
        struct Hole{double x,y,r;};
        const Hole hole[3]={{0,22,53},{-78.5,42,19.2},{78.5,42,19.2}};
        const auto clear=[&](double x,double y,double hx,double h){
            for(const Hole& q:hole){
                const double dx=std::max(0.,std::abs(x-q.x)-hx),dy=std::max(0.,y-q.y);
                if(y+h>q.y&&std::hypot(dx,dy)<q.r)return false;
                if(y+h<=q.y&&dx<q.r)return false;
            }
            return true;
        };
        const auto wall=[&](double x){return std::abs(x)<49.4||(std::abs(x)>63.2&&std::abs(x)<93.8);};
        const double ledge=69.3,floor_=61.3;
        for(double x=-92;x<=92;x+=4){
            if(!wall(x-2)||!wall(x+2))continue;
            for(double y=21.3;y<77;y+=4){
                if(!clear(x,y,2,4))continue;
                const P q=f.p(x,y,0);
                const bool gallery=y>floor_-.5&&y<floor_+.5,under_=y>floor_-4.5&&y<floor_-3.5;
                if(under_)b.place(plainOf[0][3],q,spin,.5,.5,1,unsigned(d.next()));       // streaks below the gallery
                else b.place(smallOf[0][int(d.of(0,2.99))],q,spin,1,1,1,unsigned(d.next()));
                if(gallery){
                    // a loggia, two storeys high: arches in front, the wall 2.4 m behind them
                    const P o=f.p(x,0,-2.05);
                    b.arch(o.x,o.z,y+4.6,y+8,2,.35,1.6,1.7,Kit::Round,Granite);
                    for(int e:{-1,1})slab(b,f,e<0?x-2:x+1.6,e<0?x-1.6:x+2,y,y+4.6,-2.4,-1.7,Granite);
                    slab(b,f,x-2.05,x+2.05,y+8,y+8.5,-2.7,.2,Granite);
                }
                if(gallery){
                    slab(b,f,x-2,x+2,y-.45,y,-2.4,.2,Pave);
                    fence(b,Side{0,s,face_+s*2.4},x-2,x+2,y,.15);
                    b.tube(f.p(x,y-.5,-2),f.p(x,y-1.8,-1.2),f.p(x,y-3,0),.22,Granite);
                    if(d.odds(.4))b.place(kit.kit.old.wayside[d.odds(.5)?5:12],f.p(x,y,-.22),spin);
                    if(d.odds(.35)){
                        const P l=f.p(x+1.5,y,-2.1);
                        b.rod(l,l+P{0,3.2,0},.06,Dark);
                        Houses2::hood(b,l+P{0,3.1,0},.14,Copper);
                    }
                }else if(y<ledge-1&&d.odds(.3))b.place(kit.kit.old.upper[int(d.of(0,5.99))],f.p(x,y+.6,-.2),spin);
                if(y>ledge-.5&&y<ledge+.5&&d.odds(.4))b.place(green[2],f.p(x,y,-.3),spin,d.of(.5,1.),d.of(.4,1.1),1,unsigned(d.next()));
            }
        }
        // piers of the wall stand out between arch and arcade, so its fields lie back
        for(double x:{-96.,-61.,-50.5,50.5,61.,96.}){
            slab(b,f,x-1.5,x+1.5,21.3,ledge-1,-1.9,.3,Granite);
            slab(b,f,x-1.8,x+1.8,ledge-1,ledge,-2.3,.3,Granite);
        }
        // three houses that were built into the wall later, on brackets
        const double at_[3]={s*-88.,s*68.,s*46.};
        for(double x:at_){
            const P o=f.p(x,0,.2);
            house(b,d,o.x,ledge+.5,o.z,spin,6.4,5.6,6.6,4);
            for(int e:{-1,1})b.tube(f.p(x+e*2.4,ledge+.3,-2.4),f.p(x+e*2.4,ledge-1.4,-1.8),f.p(x+e*2.4,ledge-2.6,0),.25,Timber);
        }
        // one large repair, in paler stone, where the wall was opened once
        for(int j=0;j<6;++j){
            const double y=ledge+.6+1.2*j,x0=s*78.-5+.5*(j%3),x1=s*78.+5-.6*(j%2);
            for(double x=x0;x<x1-.5;x+=2.1)slab(b,f,x+.03,std::min(x+2.07,x1),y+.03,y+1.17,-.36,.1,Ashlar);
        }
        // the damp courses right under the arcade
        for(double x=-88;x<=88;x+=8){
            if(!wall(x-4)||!wall(x+4)||!clear(x,ledge,4,8))continue;
            b.place(plainOf[0][3],f.p(x,ledge+.1,-.12),spin,1,1,1,unsigned(d.next()));
        }
    }
    // A hill of houses: terraces with a granite core, along every edge a street and houses against the wall behind.
    void hill(Build& b,Dice& d,double x0,double x1,double z0,double z1,double y0,double y1,int epoch){
        double y=y0;while(true){fence(b,{0,-1,z0},x0,x1,y,.15);fence(b,{0,1,z1},x0,x1,y,.15);fence(b,{1,-1,x0},z0,z1,y,.15);fence(b,{1,1,x1},z0,z1,y,.15);
            double h=d.of(16,22);if(y1-y-h<9)h=y1-y;const double s[4]={d.of(11.5,15),d.of(11.5,15),d.of(11.5,14),d.of(11.5,14)};const double a=x0+s[0],e=x1-s[1],c=z0+s[2],g=z1-s[3];
            if(h<8||e-a<20||g-c<18){lanes(b,d,x0+3,x1-3,y,z0+2,z1-2,std::max(9.,y1-y),.72,epoch);return;}
            b.box(a,e,y-.5,y+h-.6,c,g,Granite);b.box(a-.5,e+.5,y+h-.6,y+h,c-.5,g+.5,Pave);b.box(a-.7,e+.7,y+h-1.2,y+h-.6,c-.7,g+.7,Ashlar);
            const Side f[4]={{0,-1,z0},{0,1,z1},{1,-1,x0},{1,1,x1}};for(int k=0;k<4;++k){const double u0=k<2?x0+1:c+1,u1=k<2?x1-1:g-1,room=s[k==0?2:k==1?3:k==2?0:1];double u=u0;while(u<u1-5){double w=std::min(d.of(6,13),u1-u);if(u1-u-w<5)w=u1-u;w=std::min(w,19.);const double q=d.of(0,1);
                    if(q<.13&&w<11){
                        // over the edge, on timber struts; the street passes behind it
                        const double D=d.of(5.6,7.2),over=2.4;
                        const P o=f[k].p(u+w/2,y,D/2-over);
                        house(b,d,o.x,y,o.z,f[k].spin(),w-.6,D,3.3*(1+int(d.of(0,2.9))),epoch);
                        slab(b,f[k],u+.3,u+w-.3,y-.4,y,-over,.4,Timber);
                        for(double v:{u+1,u+w-1})b.rod(f[k].p(v,y-.3,-over+.3),f[k].p(v,y-3.4,.1),.16,Timber);
                    }
                    else if(q<.20){
                        // a lane, cut through to the next street up
                        w=std::min(w,3.6);
                        const int m=int(h/.18);
                        const double tread=std::min(.3,(room-2)/m);
                        for(int i=0;i<m;++i)slab(b,f[k],u+.4,u+w-.4,y,y+h*(i+1)/m,room-(m-i)*tread,room-(m-i-1)*tread,Ashlar);
                        const P l=f[k].p(u+w/2,y+4.2,room-(room-2)*.5);
                        Houses2::hood(b,l,.13,Copper);
                    }
                    else if(q<.82){
                        const double D=std::min(room-3.4,d.of(6.4,10.5)),back=d.of(0,std::max(.1,room-D-3.2));
                        const P o=f[k].p(u+w/2,y,room-D/2-.1-back*.6);
                        house(b,d,o.x,y,o.z,f[k].spin()+d.of(-.05,.05),w-.5,D,3.3*(2+int(d.of(0,4.4))),epoch);
                    }
                    else if(q<.93){slab(b,f[k],u+1,u+w-1,y,y+.8,4.4,8.2,Ashlar);green_(b,d,f[k].p(u+w/2,y+.7,6.3),d.of(1.1,1.8));}
                    else{const int m=int(h/.36);for(int i=0;i<m;++i)slab(b,f[k],u+w/2-1.6,u+w/2+1.6,y+h*i/m,y+h*(i+1)/m,room-(m-i)*std::min(.34,(room-3)/m),room,Ashlar);}      // stairs through to the next street
                    if(d.odds(.3))b.place(kit.kit.old.walker[int(d.of(0,7.99))],f[k].p(u+w/2,y,1.6),d.of(0,6));if(d.odds(.25))b.place(green[2],f[k].p(u+w/2,y,.05),f[k].spin(),d.of(.7,1.6),d.of(.5,1.3),1,unsigned(d.next()));if(d.odds(.22)){const P l=f[k].p(u,y,.7);b.rod(l,l+P{0,3.7,0},.06,Dark);Houses2::hood(b,l+P{0,3.6,0},.13,Copper);}u+=w;}}
            y+=h;x0=a;x1=e;z0=c;z1=g;++epoch;if(epoch>5)epoch=5;}
    }
    void w_truss2(Build& b,Dice& d,const Plan& plan_){
        Plan p=plan_;p.pier.push_back({56,22,4.8,-46});p.pier.push_back({101,20,4.8,-47});         // two feet more, free of ways (trussfeet.mjs); the plan agent has to confirm
        feetTruss={{56,22,-43.7,5},{101,20,-44.4,5}};
        skins();sure=true;auto others=stand;stand.clear();const Bay &L=p.box[0],&R=p.box[1],&T=p.box[6],&hl=p.box[7],&hr=p.box[8];const double key=20,top=77.5,xi=49.4,xo=107.4;(void)L;(void)R;
        // Feet: every pier of the plan as a battered granite tower with courses, then heavy arms to the piers of the bridge.
        for(const Pier& q:p.pier){const double g=q.foot-4,most=std::hypot(q.x+57.2,q.z-27.8)<2?1.07:std::hypot(q.x-102.8,q.z-55.8)<2?1.18:9;      // a stair and a street run close to these two (plan agent)
            for(int i=0;i<4;++i){const double a=g+(-1-g)*i/4,e=g+(-1-g)*(i+1)/4,k0=std::min(most,1.32-.08*i),k1=std::min(most,1.26-.08*i);hewn(b,q.x,q.z,a,e,q.half*k0,q.half*k1,q.foot+5.5);b.loft(e-1,e,{q.x,q.z,q.half*k1+.25,q.half*k1+.25,.7},{q.x,q.z,q.half*k1+.25,q.half*k1+.25,.7},Granite);}}
        std::vector<P> node;for(double x:{-101.,-56.,56.,101.})for(double z:{-44.,-22.,22.,44.}){node.push_back({x,key-2,z});stand.push_back({x,z,key,4});}spread(b,p,node,Granite,5.4,3);
        for(int s:{-1,1})b.box(s<0?-xo:xi,s<0?-xi:xo,key-2.6,key,-55,55,Granite);
        // The side arches stand on real piers: haunches grow out of the legs, and vaults run from pier to pier instead of a flat slab.
        for(const P& q:node){
            const double out=q.x<0?-1:1,mid=q.x+(std::abs(q.x)>80?out*.4:-out*.4);
            const bool front=std::abs(q.z)>40;
            const double zm=front?(q.z<0?-46.8:46.8):q.z,hz=front?8.2:5.4;
            b.loft(1,key-2.5,{q.x,q.z,4.6,4.6,.7},{mid,zm,5.9,hz,.7},Granite);
        }
        for(int e:{-1,1})for(double z:{-38.5,0.,38.5}){
            const double hz=z==0?22:16.5,r2=z==0?17.2:12.;      // the outer vaults open in the face of the bridge
            b.groin(e*78.5,z,4,key-2.5,22.5,hz,17.6,11.8,r2,11.8,Granite);
            Houses2::hood(b,{e*78.5,10.5,z},.3,Copper);
            b.rod({e*78.5,11,z},{e*78.5,16,z},.05,Dark);
        }
        for(int s:{-1,1}){const double z0=s<0?-54:11,z1=s<0?-11:54;
            // piers of the bridge: tall niches in rough granite, the town begins in them
            grid(13,26,31);ends=.8;for(double x:{-xo,-63.,xi,94.})mass(b,d,x,x+13.6,key,top,z0,z1,0,.55,1,false);
            span(b,d,0,xi+1,47,key,22,top,z0,z1);for(int e:{-1,1})span(b,d,e*78.5,17,15,key,42,top,z0,z1);
            for(int e:{-1,1}){lanes(b,d,e*78.5-14,e*78.5+14,key,z0+3,z1-3,20,.45,1);Houses2::hood(b,{e*78.5,50,(z0+z1)/2},.34,Copper);b.rod({e*78.5,50.6,(z0+z1)/2},{e*78.5,56.8,(z0+z1)/2},.05,Dark);}}
        for(double x:{-101.,-56.,56.,101.})b.arch(x,0,52,top,11.4,5,10,12,Kit::Round,Granite,M_PI/2);
        for(int s:{-1,1})spandrels(b,d,s,s*54.);
        // The street of the bridge: a granite arcade all round, on consoles, as wide as the plan's body.
        for(double x=T.x0()+5;x<T.x1()-3;x+=10.4)for(int s:{-1,1})b.tube({x,top-13,s*53.6},{x,top-6,s*55.},{x,top-.5,s*(T.hz-1.2)},1.1,Granite);
        ends=.8;grid(13.5,17,19);mass(b,d,T.x0(),T.x1(),top,95.5,T.z0(),T.z1(),0,.86,2,false);
        // Its two hills. The lower town first, then left and right.
        hill(b,d,T.x0(),T.x1(),T.z0(),T.z1(),95.5,128,3);hill(b,d,hl.x0()+3,hl.x1(),hl.z0()+3,hl.z1()-3,128,198,3);hill(b,d,hr.x0(),hr.x1()-3,hr.z0()+3,hr.z1()-3,128,172,4);
        // The bridge's old gate tower on the higher hill: the sign one knows it by.
        const double tx=hl.x-6,tz=hl.z;for(int i=0;i<3;++i){const double y=120+31.5*i,r=8.4-1.5*i;b.drum(tx,tz,y,y+31.5,r,r,i%2?Ashlar:Granite);b.ring(tx,tz,y+30.4,y+31.5,r+.8,r+.8,1.,Pale);for(int k=0;k<6;++k){const double a=M_PI*k/3+i;b.place(kit.kit.old.oriel[k%2],{tx+std::cos(a)*(r+.05),y+17+d.of(0,8),tz+std::sin(a)*(r+.05)},std::atan2(-std::cos(a),-std::sin(a)));}}b.put(Oval,{tx,214.4,tz},{5.6,5.8,5.6},Copper);
        grid(18.5,36,66);ends=-1;sure=false;standTruss=stand;stand=others;
    }
