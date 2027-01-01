// WHERE THINGS HANG ON THE STRANDS . The wall of every strand is made of cells, 34 m wide and 48 m high, all the way from the clamp over the sea to the knot under the moon. A rule says what hangs in a cell:
// one lift mast per strand, all the way; pipes; a gallery of rooms round the strand where the painted galleries stand (300 to 1,600 m apart); round about half of them a settlement, small or up to 1 km tall, whose trade follows from what the strand is for: living on the side that looks out, cargo at the car lanes, cooling fins in the shade; heavily loaded strands stay almost bare; long bare stretches between.
// Nothing hangs where another strand, a rail or a car's lane is in the way.
struct WorkPlan {int strand=0;double from=-1e30,to=1e30;std::vector<std::array<double,2>> edge,middle;int n=0,shaft=0;unsigned seed=0;double low=0,high_=0;std::vector<double> y;std::vector<std::vector<char>> free;std::vector<std::vector<std::array<double,2>>> shut;      // free: 1, 0: a strand, a rail or a car's way is there, 2: decks, spokes or harbours stand somewhere in this length, see shut, from and to for each column
   
    static double wave(unsigned s,double u,double v){const double a=std::floor(u),b=std::floor(v);double f=u-a,g=v-b;f=f*f*(3-2*f);g=g*g*(3-2*g);const auto q=[&](int i,int j){return chance(s,unsigned(int(a)+i+4096),unsigned(int(b)+j+1048576));};return (q(0,0)*(1-f)+q(1,0)*f)*(1-g)+(q(0,1)*(1-f)+q(1,1)*f)*g;}
    double stands(int k)const{return 960*(k+.68*(chance(seed+401,unsigned(k))-.5)+chance(seed+409,3));}
    // A cell of the wall. Its height is not on a common grid: from gallery to gallery every column begins at its own height, so that no two neighbours stand in one row.
    struct Cell {double y0,y1;int piece,n;unsigned id;};
    enum Use {Bearing=0,Living,Cargo,Power,Making};
    double load=.5;bool core=false;std::vector<float> out,lane;      // load: how much of its strength the strand gives to the rope; out: 1 where a column looks away from the bundle; lane: 1 where it looks at a car lane
    static constexpr double high=48;
    int slowBelow(double v)const{int g=int(std::floor(v/960))+1;while(stands(g)-24>v)--g;return g;}
    int galleryBelow(double v)const{return between_(v).g;}
    // What a strand is for changes every 150 to 200 km. The most heavily loaded ones stay almost bare.
    int use(int n)const{const unsigned part=unsigned((n+int(97*chance(seed,601)))/180);const double q=chance(seed+603,part);if(q<(load-.72)*1.6)return Bearing;const double z=chance(seed+605,part);return z<.34?Living:z<.56?Cargo:z<.76?Power:Making;}
    // The settlement round gallery n: how far it reaches up and down, how many columns, round which one.
    // HOW A STRETCH BETWEEN TWO GALLERIES IS MADE: laid rope, smooth sheath, riveted plates, steeply wound rope, or rope with an open lattice before a part of it.
    enum Kind {Laid=0,Smooth,Plates,Wound,Trussed};
    int kind(int g)const{const double q=chance(seed+831,unsigned(g));return q<.30?Laid:q<.50?Smooth:q<.72?Plates:q<.87?Wound:Trussed;}
    bool trussed(int g,int k)const{if(kind(g)!=Trussed)return false;const int a=((k-int(chance(seed+841,unsigned(g))*n*.9999))%n+n)%n;return a<std::max(2,int(n*(.18+.24*chance(seed+843,unsigned(g)))));}
    // Lengths between two clamps, 60 to 420 m, on no common grid: every strand has its own.
    double seam(int i)const{return 240*(i+.76*(chance(seed+833,unsigned(i))-.5)+chance(seed+835,3));}
    int length(double v)const{int i=int(std::floor(v/240-chance(seed+835,3)));if(seam(i+1)<=v)++i;else if(seam(i)>v)--i;return i;}
    // A shift house on a bare stretch: one storey of the strand's own rooms, some columns long; its windows make a row.
    bool ledge(int g,int k,int j)const{if(chance(seed+845,unsigned(g))<.34)return false;const int a=((k-int(chance(seed+847,unsigned(g))*n*.9999))%n+n)%n;return a<3+int(chance(seed+849,unsigned(g))*n*.4)&&j==2+int(chance(seed+851,unsigned(g))*8);}
    struct Place {double tall,wide;int mid;};
    // People live where others live: zones of 30 to 90 km, partly the same on all strands, with long empty stretches between them. 0 empty, 1 dense.
    double zone(double at)const{const double q=.6*wave(90001u,.5,at/83e3)+.4*wave(seed+911,.5,at/37e3),t=std::clamp((q-.30)/.40,0.,1.);return t*t*(3-2*t);}
    static double lone(int u,double z){return u==Bearing?.80-.38*z:.72-.62*z;}      // the share of galleries without a settlement
    // How much of the wall settlements take: at one place, in the stretch round a gallery, in a zone. Each is the mean of the one before.
    double townAt(double v,double turn,double foot)const{const int g=galleryBelow(v);double most=0;for(int e:{0,1}){const Place& p=placeKept(g+e);if(!(p.tall>0))continue;const double q=v-stands(g+e),t=p.tall*(q<0?.7:1.),a=std::abs(std::remainder(turn-p.mid-.5,double(n))),r=std::sqrt(q*q/(t*t)+a*a/(p.wide*p.wide));most=std::max(most,std::clamp(.5+(1-r)*std::min(t,p.wide*34)/std::max(10.,1.2*foot),0.,1.));}return most;}
    double townOf(int g)const{const Place& p=placeKept(g);return p.tall>0?std::min(1.,pi*p.wide*p.tall*.85/(960.*n)):0.;}
    double townRound(double v)const{const int g=galleryBelow(v);const double a=stands(g),b=stands(g+1),t=std::clamp((v-a)/std::max(1.,b-a),0.,1.);return townOf(g)*(1-t)+townOf(g+1)*t;}
    double townZone(double v)const{const int g=galleryBelow(v),u=use(g);const double z=zone(960.*g);return std::min(1.,(1-lone(u,z))*pi*.85/(960.*n)*(u==Bearing?1.6+.07*n:1.6+.275*n)*500*(u==Bearing?.5:1.)*(1.25-.6*load)*(.55+.9*z));}
    Place place(int n)const{const double q=chance(seed+611,unsigned(n)),big=std::pow(chance(seed+613,unsigned(n)),1.3);const int u=use(n);const double z_=zone(960.*n);if(q<lone(u,z_))return {0,0,0};Place p{130+850*big,1.6+n_()*.44*(.25+.75*chance(seed+615,unsigned(n))),0};if(u==Bearing)p.tall*=.5,p.wide=1.6+.14*n_()*chance(seed+615,unsigned(n));p.tall=std::min(980.,p.tall*(1.25-.6*load)*(.55+.9*z_));
        double best=-1;for(int t=0;t<5;++t){const int k=int(chance(seed+617+unsigned(t),unsigned(n))*this->n*.9999);const double s=(u==Cargo?lane[size_t(k)]:u==Power?.6-.5*out[size_t(k)]:out[size_t(k)])+.3*chance(seed+627,unsigned(k),unsigned(n));if(s>best)best=s,p.mid=k;}return p;}
    double n_()const{return n;}
    // A strand keeps the same seed across ranges of girth. Its number of
    // columns, shaft and outward-facing cells change at the joint. The plans
    // are immutable once built, so use the plan itself to identify both caches.
    const Place& placeKept(int g)const{struct Kept{const WorkPlan* plan=nullptr;int g=-1;Place p;};static thread_local std::vector<Kept> kept(1024);Kept& q=kept[(seed*2654435761u^unsigned(g)*40503u)&1023u];if(q.plan!=this||q.g!=g)q={this,g,place(g)};return q.p;}
    double within_(int g,const Place& p,double y,int k)const{if(!(p.tall>0))return 0;const int a=((k-p.mid)%n+n)%n,b=std::min(a,n-a);const double v=(y-stands(g))/(p.tall*(y<stands(g)?.7:1.)),w=b/p.wide;return std::max(0.,1-std::sqrt(v*v+w*w));}
    // The same cells from a small memory: one column between two galleries is worked out once; a column with nothing in it is one single step for the ray.
    struct Kept {const WorkPlan* plan=nullptr;int g=0,k=-1,n=0;double from=0;bool bare=false;signed char piece[40];char next[40];};
    // The gallery below a place, remembered per strand: a ray crosses many columns between the same two galleries.
    struct Between_ {unsigned seed=0;int g=0;double lo=1,end=0;};
    Between_ between_(double y)const{static thread_local std::array<Between_,128> last{};Between_& q=last[(seed*2654435761u)>>25];if(q.seed==seed&&y>=q.lo&&y<q.end)return q;const int g=slowBelow(y);q={seed,g,stands(g)-24,stands(g+1)-24};return q;}
    Cell cell(double y,int k)const{const Between_ at_=between_(y);const int g=at_.g;const double lo=at_.lo;static thread_local std::vector<Kept> kept(4096);Kept& q=kept[(seed*2654435761u^unsigned(g)*40503u^unsigned(k)*613u)&4095u];
        if(q.plan!=this||q.g!=g||q.k!=k){q.plan=this;q.g=g;q.k=k;q.n=0;q.bare=true;const double end=stands(g+1)-24;Cell c=slowCell(lo+high+1e-6,k);q.from=lo+high;if(c.piece==-1&&c.id==unsigned(g)*64u){q.from=c.y1;}double v=q.from;while(v<end-1e-6&&q.n<40){const Cell e=slowCell(v+1e-6,k);q.piece[q.n]=static_cast<signed char>(e.piece);q.next[q.n]=e.n!=g;if(e.piece>=0)q.bare=false;++q.n;v=q.from+q.n*high;}}
        if(y<lo+high)return slowCell(y,k);const unsigned base_=unsigned(g)*64u;const double end=at_.end;if(q.bare)return {lo+high,end,-1,g,base_};if(y<q.from)return {lo+high,q.from,-1,g,base_};
        const int j=std::min(int(std::floor((y-q.from)/high)),q.n-1);return {q.from+j*high,std::min(end,q.from+(j+1)*high),q.piece[j],g+(q.next[j]?1:0),base_+1u+unsigned(j)};}
    int galleryAt(double v)const{return galleryBelow(v);}
    // Is there light here? Round a settlement most lamps burn; of the other stretches one in five has a crew at work, with every second lamp.
    bool lamps(const Cell& c,int k)const{const int g=galleryBelow(c.y0+1);const double mid=.5*(c.y0+c.y1);const double q=chance(seed+863,unsigned(k),c.id);for(int e:{0,1}){const Place p=place(g+e);if(p.tall>0&&std::abs(mid-stands(g+e))<.9*p.tall+60)return q<.8;}return chance(seed+861,unsigned(g))<.08+.34*zone(960.*g)&&q<.5;}
    Cell slowCell(double y,int k)const{Cell c=rawCell(y,k);if((c.piece!=int(Wheel::Shaft)&&c.piece!=int(Wheel::ShaftLit)&&c.piece!=int(Wheel::Pipes)&&c.piece!=int(Wheel::Truss))||lamps(c,k))return c;c.piece=c.piece==int(Wheel::Pipes)?int(Wheel::PipesDark):c.piece==int(Wheel::Truss)?int(Wheel::TrussDark):int(Wheel::ShaftDark);return c;}
    Cell rawCell(double y,int k)const{const int g=galleryBelow(y);const double lo=stands(g)-24;const bool mast=k==shaft,pipe=!mast&&(k==(shaft+2)%n||(n>14&&chance(seed+35,unsigned(k))<.07));const unsigned base_=unsigned(g)*64u;
        if(y<lo+high)return {lo,lo+high,mast?int(Wheel::Shaft):chance(seed+33,unsigned(k),base_)<.5?int(Wheel::Gallery0):int(Wheel::Gallery1),g,base_};
        const double end=stands(g+1)-24,from=lo+high+(mast||pipe?0.:high*chance(seed+631,unsigned((k+int(5*chance(seed+633,unsigned(g))))/(3+int(2.99*chance(seed+635,unsigned(g))))),unsigned(g)));if(y<from)return {lo+high,from,-1,g,base_};const int j=int(std::floor((y-from)/high));Cell c{from+j*high,from+(j+1)*high,-1,g,base_+1u+unsigned(j)};if(c.y1>end)c.y1=end;
        if(mast){c.piece=c.y1-c.y0<high-1?int(Wheel::Shaft):chance(seed+31,c.id)<.06?int(Wheel::ShaftCar):chance(seed+31,c.id)<.25?int(Wheel::ShaftLit):int(Wheel::Shaft);return c;}if(pipe){c.piece=Wheel::Pipes;return c;}if(c.y1-c.y0<high-1e-6)return c;
        const Place p0=place(g),p1=place(g+1);const double mid=c.y0+high/2,a=within_(g,p0,mid,k),b=within_(g+1,p1,mid,k),s=std::max(a,b);const double q=chance(seed+37,unsigned(k),c.id),z=chance(seed+39,unsigned(k),c.id),x=chance(seed+40,unsigned(k),c.id);if(b>a)c.n=g+1;const int u=use(c.n);
        if(s>0&&q<(s>.14?.975:.62)){      // tall and wide forms in the middle, single huts at the edge
            static constexpr int form[8]={0,1,3,4,10,11,12,13};const int home=s>.32?(x<.12?8:x<.19?9:x<.27?(x<.23?2:5):form[int((x-.27)/.73*7.999)]):s>.14?(x<.45?7:form[int((x-.45)/.55*7.999)]):x<.65?6:7;      // rows that join in the middle; towards the edge two terraces, then one
            static constexpr double mix[5][8]={{.55,0,0,0,.1,.05,0,.3},{.74,.14,.04,0,.03,.03,.02,0},{.24,0,.10,0,.24,.02,.38,.02},{.12,.02,.22,.32,.04,.22,.02,.04},{.20,.02,.20,.10,.14,.02,.06,.26}};      // homes, glass, tanks, fins, crane, dish, depot, plant
            static constexpr int what[8]={-1,Wheel::Green,Wheel::Tanks,Wheel::Fins,Wheel::Crane,Wheel::Dish,Wheel::Depot,Wheel::Plant};double r=z;for(int i=0;i<8;++i){if(r<mix[u][i]||i==7){c.piece=i?what[i]:int(Wheel::Homes0)+home;break;}r-=mix[u][i];}return c;}
        if(trussed(g,k)){c.piece=Wheel::Truss;return c;}if(s<=0&&ledge(g,k,j)){c.piece=chance(seed+853,unsigned(g))<.5?Wheel::Gallery0:Wheel::Gallery1;return c;}
        if(q>.988)c.piece=Wheel::Cradle;else if(q>.976&&u!=Bearing)c.piece=u==Power?(z<.6?Wheel::Fins:Wheel::Dish):u==Cargo?Wheel::Crane:u==Living?Wheel::Homes6:Wheel::Tanks;return c;}
    bool open(const Cell& c,int k,int i)const{if(c.y0<low||c.y1>high_)return false;int p=i,q=std::min(int(y.size())-1,i+1);if(c.y0<y[size_t(p)]&&p>0)--p;if(c.y1>y[size_t(q)]&&q+1<int(y.size()))++q;bool ask=false;for(int j=p;j<=q;++j){const char w=free[size_t(j)][size_t(k)];if(!w)return false;ask=ask||w==2;}if(!ask)return true;const auto& s=shut[size_t(k)];const auto at=std::upper_bound(s.begin(),s.end(),c.y0,[](double v,const std::array<double,2>& e){return v<e[1];});return at==s.end()||(*at)[0]>=c.y1;}
    bool flip(const Cell& c,int k)const{if((c.piece==int(Wheel::ShaftLit)||c.piece==int(Wheel::ShaftDark)||c.piece==int(Wheel::PipesDark)))return false;return c.piece>=Wheel::Homes0&&chance(seed+45,unsigned(k),c.id)<.5;}
    unsigned key(const Cell& c,int k)const{return 1u+(seed*31u^c.id*7919u^unsigned(k)*104729u)%999983u;}
    // One settlement was built in one way, with what there was, and is of one age.
    unsigned built(const Cell& c)const{return seed*7u+unsigned(c.n)*131u;}
};
inline std::vector<WorkPlan>& workPlans(){static std::vector<WorkPlan> p;return p;}
// Which plan holds for a strand at a height.
inline std::vector<std::vector<int>>& plansOf(){static std::vector<std::vector<int>> q;return q;}
inline const WorkPlan* planAt(int strand,double y){const auto& all=plansOf();if(size_t(strand)>=all.size())return nullptr;for(int i:all[size_t(strand)]){const WorkPlan& p=workPlans()[size_t(i)];if(y>=p.from&&y<p.to)return &p;}return nullptr;}
inline constexpr double workDeep=15.5;
inline void hangWorks(Made& m,const Record& r,const std::vector<double>& at){
    auto& plans=workPlans();plans.clear();plansOf().clear();const double knot=r.shape.top-r.shape.knot;size_t cells=0,open_=0;const auto old=m.body;int no=0;
    const auto lowOf=[](int q){return q==3?civ::trunk::splitOuter:q==2?civ::trunk::splitMiddle:-1e9;};
    for(int q=0;q<4;++q)for(int k=0;k<civ::trunk::rings[q].n;++k){++no;const unsigned id=unsigned(7919*no)+(old.empty()?0u:old[0].seed-7919u);
        // Ranges of height within which the girth changes by less than 1.45 times; they begin and end at a joint of the strand.
        struct Range {double from=-1e30,to=1e30;int n=0;};std::vector<Range> range;
        {double lo=1e30,hi=0;Range now;for(double y:at){if(y>knot+1||y<std::max(16e3,lowOf(q)+400)-2e4)continue;const double g=2*pi*civ::trunk::strand(q,k,std::max(0.,y),r.shape).r/Wheel::workWide;if(std::max(hi,g)>1.45*std::min(lo,g)){now.to=y;now.n=std::max(7,int(std::lround(std::sqrt(lo*hi))));range.push_back(now);now=Range{};now.from=y;lo=hi=g;}else lo=std::min(lo,g),hi=std::max(hi,g);}now.n=std::max(7,int(std::lround(std::sqrt(lo*hi))));range.push_back(now);}
        plansOf().emplace_back();for(const Range& part:range){WorkPlan p;p.strand=no-1;p.from=part.from;p.to=part.to;p.seed=id;p.low=std::max(std::max(16e3,lowOf(q)+400),part.from);p.high_=std::min(knot-2e3,part.to);if(p.high_-p.low<500&&range.size()>1)continue;p.core=q==0;p.load=q==0?.95:civ::trunk::stout(q,k);p.n=part.n?part.n:std::max(7,int(std::lround(2*pi*civ::trunk::strand(q,k,5e6,r.shape).r/Wheel::workWide)));for(double y:at)if(y<=knot+1)p.y.push_back(y);
        std::vector<int> score(size_t(p.n),0);for(double y:p.y){const double h=std::max(0.,y);if(y<p.from-9e4&&p.y.size()>1&&p.from>0){const size_t j_=p.free.size();if(j_+2<p.y.size()&&p.y[j_+2]<p.from){p.free.push_back(std::vector<char>(size_t(p.n),0));continue;}}if(p.free.size()>1&&p.y[p.free.size()-1]>p.to&&p.y[p.free.size()-2]>p.to){p.free.push_back(std::vector<char>(size_t(p.n),0));continue;}const auto a=civ::trunk::strand(q,k,h,r.shape);std::vector<char> f(size_t(p.n),1);for(int c=0;c<p.n;++c){const double w=-pi+(c+.5)*2*pi/p.n,half=.42*2*pi/p.n;
                for(int e=-1;e<=1&&f[size_t(c)];++e){const double out=a.r+(e?9.:workDeep+1),x=a.x+out*std::cos(w+e*half),z=a.z+out*std::sin(w+e*half);
                    for(int q2=0;q2<4&&f[size_t(c)];++q2){if(h<lowOf(q2))continue;for(int k2=0;k2<civ::trunk::rings[q2].n;++k2){if(q2==q&&k2==k)continue;const auto b=civ::trunk::strand(q2,k2,h,r.shape);if(len_(x-b.x,z-b.z)<b.r+6){f[size_t(c)]=0;break;}}}
                    for(int l=0;l<civ::trunk::lanes&&f[size_t(c)];++l)for(int side:{0,1}){auto b=civ::trunk::car(l,side,h,r.shape);if(len_(x-b.x,z-b.z)<44){f[size_t(c)]=0;break;}const double g=civ::trunk::laneAngle(l),in=civ::trunk::laneOut-14;b.x-=in*std::cos(g);b.z-=in*std::sin(g);if(len_(x-b.x,z-b.z)<25){f[size_t(c)]=0;break;}}}
                score[size_t(c)]+=f[size_t(c)];open_+=size_t(f[size_t(c)]);++cells;}
            p.free.push_back(std::move(f));}
        for(int c=0;c<p.n;++c){const double w=-pi+(c+.5)*2*pi/p.n;const auto a=civ::trunk::strand(q,k,3e6,r.shape);const double l=len_(a.x,a.z);p.out.push_back(float(l<1?1.:(a.x*std::cos(w)+a.z*std::sin(w))/l));double to=0;for(int e=0;e<civ::trunk::lanes;++e){const auto b=civ::trunk::car(e,false,3e6,r.shape),b2=civ::trunk::car(e,true,3e6,r.shape);const double x=.5*(b.x+b2.x)-a.x,z=.5*(b.z+b2.z)-a.z,f=len_(x,z);to=std::max(to,(x*std::cos(w)+z*std::sin(w))/f*std::min(1.,500/f));}p.lane.push_back(float(to));}
        // The lift takes the column that is free most of the way; dice decide between equals.
        double best=-1;for(int c=0;c<p.n;++c){const double s=score[size_t(c)]+.9*chance(id+51,unsigned(c));if(s>best){best=s;p.shaft=c;}}
        {const double step=2*pi/p.n;for(int c=0;c<=p.n;++c){const double g=-pi+c*step,m_=-pi+(c+.5)*step;p.edge.push_back({std::cos(g),std::sin(g)});p.middle.push_back({std::cos(m_),std::sin(m_)});}}plansOf().back().push_back(int(plans.size()));plans.push_back(std::move(p));}}
    // What else stands at the bundle: collars and their decks, spokes, harbours, towers on the decks. No piece within a metre of them.
    {struct Near {const Body* b;double low;};std::vector<const Body*> other;const auto isStrand=[&](const Body& b){return b.chain;};
        for(const Body& b:old){if(isStrand(b)||(b.lies?b.lift<16e3||b.lift>knot:b.y1<16e3||b.y0>knot))continue;const double mid=b.lies?b.lift:.5*(b.y0+b.y1),reach=civ::trunk::width(std::max(0.,mid),r.shape)*1.1+60;double in;if(b.lies){const double t=std::clamp(0.,std::min(b.y0,b.y1),std::max(b.y0,b.y1));in=len_(t*b.c,t*b.s)-std::max(b.r0,b.r1);}else in=std::min(len_(b.x0,b.z0),len_(b.x1,b.z1))-std::max(b.r0,b.r1);if(in<reach)other.push_back(&b);}
        size_t pairs=0,lengths=0;for(size_t index=0;index<plans.size();++index){WorkPlan& p=plans[index];int q=0,k=p.strand;while(k>=civ::trunk::rings[q].n)k-=civ::trunk::rings[q++].n;p.shut.assign(size_t(p.n),{});
            for(const Body* o:other){const Body& b=*o;double lo=b.y0,hi=b.y1;if(b.lies){const double r_=std::max(b.r0,b.r1);lo=b.lift-r_;hi=b.lift+r_;}if(hi<p.low||lo>p.high_)continue;const int steps=std::max(1,int(std::ceil((hi-lo)/60)));
                for(int e=0;e<steps;++e){const double y0=lo+(hi-lo)*e/steps,y1=lo+(hi-lo)*(e+1)/steps,h=.5*(y0+y1);if(h<p.low-60||h>p.high_)continue;const auto a=civ::trunk::strand(q,k,std::max(0.,h),r.shape);const double t=std::clamp((h-b.y0)/std::max(1e-6,b.y1-b.y0),0.,1.),R=std::max(b.r0,b.r1),in=b.lies||b.box?0:std::min(b.b0,b.b1);const double bx=b.x0+(b.x1-b.x0)*t,bz=b.z0+(b.z1-b.z0)*t;
                    const auto inside=[&](double x,double z){double d;if(b.lies){const double u=std::clamp(x*b.c+z*b.s,std::min(b.y0,b.y1),std::max(b.y0,b.y1));d=len_(x-u*b.c,z-u*b.s);}else d=len_(x-bx,z-bz);return d<R+1.5&&d>in-1.5;};
                    {double d;if(b.lies){const double u=std::clamp(a.x*b.c+a.z*b.s,std::min(b.y0,b.y1),std::max(b.y0,b.y1));d=len_(a.x-u*b.c,a.z-u*b.s);}else d=len_(a.x-bx,a.z-bz);const double far=a.r+workDeep+2;if(d>R+far||d<in-far)continue;}++pairs;
                    for(int c=0;c<p.n;++c){bool hit=false;for(int w=-2;w<=2&&!hit;++w)for(double out:{0.,5.,10.,workDeep+.5}){const double g=-pi+(c+.5+.25*w)*2*pi/p.n;if(inside(a.x+(a.r+out)*std::cos(g),a.z+(a.r+out)*std::sin(g))){hit=true;break;}}if(hit)p.shut[size_t(c)].push_back({y0-1,y1+1});}}}
            for(int c=0;c<p.n;++c){auto& s=p.shut[size_t(c)];std::sort(s.begin(),s.end());std::vector<std::array<double,2>> one;for(const auto& e:s)if(!one.empty()&&e[0]<=one.back()[1])one.back()[1]=std::max(one.back()[1],e[1]);else one.push_back(e);s=std::move(one);lengths+=s.size();
                for(const auto& e:s)for(size_t j=0;j<p.y.size();++j){const double top=j+1<p.y.size()?p.y[j+1]:1e30;if(p.y[j]<e[1]&&top>e[0]&&p.free[j][size_t(c)])p.free[j][size_t(c)]=2;}}}
        std::fprintf(stderr,"PERI_CIV_CABLE works keep clear of %zu other bodies at the bundle: %zu lengths of wall stay bare\n",other.size(),lengths);
        if(havens_()){double near_=1e30;for(const Berth& q:berths())near_=std::min(near_,len_(q.x,q.z)-q.room/2-q.length/2-civ::trunk::width(std::max(0.,q.y),r.shape));std::fprintf(stderr,"PERI_CIV_CABLE works: the nearest ship at a berth stays %.0f m from the bundle\n",near_);}}
    for(const Body& b:old){if(!b.chain||(b.style!=Core&&b.style!=Sheath&&b.style!=Dark)||b.y1<16e3)continue;for(size_t i=0;i<plans.size();++i)if(plans[i].seed==b.seed&&b.y0+1e-3>=plans[i].from&&b.y0+1e-3<plans[i].to){const auto& y=plans[i].y;const int j=int(std::upper_bound(y.begin(),y.end(),b.y0+1e-3)-y.begin())-1;if(j<0||j+1>=int(y.size())||b.y0>=plans[i].high_)break;Body w=b;w.style=Worked;w.r0+=workDeep;w.r1+=workDeep;w.cords=0;w.work=int(i)+1;w.lift=double(j);m.body.push_back(w);break;}}
    for(Body& b:m.body)if(b.chain&&b.style!=Worked)for(size_t i=0;i<plans.size();++i)if(plans[i].seed==b.seed&&b.y0+1e-3>=plans[i].from&&b.y0+1e-3<plans[i].to&&(b.style==Core||b.style==Sheath||b.style==Dark))b.work=int(i)+1;
    std::fprintf(stderr,"PERI_CIV_CABLE works: %zu strands in %zu ranges of height, %zu pieces of strand carry works, %.0f %% of their walls are free\n",plansOf().size(),plans.size(),m.body.size()-old.size(),100.*double(open_)/double(std::max<size_t>(1,cells)));
}
