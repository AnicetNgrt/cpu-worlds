    // Homes in the slots of FINS. CLUSTERS_FINS_HOMES=1 switches them on; without it nothing changes.
    // Every slot floor is built up from wall to wall and from floor to ceiling with whole houses of the kit: rooms, lamps, balconies, washing. A walk stays free in front.
    bool slotLive=false;
    int slotOuter=0;                                                // -1: this slot lies behind the first wall of the row, +1: before the last one; people see into it through the arches
    static bool slotHomes(){
        static const bool on=[]{
            const char* e=std::getenv("PERI_CLUSTERS_FINS_HOMES");
            return e&&*e=='1';
        }();
        return on;
    }
    // A house that is certainly built: house() leaves some out.
    void slotHouse(Build& b,double x,double y,double z,double spin,double wide,double deep,double high,int epoch){
        const Plan& p=*now;
        const double c=std::cos(p.yaw),s=std::sin(p.yaw);
        Lot l;
        l.plan=true;
        l.at={p.cx+c*x+s*z,p.under+y,-p.cz+c*z-s*x};
        l.spin=p.yaw+spin;
        l.wide=wide;
        l.deep=deep;
        l.low=l.at.y-.2;
        l.high=high;
        l.epoch=epoch;
        uint64_t k=p.dice();
        for(double q:{x,y,z})k=(k^uint64_t(std::llround(q*100)+(1<<20)))*0x9e3779b97f4a7c15ull,k^=k>>29;
        l.seed=unsigned(k>>32)|1u;
        for(double& g:l.ground)g=l.low;
        for(const Copy& q:kit.at(l,{x,y,z},spin))b.copies.push_back(q);
        ++houses;
        homeY[p.way()].push_back(y);
        homeAt[p.way()].push_back({x,y,z});
    }
    void slotFill(Build& b,double x0,double x1,double y,double z0,double z1,double clear){
        uint64_t seed=now->dice();
        for(double q:{x0,y,z0,x1})seed=(seed^uint64_t(std::llround(q*100)+(1<<20)))*0x9e3779b97f4a7c15ull,seed^=seed>>29;
        Dice d(seed|1);
        const double walk=2.1,D=std::min(8.5,(z1-z0-2*walk)/2);
        if(D<5)return;
        const int floors=std::max(1,int(clear/3.3));
        // One row of homes along a front. at(t,q): t along the front, q inwards from the floor's edge.
        const auto row=[&](double a,double e,double spin,const auto& at,double inside){
            const int n=std::max(1,int(std::lround((e-a)/d.of(5.8,8.2))));
            std::vector<double> cut{a};
            for(int i=1;i<n;++i)cut.push_back(a+(e-a)*(i+d.of(-.18,.18))/n);
            cut.push_back(e);
            for(int i=0;i<n;++i){
                const double w=cut[size_t(i)+1]-cut[size_t(i)],m=cut[size_t(i)]+w/2,back=d.odds(.35)?d.of(.4,1.1):0;
                const int up=floors>1&&d.odds(.3)?floors-1:floors;          // here and there a roof terrace instead of the last storey
                const P p=at(m,walk+back+inside/2);
                slotHouse(b,p.x,y,p.z,spin,w-.06,inside,3.3*up,d.odds(.5)?1:2);
                // whatever is left up to the ceiling is closed further back: a wall with a small window, never a black gap
                const double low=y+3.3*up,rest=clear-3.3*up;
                if(rest>.25){
                    const P q=at(m,walk+back+inside*.55),h=at(m+w/2,walk+back+inside*.55+.3)-at(m-w/2,walk+back+inside*.55);
                    b.box(q.x-std::max(.15,std::abs(h.x)/2),q.x+std::max(.15,std::abs(h.x)/2),low-.4,y+clear+.1,q.z-std::max(.15,std::abs(h.z)/2),q.z+std::max(.15,std::abs(h.z)/2),d.odds(.5)?Pale:Clay);
                    if(rest>2.6){
                        b.place(kit.kit.old.upper[int(d.of(0,5.99))],at(m,walk+back+inside*.55-.02)+P{0,low+.1,0},spin,std::min(1.,w/3.4),std::min(1.,rest/3.2),1,unsigned(d.next()));
                        b.place(green[2],at(m+d.of(-1,1),walk+back+.1)+P{0,low+.2,0},spin,d.of(.4,.8),d.of(.4,1.),.6,unsigned(d.next()));
                    }
                }
                // washing between house and railing, now and then
                if(d.odds(.45)){
                    const double line=y+3.3*int(d.of(0,std::min(up,3)-.01))+2.35;
                    const P u=at(m-w*.42,walk+back-.25)+P{0,line,0},v=at(m+w*.42,walk+back-.25)+P{0,line,0};
                    b.rod(u,v,.012,Dark);
                    const int pieces=int(w/1.1);
                    for(int k=0;k<pieces;++k){
                        if(d.odds(.3))continue;
                        const double half=d.of(.22,.42),drop=d.of(.45,1.05),t=m-w*.42+w*.84*(k+.5)/pieces;
                        const P c=at(t,walk+back-.25)+P{0,line-drop/2,0};
                        const bool along=std::abs(v.x-u.x)>std::abs(v.z-u.z);
                        b.box(c.x-(along?half:.012),c.x+(along?half:.012),c.y-drop/2,c.y+drop/2,c.z-(along?.012:half),c.z+(along?.012:half),d.odds(.5)?White:Cloth);
                    }
                }
            }
            // lamps under the ceiling over the walk
            for(double t=a+d.of(1.5,4);t<e;t+=d.of(6,9)){
                const P l=at(t,1.1)+P{0,y+std::min(clear-.5,4.2),0};
                Houses2::hood(b,l,.13,Copper);
                b.rod(l+P{0,.13,0},{l.x,y+clear,l.z},.018,Dark);
            }
        };
        row(x0+.05,x1-.05,0,[&](double t,double q){return P{t,0,z0+q};},D);
        row(x0+.05,x1-.05,M_PI,[&](double t,double q){return P{t,0,z1-q};},D);
        const double a=z0+walk+D+1.2,e=z1-walk-D-1.2,room=std::min(7.5,x1-x0-3);
        if(slotOuter&&e-a>7&&room>5)row(a,e,slotOuter<0?M_PI/2:-M_PI/2,[&](double t,double q){return P{slotOuter<0?x0+q-1.:x1-q+1.,0,t};},room);
    }
