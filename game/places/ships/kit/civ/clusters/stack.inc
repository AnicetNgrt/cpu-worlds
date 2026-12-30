    // STACK: a hill of homes. Each plan body is a stepped mass round an open court: leaning buttresses 11 m apart (50 m scale: the steps, 10 m: the bays, 2 m: floors, parapets, joints),
    // an arch over every bay, houses deep in its shade, planted terraces where the next tier steps back. It stands on five unlike legs.
    void tier(Build& b,Dice& d,double x0,double x1,double z0,double z1,double y,double h,int wall,int trim,int epoch,double full,int phase){
        const double cx=(x0+x1)/2,cz=(z0+z1)/2,least=std::min(x1-x0,z1-z0),D=least>46?17.5:std::max(9.,least/2-3.5);
        const auto slab=[&](double a,double e,double s,double t,double u,double v,int m){b.box(a,e,u,v,s,t,m);};                  // ring floor of four strips, the court stays open
        slab(x0,x1,z0,z0+D,y-1.1,y,Pave);slab(x0,x1,z1-D,z1,y-1.1,y,Pave);slab(x0,x0+D,z0+D,z1-D,y-1.1,y,Pave);slab(x1-D,x1,z0+D,z1-D,y-1.1,y,Pave);under(b,x0+.6,x1-.6,y-.6,z0+.6,z0+D);under(b,x0+.6,x1-.6,y-.6,z1-D,z1-.6);
        for(int k=0;k<4;++k){const bool alongX=k<2;const double len=alongX?x1-x0:z1-z0,mid=alongX?cx:cz;const int m=std::max(2,int(std::lround(len/11.4)));const double w=len/m,turn=alongX?0:M_PI/2,spin=k==0?0:k==1?M_PI:k==2?M_PI/2:-M_PI/2;
            const auto at=[&](double t,double in){return k==0?P{mid+t,0,z0+in}:k==1?P{mid+t,0,z1-in}:k==2?P{x0+in,0,mid+t}:P{x1-in,0,mid+t};};
            for(int i=alongX?0:1;i<=m-(alongX?0:1);++i){const double t=std::clamp(-len/2+w*i,-len/2+1.3,len/2-1.3);const P a=at(t,1.9),e=at(t,3.1);const double s0=1.15,s1=.85;b.loft(y-1.1,y+h-.9,{a.x,a.z,alongX?s0:2.1,alongX?2.1:s0,.25},{e.x,e.z,alongX?s1:1.15,alongX?1.15:s1,.2},wall);
                for(double q:{.02,.34,.67}){const double f=.42+.8*q;const P c=at(t,1.9+1.2*q-.0);b.loft(y+h*q,y+h*q+.22,{c.x,c.z,alongX?s0+.1:2.2-f*.9+.38,alongX?2.2-f*.9+.38:s0+.1,.25},{c.x,c.z,alongX?s0+.1:2.2-f*.9+.38,alongX?2.2-f*.9+.38:s0+.1,.25},trim);}}
            for(int i=0;i<m;++i){const double t=-len/2+w*(i+.5);const P a=at(t,3.0);const double rise=std::min(w/2-.9,h*.36);b.arch(a.x,a.z,y+h-1.-rise-.7,y+h-.9,w/2,.55,w/2-.85,rise,Kit::Round,wall,turn);
                if(!alongX&&(std::abs(t)>len/2-D+w*.3))continue;const double u=d.of(0,1),high=std::min(h-2.6,3.3*(1+int(d.of(.6,4.6)))),deep=std::min(11.,D-5.4);
                if(d.odds(full)&&deep>5){const P c=at(t,4.4+deep/2);house(b,d,c.x,y,c.z,spin,w-1.9,deep,high,epoch);}
                else{const P c=at(t,6.2);b.box(c.x-1.8,c.x+1.8,y,y+.7,c.z-1.8,c.z+1.8,wall);b.bed(c.x-1.6,c.x+1.6,y+.68,c.z-1.6,c.z+1.6,.9,h-2,.5,.7,true);b.place(green[int(d.of(0,1.99))],{c.x,y+.6,c.z},d.of(0,6),.9,std::min(1.3,(h-2)/8),.9);}
                const P r=at(t,1.0);b.place(kit.lib.rail,alongX?P{r.x-w/2+1.2,y,r.z}:P{r.x,y,r.z+w/2-1.2},turn,(w-2.4)/6,1,1);
                if(u<.35){const P g=at(t,.55);b.bed(g.x-(alongX?w*.36:.4),g.x+(alongX?w*.36:.4),y+.75,g.z-(alongX?.4:w*.36),g.z+(alongX?.4:w*.36),.6,9,.6,.8,true);b.box(g.x-(alongX?w*.38:.5),g.x+(alongX?w*.38:.5),y,y+.75,g.z-(alongX?.5:w*.38),g.z+(alongX?.5:w*.38),trim);b.place(green[2],{g.x,y+.7,g.z},spin,w/6.5,.5+.5*d.of(0,1),1,unsigned(d.next()));}
                else if(u<.6){const P g=at(t,.12);b.place(laundry,{g.x,y+h*.42,g.z},turn,(w-2.6)/12.2,1,1);}}
            // the cap of the tier: a deep band with a shadow joint under it
            const P a=at(0,2.9);if(alongX){b.box(x0+1.4,x1-1.4,y+h-.9,y+h-.6,a.z-1.5,a.z+1.5,Dark);b.box(x0+.9,x1-.9,y+h-.6,y+h+.0,a.z-1.9,a.z+1.9,trim);}else{b.box(a.x-1.5,a.x+1.5,y+h-.9,y+h-.6,z0+1.4,z1-1.4,Dark);b.box(a.x-1.9,a.x+1.9,y+h-.6,y+h,z0+.9,z1-.9,trim);}}
        const double sx=cx+(phase%2?1:-1)*((x1-x0)/2-D-4.4);if(least-2*D>7)for(int i=0;i<std::max(1,int(h/8+.5));++i)b.place(flight,{sx,y+8*i,cz},0,1,std::min(1.,h/8),1);
    }
    void w_stack(Build& b,Dice& d,const Plan& p){
        small();const Bay& f=p.box[0];std::vector<P> node;const double s=18;struct L{double x,z,h;int m;};std::vector<L> leg={{f.x-f.hx*.72,f.z-f.hz*.62,6.4,Granite},{f.x+f.hx*.66,f.z-f.hz*.7,4.4,Granite},{f.x-f.hx*.55,f.z+f.hz*.66,5.2,Ashlar},{f.x+f.hx*.74,f.z+f.hz*.52,7.1,Granite},{f.x+f.hx*.05,f.z-f.hz*.1,5.,Brick}};for(const L& l:leg)node.push_back({l.x,s-9,l.z});for(size_t i=0;i<p.pier.size();++i){const Pier& q=p.pier[i];mast(b,d,q.x,q.z,q.foot+1.4,0,q.half*.98,q.half*.84,i%5==3?2:3);b.box(q.x-q.half,q.x+q.half,-1.2,0,q.z-q.half,q.z+q.half,Granite);}spread(b,p,node,Granite,3.8,2);
        for(const L& l:leg){b.flare(l.x,l.z,s-9.5,s-1,l.h*.62,std::min(l.h*2.2,16.),std::min(l.h*2.2,16.),true,l.m);double t=f.hi[0]*.55;b.loft(s-1,t,{l.x,l.z,l.h*.6,l.h*.6,1.2},{l.x,l.z,l.h*.42,l.h*.42,.9},l.m);}
        const int mat[3][2]={{Brick,Granite},{Clay,Ashlar},{Pale,Brick}};
        for(size_t i=0;i<p.box.size();++i){const Bay& q=p.box[i];const double y0=i?q.lo[0]:s,H=q.hi[0]-y0;if(H<9)continue;const int n=std::max(1,int(std::lround(H/19)));double a=q.x0(),e=q.x1(),u=q.z0(),v=q.z1();
            for(int j=0;j<n;++j){const double h=H/n;tier(b,d,a,e,u,v,y0+h*j+.05,h-.1,mat[i%3][0],mat[i%3][1],2+int(i+j)%4,.88,int(i)+j);
                // the next tier steps back, more on the side of the sun and the water, sometimes not at all: the houses there gain a terrace
                double g[4];for(double& w:g)w=d.odds(.28)?0:d.of(3.5,7.5);if(now->vx>0)g[1]+=2.5;else g[0]+=2.5;if(e-a-g[0]-g[1]>30)a+=g[0],e-=g[1];if(v-u-g[2]-g[3]>30)u+=g[2],v-=g[3];}
            const double y=q.hi[0];if(y>p.top()*.55){for(int k=0;k<4;++k){const double x=d.of(a+5,e-5),z=k%2?u+4.5:v-4.5;b.place(k==0?kit.kit.old.mast:k==1?kit.kit.old.tank:k==2?kit.kit.old.roofpod[1]:kit.kit.old.intake,{x,y,z},d.of(0,6));}}}
    }
