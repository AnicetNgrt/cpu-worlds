    // HULL, new from the ground up: the mill hall is a closed white shell with thick ribs, a few very tall openings, galleries with homes and workshops inside. Never a wire dome.
    // The feet with wheels and channel stay from hull.inc. Three rough forms, CLUSTERS_HULL = 0, 1, 2:
    //   0 HOODS (three vaulted halls pushed into each other, each higher than the last)   1 DOMES (one great stepped dome, two smaller)   2 SILOS (white round towers in a row, a hall under one arch between them)
    static constexpr int White_=5;
    inline static std::vector<std::array<double,4>> standHull,feetHull;       // HULL's own legs for check.cpp; `stand` is shared by all works
    void mill_feet(Build& b,Dice& d,const Plan& p){
        std::vector<Pier> row=p.pier;std::sort(row.begin(),row.end(),[](const Pier& a,const Pier& e){return a.z<e.z-1||(std::abs(a.z-e.z)<=1&&a.x<e.x);});double water=0;for(const Pier& q:row)water=std::min(water,q.foot);const double race=water+44;
        for(size_t i=0;i<row.size();++i){const Pier& q=row[i];const double wet=q.foot+13;b.loft(q.foot-3,wet,{q.x,q.z,q.half*1.12,q.half*1.12,.5},{q.x,q.z,q.half*.99,q.half*.99,.5},Granite);for(int k=0;k<4;++k)b.loft(q.foot+1+3.1*k,q.foot+1.5+3.1*k,{q.x,q.z,q.half*(1.14-.03*k),q.half*(1.14-.03*k),.5},{q.x,q.z,q.half*(1.14-.03*k),q.half*(1.14-.03*k),.5},Dark);mast(b,d,q.x,q.z,wet,0,q.half*.97,q.half*.86,1);b.loft(wet-1,-1,{q.x,q.z,2.1,2.1,.5},{q.x,q.z,1.8,1.8,.4},Ashlar);b.box(q.x-q.half,q.x+q.half,-1.2,0,q.z-q.half,q.z+q.half,Granite);
            if(i+1<row.size()&&std::abs(row[i+1].z-q.z)<1){const Pier& o=row[i+1];const double a=q.x+q.half*.9,e=o.x-o.half*.9,W=(e-a)/2;if(W<2)continue;const int m=std::max(1,int(std::ceil(W/14)));const double w=W/m;
                for(int k=0;k<m;++k){const double c=a+w*(2*k+1),r=w-(m>1?1.1:.3),rise=std::min(r*1.05,11.);b.arch(c,q.z,race-2.2-rise,race-.9,w,1.9,r,rise,Kit::Round,Ashlar);if(k)b.loft(o.foot-3,race-2.2-rise,{c-w,q.z,2.,3.,.3},{c-w,q.z,1.2,1.9,.2},Ashlar);}
                b.box(a-.6,e+.6,race-.9,race-.5,q.z-2.2,q.z+2.2,Granite);for(int s:{-1,1}){b.box(a-.6,e+.6,race-.5,race+1.3,q.z+s*1.9-.32,q.z+s*1.9+.32,Ashlar);b.box(a-.6,e+.6,race+1.3,race+1.5,q.z+s*1.9-.42,q.z+s*1.9+.42,Granite);}
                if(2*W>7.4)for(int k=0;k<(2*W>24?2:1);++k){const double x=k?e-3.4:a+3.4,y=std::max(q.foot,o.foot)+8.1;b.place(wheelPart,{x,y,q.z},0,1,1,1);b.rod({x,y+8.9,q.z},{x,race-.9,q.z},.42,Copper);b.rod({x+(k?2.7:-2.7),y,q.z+1.2},{x+(k?2.7:-2.7),-1.2,q.z+1.2},.16,Rust);}}}
    }
    // Homes and workshops behind a tall opening: floors set back from the face, f: the face, c: middle, r: half width.
    void shelves(Build& b,Dice& d,const Side& f,double c,double r,double y0,double y1,double in,int epoch){
        const int k=std::max(1,int((y1-y0)/11.5));const double fh=(y1-y0)/k;for(int t=0;t<k;++t){const double y=y0+fh*t;slab(b,f,c-r,c+r,y-.6,y,in,in+15,Pave);fence(b,f,c-r,c+r,y,in+.2);for(double u=c-r+1;u<c+r-1;u+=6)slab(b,f,u-.25,u+.25,y-1.3,y-.6,in+.3,in+14,Timber);
            for(double u=c-r+.3;u<c+r-5;){double w=std::min(d.of(6,11),c+r-.3-u);if(c+r-.3-u-w<5)w=c+r-.3-u;w=std::min(w,18.);if(d.odds(.84)){const P q=f.p(u+w/2,y,in+3.2+5);house(b,d,q.x,y,q.z,f.spin(),w-.1,10,std::min(fh-1.6,3.3*(2+int(d.of(0,1.99)))),epoch);}else green_(b,d,f.p(u+w/2,y,in+4),std::min(1.3,(fh-1)/7));u+=w;}
            b.place(green[2],f.p(c+d.of(-.6,.6)*r,y,in),f.spin(),d.of(.8,1.8),d.of(.8,1.7),1,unsigned(d.next()));}
    }
    // One hood: a vaulted hall along x from xa to xe. Straight walls up to `spring`, then a shell 2 m thick on ribs; slots of light in every second bay; both ends open in one tall window with a town of shelves behind.
    void hood(Build& b,Dice& d,double xa,double xe,double zc,double W,double y0,double spring,double top,int epoch,bool back){
        const double R=top-spring-2.5,Wi=W-3;const int N=40,bays=std::max(1,int(std::lround((xe-xa)/15)));const double w=(xe-xa)/bays;const auto at=[&](double t){return P{0,spring+R*std::sin(t),Wi*std::cos(t)};};
        const auto strip_=[&](double x0,double x1,double t0,double t1,int s,double lift,double thick,int m){const P a=at(t0),e=at(t1);const P m_{0,(a.y+e.y)/2,(a.z+e.z)/2},v=(e-a).unit();P n{0,-v.z,v.y};if(n.y<0||(std::abs(n.y)<1e-6&&n.z<0))n=n*-1.;if(n.z<-1e-6&&n.y<.2)n=n*-1.;const P c=m_+n*lift;Solid& q=b.put(Box,{(x0+x1)/2,c.y,zc+s*c.z},{(x1-x0)/2,(e-a).size()/2+.12,thick},m);q.u={1,0,0};q.v={0,v.y,s*v.z};q.w={0,n.y,s*n.z};};
        for(int s:{-1,1}){for(int i=0;i<bays;++i){const double x0=xa+w*i,x1=x0+w,c=(x0+x1)/2;const bool slot=(i+(s>0))%2==0&&bays>1;for(int k=0;k<N;++k){const double t0=M_PI/2*k/N,t1=M_PI/2*(k+1)/N,mid=(t0+t1)/2;const bool open=slot&&mid>.16&&mid<1.05;if(!open)strip_(x0,x1,t0,t1,s,0,1.,Plaster);else{strip_(x0,c-2.6,t0,t1,s,0,1.,Plaster);strip_(c+2.6,x1,t0,t1,s,0,1.,Plaster);for(int e:{-1,1})strip_(c+e*2.6-.45,c+e*2.6+.45,t0,t1,s,1.4,2.4,Ashlar);}}}
            for(int i=0;i<=bays;++i){const double x=std::clamp(xa+w*i,xa+1.4,xe-1.4);for(int k=0;k<N;++k)strip_(x-1.4,x+1.4,M_PI/2*k/N,M_PI/2*(k+1)/N,s,1.2,2.2,i%2?Pale:Ashlar);}}
        // ends: a wall in strips up to the shell, one tall pointed window
        for(int e:{-1,1}){if(e>0&&!back)continue;const Side f{1,e,e<0?xa:xe};const double open=Wi*.46;const int n=int(2*Wi/2.4);const auto roof=[&](double u){const double q=std::min(1.,std::abs(u)/Wi);return spring+R*std::sqrt(1-q*q);};const auto window=[&](double u){const double q=std::abs(u)/open;return q>=1?-1.:y0+3+(top-y0-16)*(1-q*q*q*.62);};
            for(int i=0;i<n;++i){const double u=-Wi+2*Wi*(i+.5)/n,h=Wi/n+.02,g=window(u);slab(b,f,zc+u-h,zc+u+h,g>0?g:y0,roof(u)+.4,1,3,Plaster);}
            for(int q:{-1,0,1})slab(b,f,zc+q*open*.5-.8,zc+q*open*.5+.8,y0,window(q*open*.5)+1,1.2,3.4,Ashlar);for(int q:{-1,1})slab(b,f,zc+q*open-1.3,zc+q*open+1.3,y0,window(open*.98)+2,-.2,4,Ashlar);
            for(int q:{-1,1})shelves(b,d,f,zc+q*open*.76,open*.23,y0+.1,y0+(top-y0)*.55,7,epoch);}
        for(int s:{-1,1}){const Side f{0,s,zc+s*W};if(spring-y0>14){grid(17,spring-y0,spring-y0+1);side(b,d,f,xa+.5,xe-.5,y0,spring,White_,14,.6,epoch);}else slab(b,f,xa,xe,y0,spring,2.4,5,Plaster);}
        b.box(xa+1,xe-1,y0-.8,y0,zc-W+3,zc+W-3,Pave);
        // The hall itself: a floor one can use (stalls, trees, people), galleries along both inner sides, large lamps under the ribs.
        const double side_=std::max(8.,W-16);lanes(b,d,xa+24,xe-(back?24:2),y0,zc-side_+4,zc+side_-4,std::min(spring-y0,14.),.28,epoch);
        for(int q:{-1,1}){const Side in{0,-q,zc+q*side_};const int k=std::max(1,int((spring-y0)/9));for(int t=1;t<=k;++t){const double y=y0+9*t;if(y>spring)break;slab(b,in,xa+4,xe-4,y-.6,y,0,W-side_-2,Pave);fence(b,in,xa+4,xe-4,y,.2);for(double u=xa+8;u<xe-6;u+=9){b.place(kit.kit.old.wayside[(int(u)+t)%3?5:12],in.p(u,y,3.4),in.spin());slab(b,in,u-1.6,u+1.6,y,y+4.2,3.45,3.9,Plaster);}}}
        for(double x=xa+w/2;x<xe;x+=w){const double y=spring+R*.35;Houses2::hood(b,{x,y,zc},.4,Copper);b.rod({x,y+.6,zc},{x,spring+R-.3,zc},.05,Dark);}
        // Ledges on the shell between the ribs: planted streets with homes, on consoles; the ribs come out as buttresses that stand on the old mill's roof.
        for(int s:{-1,1})for(int i=0;i<bays;++i){const double a=xa+w*i+1.5,e=xa+w*(i+1)-1.5,c=(a+e)/2;const bool slot=(i+(s>0))%2==0&&bays>1;if(e-a<6)continue;for(double t:{.12,.42,.72}){if(slot&&t<.7)continue;const P q=at(t);const double z=zc+s*q.z,out=6.5;const Side f{0,s,z+s*out};slab(b,f,a,e,q.y-.6,q.y,0,out+4,Pave);slab(b,f,a,e,q.y-1.5,q.y-.6,.3,1,Ashlar);fence(b,f,a,e,q.y,.2);for(int g:{-1,1})b.tube({c+g*(e-a)*.38,q.y-7,z-s*.5},{c+g*(e-a)*.38,q.y-2.5,z+s*1.5},{c+g*(e-a)*.38,q.y-.7,z+s*(out-1)},.6,Ashlar);
                if(d.odds(.72)){const P h=f.p(c,q.y,2.6+2.2);house(b,d,h.x,q.y,h.z,f.spin(),e-a-.4,4.4,3.3*(1+int(d.of(0,1.99))),epoch);}else green_(b,d,f.p(c,q.y,2.6),d.of(.7,1.1));b.place(green[2],f.p(c+d.of(-2,2),q.y,0),f.spin(),d.of(.8,1.6),d.of(.5,1.2),1,unsigned(d.next()));}}
        for(int s:{-1,1})for(int i=0;i<=bays;++i){const double x=std::clamp(xa+w*i,xa+1.4,xe-1.4);b.loft(y0,spring+R*.30,{x,zc+s*(W+1.6),1.3,3.4,.3},{x,zc+s*(at(.3).z+2.),1.1,1.6,.3},Plaster);b.loft(y0,y0+2.4,{x,zc+s*(W+1.7),1.7,3.9,.3},{x,zc+s*(W+1.7),1.5,3.7,.3},Ashlar);b.loft(spring+R*.30,spring+R*.30+5,{x,zc+s*(at(.3).z+2.),1.1,1.6,.3},{x,zc+s*(at(.3).z+2.),.2,.3,.05},Copper);}
    }
    // A stepped dome: courses of plaster that step in, every few courses a planted ledge with rooms and people; a lantern at the top.
    void dome(Build& b,Dice& d,double x,double z,double y0,double drum_,double top,double R,int epoch){
        rounds(b,d,x,z,y0,y0+drum_,R-1.6,1,0,Plaster,Ashlar);rounds(b,d,x,z,y0,y0+drum_,R-1.6,-1,0,Plaster,Ashlar);const int n=6;const double s=y0+drum_,H=top-s-9;double low=s,r0=R-1.6;
        for(int i=0;i<n;++i){const double t=double(i+1)/n,r1=(R-1.6)*std::cos(t*1.25),y=s+H*std::sin(t*1.25)/std::sin(1.25);b.drum(x,z,low-.5,y,r0-3.2,r0-3.2,Plaster);b.ring(x,z,low-.5,low+.9,r0,r0,.7,Ashlar);b.ring(x,z,low-.6,low+.05,r0,r0,3.4,Pave);b.ring(x,z,y-1.2,y-.2,r0-2.6,r0-2.6,.8,Ashlar);
            const int m=int(2*M_PI*r0/9);for(int k=0;k<m;++k){const double a=2*M_PI*(k+d.of(-.2,.2))/m,ca=std::cos(a),sa=std::sin(a),spin=std::atan2(-ca,-sa);const double g=d.of(0,1);const P wall{x+ca*(r0-3.15),low+.05,z+sa*(r0-3.15)};if(g<.4)b.place(kit.kit.old.wayside[g<.14?0:g<.26?5:12],wall,spin);else if(g<.62&&y-low>8)b.place(kit.kit.old.oriel[k%2],{wall.x,low+4.5,wall.z},spin);else if(g<.85)green_(b,d,{x+ca*(r0-1.6),low,z+sa*(r0-1.6)},d.of(.5,.9));if(d.odds(.3))b.place(green[2],{x+ca*r0,low+.1,z+sa*r0},spin,d.of(.5,1.2),d.of(.5,1.4),1,unsigned(d.next()));}
            low=y;r0=r1;}
        b.drum(x,z,low-.5,low+1,r0,r0,Ashlar);for(int k=0;k<8;++k){const double a=M_PI*k/4;b.rod({x+std::cos(a)*r0*.7,low+1,z+std::sin(a)*r0*.7},{x+std::cos(a)*r0*.7,top-3,z+std::sin(a)*r0*.7},.6,Plaster);}b.put(Oval,{x,top-3,z},{r0*.95,3,r0*.95},Copper);(void)epoch;
    }
    // Ground round the feet, from hullfeet.mjs (section 2e): quays at the river where no way runs, with a flight down to his steps at 2373.99 m; the new feet go down through the terraces. x, z, half, lowest land, height of the floor.
    void grounds(Build& b,Dice& d){
        // Cut to the ground agent's edges (22 Dec): x0, x1, z0, z1, floor, side of the flight, its foot. One flight each, along the edge, down to his low rows. At (44.2,57.5) his quay reaches the pier; (74.6,0) stands alone in the river.
        struct Quay{double x0,x1,z0,z1,y;int side;double down;};const Quay all[3]={{16.775,32.275,20.458,37.058,-95,1,-98.41},{27.569,44.269,-66.035,-49.335,-93.2,0,0},{49.499,64.499,-37.068,-22.668,-93.8,-1,-97.86}};
        for(const Quay& g:all){const double y=g.y,cx=(g.x0+g.x1)/2,cz=(g.z0+g.z1)/2,hx=(g.x1-g.x0)/2,hz=(g.z1-g.z0)/2;b.loft(-103,y-.5,{cx,cz,hx,hz,.6},{cx,cz,hx,hz,.6},Granite);b.box(g.x0,g.x1,y-.5,y,g.z0,g.z1,Pave);
            for(int s:{-1,1}){if(g.side||s>0)fence(b,{0,s,s<0?g.z0:g.z1},g.x0,g.x1,y,.25);if(g.side||s>0)fence(b,{1,s,s<0?g.x0:g.x1},g.z0+(s==g.side?2.6:0),g.z1,y,.25);}      // no rail where the floor runs on into his quay
            if(g.side){const int n=int(std::ceil((y-g.down)/.17));const double e=g.side<0?g.x0:g.x1,a=std::min(e,e+g.side*2.4),c=std::max(e,e+g.side*2.4);b.box(a,c,-103,y,g.z0+.1,g.z0+2.5,Granite);for(int i=0;i<n;++i)b.box(a,c,-103,y-(y-g.down)*(i+1)/n,g.z0+2.5+.3*i,g.z0+2.8+.3*i,i%6?Ashlar:Pale);}
            for(int s:{-1,1}){const P l{s<0?g.x0+.8:g.x1-.8,y,g.z1-.8};b.rod(l,l+P{0,3.9,0},.08,Dark);Houses2::hood(b,l+P{0,3.8,0},.14,Copper);}
            for(int i=0;i<3;++i)b.place(kit.kit.old.walker[int(d.of(0,7.99))],{d.of(g.x0+1,g.x1-1),y,g.z0+d.of(.7,1.6)},d.of(0,6));}
        b.loft(-92.5,-80,{-52,28,6.7,6.7,.5},{-52,28,6.7,6.7,.5},Granite);b.loft(-92.5,-85,{-19,44,6.15,6.15,.5},{-19,44,6.15,6.15,.5},Granite);       // the two new feet go down through his terraces, solid to 2380 m
    }
    void w_hull2(Build& b,Dice& d,const Plan& plan_){
        // Without the variable: the third design, hull3.inc. 0 to 2 are the older ones on a base, dropped on 22 December.
        const char* which=std::getenv("PERI_CLUSTERS_HULL");
        if(!which||std::atoi(which)==3){w_hull3(b,d,plan_);return;}
        Plan p=plan_;p.pier.push_back({-52,28,6,-79});p.pier.push_back({-19,44,5.5,-88});         // the plan has no pier within 60 m of this corner; free ground found, the plan agent has to confirm
        feetHull={{-52,28,-76,6},{-19,44,-85,6}};
        skins();wheels();const char* pick=std::getenv("PERI_CLUSTERS_HULL");const int form=pick?std::atoi(pick):0;const Bay &f=p.box[0],&k=p.box[5],&l=p.box[6];const double key=24;sure=true;ends=.8;auto others=stand;stand.clear();mill_feet(b,d,p);grounds(b,d);
        std::vector<P> node;for(double x:{-62.,-21.,21.,62.})for(double z:{-44.,0.,44.}){node.push_back({x,key-2,z});stand.push_back({x,z,key,4});}spread(b,p,node,Ashlar,4.6,2);b.box(f.x0(),f.x1(),key-2.4,key,f.z0(),f.z1(),Ashlar);
        // The base grows out of its legs: six groined vaults from leg to leg, no flat underside.
        for(double x:{-41.5,0.,41.5})for(double z:{-22.,22.}){
            const double hx=x==0?21:20.5;
            b.groin(x,z,7,key-2.3,hx,22,hx-3.4,13.2,18.4,13.2,Ashlar);
            b.rod({x,14.2,z},{x,20.4,z},.05,Dark);
            Houses2::hood(b,{x,14,z},.3,Copper);
        }
        // Great ribs: out of the legs, round the edge of the base, up its face.
        const auto taken=[&](double x,int s){
            for(const Bay* q:{&k,&l})if(x>q->x0()-2&&x<q->x1()+2&&(s<0?q->z0()<f.z0()-1:q->z1()>f.z1()+1))return true;
            return false;
        };
        for(int s:{-1,1}){
            const double face_=s<0?f.z0():f.z1();
            for(double x:{-62.,-21.,21.,62.}){
                b.tube({x,5,s*43.},{x,9,face_+s*.6},{x,27,face_+s*.6},2.5,Ashlar);
                if(!taken(x,s))b.loft(26,38.5,{x,face_+s*.6,2.4,2.2,.4},{x,face_+s*.2,2.1,1.7,.4},Ashlar);
            }
        }
        // Every rib of the three halls carries on as a flying arch, over the roof town, down to the edge of the base.
        if(form==0){
            struct Hall{double xa,xe,zc,W,spring,top;};
            for(const Hall& h:{Hall{-70.5,-41,4,45.5,62,88},Hall{-48,-18,8,40,76,123},Hall{-24,51,14,35,92,149}}){
                const int bays=std::max(1,int(std::lround((h.xe-h.xa)/15)));
                for(int i=0;i<=bays;++i)for(int s:{-1,1}){
                    const double x=std::clamp(h.xa+(h.xe-h.xa)/bays*i,h.xa+1.4,h.xe-1.4),face_=s<0?f.z0():f.z1();
                    if(taken(x,s))continue;
                    const double wall=h.zc+s*(h.W+2.5),up=h.spring+(h.top-h.spring)*.12;
                    b.loft(key-1,39,{x,face_+s*.4,1.7,1.6,.3},{x,face_,1.5,1.4,.3},Plaster);
                    b.tube({x,38,face_},{x,up-3,face_-s*1.5},{x,up,wall},1.35,Ashlar);
                }
            }
        }
        // The old mill itself: thick white walls, few and tall openings; its roof is a hill town around the halls.
        grid(11,12,13);mass(b,d,f.x0(),f.x1(),key,37,f.z0(),f.z1(),White_,.72,1,false);for(double z:{f.z0(),f.z1()-8.5})lanes(b,d,f.x0()+3,f.x1()-3,37,z+.6,z+7.9,14,0,1);for(int s:{-1,1}){fence(b,{0,s,s<0?f.z0():f.z1()},f.x0(),f.x1(),37,.1);fence(b,{1,s,s<0?f.x0():f.x1()},f.z0(),f.z1(),37,.1);}
        grid(22,17,18);mass(b,d,f.x0()+8.5,f.x1()-8.5,37,54,f.z0()+8.5,f.z1()-8.5,White_,.7,2);
        // outside stairs from the lower street to the roof, on arches
        for(int e:{-1,1})for(int j=0;j<30;++j){const double x=e*(24+j*1.05),y=37+17*(j+1)/30.;b.box(x-.55,x+.55,j%5?y-.9:37,y,f.z0()+4.6,f.z0()+8.6,j%5?Ashlar:Granite);if(j%5==0)b.rod({x,y,f.z0()+4.7},{x,y+1.1,f.z0()+4.7},.04,Bronze);}
        grid(20,30,42);mass(b,d,k.x0(),k.x1(),k.lo[0],k.hi[0],k.z0(),f.z0()+3,White_,.7,2);mass(b,d,l.x0(),l.x1(),l.lo[0]-27,l.hi[0],l.z0(),l.z1(),White_,.7,3);
        if(form==0){hood(b,d,-70.5,-41,4,45.5,54,62,88,2,false);hood(b,d,-48,-18,8,40,54,76,123,3,false);hood(b,d,-24,51,14,35,54,92,149,4,true);}
        else if(form==1){dome(b,d,12,20,54,44,149,36.5,3);dome(b,d,-50,8,54,12,89,28,2);dome(b,d,-26,44,54,14,96,19,3);for(int s:{-1,1})b.arch(12+0*s,20+s*36.,72,100,17,3.5,13,20,Kit::Rise,Ashlar);}
        else{const double q[6][4]={{-62,14,17,88},{-30,36,15,123},{-30,-6,16,112},{4,42,17,149},{4,2,17,137},{38,22,17.5,146}};for(const auto& s:q){for(int e:{-1,1}){rounds(b,d,s[0],s[1],54,s[3]-10,s[2]-1.6,e,1,Plaster,Ashlar);rounds(b,d,s[0],s[1],54,s[3]-10,s[2]-1.6,e,-1,Plaster,Ashlar);}
                b.ring(s[0],s[1],s[3]-10,s[3]-8.6,s[2],s[2],1.4,Ashlar);for(int j=0;j<10;++j){const double a=2*M_PI*j/10;b.rod({s[0]+std::cos(a)*(s[2]-3),s[3]-10,s[1]+std::sin(a)*(s[2]-3)},{s[0]+std::cos(a)*(s[2]-3),s[3]-3,s[1]+std::sin(a)*(s[2]-3)},.7,Plaster);}b.drum(s[0],s[1],s[3]-3,s[3]-1.6,s[2]-1.5,s[2]-1.5,Ashlar);green_(b,d,{s[0],s[3]-10,s[1]},.85);}
            for(double z:{2.,42.}){b.arch(21,z,84,112,9.,6,7.4,13,Kit::Rise,Plaster);b.arch(-13,z,82,108,11.,6,8.6,13,Kit::Rise,Plaster);}
            const Side s0{0,1,58},s1{0,-1,-14};for(double c:{-13.,21.}){shelves(b,d,s0,c,8,54.1,82,4,3);shelves(b,d,s1,c,8,54.1,82,4,3);}}
        grid(18.5,36,66);ends=-1;sure=false;standHull=stand;stand=others;
    }
