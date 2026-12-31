#pragma once
// In peri::geo::loft. A gravity-driven, channelized basaltic current
// over the same geodesic terrain as player contact. SI units throughout.
struct Artery {
    static constexpr int maxStations=23;
    static constexpr double gravity=11.35,density=2580.,heatCapacity=1225.;
    static constexpr double stefan=5.670374419e-8,emissivity=.954,conductivity=1.74;
    static constexpr int pieces=12,substeps=2;
    struct Station {
        double bank[pieces+1]{},toe=1;
        D point{},along{},side{};
        double s=0,z=0,slope=0,grade=0,drop=0;
        double width=0,depth=0,viscosity=0,yield=0,plug=0,speed=0,age=0;
        double bulk=0,skin=0,loss=0,pressure=0,stretch=0;
    };
    Station knots[maxStations];
    Station sheets[substeps*(maxStations-1)+1];
    // Invariant shape and conservative all-time bounds. Keep this
    // separate from the physical knots used by the flow integrator.
    struct Curve {double relief[pieces+1],extent;};
    Curve profile[substeps*(maxStations-1)+1];
    int strips=0;
    unsigned key=0;
    int count=0;
    double discharge=0,step=0,radius=0;
    D up{},root{};
    static double intensity(double t){double q=t*t;return emissivity*stefan*q*q;}
    // Wide-channel Bingham velocity. The central plug begins at
    // d=tau_y/(rho g sin(theta)). Add continuous inertial resistance
    // at high Froude number to avoid arbitrarily fast thin sheets.
    static double velocity(double h,double stress,double eta,double yield){
        double b=std::min(1.,yield/(stress*h));
        double free=stress*h*h/(3.*eta)*(1.-b)*(1.-b)*(1.+.5*b);
        return free/std::sqrt(1.+free*free/(2.41*gravity*h));
    }
    static double flowDepth(double flux,double w,double stress,double eta,double yield){
        double lo=yield/stress,hi=lo+w;
        while(2.*w*hi*velocity(hi,stress,eta,yield)<flux)hi*=2.;
        for(int i=0;i<26;i++){
            double h=.5*(lo+hi);
            if(2.*w*h*velocity(h,stress,eta,yield)<flux)lo=h;else hi=h;
        }
        return .5*(lo+hi);
    }
    // A shell growing by conductive diffusion. Balance heat through
    // that skin against visible/IR radiation and sensible loss to air.
    static double equilibrium(double bulk,double seconds,double convection){
        double layer=.001463*std::sqrt(seconds+.0000037);
        double transfer=conductivity/layer;
        double t=bulk;
        for(int i=0;i<6;i++){
            double flux=intensity(t);
            double balance=transfer*(bulk-t)-flux+intensity(483.)-convection*(t-483.);
            t+=balance/(transfer+4.*flux/t+convection);
        }
        return t;
    }
    // Sixteen body-fixed probes at a time use the production kernel.
    // Always return elevation relative to the source reference plane.
    struct Bed {
        const Frame& frame;
        D n;
        double sphere;
        void sample(D* p,float width,float* z)const{
            using shadeworld::load;
            using shadeworld::store;
            constexpr int lanes=shadeworld::lanes;
            alignas(64) float coord[3][16];
            for(int j=0;j<16;++j){
                coord[0][j]=float(p[j].x);
                coord[1][j]=float(p[j].y);
                coord[2][j]=float(p[j].z);
            }
            for(int j=0;j<16;j+=lanes){
                V off(load(coord[0]+j),load(coord[1]+j),load(coord[2]+j));
                F r2=dot(off,off);
                F sag=r2*float(.5/sphere);
                V dp=(off-V(n.single())*sag)*float(frame.r/sphere);
                F dist=sqrtF(hi(1.e-12f,r2));
                store(z+j,evaluate<false>(frame,dp,dist*4.f,width).bed-sag);
            }
        }
    };
    void build(const Source& site,double cell){
        key=site.seed;
        up=site.up;root=site.root;
        Frame f;f.init(3,up.x,up.y,up.z);
        Bed bed{f,up,planets[3][0]*1.e6+site.elevation};
        auto rnd=[&](unsigned i){return sample01(key+i);};
        double heat=site.heat;
        step=.106*cell;
        radius=.106*std::pow(cell,.933)*(.857+.289*heat);
        double head=.0651*std::pow(cell,.492)*(.767+.172*rnd(317)+.41*heat);
        radius=std::max(radius,head*1.674);
        D course=site.slope*(-1.);
        if(length(course)<1.e-7)course=up.cross(std::abs(up.y)<.8?D{0,1,0}:D{1,0,0});
        course=course.unit();
        count=1;
        knots[0].point={0,0,0};knots[0].z=0.;
        // Probe the near and far bed in the same angular fan. The
        // second ring discourages flow into small blind embayments.
        while(count<maxStations){
            const auto& a=knots[count-1];
            D side=up.cross(course).unit();
            D q[16];float h[16];
            for(int j=0;j<8;++j){
                double phi=count==1?(j-3)*.7853981633974483:(j==7?0.:(j-3)*.273);
                D offset=(course*std::cos(phi)+side*std::sin(phi))*step;
                q[j]=a.point+offset;q[j+8]=a.point+offset*2.;
            }
            bed.sample(q,float(.046*radius),h);
            double best=-1.e9;
            int pick=-1;
            for(int j=0;j<(count==1?8:7);++j){
                double dl=a.z-h[j];
                if(dl<step*.0021)continue;
                double look=a.z-h[j+8];
                double angle=(q[j]-a.point).scalar(course)/step;
                double score=.72*dl+.14*look-step*(1.-angle)*(count==1?.017:.119);
                if(score>best){pick=j;best=score;}
            }
            if(pick<0)break;
            const D there=root+q[pick];if(lakes::inside(there.x,there.y,there.z))break;      // it falls into a lake of melt
            auto& next=knots[count++];
            next.point=q[pick];
            next.z=h[pick];
            next.drop=a.z-next.z;
            next.s=a.s+std::sqrt(step*step+next.drop*next.drop);
            course=(next.point-a.point).unit();
        }
        if(count<3){count=0;return;}
        for(int i=0;i<count;++i){
            auto& a=knots[i];
            auto& first=knots[std::max(0,i-1)];
            auto& last=knots[std::min(count-1,i+1)];
            a.along=(last.point-first.point).unit();
            a.side=up.cross(a.along).unit();
            a.slope=(first.z-last.z)/(last.s-first.s);
            a.grade=(first.z-last.z)/length(last.point-first.point);
        }
        double bulk=1419.+53.*heat+17.*(rnd(56)-.5);
        double age=0;
        for(int i=0;i<count;i++){
            auto& a=knots[i];
            double stress=density*gravity*a.slope;
            a.viscosity=122.*std::exp(.0213*(1423.-bulk));
            a.yield=61.*std::exp(.0161*(1423.-bulk));
            if(!i){
                head=std::max(head,1.67*a.yield/stress);
                if(head>radius*.87){count=0;return;}
                discharge=2.*radius*head*velocity(head,stress,a.viscosity,a.yield);
            }
            a.width=radius*(1.+.164*std::sin(.46*i+.63*step)+.183*(.33-a.slope));
            double depth=flowDepth(discharge,a.width,stress,a.viscosity,a.yield);
            // The local normal depth can demand more energy than
            // gravity has supplied. Spread laterally until the energy
            // grade descends, or terminate in a pool if the obstacle
            // exceeds the available head.
            if(i){
                double cap=knots[i-1].pressure-a.z-.001*step;
                auto specific=[&](double h){
                    double u=velocity(h,stress,a.viscosity,a.yield);
                    return h+.5*u*u/gravity;
                };
                if(specific(depth)>cap){
                    double lo=a.yield/stress,hi=depth;
                    if(cap<=lo){count=i;break;}
                    for(int j=0;j<23;++j){
                        double h=.5*(lo+hi);
                        if(specific(h)<cap)lo=h;else hi=h;
                    }
                    depth=lo;
                    a.width=discharge/(2.*lo*velocity(lo,stress,a.viscosity,a.yield));
                    if(a.width>radius*1.487){count=i;break;}
                }
            }
            if(depth>1.3*a.width||bulk<1145.||a.slope<.002){count=i;break;}
            a.depth=depth;
            a.speed=velocity(depth,stress,a.viscosity,a.yield);
            a.plug=a.yield/(stress*depth);
            a.bulk=bulk;
            if(i){
                auto& b=knots[i-1];
                age+=2.*(a.s-b.s)/(b.speed+a.speed);
                a.stretch=(a.speed-b.speed)/(a.s-b.s);
            }
            a.age=age;
            a.skin=equilibrium(bulk,age+1.93*rnd(732),24.);
            double hot=.093+.289*std::exp(-.116*a.age)+.231*std::min(1.,std::abs(a.stretch));
            double loss=hot*(intensity(a.bulk)-intensity(483.)+24.*(a.bulk-483.))+
                (1.-hot)*(intensity(a.skin)-intensity(483.)+24.*(a.skin-483.));
            a.loss=loss;
            a.pressure=a.z+a.depth+.5*a.speed*a.speed/gravity;
            if(i+1<count){
                double predict=(knots[i+1].s-a.s)/a.speed;
                bulk-=predict*loss/(density*heatCapacity*depth);
            }
        }
        if(count<3)count=0;
        if(!count)return;
        // Interpolate a smooth centreline through the solved stations.
        // Energy, discharge and temperature use the adjacent sections.
        // Add cross-stream bed probes to preserve dry rocks and banks.
        strips=(count-1)*substeps+1;
        for(int i=0;i<strips;i++){
            int k=i/substeps;
            auto& current=sheets[i];
            const auto& a=knots[k];
            const auto& b=knots[std::min(count-1,k+1)];
            current=a;
            if(i%substeps){
                double t=double(i%substeps)/substeps;
                double u=1.-t,w=3.*t*t-2.*t*t*t;
                current.point=a.point*(1.-w)+b.point*w+
                    (a.along*u-b.along*t)*(step*u*t);
                current.along=((b.point-a.point)*(6.*u*t)+a.along*(step*u*(1.-3.*t))
                               +b.along*(step*t*(3.*t-2.))).unit();
                current.side=up.cross(current.along).unit();
                auto mean=[&](double x,double y){return x+t*(y-x);};
                current.z=mean(a.z,b.z);current.s=mean(a.s,b.s);
                current.grade=mean(a.grade,b.grade);
                current.age=mean(a.age,b.age);
                current.speed=mean(a.speed,b.speed);
                current.bulk=mean(a.bulk,b.bulk);
                current.stretch=mean(a.stretch,b.stretch);
                current.width=mean(a.width,b.width);
                current.depth=mean(a.depth,b.depth);
            }
            double fringe=double(std::min(i,strips-1-i))/substeps;
            double taper=std::max(0.,1.-.354*fringe);
            current.toe=std::sqrt(1.-.933*taper*taper);
            D p[16]{};float h[16];
            for(int j=0;j<=pieces;++j){
                double q=2.*j/pieces-1.;
                p[j]=current.point+current.side*(current.width*q*current.toe);
            }
            bed.sample(p,float(.013*radius),h);
            auto& shape=profile[i];
            double margin=0,phase=sample01(key+47);
            for(int j=0;j<=pieces;++j){
                current.bank[j]=h[j];
                margin=std::max(margin,std::abs(current.bank[j]-current.z));
                double q=2.*j/pieces-1.,x=current.s/radius;
                shape.relief[j]=.38*std::sin(x*1.49+7.13*q+12.*phase)
                    +.32*std::sin(x*3.13+3.46*q)+.27*std::sin(x*5.96+13.41*q+179.*phase);
            }
            double m=margin+1.49*current.depth,w=current.width*current.toe;
            shape.extent=std::sqrt(w*w+m*m);
        }
    }
    static std::shared_ptr<const Artery> get(const Source& site,double cell){
        struct Slot {
            std::mutex guard;
            std::shared_ptr<Artery> pages[2];
            int recent=0;
        };
        static Slot slots[512];
        auto& table=slots[mixHash(site.seed)&511u];
        std::lock_guard<std::mutex> hold(table.guard);
        auto& q=table.pages[table.recent];
        if(!q||q->key!=site.seed)table.recent^=1;
        auto& p=table.pages[table.recent];
        D root=site.root;
        if(!p||p->key!=site.seed||p->root.x!=root.x||p->root.y!=root.y||p->root.z!=root.z){
            p=std::make_shared<Artery>();
            p->build(site,cell);
        }
        return p;
    }
};
