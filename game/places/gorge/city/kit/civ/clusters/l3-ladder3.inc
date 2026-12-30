    // LADDER, form 3: TABLES reworked. Unlike quarters, each built at another time by other people, on open squares under vaults; one enormous arch, out of the middle, through both blades; a broad foot that grows into the town.
    // ROUGH FORM. The foot, the wings and the head are larger than section 2e's boxes: not cleared with the plan yet.
    // Round corner towers of a body, with ring galleries and rooms that stick out.
    void rounds(Build& b,Dice& d,double x,double z,double y0,double y1,double R,int sx,int sz,int m,int tr){
        b.drum(x,z,y0,y1,R,R,m);const double out=std::atan2(double(sz),double(sx));
        for(double y=y0+d.of(5,9);y<y1-4;y+=d.of(9,17)){b.ring(x,z,y-.5,y,R+1.5,R+1.5,1.7,tr);for(int i=0;i<4;++i){const double a=out+(-1.05+.7*i);if(!d.odds(.55))continue;const P q{x+std::cos(a)*(R+.05),y+.1,z+std::sin(a)*(R+.05)};const int part=d.odds(.5)?kit.kit.old.oriel[i%2]:kit.kit.old.upper[int(d.of(0,5.99))];b.place(part,q,std::atan2(-std::cos(a),-std::sin(a)));}}
        b.ring(x,z,y1-1.4,y1,R+.8,R+.8,1.2,tr);
    }
    void rounded(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z0,double z1,double R,int m,int mat,int tr,double open,int epoch){
        const double deep=std::min(16.5,(z1-z0)/2-1.4);for(int s:{-1,1})side(b,d,{0,s,s<0?z0:z1},x0+R,x1-R,y0,y1,m,deep,open,epoch);for(int s:{-1,1})side(b,d,{1,s,s<0?x0:x1},z0+R,z1-R,y0,y1,m,deep,.9,epoch);
        for(int s:{-1,1})for(int e:{-1,1})rounds(b,d,s<0?x0+R:x1-R,e<0?z0+R:z1-R,y0,y1,R-1.6,s,e,mat,tr);
        b.box(x0+R,x1-R,y0-1.2,y0,z0+1,z1-1,Cast);b.box(x0+1,x1-1,y0-1.2,y0,z0+R,z1-R,Cast);b.box(x0+R*.4,x1-R*.4,y1-.8,y1,z0+R*.4,z1-R*.4,Pave);roofTown(b,d,x0+R*.6,x1-R*.6,y1,z0+R*.6,z1-R*.6);++decks;
    }
    // A wing of the foot: terraces that step down from the body to the town, each on a tall arch one walks through; houses and trees on top. ux, uz: outwards.
    // Everything that touches the ground comes from a list, never mirrored: the plan says where a leg or a post may stand. Heights above the underside; a post of height NONE has no place and is left out.
    static constexpr double NONE=1e9;
    struct Leg {double x,z,half,ground,topx,topz;};
    struct Wing {double x,z;int ux,uz;double post[3][2];};       // where its middle leaves the body, outwards; ground under the posts, 10, 24 and 36 m out, on the lower and the higher side of its width of 30 m
    struct Foot {std::vector<Leg> leg;std::vector<Wing> wing;std::vector<std::array<double,4>> held;};       // held: corners without a leg (x, z), carried from a pier (x, z)
    static Foot trial2e(){                                         // section 2e, from the plan's ladder-foot.json. In the next section this list comes from a file
        const auto g=[](double v){return v>1e8?NONE:v-2504.1;};
        return {{{-98,-74,13,g(2468.4),-98,-73},{-122,61,13,g(2399.3),-100,68},{53,-79,13,g(2417.6),62,-73}},
            {{-112,-71,-1,0,{{g(2490.7),g(2477.4)},{g(2496.7),g(2482.4)},{g(2501.),g(2486.4)}}},{-112,70,-1,0,{{g(2410.),g(2398.7)},{g(2415.5),g(2404.)},{g(2420.6),g(2408.5)}}},
             {38,-82,0,-1,{{g(2442.),g(2437.3)},{g(2445.6),g(2442.5)},{g(2448.3),g(2445.2)}}},{-46,-82,0,-1,{{NONE,NONE},{g(2477.2),g(2467.9)},{g(2481.),g(2471.5)}}},
             // the tower above (d) and the next one (e): places from towersearch.mjs, clear of lift 6542 and car street 3529
             {114,-2,1,0,{{NONE,NONE},{g(2381.6),g(2375.6)},{g(2379.8),g(2373.5)}}},{-70,82,0,1,{{NONE,g(2378.8)},{g(2379.2),g(2375.3)},{g(2376.4),g(2373.5)}}}},
            {{104,78,69.329,40.83},{104,40,69.329,40.83},{66,78,60.236,40.822},{104,-30,78.972,-20.384},{104,-72,78.972,-20.384}}};}
    void wing(Build& b,Dice& d,const Wing& g,double top){
        const double wide=30,out[4]={0,10,24,38};const bool ax=g.ux!=0;const double spin=ax?(g.ux>0?-M_PI/2:M_PI/2):(g.uz>0?M_PI:0);double high=-1e9;for(double v:g.post[2])if(v<NONE)high=std::max(high,v);const double end=high+13;
        for(int i=0;i<3;++i){const double w=out[i+1]-out[i],m=(out[i]+out[i+1])/2,cx=g.x+g.ux*m,cz=g.z+g.uz*m,y=top+(end-top)*(i+.35)/2.35,r=w/2-1.6,rise=r*1.25,line=y-3-rise;const int wall=i%2?Ashlar:Brick;
            for(int k:{0,1}){const double o=(k?1:-1)*(wide/2-2),px=ax?g.x+g.ux*(out[i+1]-(i==2?2:0)):g.x+o,pz=ax?g.z+o:g.z+g.uz*(out[i+1]-(i==2?2:0)),f=g.post[i][k];
                if(f<NONE){b.loft(f-5,f+1.6,{px,pz,2.4,2.4,.4},{px,pz,2.1,2.1,.4},Granite);b.loft(f+1.6,y-.6,{px,pz,2,2,.35},{px,pz,1.6,1.6,.3},wall);}
                else b.tube({px+(ax?0:-o*.0)-(ax?g.ux*13.:0),top-34,pz-(ax?0:g.uz*13.)},{px,y-16,pz},{px,y-1,pz},1.5,Granite);       // no place for a post: carried from the body
                if(i)b.arch(ax?cx:g.x+o,ax?g.z+o:cz,line,y-.6,w/2,1.6,r,rise,i%2?Kit::Rise:Kit::Round,wall,ax?0:M_PI/2);else b.tube({ax?g.x:g.x+o,y-13,ax?g.z+o:g.z},{ax?g.x+g.ux*2.:g.x+o,y-4,ax?g.z+o:g.z+g.uz*2.},{ax?g.x+g.ux*10.:g.x+o,y-1.5,ax?g.z+o:g.z+g.uz*10.},1.1,Granite);}
            {const double far=out[i+1]-(i==2?2:0),R=wide/2-4,up=8;b.arch(ax?g.x+g.ux*far:g.x,ax?g.z:g.z+g.uz*far,y-2.4-up,y-.6,wide/2-2,1.3,R,up,Kit::Round,wall,ax?M_PI/2:0);}
            const double hx=ax?w/2:wide/2,hz=ax?wide/2:w/2;b.box(cx-hx,cx+hx,y-.6,y,cz-hz,cz+hz,Pave);for(int s:{-1,1}){fence(b,{0,s,s<0?cz-hz:cz+hz},cx-hx,cx+hx,y,.12);fence(b,{1,s,s<0?cx-hx:cx+hx},cz-hz,cz+hz,y,.12);}
            for(int k:{-1,0,1}){const double u=k*wide*.32,X=ax?cx:cx+u,Z=ax?cz+u:cz;if(k==i%3-1){b.box(X-2.2,X+2.2,y,y+.7,Z-2.2,Z+2.2,Ashlar);green_(b,d,{X,y+.65,Z},d.of(1,1.6));continue;}house(b,d,X,y,Z,spin,wide*.3,std::min(9.,w-4.2),3.3*(1+int(d.of(0,3))),1+i%2);}
            b.place(green[2],{ax?cx+g.ux*w/2:cx+wide*.2,y,ax?cz+wide*.2:cz+g.uz*w/2},spin,2,d.of(1,2.2),1,unsigned(d.next()));}
    }
    // The hanging bridge in the great arch: planks on a steel spine, two ropes, hangers, rails, lamps in housings.
    void hanging(Build& b,double xa,double xe,double y,double z){
        const int n=std::max(8,int((xe-xa)/3));const double c=(xa+xe)/2,W=(xe-xa)/2,sag=5,high=17;const auto deck_=[&](double t){return y-sag*(1-t*t);};const auto rope=[&](double t){return y-sag+1.6+(high+sag-1.6)*t*t;};
        for(int i=0;i<n;++i){const double t0=-1+2.*i/n,t1=-1+2.*(i+1)/n,xx0=c+W*t0,xx1=c+W*t1;b.rod({xx0,deck_(t0)-.35,z},{xx1,deck_(t1)-.35,z},.35,Rust);
            Solid& q=b.put(Box,{(xx0+xx1)/2,(deck_(t0)+deck_(t1))/2,z},{(xx1-xx0)/2+.06,.12,1.9},Timber);q.u=P{xx1-xx0,deck_(t1)-deck_(t0),0}.unit();q.w={0,0,1};q.v=q.w.cross(q.u);if(q.v.y<0)q.v=q.v*-1.;
            for(int e:{-1,1}){const double Z=z+e*1.95;b.rod({xx0,rope(t0),Z},{xx1,rope(t1),Z},.14,Dark);b.rod({xx0,deck_(t0)+1.1,Z},{xx1,deck_(t1)+1.1,Z},.035,Bronze);b.rod({xx0,deck_(t0)-.1,Z},{xx0,rope(t0),Z},.035,Dark);if(i%4==2){b.rod({xx0,deck_(t0),Z},{xx0,deck_(t0)+3.4,Z},.05,Dark);Houses2::hood(b,{xx0,deck_(t0)+3.3,Z},.14,Copper);}}}
    }
    // A flying arch in masonry: hewn blocks with open joints over a dark core, thicker at its foot (p0), stepped in width. On top either an open water channel (1) or a stair with handrails (0); plants hang from it here and there.
    void flying(Build& b,Dice& d,P p0,P p1,P p2,double wide,double deep,int m,int trim,int top_){
        const P chord=(p2-p0).unit(),s=P{-chord.z,0,chord.x}.unit();const double sign=s.cross(chord).y>=0?1:-1;const auto at=[&](double t){return p0*((1-t)*(1-t))+p1*(2*t*(1-t))+p2*(t*t);};
        double len=0;for(int i=0;i<40;++i)len+=(at((i+1)/40.)-at(i/40.)).size();const int n=std::max(8,int(len/2.3));
        const auto piece=[&](P c,P u,double l,double h,double w,int mat){Solid& q=b.put(Box,c,{l,h,w},mat);q.u=u;q.w=s;q.v=s.cross(u)*sign;return q.v;};
        for(int i=0;i<n;++i){const double t=(i+.5)/n;const P a=at(double(i)/n),e=at(double(i+1)/n),c=(a+e)*.5,u=(e-a).unit(),up=s.cross(u)*sign;const double l=(e-a).size()/2,h=deep*(1.45-.6*t)/2,w=wide*(1.18-.22*t)/2;
            piece(c,u,l+.12,h-.16,w-.16,Dark);piece(c,u,l-.035,h,w-(i%2?.07:0.),m);                             // core and block: the joint is a real gap of 7 cm
            piece(c+up*(h+.18),u,l+.05,.2,w+.32,trim);piece(c-up*(h*.62),u,l-.03,.22,w+.14,trim);                // coping and a string course low on the side
            if(i%6==3)piece(c,u,.55,h+.2,w+.22,trim);
            const P road=c+up*(h+.38);if(top_==1){for(int k:{-1,1})piece(road+s*(k*(w+.02))+up*.38,u,l+.04,.4,.24,m);if(i%5==2)b.place(green[2],road+s*(w+.3)+up*.6,std::atan2(-s.x,-s.z),d.of(.35,.6),d.of(.4,.9),1,unsigned(d.next()));}
            else{const double slope=std::abs(u.y);if(slope<.8){const int k=std::max(1,int(2*l*slope/.19));for(int j=0;j<k;++j){const P q=a+(e-a)*((j+.5)/k)+up*(h+.38);Solid& r=b.put(Box,q,{l/k+.06,.1,w-.25},trim);const P flat=P{u.x,0,u.z}.unit();r.u=flat;r.v={0,1,0};r.w=s;}}
                for(int k:{-1,1}){const P f=road+s*(k*(w+.1));b.rod(f,f+P{0,1.1,0},.04,Bronze);b.rod(f-u*l+P{0,1.1,0},f+u*l+P{0,1.1,0},.035,Bronze);}}}
    }
    // Arcades round a leaning leg, storey on storey: galleries with shops, stairs and lamps. from[side]: height above the underside where they may begin (-x, +x, -z, +z): over the land, or over the paths and lifts that pass there.
    // room[side]: lowest land of the strip beside it if a terrace with workshops may stand on the ground there, NONE if not.
    void arcades(Build& b,Dice& d,const Leg& l,double base,const double (&from)[4],const double (&room)[4]){
        const double g=l.ground-8;const auto at=[&](double y,double& x,double& z,double& h){const double t=std::clamp((y-g)/(base-g),0.,1.);h=l.half*(1-.30*t)+.5;x=l.x+(l.topx-l.x)*t;z=l.z+(l.topz-l.z)*t;};
        for(int k=0;k<4;++k){const bool ax=k<2;const int s=k%2?1:-1;double y=from[k];const auto plane=[&](double y0,double y1,double& c,double& W){double x,z,h,X,Z,H;at(y0,x,z,h);at(y1,X,Z,H);c=ax?(z+Z)/2:(x+X)/2;W=std::min(h,H)-.6;return s*std::max(s*(ax?x:z)+h,s*(ax?X:Z)+H)+s*2.7;};
            double c,W;
            if(room[k]<NONE){const double face_=plane(y,y+9,c,W),out=face_+s*6.5;const Side f{ax?1:0,s,out};slab(b,f,c-W-2,c+W+2,room[k]-4,y-.5,.4,9.5,Granite);for(double q=room[k]+2;q<y-1.5;q+=2.6)slab(b,f,c-W-2,c+W+2,q,q+.35,.2,.5,Pale);slab(b,f,c-W-2,c+W+2,y-.5,y,0,9.6,Pave);
                const int n=std::max(2,int(2*(W+2)/7));const double w=2*(W+2)/n;for(int i=0;i<n;++i){const double u=c-W-2+w*(i+.5);const P q=f.p(u,0,1.1);b.arch(q.x,q.z,y+3.6,y+7.4,w/2,.7,w/2-.7,2.8,Kit::Round,Ashlar,ax?M_PI/2:0);for(int e:{-1,1})slab(b,f,u+e*w/2-(e>0?.7:0),u+e*w/2+(e>0?0:.7),y,y+3.6,.4,1.8,Ashlar);
                    if(i%2==0){const P h=f.p(u,y+5.6,2.6);Houses2::hood(b,h,.14,Copper);b.rod(h+P{0,.2,0},{h.x,y+7.1,h.z},.03,Dark);}const P r=f.p(u,y,6.7);house(b,d,r.x,y,r.z,f.spin(),w-.2,5.2,6.4,1);if(d.odds(.6))b.place(kit.kit.old.walker[int(d.of(0,7.99))],f.p(u+d.of(-1.5,1.5),y,2.8),d.of(0,6));}
                slab(b,f,c-W-2,c+W+2,y+7.4,y+7.8,0,9.4,Pave);fence(b,f,c-W-2,c+W+2,y+7.8,.2);for(double u=c-W+2;u<c+W-1;u+=7.5){slab(b,f,u-1.4,u+1.4,y+7.8,y+8.5,1.2,4,Ashlar);green_(b,d,f.p(u,y+8.4,2.6),d.of(.6,1.));}y+=7.8;}
            for(int j=0;y+9.5<base-6;++j){const double h=std::min(d.of(10,14),base-6-y)<9.5?9.5:std::min(d.of(10,14),base-6-y),face_=plane(y,y+h,c,W);if(W<4)break;const Side f{ax?1:0,s,face_};slab(b,f,c-W,c+W,y-.5,y,-.3,3.2,Pave);slab(b,f,c-W,c+W,y,y+h-.5,2.4,3.2,Ashlar);
                const int n=j%3==1?3:2;const double w=2*W/n,r=w/2-.9,rise=std::min(r*1.1,h*.4),line=y+h-1.5-rise;const int door=int(d.of(0,n-.01));for(int i=0;i<n;++i){const double u=c-W+w*(i+.5);const P q=f.p(u,0,.6);b.arch(q.x,q.z,line,y+h-.5,w/2,.6,r,rise,j%2?Kit::Rise:Kit::Round,j%2?Ashlar:Lime,ax?M_PI/2:0);for(int e:{-1,1})slab(b,f,u+e*(r+.45)-.45,u+e*(r+.45)+.45,y,line,0,1.2,j%2?Ashlar:Lime);
                    b.place(kit.kit.old.wayside[i==door?0:(i+j)%2?5:12],f.p(u,y+.05,2.36),f.spin());if(h>9)b.place(kit.kit.old.upper[(i+2*j)%6],f.p(u,y+5,2.36),f.spin());if(i==door){const P o=f.p(u,line+rise*.3,1.2);Houses2::hood(b,o,.12,Copper);b.rod(o+P{0,.2,0},{o.x,line+rise-.1,o.z},.03,Dark);}else if(d.odds(.4))b.place(green[2],f.p(u,y+.1,0),f.spin(),.6,d.of(.4,.9),1,unsigned(d.next()));}
                fence(b,f,c-W,c+W,y,-.15);y+=h;}
            {const double f2=plane(y-1,y,c,W);slab(b,{ax?1:0,s,f2},c-W-.4,c+W+.4,y-.5,y+.4,-.5,3.4,Pale);}}
    }
    // The gate at the weir, drawn open: a steel leaf between two stone posts, two toothed rods, gears and hand wheels, a keeper's walkway behind it.
    // Shut in strong wind; the water then runs over a side weir into a down pipe, back to the pumps. x: middle, h: half width of the channel, z: the leaf.
    void weirgate(Build& b,double x,double h,double sill,double z,double wall){
        const double low=sill+1.5,high=sill+3.1,walk=sill+3.5,beam=sill+6.2;
        for(int s:{-1,1}){
            const double c=x+s*(h+1.);
            b.box(c-.6,c+.6,sill-1,beam,z-.7,z+.7,Granite);
            b.box(c-.75,c+.75,beam,beam+.35,z-.85,z+.85,Pale);
            b.box(x+s*(h-.02)-.1,x+s*(h-.02)+.1,sill,beam-.3,z-.16,z+.16,Bronze);
            b.box(x+s*h*.5-.09,x+s*h*.5+.09,high,beam+1.5,z-.09,z+.09,Dark);
            for(int i=0;i<14;++i)b.box(x+s*h*.5-.15,x+s*h*.5+.15,high+.3*i,high+.3*i+.13,z-.14,z-.08,Dark);
            b.rod({x+s*h*.5+.5,beam+.8,z-.12},{x+s*h*.5+.5,beam+.8,z+.12},.62,Rust);
            Houses2::hood(b,{c,beam-.8,z-1.1},.14,Copper);
        }
        b.box(x-h,x+h,low,high,z-.07,z+.07,Rust);
        for(double y:{low+.1,low+.8,high-.1})b.box(x-h,x+h,y-.1,y+.1,z-.2,z+.07,Rust);
        for(int i=-3;i<=3;++i)b.box(x+i*h/3.5-.06,x+i*h/3.5+.06,low,high,z-.18,z+.07,Rust);
        b.box(x-h-1.4,x+h+1.4,beam,beam+.3,z-.35,z+.35,Rust);
        b.rod({x-h*.5-.5,beam+.8,z},{x+h*.5+.5,beam+.8,z},.08,Bronze);
        // walkway between the leaf and the wall, with a hand wheel and steps down
        const double z0=z+.8,z1=std::max(z0+1.4,wall+1.);
        b.box(x-h-1.6,x+h+1.6,walk-.15,walk,z0,z1,Timber);
        for(int s:{-1,1})b.rod({x-h-1.6,walk+1.1,s<0?z0+.05:z1-.05},{x+h+1.6,walk+1.1,s<0?z0+.05:z1-.05},.04,Bronze);
        for(int i=0;i<=6;++i)for(int s:{-1,1}){
            const double u=x-h-1.5+(2*h+3)*i/6;
            b.rod({u,walk,s<0?z0+.05:z1-.05},{u,walk+1.1,s<0?z0+.05:z1-.05},.035,Bronze);
        }
        b.rod({x+h*.5+.5,walk+1.2,z0+.2},{x+h*.5+.5,walk+1.2,z0+.28},.45,Bronze);
        b.rod({x+h*.5+.5,walk+1.2,z0+.24},{x+h*.5+.5,beam+.8,z+.1},.05,Dark);
        for(int i=0;i<18;++i)b.box(x-h-2.5,x-h-1.6,walk-.2*(i+1)-.05,walk-.2*(i+1),z1-.4+.26*i,z1-.1+.26*i,Timber);
        // side weir and down pipe
        b.box(x+h+.1,x+h+1.5,sill+.55,sill+.75,wall+3,wall+5,Copper);
        b.tube({x+h+1.3,sill+.65,wall+4},{x+h+2.1,sill+.65,wall+4},{x+h+2.1,sill-.6,wall+4},.4,Copper);
    }
    // The fall in the east slot: 21 m wide between the two blades, 34 m deep, open to the lake, the main square and the first market. The lip stands 32 m behind the slot's mouth.
    // Behind the water a wall with a tall gate: spray drifts through it onto wet terraces, and people walk from the square in the great arch to the basin.
    void eastFall(Build& b,Dice& d,double floor){
        const double lip=50,wall0=31,wall1=33.6,half=10.9;
        Build f;
        fall(f,0,8,430,430.4,5.5,0,floor,-9,9,-31.5,12);
        // the lip: eight openings of unequal width between seven stone teeth, so the water falls as eight strands. Widths as in falls.py, OPEN
        const double open[8]={.98,.62,.85,1.05,.55,.90,.70,.95},tooth=.2;
        double u=-4;
        for(int i=0;i<7;++i){
            u+=open[i];
            const double tall=1.15+.12*(i*3%4);
            f.box(u,u+tooth,429.3,430.4+tall,5.05,7.1,Granite);
            f.box(u-.03,u+tooth+.03,430.4+tall,430.52+tall,5.0,7.15,Pale);
            u+=tooth;
        }
        b.place(kit.lib.f.add(f.take()),{lip,0,0},-M_PI/2);
        // floor of the tank between the blades, on a deep vault; the lip looks out from under it
        b.box(12,49,428.4,430,-half,half,Granite);
        b.arch(41,0,414,428.4,half,8,half-1.2,11.5,Kit::Pointed,Lime,M_PI/2);
        b.box(48.7,49.3,428.2,429.2,-half,half,Pale);
        // the wall behind the water
        const double line=floor+20,over=floor+34;
        b.arch((wall0+wall1)/2,0,line,over,half,(wall1-wall0)/2,7.6,10,Kit::Pointed,Granite,M_PI/2);
        for(int s:{-1,1})b.box(wall0,wall1,floor-.5,line,s<0?-half:7.6,s<0?-7.6:half,Granite);
        b.box(wall0,wall1,over,428.4,-half,half,Lime);
        const int rows=int((428-over)/8);
        const double h=(428-over)/rows,w=2*half/3;
        for(int j=0;j<rows;++j){
            const double y=over+h*j;
            for(int i=-1;i<=1;++i){
                b.place(plainOf[1][j<5?3:int(d.of(0,2.99))],{wall1,y,w*i},-M_PI/2,w/8,h/8,1,unsigned(d.next()));
                b.place(j%4==1?doorOf[1]:plainOf[1][int(d.of(0,2.99))],{wall0,y,w*i},M_PI/2,w/8,h/8,1,unsigned(d.next()));
                if(j%2==1&&d.odds(.8)){
                    b.box(wall1-.2,wall1+1.1,y-.5,y,w*i-w*.45,w*i+w*.45,Granite);
                    b.place(green[2],{wall1+.9,y,w*i},-M_PI/2,w/5,d.of(.5,1.5),1,unsigned(d.next()));
                }
            }
        }
        // wet terraces: inwards, where the lake wind carries the spray, and two low ones before the mouth. Each has a channel along its lower edge
        const auto terrace=[&](double x0,double x1,double y,int side_,double z){
            b.box(x0,x1,floor-.3,y,-z,z,Pave);
            const double e=side_<0?x1:x0;                      // the edge towards the basin
            for(double o:{0.,1.3})b.box(std::min(e+side_*o,e+side_*(o+.3)),std::max(e+side_*o,e+side_*(o+.3)),y,y+.16,-z,z,Granite);
            for(double u=-z+1.5;u<z-1;u+=d.of(3,5)){
                if(std::abs(u)<2.2)continue;                    // the way through the middle stays open
                b.place(green[2],{e+side_*d.of(2.4,3.6),y,u},d.of(0,6),d.of(.5,1.1),d.of(.5,1.2),1,unsigned(d.next()));
            }
        };
        terrace(24.2,30.8,floor+.3,-1,7.4);
        terrace(17.4,24.2,floor+.6,-1,9.5);
        terrace(10.6,17.4,floor+.9,-1,9.5);
        terrace(83.2,86.2,floor+.3,1,9.5);
        terrace(86.2,89.2,floor+.6,1,9.5);
        for(int s:{-1,1})for(double x:{13.,27.5}){
            b.rod({x,floor,s*6.8},{x,floor+4.4,s*6.8},.07,Dark);
            Houses2::hood(b,{x,floor+4.3,s*6.8},.14,Copper);
        }
    }
    // LADDER's waterfall, building side only: tank, channel, lip, basin, lamps. No water is drawn: the world's own water starts at the lip. The numbers are those of falls.py and civ/works/falls.json.
    // x: middle, w: width of the lip, floor: the square, sill: the lip, wall: face of the blade, lip: z of the edge (towards -z), y: floor of the basin, then its water surface's outline.
    void fall(Build& b,double x,double w,double floor,double sill,double wall,double lip,double y,double x0,double x1,double z0,double z1){
        const double h=w/2,back=wall+23;b.box(x-h-.8,x+h+.8,sill-1,sill,lip,back,Granite);for(int s:{-1,1})b.box(x+s*(h+.4)-.4,x+s*(h+.4)+.4,sill,sill+1.1,lip+.5,back,Ashlar);        // channel
        for(int s:{-1,1})b.tube({x+s*(h-.6),sill-12,wall+.6},{x+s*(h-.6),sill-4,wall-1.2},{x+s*(h-.6),sill-1,lip+1},.8,Pale);
        const double t1=back+8;b.box(x-h-3,x+h+3,floor,floor+.5,back,t1,Granite);for(int s:{-1,1})b.box(x+s*(h+2.6)-.4,x+s*(h+2.6)+.4,floor+.5,floor+2.8,back,t1,Ashlar);b.box(x-h-2.2,x+h+2.2,floor+.5,floor+2.8,t1-.8,t1,Ashlar);for(int s:{-1,1})b.box(s<0?x-h-2.2:x+h,s<0?x-h:x+h+2.2,floor+.5,floor+2.8,back,back+.8,Ashlar);       // tank, open to the channel
        for(double o:{-3.,-1.,1.,3.}){b.rod({x+o,floor-.5,t1+.9},{x+o,floor+3.4,t1+.9},.42,Copper);b.tube({x+o,floor+3.4,t1+.9},{x+o,floor+4.2,t1+.7},{x+o,floor+3.1,t1-1.6},.42,Copper);}      // risers from the pumps
        b.box(x-h-2.4,x+h+2.4,sill+1.1,sill+1.35,wall+9,wall+12,Timber);for(double q:{wall+9.1,wall+11.9})for(int s:{-1,0,1})b.rod({x+s*(h+2.2),sill+1.35,q},{x+s*(h+2.2),sill+2.45,q},.05,Bronze);for(double q:{wall+9.1,wall+11.9})b.rod({x-h-2.2,sill+2.45,q},{x+h+2.2,sill+2.45,q},.04,Bronze);        // footbridge over the channel
        weirgate(b,x,h,sill,lip+2.6,wall);
        b.box(x0-1.4,x1+1.4,y,y+.3,z0-1.4,z1+1.4,Granite);for(int s:{-1,1}){const double q=s<0?x0-1.4:x1,u=s<0?z0-1.4:z1;b.box(q,q+1.4,y+.3,y+1.9,z0-1.4,z1+1.4,Ashlar);b.box(x0,x1,y+.3,y+1.9,u,u+1.4,Ashlar);b.box(q-.12,q+1.52,y+1.9,y+2.05,z0-1.5,z1+1.5,Pale);b.box(x0,x1,y+1.9,y+2.05,u-.12,u+1.52,Pale);}      // basin; water stands 1.3 m over the floor
        for(int i=0;i<9;++i){const double q=x-6+1.5*i;b.box(q,q+1.2,y+.3,y+.7+.25*(i*5%3),-13+(i*7%5),-9+(i*7%5),Granite);}
        // housings of the four narrow beams at the corners (values: falls.json, light agent); the light itself is not a kit lamp
        for(int s:{-1,1})for(int e:{-1,1}){const P q{s<0?x0-1.2:x1+1.2,y+3.6,e<0?z0-1.5:z1+1.5},v=(P{x,200,-10}-q).unit();b.rod({q.x,y+2,q.z-e*.35},{q.x,y+3.3,q.z-e*.1},.09,Dark);b.rod(q-v*.55,q-v*.06,.26,Copper);b.rod(q-v*.1,q+v*.12,.31,Dark);}
        for(int s:{-1,1}){const P q{s<0?x0-1.2:x1+1.2,y+2.05,(z0+z1)/2-2};b.rod(q,q+P{0,1.7,0},.06,Dark);Houses2::hood(b,q+P{0,1.6,0},.14,Copper);}
    }
    // A buttress of the foot: a gate tower on four posts, 40 m of air under its arches so that lanes and houses stay, and two flying arches from it to the body. g: a wing's posts, 24 and 36 m out.
    void buttress(Build& b,Dice& d,const Wing& g,double top,double land,double back){
        const bool ax=g.ux!=0;const double o0=21,o1=40,W=15;const auto at=[&](double o,double y,double u){return ax?P{g.x+g.ux*o,y,g.z+u}:P{g.x+u,y,g.z+g.uz*o};};double high=-1e9;for(int i:{1,2})for(double v:g.post[i])if(v<NONE)high=std::max(high,v);const double line=high+30,sole=line+14;
        for(int i:{1,2})for(int k:{0,1}){const double f=g.post[i][k];if(f>=NONE)continue;const P q=at(i==1?24:36,0,(k?1:-1)*13);feet.push_back({q.x,q.z,f,2.5});b.loft(f-6,f+2,{q.x,q.z,2.7,2.7,.5},{q.x,q.z,2.3,2.3,.5},Granite);b.loft(f+2,line,{q.x,q.z,2,2,.4},{q.x,q.z,2,2,.4},Lime);for(double y=f+12;y<line-3;y+=11)b.loft(y,y+.8,{q.x,q.z,2.25,2.25,.4},{q.x,q.z,2.25,2.25,.4},Pale);}
        for(double o:{24.,36.}){const P q=at(o,0,0);b.arch(q.x,q.z,line,sole,W,3,11,12.5,Kit::Rise,Lime,ax?M_PI/2:0);}for(int k:{-1,1}){const P q=at(30.5,0,k*13.);b.arch(q.x,q.z,line,sole,9.5,2,4,7,Kit::Rise,Lime,ax?0:M_PI/2);}
        const P a=at(o0,0,-W),c=at(o1,0,W);const double x0=std::min(a.x,c.x),x1=std::max(a.x,c.x),z0=std::min(a.z,c.z),z1=std::max(a.z,c.z);grid(15,34,48);mass(b,d,x0,x1,sole,top,z0,z1,1,0,2,true);
        for(int k:{-1,1}){const P big=at((o0+o1)/2,top,k*(W-4));green_(b,d,big,2.2);}
        // The town climbs onto the posts: small houses on brackets, one above the other round each post, fewer and smaller higher up, ladders of steps between them.
        Dice t_(mixKey(g.x,g.z,top,now->dice()));
        for(int i:{1,2})for(int k:{0,1}){
            const double f_=g.post[i][k];
            if(f_>=NONE)continue;
            const P q=at(i==1?24:36,0,(k?1:-1)*13);
            int turn_=int(t_.of(0,3.99));
            const double end=f_+(line-f_)*t_.of(.55,.85);
            double before=0;
            P last{0,0,0};
            for(double y=f_+9;y<end;){
                static const double ux[4]={0,1,0,-1},uz[4]={-1,0,1,0},sp[4]={0,-M_PI/2,M_PI,M_PI/2};      // the front looks away from the post
                const double w=t_.of(4.8,6.8),D=4.4,out=2+D/2+.15;
                const P c{q.x+ux[turn_]*out,y,q.z+uz[turn_]*out};
                const bool ns=turn_%2==0;
                b.box(c.x-(ns?w/2+.5:D/2+.1),c.x+(ns?w/2+.5:D/2+.1),y-.35,y,c.z-(ns?D/2+.1:w/2+.5),c.z+(ns?D/2+.1:w/2+.5),Timber);
                for(double s:{-.38,.38}){
                    const P foot{q.x+ux[turn_]*1.9+(ns?s*w*.6:0),y-3.4,q.z+uz[turn_]*1.9+(ns?0:s*w*.6)},tip{c.x+ux[turn_]*D*.4+(ns?s*w:0),y-.3,c.z+uz[turn_]*D*.4+(ns?0:s*w)};
                    b.rod(foot,tip,.16,Timber);
                }
                slotHouse(b,c.x,y,c.z,sp[turn_],w,D-.6,3.3*(t_.odds(.4)?2:1),1+int(t_.of(0,2.99)));
                const P l{c.x+ux[turn_]*(D/2+.3),y+2.5,c.z+uz[turn_]*(D/2+.3)};
                Houses2::hood(b,l,.12,Copper);
                b.rod(l+P{0,.1,0},l-P{ux[turn_]*.7,-.3,uz[turn_]*.7},.02,Dark);
                if(before>0){                                       // steep steps round the corner from the last house to this one
                    const P a=last+P{0,.1,0},e{c.x-(ns?w/2*(ux[(turn_+3)%4]):0),y,c.z-(ns?0:w/2*(uz[(turn_+3)%4]))},mid{(a.x+e.x)/2,(a.y+e.y)/2,(a.z+e.z)/2};
                    const P push=P{mid.x-q.x,0,mid.z-q.z}.unit()*1.2,m_=mid+push;
                    for(const auto& leg:{std::array<P,2>{a,m_},std::array<P,2>{m_,e}}){
                        const int n=std::max(2,int((leg[1].y-leg[0].y)/.24));
                        for(int j=0;j<=n;++j){
                            const P s=leg[0]+(leg[1]-leg[0])*(double(j)/n);
                            b.box(s.x-.42,s.x+.42,s.y-.05,s.y,s.z-.42,s.z+.42,Timber);
                        }
                        b.rod(leg[0]+P{0,.95,0},leg[1]+P{0,.95,0},.025,Dark);
                    }
                }
                last=c+P{ux[turn_]*.0,0,uz[turn_]*.0};
                before=y;
                turn_=(turn_+1)%4;
                y+=t_.of(5.2,7.5)*(1+.7*(y-f_)/(line-f_));
            }
        }
        // flying arches, upper one steeper, joined by posts; back: how far behind the foot's face the body stands at that height
        for(int k:{-1,1})for(int j:{0,1}){const double lift=j*24;const P p0=at(o0+2,top-26+lift*.75,k*9.),p2=at(-back,land-30+lift,k*9.),p1=at((o0-back)*.62,land-31+lift,k*9.);flying(b,d,p0,p1,p2,j?3.4:4.4,j?3.2:4.6,j?Lime:Ashlar,j?Pale:Granite,j);if(j)for(double t:{.25,.5,.75}){const auto q=[&](double L0,double L2,double L1){return at((1-t)*(1-t)*(o0+2)+2*t*(1-t)*(o0-back)*.62+t*t*-back,(1-t)*(1-t)*L0+2*t*(1-t)*L1+t*t*L2,k*9.);};b.rod(q(top-26,land-30,land-31),q(top-8,land-6,land-7),.8,Lime);}}
    }
    // Second rank: pinnacles on the shoulder of the town hall, with a flying arch to the piers of the great arch.
    void pinnacle(Build& b,Dice& d,double x,double z,double y,double tall,P to){for(int i=0;i<3;++i){const double a=y+tall*i/3,h=5.2-1.1*i;b.loft(a,a+tall/3,{x,z,h,h,1},{x,z,h-.8,h-.8,1},Lime);b.loft(a+tall/3-1,a+tall/3,{x,z,h-.1,h-.1,1},{x,z,h-.1,h-.1,1},Pale);}b.loft(y+tall,y+tall+13,{x,z,2.2,2.2,.6},{x,z,.35,.35,.1},Copper);
        for(double s:{0.,-26.})flying(b,d,{x,y+tall*.80+s*.7,z},{x+(to.x-x)*.55,to.y-3+s,z+(to.z-z)*.55},{to.x,to.y+s,to.z},s<0?2.6:3.2,s<0?2.6:3.4,Lime,s<0?Granite:Pale,s<0?0:1);}
    void grid(double bay,double lo,double hi){bayW=bay;tierA=lo;tierB=hi;}
    // The inside of the great arch: large set stones with open joints, fields where water seeps through and darkens them, one field mended in brick, brackets that once carried the centering.
    // The curve is the one of gate(): a parabola, half width r at `line`, `rise` high.
    void archStones(Build& b,Dice& d,double xa,double xe,double y0,double y1,double z0,double z1,double over){
        const double half=(xe-xa)/2,c=(xa+xe)/2,r=half-.6,rise=std::min(r*1.35,(y1-y0)*.6),line=y1-over-rise;
        const int fields=std::max(1,int(std::lround((z1-z0)/5.2))),n=38;
        const double w=(z1-z0)/fields;
        const int mended=int(d.of(1,fields-1)),from=int(d.of(5,12));
        for(int f=0;f<fields;++f){
            const bool wet=d.odds(.3);
            const int side_=d.odds(.5)?1:-1,runs=int(d.of(8,19));
            const double z=z0+w*(f+.5);
            for(int i=0;i<n;++i){
                const double u0=-r*std::cos(M_PI*i/n),u1=-r*std::cos(M_PI*(i+1)/n);
                const P p{c+u0,line+rise*(1-u0*u0/(r*r)),z},q{c+u1,line+rise*(1-u1*u1/(r*r)),z};
                const P t=(q-p).unit(),in{t.y,-t.x,0};
                const double out=d.of(.05,.34);
                const int from_foot=side_<0?i:n-1-i;
                const bool brick=f==mended&&i>=from&&i<from+4,dark=wet&&from_foot<runs&&d.odds(.86);
                Solid& k=b.put(Box,(p+q)*.5+in*(out-.4),{(q-p).size()/2-.05,.4,w/2-.05},brick?int(Brick):dark?int(Cast):d.odds(.16)&&!repairs()?int(Pale):int(Lime));
                k.u=t;
                k.v=in*-1;
                k.w=t.cross(in*-1);
            }
            for(int e:{-1,1}){
                const double x=c+e*half;
                b.loft(line-3.4,line-1.6,{x-e*.1,z,.3,.5,.05},{x-e*.55,z,.75,.62,.05},Pale);
                b.box(std::min(x-e*1.35,x+e*.2),std::max(x-e*1.35,x+e*.2),line-1.6,line-1.1,z-.75,z+.75,Lime);
            }
        }
    }
    // An open stair tower beside the great arch, with a lift shaft: 4 m a storey, so its height can be read from far. x0: its back, it opens to +x.
    void stairTower(Build& b,double x0,double y0,int storeys){
        const double h=4,riser=h/24,tread=.29,za=-3.1,ze=za-12*tread,D=9.4,W=8.9;
        Build s;
        s.box(0,D,-.3,0,za,3.3,Pave);
        s.box(.6,4.7,h/2-.28,h/2,-W,ze,Pave);
        for(int i=0;i<12;++i)for(int q=0;q<3;++q){
            const double a=2.9+1.6*q/3,e=1.0+1.6*q/3,low=q==1?.012:0;
            s.box(a,a+1.6/3,riser*(i+1)-.2,riser*(i+1)-low,za-tread*(i+1)-.02,za-tread*i,Pave);
            s.box(e,e+1.6/3,h/2+riser*(i+1)-.2,h/2+riser*(i+1)-low,ze+tread*i,ze+tread*(i+1)+.02,Pave);
        }
        for(double x:{3.1,4.3})s.rod({x,-.1,za},{x,h/2-.3,ze},.13,Lime);
        for(double x:{1.2,2.4})s.rod({x,h/2-.2,ze},{x,h-.3,za},.13,Lime);
        for(double x:{4.56,2.75}){
            s.rod({x,riser+.95,za},{x,h/2+.95,ze},.035,Timber);
            for(int i=0;i<12;i+=2)s.rod({x,riser*(i+1)-.1,za-tread*(i+.5)},{x,riser*(i+1)+.97,za-tread*(i+.5)},.015,Dark);
        }
        s.rod({2.65,h/2+riser+.95,ze},{2.65,h+.95,za},.035,Timber);
        for(int i=0;i<12;i+=2)s.rod({2.65,h/2+riser*(i+1)-.1,ze+tread*(i+.5)},{2.65,h/2+riser*(i+1)+.97,ze+tread*(i+.5)},.015,Dark);
        s.box(4.75,D-.4,0,1.05,za-.1,za+.02,Lime);
        s.box(.6,4.7,h/2,h/2+1.05,-W-.02,-W+.1,Lime);
        s.box(4.58,4.7,h/2,h/2+1.05,-W,ze-.02,Lime);
        s.box(.9,D-.5,0,1.05,3.2,3.32,Lime);
        s.box(3.6,5.6,1.05,2.1,3.22,3.3,Timber);
        const double bay[3][2]={{-W+.5,za-.35},{za+.35,2.95},{3.65,W-.5}};
        for(const auto& q:bay)s.arch(D-.45,(q[0]+q[1])/2,h-1.3,h-.3,(q[1]-q[0])/2+.02,.35,(q[1]-q[0])/2-.02,.85,Kit::Rise,Lime,M_PI/2);
        for(double z:{-W+.1,za-.05,3.3,W-.1})for(double x:{.3,D-.45}){
            s.box(x-.35,x+.4,-.02,h+.02,z-.42,z+.42,Lime);
            s.box(x-.42,x+.5,-.35,0,z-.5,z+.5,Pale);
        }
        const int plain=kit.lib.f.add(s.take());
        s.box(D-.75,D-.55,0,1.05,za,3.3,Lime);                      // parapet towards the arch; the lowest storey is open there
        const int parapet=kit.lib.f.add(s.take());
        for(int k=0;k<storeys;++k){
            const double y=y0+h*k;
            b.place(plain,{x0,y,0},0);
            if(k)b.place(parapet,{x0,y,0},0);
            if(k%3==0){
                Houses2::hood(b,{x0+5,y+2.9,0},.14,Copper);
                b.rod({x0+5,y+3,0},{x0+5,y+h-.3,0},.03,Dark);
            }
        }
        const double top=y0+h*storeys;
        b.box(x0,x0+D,top-.3,top,za,3.3,Pave);
        b.place(parapet,{x0,top,0},0);
        b.box(x0+2.7,x0+D-.4,top,top+1.05,za-.1,za+.02,Lime);
        for(double z:{-W+.1,za-.05,3.3,W-.1})for(double x:{.3,D-.45})b.box(x0+x-.35,x0+x+.4,top,top+4.4,z-.42,z+.42,Lime);
        b.box(x0-.4,x0+D+.4,top+4.4,top+4.8,-W-.5,W+.5,Pale);
        b.loft(top+4.8,top+9,{x0+D/2,0,D/2,W-.2,.3},{x0+D/2,0,.4,W*.45,.1},Copper);
        // lift: guides, ropes, one car at the bottom and one high up
        for(double x:{2.2,7.})for(double z:{4.2,8.2})b.rod({x0+x,y0,z},{x0+x,top+4.4,z},.09,Dark);
        b.box(x0+.5,x0+D-.6,top+3.7,top+4.3,5.8,6.6,Dark);
        for(int i:{0,1}){
            const double y=y0+(i?h*std::floor(storeys*.62):0),a=i?4.75:2.35,e=a+2.1;
            b.box(x0+a,x0+e,y,y+.18,4.3,8.1,Timber);
            for(double x:{a+.05,e-.05})for(double z:{4.4,8.})b.rod({x0+x,y+.1,z},{x0+x,y+2.6,z},.05,Bronze);
            for(double x:{a+.05,e-.05})b.box(x0+x-.03,x0+x+.03,y+.18,y+1.1,4.4,8.,Timber);
            b.box(x0+a,x0+e,y+2.6,y+2.75,4.3,8.1,Copper);
            b.rod({x0+(a+e)/2,y+2.7,6.2},{x0+(a+e)/2,top+3.8,6.2},.03,Dark);
        }
    }
    void w_ladder3(Build& b,Dice& d,const Plan& p){
        skins();const Bay &t=p.box[1],&s=p.box[2],&k=p.box[3];const double tz0=t.z0(),tz1=t.z1(),sz0=s.z0(),sz1=s.z1(),X=112,Z=86,base=34;
        // The plan's piers, four corner legs, arches between them, eight wings: the foot grows out of the town.
        for(size_t i=0;i<p.pier.size();++i)cleft(b,d,p.pier[i],int(i));
        const Foot foot=trial2e();
        for(const Leg& l:foot.leg){const double g=l.ground-8;feet.push_back({l.x,l.z,l.ground,l.half});const auto at=[&](double t,double more){const double h=l.half*(1-.30*t)+more;return Sec{l.x+(l.topx-l.x)*t,l.z+(l.topz-l.z)*t,h,h,2.5};};for(int i=0;i<4;++i){const double t=i/4.,u=(i+1)/4.;b.loft(g+(base-g)*t,g+(base-g)*u,at(t,0),at(u,0),Granite);b.loft(g+(base-g)*u-1.2,g+(base-g)*u,at(u,.5),at(u,.5),Pale);}}
        // Where they begin comes from the land and the ways round each leg (towersearch.mjs legs, section 2e): 0.3 m over the land, or 5 m over the highest path, stair or lift top there.
        {const auto g=[](double v){return v-2504.1;};const double fa[4]={g(2494),g(2494),g(2497),g(2497)},fb[4]={g(2425.7),g(2427),g(2426.7),g(2409.4)},fc[4]={g(2446),g(2430.5),g(2446.2),g(2430.5)};const double none[4]={NONE,NONE,NONE,NONE},rb[4]={g(2409.1),NONE,NONE,g(2395.5)};
            arcades(b,d,foot.leg[0],base,fa,none);arcades(b,d,foot.leg[1],base,fb,rb);arcades(b,d,foot.leg[2],base,fc,none);}
        for(double x:{-60.,-20.,20.,60.})for(double z:{-36.,8.,40.}){Houses2::hood(b,{x,base-16,z},.34,Copper);b.rod({x,base-15.5,z},{x,base-2.7,z},.05,Dark);}       // large lamps on rods under the town hall
        b.arch(-18,-73,-14,base-2.4,72,8,70,42,Kit::Rise,Granite);b.arch(-99,-2.5,-14,base-2.4,63,8,61,42,Kit::Rise,Granite,M_PI/2);
        // The corner over the river has no leg: ribs fan out from the plan's own piers.
        for(const auto& h:foot.held)for(double o:{-2.4,2.4})b.tube({h[2]+o*.5,-22,h[3]+o*.5},{h[2]+(h[0]-h[2])*.35+o,14,h[3]+(h[1]-h[3])*.35-o},{h[0]+o*.6,base-2,h[1]-o*.6},2.6,Granite);
        // right under the legs of the town hall's vaults
        std::vector<P> node;for(double x:{-67.2,-22.4,22.4,67.2})for(double z:{-43.,0.,43.})node.push_back({x,base-3,z});sure=true;spread(b,p,node,Granite,5.2,2);
        b.box(-X,X,base-2.6,base,-Z,Z,Cast);
        // No flat underside: deep vaults between the piers, shallow ones with hanging bosses towards the edge.
        for(double x:{-89.6,-44.8,0.,44.8,89.6})for(double z:{-64.5,-21.5,21.5,64.5}){
            const bool inner=std::abs(x)<50&&std::abs(z)<30;
            const double line=inner?base-19:base-11,rise=inner?15.6:7.8;
            b.groin(x,z,line,base-2.5,22.4,21.5,19.4,rise,18.5,rise,Lime);
        }
        // Ribs from the piers out to the edge: they carry the legs that stand on it.
        for(double x:{-67.2,-22.4,22.4,67.2})for(int s:{-1,1}){
            const Pier* q=&p.pier[0];
            for(const Pier& o:p.pier)if(std::hypot(o.x-x,o.z-s*70.)<std::hypot(q->x-x,q->z-s*70.))q=&o;
            b.tube({q->x,-3,q->z},{(q->x+x)/2,12,q->z*.35+s*83.*.65},{x,base-2,s*82.},2.8,Granite);
        }
        for(double x:{-67.2,-22.4,22.4,67.2})for(double z:{-43.,0.,43.}){
            for(int i=0;i<3;++i){
                const double a=2.9-.8*(i+1),e=2.9-.8*i,y=base-19-1.4*i;
                b.loft(y-1.4,y,{x,z,a,a,a*.25},{x,z,e,e,e*.2},Lime);
            }
        }
        for(const Wing& g:foot.wing)buttress(b,d,g,82+(g.x*7+g.z*3>0?-9:6),146,g.x>112?21:g.ux?19:13);
        for(int e:{-1,1}){for(double z:{-60.,60.})pinnacle(b,d,e*103.,z,112,62,{e<0?-80.:82.,232,z*.95});for(double x:{-64.,57.})pinnacle(b,d,x,e*78.,112,66,{x,238,e*65.});}
        // 1. Broad and low, brick, the oldest: a vaulted town hall, wide bays, hill towns on its shoulders.
        square(b,d,-X,X,base,84,-Z,Z,0,5,4,7,.55);grid(27,24,30);kept_free={{-95,92,-60,60}};mass(b,d,-X,X,84,112,-Z,Z,3,.85,1);kept_free.clear();      // no roof town where the next body stands
        grid(15,40,52);mass(b,d,-93,90,112,158,-69,69,4,.8,1,false);for(int e:{-1,1}){fence(b,{0,e,e*69.},-93,90,158,.1);fence(b,{1,e,e<0?-93.:90.},-69,69,158,.1);}      // its roof is the square inside the arch, built once, by lanes() below
        // Bearing walls inside the town hall, right under the piers of the great arch, on legs of their own in the vaults.
        for(double z:{-61.,-15.,15.,61.})for(int e:{-1,1}){const double a=e<0?-79:31,c=e<0?-47:81;b.box(a,c,83,158,z-3,z+3,Granite);for(double x:{a+7,c-7}){b.loft(base,83,{x,z,7,6,1},{x,z,6,5,1},Granite);stand.push_back({x,z,base,5});}}
        // 2. The great arch, out of the middle: 76 m wide, 234 m high. Its piers have hardly any bays outside; the town lives on their inner faces and looks at itself across the gap.
        const double A=-46,E=30,y0=158,y1=392;for(const Bay* q:{&t,&s}){const double a=q->z0(),e=q->z1();const std::vector<double> legs=q==&t?std::vector<double>{-57.5,35.5}:std::vector<double>{73.5};ends=.95;carryHalf=13;carry=legs;mixed=true;grid(33,70,95);mass(b,d,-80,A,y0,y1,a,e,1,.05,2,false);grid(23,52,84);mass(b,d,E,82,y0,y1,a,e,1,.16,2,false);mixed=false;ends=-1;gate(b,A,E,y0,y1,a,e,1,13);
            archStones(b,d,A,E,y0,y1,a+.6,e-.6,13);
            // 3. A trading storey across the arch: low, many narrow bays, brick. The legs of the first square go through it.
            carry=q==&t?std::vector<double>{-57.5,-11,35.5}:std::vector<double>{-23.5,25,73.5};grid(11.5,19,21);mass(b,d,-82,84,y1,430,a,e,3,.85,3);carry.clear();}
        kept_free={{8,92,-11,11}};
        eastFall(b,d,y0);
        // The other slot, to the west: stairs and lift from the square in the arch to the first open square, 272 m higher.
        stairTower(b,-52,y0,68);
        lanes(b,d,A+3,E-3,y0,sz0+3,tz1-3,80,.34,2);kept_free.clear();hanging(b,A+.5,E-.5,252,-44);hanging(b,A+.5,E-.5,318,tz1-9);
        // 4. First open square, 62 m high, at one height in both blades.
        const double o1=492,o2=692;kept_free={{-49,-44.5,-20,24}};square(b,d,-64,42,430,o1,tz0+2,tz1-2,1,2,1,13,.3);kept_free.clear();b.box(-49.2,-44.3,429.55,430,3,tz0+3.2,Pave);
        for(double x:{-49.1,-44.4})b.box(x-.12,x+.12,430,431.05,3.4,tz0+2.6,Lime);
        square(b,d,-30,80,430,o1,sz0+2,sz1-2,1,2,1,13,.3);
        // 5. High blade: one run of deep niches over the whole height. Low blade: steps with gardens.
        // The waist: the high blade is narrowest here. The low blade is shifted out towards the river, so its garden steps show beside it.
        carry={-52,30};carryHalf=10;grid(25,125,140);mass(b,d,-70,48,o1,628,tz0,tz1,1,.92,4);carry.clear();carryHalf=8;
        for(double z:{sz0+7,(sz0+sz1)/2,sz1-7})for(int j:{-1,1})b.tube({79,o1-34,z+j*3.},{82,o1-10,z+j*3.},{103,o1-.6,z+j*4.},2.1,Pale);
        const double st[5]={o1,540,592,640,677},sa[4]={-34,-34,-10,14},se[4]={108,90,90,66};for(int i=0;i<4;++i){grid(i%2?19:14,22+6*i,30+6*i);const double in=i>1?6:0;mass(b,d,sa[i],se[i],st[i],st[i+1],sz0+in,sz1-in*.4,4,.82,3+i%2);}
        grid(16,20,30);mass(b,d,k.x0(),k.x1(),o1+2,528,sz1-2,tz0+2,2,.6,3);
        // 6. Second open square, then the head: widest and heaviest, round towers at its corners, on ribs that lean out.
        const double hx0=-104,hx1=72,hz0=6,hz1=75;square(b,d,-62,40,628,o2,tz0+2,tz1-2,1,1,1,20,.35);        // two enormous piers and one wide vault instead of many thin legs
        for(double x=-58;x<40;x+=12.3){b.tube({x,o2-24,tz1-4},{x,o2-8,tz1-3},{x,o2-.4,hz1-1.5},1.3,Pale);b.tube({x,o2-18,tz0+4},{x,o2-7,tz0+3},{x,o2-.4,hz0+1.5},1.1,Pale);}
        for(double z:{tz0+8,(tz0+tz1)/2,tz1-8})for(int e:{-1,1})for(int j:{-1,1})b.tube({e<0?-58.:36.,o2-44,z+j*4.},{e<0?-64.:42.,o2-12,z+j*4.},{e<0?hx0+4:hx1-4,o2-.6,z+j*5.},2.6,Pale);
        grid(21,44,60);rounded(b,d,hx0,hx1,o2,784,hz0,hz1,15,1,Lime,Copper,.8,5);grid(13,24,30);mass(b,d,-60,16,784,806,hz0+16,hz1-16,1,.7,5);
        grid(18.5,36,66);sure=false;
    }
