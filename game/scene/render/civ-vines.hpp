// Part of struct Garden, included after civ-beds.hpp. Climbers on walls and shoots that hang over the edge of a bed.
// Codex has no such plant. Ours is only the way a shoot grows; leaf, stem, wind, light and shade are Codex's functions, with the
// leaf outline and colours of Codex's shrub in the biome's pigment.
struct CivVines {
    // Two climbers: small pointed leaves, and one with leaves 1.6 times as long and broader, fewer of them. One wall in three has the second.
    struct Kind {float size,broad;};
    static const Kind& kind(const civ::Vine& v){static constexpr Kind all[2]={{1.f,.30f},{1.6f,.40f}};return all[!v.hangs&&!v.wire&&(v.seed>>40)%3==0];}
    struct Node {civ::D3 at;Vec out;float radius,swing;int from;};            // from = previous node, -1 = the root
    struct Leaf {civ::D3 at;Vec way,out;float size,broad,tone,rank,swing,turn;float mass=0,ahead=0,spread=0;   // the leaves around it: see Veil
        float arch=.34f,bend=0,old=0;bool eaten=false;};                          // how far it curls, how far its midrib swings aside, 0 green .. 1 brown, holes
    // Leaves while a wall grows (`open`), then packed for as long as it is kept: 34 bytes instead of 104. Place in steps of the plant's own size / 65535
    // (under half a millimetre for 30 m), directions in 2 x 16 bit, the rest as 16-bit floats. Pictures near by and from afar use the packed ones, so they agree.
    struct Leaves {
        struct Small {uint16_t at[3];int16_t way[2],out[2];uint16_t size,broad,rank,swing,turn,mass,ahead,spread,bend;uint8_t tone,arch,old,eaten;};
        std::vector<Leaf> open;std::vector<Small> kept;civ::D3 low;double grain=0;
        size_t size()const{return kept.empty()?open.size():kept.size();}
        bool empty()const{return !size();}
        void clear(){open.clear();kept.clear();}
        size_t bytes()const{return open.capacity()*sizeof(Leaf)+kept.capacity()*sizeof(Small);}
        static void fold(Vec v,int16_t to[2]){                                       // the octahedron unfolded to a square
            const float s=1.f/(std::abs(v.x)+std::abs(v.y)+std::abs(v.z));float a=v.x*s,b=v.y*s;if(v.z<0){const float c=(1.f-std::abs(b))*(a<0?-1.f:1.f);b=(1.f-std::abs(a))*(b<0?-1.f:1.f);a=c;}
            to[0]=int16_t(std::lround(a*32767.f));to[1]=int16_t(std::lround(b*32767.f));
        }
        static Vec open_(const int16_t q[2]){float a=q[0]/32767.f,b=q[1]/32767.f;const float z=1.f-std::abs(a)-std::abs(b);if(z<0){const float c=(1.f-std::abs(b))*(a<0?-1.f:1.f);b=(1.f-std::abs(a))*(b<0?-1.f:1.f);a=c;}return unit(Vec{a,b,z});}
        static uint16_t half(float v){return uint16_t(_cvtss_sh(v,0));}
        static float full(uint16_t v){return _cvtsh_ss(v);}
        void close(){
            if(open.empty()){open.shrink_to_fit();return;}
            civ::D3 high=low=open[0].at;for(const auto& l:open){low={std::min(low.x,l.at.x),std::min(low.y,l.at.y),std::min(low.z,l.at.z)};high={std::max(high.x,l.at.x),std::max(high.y,l.at.y),std::max(high.z,l.at.z)};}
            grain=std::max({high.x-low.x,high.y-low.y,high.z-low.z,.01})/65535;kept.resize(open.size());
            for(size_t i=0;i<open.size();i++){const Leaf& l=open[i];Small& s=kept[i];const civ::D3 d=l.at-low;const double q[3]={d.x,d.y,d.z};for(int k=0;k<3;k++)s.at[k]=uint16_t(std::lround(q[k]/grain));fold(l.way,s.way);fold(l.out,s.out);
                s.size=half(l.size);s.broad=half(l.broad);s.rank=half(l.rank);s.swing=half(l.swing);s.turn=half(l.turn);s.mass=half(l.mass);s.ahead=half(l.ahead);s.spread=half(l.spread);s.bend=half(l.bend);
                s.tone=uint8_t(std::lround(limit(l.tone)*255.f));s.arch=uint8_t(std::lround(limit(l.arch*.5f)*255.f));s.old=uint8_t(std::lround(limit(l.old)*255.f));s.eaten=l.eaten;}
            std::vector<Leaf>().swap(open);
        }
        Leaf operator[](size_t i)const{
            const Small& s=kept[i];Leaf l{low+civ::D3{s.at[0]*grain,s.at[1]*grain,s.at[2]*grain},open_(s.way),open_(s.out),full(s.size),full(s.broad),s.tone/255.f,full(s.rank),full(s.swing),full(s.turn)};
            l.mass=full(s.mass);l.ahead=full(s.ahead);l.spread=full(s.spread);l.arch=s.arch/127.5f;l.bend=full(s.bend);l.old=s.old/255.f;l.eaten=s.eaten;return l;
        }
        struct Step {const Leaves* of;size_t i;Leaf operator*()const{return (*of)[i];}Step& operator++(){++i;return *this;}bool operator!=(const Step& o)const{return i!=o.i;}};
        Step begin()const{return {this,0};}
        Step end()const{return {this,kept.size()};}
    };
    struct Shoots {
        // The camera needs the mean directions of these same packed leaves.
        // Reconstruction of the wall texture belongs to its actual receivers.
        mutable std::once_flag directionsReady;
        mutable Vec leafAxis[8]{};
        mutable float leafArea[8]{};
        const civ::Vine* vine=nullptr;
        std::vector<Node> nodes;Leaves leaves;std::vector<int> feet;     // feet = where the plants leave the soil
        uint32_t pigment=0;float life=0,dry=0;Kind kind{1.f,.30f};civ::Scan scan;
        // Average for the wall itself once leaves are too small to draw: share covered, in squares of 0.25 m.
        static constexpr double square=.25;
        int across=0,down=0;double low=0;std::vector<float> cover;
        static constexpr size_t most=16000;
        static Vec small(civ::D3 a){return CivBeds::small(a);}
        static Vec flat(Vec v,Vec n){return step(v,n,-dot3(v,n));}
        void leaf(Dice& dice,civ::D3 at,Vec along,Vec out,Vec down,float side,float size,float swing){
            if(leaves.size()>=most)return;
            const Vec lateral=cross3(out,along);
            size*=.48f+.95f*dice();                                              // young and grown leaves side by side; the mean of size * size stays 1
            // The blade turns to the light: it hangs off its stalk, its face outwards and a little up.
            const float d0=dice(),d1=dice(),d2=dice();Vec way=unit(add(add(scale(lateral,side*(.30f+.9f*d0)),scale(down,.15f+1.1f*d1)),scale(out,.45f*d2)))      /* draws named: g++ and clang take arguments in different order */;
            const float d3=dice(),d4=dice();Vec face=unit(step(step(out,down,.10f-.9f*d3),lateral,2.1f*(d4-.5f)));
            face=unit(flat(face,way));
            const float stalk=size*(.25f+.35f*dice());
            const Vec foot=add(scale(lateral,side*stalk),scale(out,.012f+.5f*stalk));
            Leaf l{at+civ::D3{foot.x,foot.y,foot.z},way,face,size,(kind.broad+.06f)*(.75f+.5f*dice()),dice(),dice(),swing,dice()*6.283185f};
            // One in twenty is dead and rolled up, one in ten turns yellow, one in fifteen has been eaten at.
            const float fate=dice();l.old=fate<.05f?.75f+.25f*dice():fate<.15f?.15f+.4f*dice():0.f;l.arch=l.old>.6f?.75f+.4f*dice():.08f+.55f*dice();l.bend=.7f*(dice()-.5f);l.eaten=dice()<.067f;
            if(l.old>.6f){                                                      // dried: shrunk, narrow, hanging from its stalk, turned any way
                l.size*=.72f;l.broad*=.55f;l.way=unit(add(scale(down,1.f),scale(l.way,.35f)));l.out=unit(flat(add(l.out,scale(lateral,2.4f*(l.tone-.5f))),l.way));
            }else if(size<.055f)l.tone=.55f+.45f*l.tone;                       // young leaves are paler
            leaves.open.push_back(l);
        }
        // Does the whole blade lie before the same wall as its branch? Its middle line and both sides, against the scan and the listed openings.
        // A wall queried by a climber needs exactly the original contacts at
        // reached cells, including leaf tips, clearance and ledge neighbours.
        // Keep this private to one growth. Archive generation still surveys all.
        struct WallSamples {
            civ::Scan& grid;
            const civ::Vine& v;
            bool lazy;
            WallSamples(civ::Scan& g,const civ::Vine& plant,bool archive):grid(g),v(plant),lazy(false){
                if(archive||!v.world||!v.world->hit||CivFar::book().all||CivFar::book().only){
                    CivFar::survey(v,grid);
                    return;
                }
                lazy=true;CivFar::book().rays++;
                const auto& f=v.face;
                grid.none(f);
                if(v.world->land)for(int i=0;i<grid.across;i++){
                    const civ::D3 q=f.o+f.u*((i+.5)*civ::Scan::pace)+f.n*.15;
                    grid.foot[i]=civ::Scan::even(v.world->land(civ::unit(q))-std::sqrt(civ::dot(q,q)));
                }
            }
            float at(int i,int j){
                if(!lazy)return grid.at(i,j);
                // grid.free is a private sample-present map until this survey
                // is discarded. Every depth starts at the same miss value.
                const size_t k=size_t(j)*grid.across+i;
                if(!grid.free[k]){
                    grid.free[k]=1;
                    constexpr double pace=civ::Scan::pace,start=civ::Scan::start;
                    if(j>=std::max(0,int(grid.foot[i]/pace))){
                        const auto& f=v.face;
                        double t;civ::D3 n;bool wall=false;
                        if(v.world->hit(f.o+f.u*((i+.5)*pace)+f.up*((j+.5)*pace)+f.n*start,f.n*-1,start+.8,t,n,wall)&&wall&&t>.35&&civ::dot(n,f.n)>.7)
                            grid.depth[k]=civ::Scan::even(start-t);
                    }
                }
                return grid.depth[k];
            }
            double out(double a,double b){
                if(!lazy)return grid.out(a,b);
                const float d=at(grid.column(a),std::min(grid.up-1,std::max(0,int(b/civ::Scan::pace))));
                return d<1e8f?d:0;
            }
            bool open(int i,int j){
                constexpr double pace=civ::Scan::pace;
                const double a=(i+.5)*pace,b=(j+.5)*pace;
                if(!lazy)return grid.open(v.face,a,b,.2);
                if(!v.face.open(a,b,.2)||i<2||i>=grid.across-2||!(b>=grid.foot[i]))return false;
                const float d=at(i,j);
                if(!(d<1e8f))return false;
                for(int y=std::max(0,j-2);y<=std::min(grid.up-1,j+2);y++)for(int x=i-2;x<=i+2;x++){
                    if((y+.5)*pace<grid.foot[x]+pace)continue;
                    if(!(std::abs(at(x,y)-d)<.12f))return false;
                }
                return true;
            }
        };
        bool clear(const civ::Face& f,const Leaf& l,double out,WallSamples& sample)const{
            const Vec across_=scale(cross3(l.way,l.out),l.size*l.broad);
            for(int k=0;k<=4;k++)for(int s=-1;s<=1;s++){
                const Vec q=add(scale(l.way,l.size*.25f*k),scale(across_,k==0||k==4?0.f:float(s)));
                const civ::D3 d=l.at+civ::D3{q.x,q.y,q.z}-f.o;const double a=civ::dot(d,f.u),b=civ::dot(d,f.up);
                if(!f.open(a,b,0))return false;
                if(!scan.plain&&b>scan.foot[scan.column(a)]+civ::Scan::pace&&!(std::abs(sample.at(scan.column(a),std::clamp(int(b/civ::Scan::pace),0,scan.up-1))-out)<.12))return false;
            }
            return true;
        }
        // One or two old plants, not a wall full of young ones. From each root the plant takes the cells of the wall it reaches with the
        // least effort: along ledges, joints with a step and the edges of pipes it runs easily, upwards better than sideways, never over an
        // opening. The ways it took are its branches, each as thick as what it carries. The leaves are one mass over all of them.
        void climb(const civ::Vine& v,const CivBeds::Climate& here,double depth,double headroom,bool archive){
            const auto& f=v.face;
            const Vec U=small(f.u),W=small(f.up),N=small(f.n);
            Dice dice{uint32_t(v.seed)};
            constexpr double pace=civ::Scan::pace;                      // no leaf tip gets farther than gap from its branch
            WallSamples sample(scan,v,archive);
            const int A=scan.across,H=scan.up,cells=A*H;
            // Each cell is unknown, closed, flat or on a ledge.
            std::vector<uint8_t> state(cells);
            const auto open=[&](int i,int j){
                auto& s=state[j*A+i];
                if(s)return s>1;
                if(!sample.open(i,j)){s=1;return false;}
                s=2;
                if(!scan.plain){
                    const auto step=[&](int x,int y){if(x<0||y<0||x>=A||y>=H)return false;const float d=std::abs(sample.at(x,y)-sample.at(i,j));return d>.012f&&d<.12f;};
                    if(step(i,j+1)||step(i,j-1)||step(i+1,j)||step(i-1,j))s=3;
                }
                return true;
            };
            // Where can it root? The first places drawn that have soil and a free wall above it.
            const int plants=f.wide>9.&&dice()<.5f?2:1;
            struct Cell {float cost=1e30f;int from=-1;uint8_t done=0;};std::vector<Cell> way(cells);
            using Next=std::pair<float,int>;std::vector<Next> heap;const auto later=[](const Next& p,const Next& q){return p>q;};
            const float high=float(std::min({f.high,headroom,depth*8.,14.}))*(.45f+.55f*here.wet);
            float low_=1e9f;int rooted=0;
            for(int tries=0;tries<40&&rooted<plants;tries++){
                const double a0=std::max(.35,v.from),a1=std::min(f.wide-.35,v.to),a=a0+(a1-a0)*dice();if(a1<=a0)break;
                const int i=scan.column(a);const double soil=scan.foot[i];if(soil>f.high-1.)continue;
                if(v.pavedCheck){                                              // paving, a street or another house at the foot: nothing roots
                    const civ::D3 q=f.o+f.u*a+f.up*soil+f.n*.15,d=civ::unit(q);
                    if(soil<-.2||civ::growth().occupied(&d.x,civ::dot(q,d),0,.5))continue;
                }
                int j=std::max(0,int(std::ceil(soil/pace)));while(j<H&&j<int(soil/pace)+4&&!open(i,j))j++;
                if(j>=H||!open(i,j)||way[j*A+i].cost<1)continue;
                way[j*A+i].cost=0;heap.push_back({0.f,j*A+i});rooted++;low_=std::min(low_,float(soil));
            }
            if(!rooted)return;
            const uint32_t salt=uint32_t(v.seed>>17);
            const auto chance=[&](int x,int y,uint32_t s){return float(mixBits(uint32_t(x)*0x9e3779b1u^uint32_t(y)*0x85ebca77u^salt^s)&0xffffu)/65535.f;};
            const auto smooth=[&](double x,double y,uint32_t s){const int i=int(std::floor(x)),j=int(std::floor(y));const float p=smooth1(float(x-i)),q=smooth1(float(y-j));return (chance(i,j,s)*(1-p)+chance(i+1,j,s)*p)*(1-q)+(chance(i,j+1,s)*(1-p)+chance(i+1,j+1,s)*p)*q;};
            const size_t room=size_t(3700*(.55f+.45f*here.wet)*(.7f+.3f*dice()))*size_t(rooted)/size_t(plants);
            std::vector<int> taken;taken.reserve(room);
            while(!heap.empty()&&taken.size()<room){
                std::pop_heap(heap.begin(),heap.end(),later);const auto [cost,k]=heap.back();heap.pop_back();if(way[k].done)continue;
                way[k].done=1;taken.push_back(k);const int i=k%A,j=k/A;
                static constexpr int to[16][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1},{1,2},{-1,2},{2,1},{-2,1},{1,-2},{-1,-2},{2,-1},{-2,-1}};
                for(const auto& s:to){
                    const int x=i+s[0],y=j+s[1];if(x<0||y<0||x>=A||y>=H)continue;const int q=y*A+x;if(way[q].done)continue;
                    if((y+.5)*pace-low_>high||!open(x,y))continue;
                    const float l=float(pace)*std::sqrt(float(s[0]*s[0]+s[1]*s[1])),rise=s[1]*float(pace)/l;
                    const float effort=(rise>0?1.25f-.25f*rise:1.25f-1.1f*rise)*(state[q]==3?.45f:1.f)*(.45f+1.5f*smooth(x*.16,y*.16,1))*(.8f+.4f*chance(x,y,2));
                    const float c=cost+l*effort;if(c<way[q].cost){way[q].cost=c;way[q].from=k;heap.push_back({c,q});std::push_heap(heap.begin(),heap.end(),later);}
                }
            }
            const int count=int(taken.size());const float edge=std::max(.2f,way[taken.back()].cost);
            std::vector<int> index(cells,-1),from(count),carries(count,1),heavy(count,-1);std::vector<std::array<double,2>> at(count);
            for(int n=0;n<count;n++){
                const int k=taken[n];index[k]=n;from[n]=way[k].from<0?-1:index[way[k].from];
                at[n]={(k%A+.5)*pace+.05*(chance(k,0,3)-.5),(k/A+.5)*pace+.05*(chance(k,0,4)-.5)};
            }
            for(int n=count-1;n>0;n--)if(from[n]>=0){carries[from[n]]+=carries[n];int& h=heavy[from[n]];if(h<0||carries[n]>carries[h])h=n;}
            for(int turn=0;turn<4;turn++){                                       // wood bends slowly: branches lose the steps of the grid
                auto next=at;for(int n=0;n<count;n++)if(from[n]>=0&&heavy[n]>=0&&carries[n]>6)for(int c=0;c<2;c++)next[n][c]=.4*at[n][c]+.3*(at[from[n]][c]+at[heavy[n]][c]);
                at.swap(next);
            }
            for(int n=0;n<count;n++){
                const double a=at[n][0],b=at[n][1];const float radius=.0018f+.0008f*std::sqrt(float(carries[n]));
                nodes.push_back({f.o+f.u*a+f.up*b+f.n*(sample.out(a,b)+.8f*radius),N,radius,0.f,from[n]});
            }
            for(int n=0,first=count;n<first;n++)if(from[n]<0){                    // the foot: out of the soil, a little in front of the wall
                const Node top=nodes[n];const double soil=scan.foot[scan.column(at[n][0])];
                nodes.push_back({f.o+f.u*at[n][0]+f.up*(soil-.06)+f.n*(.03+1.5*top.radius),N,top.radius*1.25f,0.f,-1});
                feet.push_back(int(nodes.size())-1);nodes.push_back({top.at,N,top.radius*1.1f,0.f,int(nodes.size())-1});
            }
            // Leaves: closed where the plant is old, thin at its young border and around the bare foot, deeper over the thick branches.
            for(int n=0;n<count&&leaves.size()<most;n++){
                const double a=at[n][0],b=at[n][1];const float old=limit(1.f-way[taken[n]].cost/edge),over=float(b-scan.foot[scan.column(a)]);
                const float patch=smooth(a*1.1,b*1.1,5),many=5.4f*smooth1(old*6.f)*(.12f+.88f*smooth1((patch-.18f)*2.7f))*(.12f+.88f*smooth1((over-.25f)*1.1f))+.35f;
                const float thick=.03f+.17f*smooth1(old*2.5f)*(.4f+.6f*patch);
                Vec along=W;if(from[n]>=0){const float x=float(a-at[from[n]][0]),y=float(b-at[from[n]][1]),l=std::sqrt(x*x+y*y);if(l>1e-4f)along=add(scale(U,x/l),scale(W,y/l));}
                float side=chance(n,1,6)>.5f?1.f:-1.f;const double out=sample.out(a,b);
                for(int m=int(many*.54f/(kind.size*kind.size*(kind.broad+.06f))+dice());m>0;m--){
                    const float size=kind.size*(.060f+.045f*dice())*(.6f+.4f*limit(old*6.f))*(.8f+.2f*here.wet);
                    const size_t before=leaves.size();
                    leaf(dice,f.o+f.u*a+f.up*b+f.n*(out+thick*std::sqrt(dice())),along,N,scale(W,-1.f),side,size,0.f);side=-side;
                    if(leaves.size()>before&&!clear(f,leaves.open.back(),out,sample))leaves.open.pop_back();      // large leaves reach farther than gap
                }
            }
            low=0;measure(v,f.high);
        }
        void hang(const civ::Vine& v,const CivBeds::Climate& here){
            const auto& f=v.face;
            const Vec U=small(f.u),W=small(f.up),N=small(f.n);
            Dice dice{uint32_t(v.seed)};
            const float phase=dice()*6.283185f;
            const int count=std::max(1,int(f.wide/.085));
            for(int i=0;i<count&&leaves.size()<most;i++){
                double a=f.wide*(i+.5+(dice()-.5)*.9)/count;
                const float age=dice(),luck=dice();
                // Neighbours are one plant: lengths come in tufts, not as a comb.
                const float tuft=.5f+.32f*float(std::sin(a*5.3+phase))+.18f*float(std::sin(a*13.7+2.1*phase));
                if(luck>.25f+.75f*tuft*(.5f+.5f*here.wet))continue;
                const float length=float(v.drop)*(.12f+.88f*tuft*std::sqrt(age))*(.45f+.55f*here.wet);
                float side=dice()>.5f?1.f:-1.f,drift=.5f*(dice()-.5f);
                const float radius=.0016f+.0018f*age,high=float(v.lip[0])+.015f+.05f*dice(),fa=dice(),fb=dice(),far=float(v.lip[1])+.02f+.09f*fa*fb;
                int from=-1;
                const auto grow=[&](double b,double out,Vec along,float swing,bool green){
                    const civ::D3 at=f.o+f.u*a+f.up*b+f.n*out;
                    nodes.push_back({at,N,radius,swing,from});from=int(nodes.size())-1;
                    if(green){leaf(dice,at,along,swing>0?N:W,swing>0?scale(W,-1.f):N,side,(.03f+.038f*dice())*(.7f+.3f*here.wet),swing);side=-side;}
                };
                const double inside=.06+.2*dice();
                grow(-.02,-inside,W,0,false);grow(high,-.35*inside,add(scale(W,.7f),scale(N,.7f)),0,true);grow(high+.01,.5*far,N,0,true);
                // Over the kerb in a small bow, then straight down.
                for(float s=0;s<length;){
                    const float bow=far*(1.f+.25f*smooth1(s*5.f));
                    s+=.045f;drift=.9f*drift+.16f*(dice()-.5f);
                    a=std::clamp(a+.045*double(drift),.02,f.wide-.02);
                    grow(double(high)-s,bow,unit(add(scale(W,-1.f),scale(U,drift))),s,true);
                }
            }
            low=-v.drop-.15;measure(v,v.face.high);
        }
        // Up the wall as one stem, then along the wire, with shoots that hang from it. The stem winds round the wire and hides it.
        void string(const civ::Vine& v,const CivBeds::Climate& here){
            const auto& f=v.face;const Vec U=small(f.u),W=small(f.up),N=small(f.n);Dice dice{uint32_t(v.seed)};const float phase=dice()*6.283185f,wet=.45f+.55f*here.wet;
            const double tall=civ::dot(v.ends[0]-v.foot,f.up);double out=.03;int from=-1;
            const auto node=[&](civ::D3 at,Vec n,float radius,float swing){nodes.push_back({at,n,radius,swing,from});from=int(nodes.size())-1;};
            const auto size=[&]{return (.055f+.045f*dice())*(.7f+.3f*here.wet);};
            float side=1.f;feet.push_back(0);
            for(double h=-.06;h<tall-.04;h+=.08){
                double t;civ::D3 n;bool wall=false;const civ::D3 level=v.foot+f.up*std::max(.04,h);
                if(v.world&&v.world->hit&&v.world->hit(level+f.u*1.2,f.u*-1,2.4,t,n,wall)&&t>.3)out=1.2-t;
                const civ::D3 at=v.foot+f.up*h+f.u*(out+.012)+f.n*(.035*std::sin(1.9*h+phase));node(at,U,float(.013-.0009*h),0.f);
                if(h>.6)for(int k=0;k<2;k++){leaf(dice,at,W,U,scale(W,-1.f),side,size(),0.f);side=-side;}
            }
            const civ::D3 line=v.ends[1]-v.ends[0];const double l=std::sqrt(civ::dot(line,line));const int steps=std::max(4,int(l/.05));
            const auto on=[&](double t){return v.ends[0]+line*t-f.up*(4*v.sag*t*(1-t));};
            for(int i=0;i<=steps;i++){
                const double t=double(i)/steps;const float a=phase+19.f*float(t*l)/6.f,loose=.30f*std::sin(3.14159f*float(t));      // the wire's middle moves most in the wind
                const Vec round=add(scale(N,std::cos(a)),scale(W,std::sin(a)));
                node(on(t)+civ::D3{round.x,round.y,round.z}*.012,round,float(.0085-.0055*t),loose);const int stem=from;
                for(int k=0;k<3;k++){const float b=6.283185f*dice();const Vec o=unit(add(add(scale(N,std::cos(b)),scale(W,std::sin(b))),scale(W,.35f)));leaf(dice,on(t),U,o,scale(W,-1.f),side,size(),loose);side=-side;}
                const float along=float(t*l),tuft=.5f+.32f*std::sin(along*4.1f+phase)+.18f*std::sin(along*11.3f+2.1f*phase),luck=dice(),age=dice();
                if(t<.02||t>.98||luck>.35f+.65f*tuft)continue;
                const float length=(.10f+.60f*tuft*std::sqrt(age))*wet;float drift=.6f*(dice()-.5f),sway=.7f*(dice()-.5f);double x=t*l,z=0;
                for(float s=0;s<length;){
                    s+=.045f;drift=.9f*drift+.16f*(dice()-.5f);sway=.9f*sway+.16f*(dice()-.5f);x=std::clamp(x+.045*double(drift),.05,l-.05);z+=.045*double(sway);
                    const civ::D3 at=on(t)+f.u*(x-t*l)+f.n*z-f.up*double(s);const Vec o=dice()>.5f?N:scale(N,-1.f);
                    node(at,o,.0019f,loose+s);leaf(dice,at,unit(add(scale(W,-1.f),scale(U,drift))),o,scale(W,-1.f),side,size(),loose+s);side=-side;
                }
                from=stem;
            }
            low=0;measure(v,f.high);
        }
        void measure(const civ::Vine& v,double high){
            const auto& f=v.face;
            across=std::max(1,int(std::ceil(f.wide/square)));down=std::max(1,int(std::ceil((high-low)/square)));
            cover.assign(size_t(across)*down,0.f);
            const Vec N=small(f.n);
            for(const auto& l:leaves.open){
                const Vec half=scale(l.way,.5f*l.size);const civ::D3 d=l.at+civ::D3{half.x,half.y,half.z}-f.o;
                const int i=std::clamp(int(civ::dot(d,f.u)/square),0,across-1),j=std::clamp(int((civ::dot(d,f.up)-low)/square),0,down-1);
                cover[size_t(j)*across+i]+=area(l)*std::abs(dot3(l.out,N))/float(square*square);
            }
            for(float& c:cover)c=1.f-std::exp(-c);
            // For the mean shade: in squares of 12.5 cm the leaf area before the wall, how far its middle lies before each leaf, and its depth.
            constexpr double cell=.5*square;const int A=2*across,B=2*down;struct Heap {double m=0,z=0,zz=0;};std::vector<Heap> heap(size_t(A)*B);
            const auto place=[&](const Leaf& l,double& out){
                const Vec half=scale(l.way,.5f*l.size);const civ::D3 d=l.at+civ::D3{half.x,half.y,half.z}-f.o;out=civ::dot(d,f.n);
                return size_t(std::clamp(int((civ::dot(d,f.up)-low)/cell),0,B-1))*A+size_t(std::clamp(int(civ::dot(d,f.u)/cell),0,A-1));
            };
            double z=0;
            for(const auto& l:leaves.open){auto& h=heap[place(l,z)];const double m=area(l)*std::abs(dot3(l.out,N))/(cell*cell);h.m+=m;h.z+=m*z;h.zz+=m*z*z;}
            for(auto& l:leaves.open){const auto& h=heap[place(l,z)];if(h.m<=0)continue;const double mean=h.z/h.m;l.mass=float(h.m);l.ahead=float(mean-z);l.spread=float(std::sqrt(std::max(0.,h.zz/h.m-mean*mean)));}
        }
        // keep: gets the packed scan of the wall, empty if none was needed.
        IN_PLANTING void sow(const civ::Vine& v,std::vector<uint8_t>* keep=nullptr)
#ifdef PART_PLANTING
        {
            vine=&v;nodes.clear();leaves.clear();feet.clear();
            CivBeds::Climate here(v.root);
            if(CivicHabitat::managed()){
                const CivicHabitat local(v.root);
                here.pigment=local.pigment;here.life=local.life;here.wet=local.wet;
                dry=local.dry;
            }else dry=limit(here.dry*(1.f-here.wet));
            pigment=here.pigment;life=here.life;kind=CivVines::kind(v);
            if(v.wire)string(v,here);else if(v.hangs)hang(v,here);else climb(v,here,v.root.w.depth,v.root.w.headroom,keep!=nullptr);
            if(keep){keep->clear();if(!scan.plain&&scan.across)scan.pack(*keep);}
            scan=civ::Scan{};nodes.shrink_to_fit();leaves.close();              // only growing needs the scan
        }
#else
        ;
#endif
    };
    static float area(const Leaf& l){return 1.42f*l.size*l.size*l.broad;}       // of a leaf blade with this half width
    static size_t weigh(const Shoots& s){return sizeof(Shoots)+s.nodes.capacity()*sizeof(Node)+s.leaves.bytes()+(s.feet.capacity()+s.cover.capacity()+s.scan.depth.capacity()+s.scan.foot.capacity())*4+s.scan.free.capacity();}
    static std::shared_ptr<const Shoots> shoots(const civ::Vine& v,float gap=0){       // gap: metres from the viewer; far walls give way first
        // One store for walls and hanging edges, limited by bytes, shared by all cameras: civ-wallstore.hpp. A vine keeps its address as long as the program runs.
        static const bool count=std::getenv("PERI_CIV_VINES")!=nullptr;static auto& store=*new civ::WallStore<Shoots>(civ::wallBytes(),count);
        static const bool told=[]{if(count)std::atexit([]{const auto& c=store.count;std::fprintf(stderr,"PERI_CIV walls: asked %zu, grown %zu, of these again %zu, pushed out %zu, of these still in use %zu, at most %.1f MB held, largest %.2f MB\n",c.asked,c.grown,c.again,c.out,c.tight,c.most/1048576.,c.largest/1048576.);});return true;}();(void)told;
        return store.get(&v,[&](Shoots& s){s.sow(v);},[](const Shoots& s){return weigh(s);},gap);
    }
    // Detail by angle per pixel, so zoom counts. A leaf under 2.5 pixels is not drawn smaller: fewer leaves are drawn, each larger
    // by just as much as keeps the covered area. Under 1.5 pixels, step by step, the wall's own average takes over (civGreen).
    struct Share {float part,grow,seen;};
    static Share share(float pixelsPerMetre){
        const float px=.08f*pixelsPerMetre*(1.f/2.5f),f=std::min(1.f,px*px);
        const float cut=std::max(0.f,1.15f*f-1.f),mean=1.075f*f-cut*cut/(.3f*f);
        return {f,1.f/std::sqrt(mean),smooth1((2.5f*px-.45f)/1.1f)};     // leaves of 1.55 to 0.45 pixels give way to the average
    }
    static float keep(const Share& s,float rank){return limit((1.15f*s.part-rank)/(.15f*s.part));}
    struct Tones {
        Vec heart,flush;
        Tones(uint32_t pigment,float hue){                                       // the shrub's colours in sprout()
            const auto dye=heath::unpack(pigment);
            heart=dye.apply(blend({.021f,.112f,.071f},{.071f,.207f,.047f},hue));
            flush=dye.apply(blend({.219f,.53f,.278f},{.487f,.684f,.177f},hue));
        }
    };
    // The two paints of one leaf, its fresh end and its older one. Near and far take them from here, so both have the same colours.
    struct Dye {Vec fresh,old;};
    static Dye dye(const Tones& tone,const Leaf& l,float life){
        const Vec fresh=scale(tone.flush,(.42f+.5f*l.tone)*(.8f+.2f*life));Dye d{fresh,blend(tone.heart,fresh,.3f)};if(l.old<=0.f)return d;
        const Vec dying=l.old>.6f?Vec{.40f,.27f,.15f}:Vec{.58f,.53f,.20f};const float much=l.old>.6f?l.old:1.3f*l.old;
        return {blend(d.fresh,scale(dying,.75f+.5f*l.tone),much),blend(d.old,scale(dying,.6f+.4f*l.tone),much)};
    }
    static float hue(const civ::Vine& v){return .15f+.7f*float(uint32_t(v.seed>>20)&1023u)/1023.f;}
};
// Leaves shade each other and the wall. Up to 3.8 m from the eye the engine does that leaf by leaf (SunBrush), and from there to 6.88 m it
// lets the shade fade out. What fades is kept here as its mean, so that a wall does not grow brighter as one steps back.
// The formula and its numbers are SunBrush::receive(); only the leaf area around a point comes from the grown plant instead of the picture.
struct Veil {
    float area=0,slope=1,day=0;                                                    // leaf area towards the sun over area before the wall, 1 / cosine
    float loss(float mass,float ahead,float spread)const{                            // share of the sun's own light that does not arrive
        const float m=mass*area,front=limit(.5f+(ahead*slope-.025f)/(.054f+2.39f*spread*slope)),b=m*front;
        return day*.905f*b/(b+.613f);
    }
    static float near(float metres){return smooth1((6.88f-metres)*(1.f/3.08f));}     // SunBrush's own share at this distance
    static float dawn(float height){return smooth1((height+.043f)*5.7f);}
};
float civOwn=1.f;                                                                  // share of the sun's light for the leaves patch() makes next; 1 for all wild plants
IN_PLANTING void civVines(const Camera& c,const Frame& frame)
#ifdef PART_PLANTING
{
    const auto& g=civ::growth();
    if(g.vines.empty()||DeepFloor::absent(frame))return;
    const civ::D3 e{c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
    if(!g.near(&e.x,4000./civLens(c)))return;
    const float wide=c.tanHalf*float(c.w)/c.h;
    const float oldStrength=brush.strength,oldStress=stress;const bool oldHidden=brush.hidden;
    CIV_NOTE(Vines);
    const auto beside=[&](Vec p,float r){
        const float z=dot3(p,c.forward);
        return z<-r||std::abs(dot3(p,c.right))>z*wide+r*std::sqrt(1.f+wide*wide)||outside(p,r);
    };
    const auto close=civ::Growth::pick(g.vineGroups,[&](civ::D3 m,double r){
        const Vec p=CivBeds::small(m-e);const float b=float(r)+.05f;
        return CivVines::share(1.6f*focal/std::max(.25f,dot3(p,c.forward)-b)).seen>0.f&&(std::sqrt(dot3(p,p))-b<9.8f||!beside(p,b));
    });
    size_t turn=0;                                                                 // round 0: each thread grows its share of what is new, round 1: draw
    for(int round=shards>1?0:1;round<2;round++)for(const uint32_t number:close){
        const auto& v=g.vines[number];
        const Vec middle=CivBeds::small(v.middle-e);
        const float bound=float(v.bound),gap=std::max(.25f,std::sqrt(dot3(middle,middle))-bound),front=std::max(.25f,dot3(middle,c.forward)-bound);
        const float large=CivVines::kind(v).size;if(CivVines::share(large*focal/front).seen<=0.f)continue;
        const float strength=brush.active?smooth1((9.8f-gap)*.342f):0.f;       // near leaves shade each other and the wall
        const auto off=[&](Vec p,float r){
            const float z=dot3(p,c.forward);
            return z<-r||std::abs(dot3(p,c.right))>z*wide+r*std::sqrt(1.f+wide*wide)||outside(p,r);
        };
        if(off(middle,bound)&&strength<=0.f)continue;
        if(!round){if(turn++%size_t(shards)==size_t(shard))CivVines::shoots(v,gap);continue;}
        const auto plant=CivVines::shoots(v,gap);CIV_ASKED(1);
        const CivVines::Tones tone(plant->pigment,CivVines::hue(v));stress=plant->dry;       // curvedPatch() tints with it
        const Vec N=CivBeds::small(v.face.n),U=CivBeds::small(v.face.u),W=CivBeds::small(v.face.up);
        const Veil veil=CivFar::leafVeil(number,v,*plant,{dot3(sun,U),dot3(sun,W),dot3(sun,N)},Veil::dawn(dot3(frame.up,sun)));const float exact=brush.active&&veil.day>0.f?brush.light/veil.day:0.f;
        const Vec breeze=currentWind.grass(middle,U,cross3(U,radialUp));
        const auto moved=[&](Vec p,float swing){
            if(swing<=0.f)return p;
            Vec s=scale(breeze,std::min(.16f,.11f*swing*swing));
            const float in=dot3(s,N);if(in<0.f&&!v.wire)s=step(s,N,-in);                 // never into the wall
            return add(p,s);
        };
        for(size_t i=size_t(shard);i<plant->nodes.size();i+=size_t(shards)){
            const auto& q=plant->nodes[i];if(q.from<0)continue;
            const auto& p=plant->nodes[size_t(q.from)];
            const Vec b=moved(CivBeds::small(q.at-e),q.swing),a=moved(CivBeds::small(p.at-e),p.swing);
            const float dist=std::sqrt(dot3(b,b)),width=q.radius*focal/std::max(.1f,dist);
            const float fade=smooth1((width-.12f)*4.f);
            if(fade<=0.f||off(b,.12f))continue;
            brush.strength=0.f;brush.hidden=false;
            wood(a,b,q.radius,fade,.4f);
            if(i%5==0&&q.swing<=0.f&&!v.wire)addBlade(view,b,q.out,.16f,.16f,.35f*fade,.4f,-1);   // contact shade on the wall
        }
        for(size_t i=size_t(shard);i<plant->leaves.size();i+=size_t(shards)){
            const auto l=plant->leaves[i];
            const Vec p=moved(CivBeds::small(l.at-e),l.swing);
            const float dist=std::max(.1f,std::sqrt(dot3(p,p))),scalePx=focal/dist;
            const auto s=CivVines::share(large*focal/std::max(.1f,dot3(p,c.forward)));   // depth, not distance: the same pixel size as in civGreen
            const float fade=s.seen*CivVines::keep(s,l.rank);
            if(fade<=.002f)continue;
            const float size=l.size*s.grow,r=size*l.broad;
            const bool hidden=off(p,1.3f*size);
            if(hidden&&strength<=0.f)continue;
            brush.strength=strength;brush.hidden=hidden;
            civOwn=1.f-veil.loss(l.mass,l.ahead,l.spread)*(1.f-exact*Veil::near(dist));
            const float beat=currentWind.flutter(p,l.turn);
            const Vec side=cross3(l.way,l.out);
            const Vec way=unit(step(step(l.way,l.out,.10f*beat),side,.05f*beat));
            const Vec chord=scale(way,size),camber=scale(l.out,size*l.arch),swing=scale(side,2.f*r*l.bend);         // arched over its midrib, like the shrub's leaf, and swung aside
            const Vec tip=add(p,chord),centre=step(step(step(p,chord,.5f),camber,.25f),swing,.5f);
            // patch() leaves out ribs, veins and spots on small leaves and gives every leaf a pale rim one pixel wide: see CivFar::steady().
            const auto [fresh,old]=CivVines::dye(tone,l,plant->life);const int outline=l.eaten?42:41;      // 41 and 42: a matt blade, 42 with holes (garden.hpp)
            const float along=dot3(way,p)/dist,half=r*focal/std::max(1.f,dot3(p,c.forward))*std::abs(dot3(l.out,p))/dist/std::sqrt(std::max(.01f,1.f-along*along));   // half width in pixels as seen
            const Vec bright=CivFar::steady(fresh,half),dark=CivFar::steady(old,half),mid=CivFar::steady(blend(fresh,old,.15f),half);
            const Vec tangent=scale(chord,.5f),rise=add(step(tangent,camber,.5f),swing),fall=add(step(tangent,camber,-.5f),scale(swing,-1.f));
            const float px=size*scalePx,coarse=smooth1((px-8.f)/14.f),fine=smooth1((px-32.f)/25.f);
            curvedPatch(p,centre,side,r,r,dark,mid,fade,l.turn,3,0,.5f,rise,tangent,coarse,fine,0.f,outline);
            curvedPatch(centre,tip,side,r,r,mid,bright,fade,l.turn,3,.5f,.5f,tangent,fall,coarse,fine,0.f,outline);
        }
    }
    brush.strength=oldStrength;brush.hidden=oldHidden;stress=oldStress;civOwn=1.f;
}
#else
;
#endif
// FAR LEVEL. One small map per wall: covered share in squares of 0.25 m, halved again and again for larger pixels. Made from the
// very leaves that are drawn near by, kept for good (about 2 kB for a wall of 10 x 10 m), all made when the town is planted.
struct CivFar {
    struct Map {int across=0,down=0;std::vector<uint8_t> cover,wood;};           // wood: share of the wall between the leaves that stems hide
    // Stems thinner than a third of a pixel fade out in civVines. What fades stays here: area, bark and direction of the stems that grew.
    Vec bark{};float upright=0;static constexpr int sizes=16;float gone[sizes]{};     // gone: part of their area no longer drawn, for pixels of 1 mm * 1.5^k
    static float drawn(float pixels){return smooth1((pixels-.12f)*4.f);}              // of a stem with this radius in pixels, as in civVines
    float missing(float pixel)const{const float x=std::clamp(std::log(std::max(1e-6f,pixel/.001f))/std::log(1.5f),0.f,float(sizes-1)-.001f);const int k=int(x);return gone[k]+(gone[k+1]-gone[k])*(x-k);}
    // Bark as Garden::tube() paints it seen close, its own lines, at the front of one stem.
    static Vec barkOf(Vec way,Vec out,float radius,float seed){
        const V axis(way),b=V(out)*F(radius);const F v(0.f);const F crease=noise(b*24.7f+axis*(v*2.7f+seed*6.8f)),pore=noise((b*24.7f+axis*(v*2.7f+seed*6.8f))*3.87f+V(crease*.18f,F(0.f),F(0.f))),scales=noise(b*173.f+axis*(v*63.f));
        const F grooved=bell(crease*7.7f+.36f*pore),sap=smooth(.19f,.56f,pore+.41f*crease+.30f*scales),grooves=sat(.43f+.498f*crease+.27f*pore+.14f*seed+.21f*scales);
        V paint=mix(V(.111f,.081f,.041f),V(.536f,.423f,.307f),grooves);paint=mix(paint,V(.24f,.39f,.212f),sap*.71f);paint=paint*(1.f-.36f*grooved);
        alignas(64) float x[sizeof(F)/4],y[sizeof(F)/4],z[sizeof(F)/4];std::memcpy(x,&paint.x,sizeof x);std::memcpy(y,&paint.y,sizeof y);std::memcpy(z,&paint.z,sizeof z);return {x[0],y[0],z[0]};
    }
    std::vector<Map> maps;double low=0;Vec paint{};bool some=false;size_t wall=~size_t(0);
    // What drawLeaf() adds to the paint of a leaf seen large: ribs, veinlets, pores and spots, its own lines, as the mean over the blade.
    // Nothing chosen here. Its pale rim is one pixel wide at any size, so on a large leaf it is next to nothing and left out.
    // Light goes with the square of paint, so the spread counts too.
    struct Relief {Vec mean,spread;};
    static const Relief& relief(){
        static const Relief both=[]{
            double sum[3]{},square[3]{},all=0;alignas(64) float x[sizeof(F)/4],y[sizeof(F)/4],z[sizeof(F)/4];constexpr int lanes=int(sizeof(F)/4);
            for(int p=0;p<4;p++)for(int i=0;i<96;i++)for(int j=0;j<96;j++){
                const float a=(i+.5f)/96,u=limit((a-.084f)*1.091703f),taper=limit(std::max(.071f*(1.f-u),.964f*std::sqrt(limit(4.f*u*(1.f-u)))*(1.118f-.376f*u))),phase=1.5708f*p+.4f;
                const F age(a),side((j+.5f)/48-1.f),q=absF(side),rim=pow4(sat(q)),rib=bell(side*(29.f+27.f*age)),ridge=age*47.15f-5.931f*q-2.37f*q*q+phase;
                const F veinlets=pow16(sat(sine(ridge+.29f*sine(age*18.f+phase))))*(.067f-.031f*q),facet=sine(age*49.7f-q*6.87f+phase+.43f);
                const F grain=sine(age*158.f-34.f*q+phase*.88f+facet*.53f),pore=sine(side*54.f+age*18.f+phase*1.72f+facet),edge=sine(side*9.f+age*20.f+phase)*rim;
                F light=.127f*rib+veinlets+.014f*facet+.008f*grain+.006f*pore+.017f*edge;light=light+.053f*rim+.038f*side;
                const V uv(age*29.12f,side*7.82f,F(phase));const F blot=noise(uv),tissue=noise(uv*5.623f+V(blot*.21f,F(.31f),F(2.1f)));
                light=light+.046f*blot+.021f*tissue;const F spot=smooth(.41f,.84f,blot+.33f*tissue)*(.41f+.59f*age);
                const V more=V(.93f,.95f,.56f)*light+V(.143f,.053f,-.078f)*spot;
                std::memcpy(x,&more.x,sizeof x);std::memcpy(y,&more.y,sizeof y);std::memcpy(z,&more.z,sizeof z);sum[0]+=taper*x[lanes-1];sum[1]+=taper*y[lanes-1];sum[2]+=taper*z[lanes-1];all+=taper;
                square[0]+=taper*x[lanes-1]*x[lanes-1];square[1]+=taper*y[lanes-1]*y[lanes-1];square[2]+=taper*z[lanes-1]*z[lanes-1];
            }
            Relief q;float* m[3]={&q.mean.x,&q.mean.y,&q.mean.z};float* s[3]={&q.spread.x,&q.spread.y,&q.spread.z};
            for(int k=0;k<3;k++){*m[k]=float(sum[k]/all);*s[k]=float(std::max(0.,square[k]/all-(sum[k]/all)*(sum[k]/all)));}
            return q;
        }();
        return both;
    }
    // The pale rim of drawLeaf(), its own lines, as the mean over a blade whose half width is so many pixels.
    static float rim(float half){
        constexpr int count=32;static const std::array<float,count> table=[]{
            std::array<float,count> to{};const auto smooth=[](float a,float b,float x){return smooth1((x-a)/(b-a));};
            for(int k=0;k<count;k++){
                const float R=.0625f*std::exp2(.5f*k);double sum=0,all=0;
                for(int i=0;i<64;i++){
                    const float age=(i+.5f)/64,u=limit((age-.084f)*1.091703f),w=R*limit(std::max(.071f*(1.f-u),.964f*std::sqrt(limit(4.f*u*(1.f-u)))*(1.118f-.376f*u)));
                    const float far=w+.6f;const int n=std::max(64,int(16*far));
                    for(int j=0;j<n;j++){
                        const float v=far*((2*j+1.f)/n-1.f),l=w+v,r=w-v,cover=limit(limit(l*.854f+.5f)+limit(r*.854f+.5f)-1.f)*far/n;
                        sum+=cover*limit(1.f-std::min(l,r))*smooth(.04f,.59f,l+r)*.039f*(.23f+.77f*age);all+=cover;
                    }
                }
                to[size_t(k)]=float(sum/std::max(1e-12,all));
            }
            return to;
        }();
        const float x=std::clamp(2.f*std::log2(std::max(1e-6f,half)*16.f),0.f,count-1.001f);const int k=int(x);return table[size_t(k)]+(table[size_t(k)+1]-table[size_t(k)])*(x-k);
    }
    // The paint of a leaf seen large, as its mean light: root of (paint + mean)^2 + spread.
    static Vec whole(Vec p){const auto& q=relief();const auto f=[](float p,float m,float s){return std::sqrt((p+m)*(p+m)+s);};return {f(p.x,q.mean.x,q.spread.x),f(p.y,q.mean.y,q.spread.y),f(p.z,q.mean.z,q.spread.z)};}
    // The paint to hand to drawLeaf() so that a leaf of this half width in pixels gives the same mean light as one seen large.
    // detail: patch()'s own rule for the part of the relief it draws. Near by this is the paint itself.
    static Vec steady(Vec p,float half){
        const auto& q=relief();float d=limit(.236f*half);if(d<=.035f)d=0.f;const float edge=rim(half);const Vec all=whole(p);
        const auto f=[&](float a,float m,float s,float tint){return std::max(0.f,std::sqrt(std::max(0.f,a*a-d*d*s))-d*m-tint*edge);};
        return {f(all.x,q.mean.x,q.spread.x,.98f),f(all.y,q.mean.y,q.spread.y,.88f),f(all.z,q.mean.z,q.spread.z,.38f)};
    }
    // Which cells of the wall the leaves hide, with the blade's own outline: fine x fine cells in each square of 0.25 m. Seen along a ray d:
    // shearU, shearW = d.u / d.n and d.up / d.n; a leaf before the wall hides a place beside its foot.
    static std::vector<uint8_t> hidden(const CivVines::Shoots& s,const civ::Face& face,int fine,float shearU=0,float shearW=0){
        const double cell=CivVines::Shoots::square/fine;const int A=s.across*fine,B=s.down*fine;std::vector<uint8_t> hit(size_t(A)*B,0);
        const Vec n=CivBeds::small(face.n),U=step(CivBeds::small(face.u),n,-shearU),W=step(CivBeds::small(face.up),n,-shearW);
        for(const auto& l:s.leaves){
            const Vec side=cross3(l.way,l.out);const civ::D3 d=l.at-face.o;const double z=civ::dot(d,face.n),x=(civ::dot(d,face.u)-z*shearU)/cell,y=(civ::dot(d,face.up)-z*shearW-s.low)/cell;
            const double ax=l.size*dot3(l.way,U)/cell,ay=l.size*dot3(l.way,W)/cell,r=l.size*l.broad,bx=r*dot3(side,U)/cell,by=r*dot3(side,W)/cell,det=ax*by-ay*bx;
            if(std::abs(det)<1e-3)continue;
            const double w=std::abs(bx),h=std::abs(by);
            const int i0=std::max(0,int(std::floor(x+std::min(0.,ax)-w))),i1=std::min(A-1,int(std::ceil(x+std::max(0.,ax)+w))),j0=std::max(0,int(std::floor(y+std::min(0.,ay)-h))),j1=std::min(B-1,int(std::ceil(y+std::max(0.,ay)+h)));
            for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++){
                const double p=i+.5-x,q=j+.5-y,a=(p*by-q*bx)/det,v=(q*ax-p*ay)/det;if(a<0||a>1)continue;
                const float u=limit((float(a)-.084f)*1.091703f);if(std::abs(v)<=limit(std::max(.071f*(1.f-u),.964f*std::sqrt(limit(4.f*u*(1.f-u)))*(1.118f-.376f*u))))hit[size_t(j)*A+i]=1;
            }
        }
        return hit;
    }
    // From the side, leaves at different depths hide each other less than chance says. By how much is counted for eight directions:
    // to the left, right, down and up, at slopes .7 and 2. sideways() is the factor on the exponent in civGreen, 1 seen straight on.
    float askew[4][2]={{1,1},{1,1},{1,1},{1,1}};
    float sideways(float u,float w)const{
        const float all=u*u+w*w,s=std::sqrt(all);if(s<1e-4f)return 1.f;
        const auto at=[&](int k){return s<.7f?1.f+(askew[k][0]-1.f)*s/.7f:askew[k][0]+(askew[k][1]-askew[k][0])*limit((s-.7f)/1.3f);};
        return (at(u<0?0:1)*u*u+at(w<0?2:3)*w*w)/all;
    }
    float slant(Vec d)const{                                                        // d = a ray in u, up, n of the wall: leaf area it meets over leaf area seen straight on
        float seen=0,front=0;for(int j=0;j<ways;j++){seen+=part[j]*std::abs(dot3(way[j],d));front+=part[j]*std::abs(way[j].z);}return seen/std::max(1e-6f,front)/std::max(.08f,std::abs(d.z));
    }
    void lean(const CivVines::Shoots& s,const civ::Face& face,const std::vector<float>& straight){
        for(int k=0;k<4;k++)for(int m=0;m<2;m++){
            const float h=(k&1?1.f:-1.f)*(m?2.f:.7f),u=k<2?h:0.f,w=k<2?0.f:h;double real=0;const auto hit=hidden(s,face,20,u,w);for(uint8_t v:hit)real+=v;real/=400.;
            double a=0,b=12;for(int turn=0;turn<30;turn++){const double x=.5*(a+b);double sum=0;for(float c:straight)sum+=1-std::pow(1.-std::min(c,.995f),x);(sum<real?a:b)=x;}
            askew[k][m]=float(a)/slant(unit({-u,-w,-1.f}));
        }
    }
    // Share of each square of 0.25 m that the leaves really hide, seen straight on, and the stems between them.
    std::vector<float> counted(const CivVines::Shoots& s,const civ::Face& face,std::vector<float>& between){
        constexpr int fine=40;constexpr double cell=CivVines::Shoots::square/fine;const int A=s.across*fine,B=s.down*fine;const auto hit=hidden(s,face,fine);const Vec W=CivBeds::small(face.up);
        std::vector<float> to(size_t(s.across)*s.down);
        for(int j=0;j<B;j++)for(int i=0;i<A;i++)to[size_t(j/fine)*s.across+i/fine]+=hit[size_t(j)*A+i]*(1.f/(fine*fine));
        // The stems, where no leaf hides them. .872: a stem piece tapers to .744 of its radius.
        between.assign(to.size(),0.f);double all=0,up=0,paint2[3]{},left[sizes]{};
        for(const auto& q:s.nodes){
            if(q.from<0)continue;const auto& p=s.nodes[size_t(q.from)];const civ::D3 e=q.at-p.at;const double l=std::sqrt(civ::dot(e,e));if(l<3e-4)continue;
            const Vec way=CivBeds::small(e*(1/l));const double inWall=std::sqrt(std::max(0.,1-double(dot3(way,CivBeds::small(face.n)))*dot3(way,CivBeds::small(face.n)))),rise=dot3(way,W);
            const int n=std::max(1,int(l/cell));const double piece=2*.872*q.radius*l/n*inWall;double seen=0;
            for(int k=0;k<n;k++){const civ::D3 d=p.at+e*((k+.5)/n)-face.o;const int i=int(std::floor(civ::dot(d,face.u)/cell)),j=int(std::floor((civ::dot(d,face.up)-s.low)/cell));
                if(i<0||j<0||i>=A||j>=B||hit[size_t(j)*A+i])continue;seen+=piece;between[size_t(j/fine)*s.across+i/fine]+=float(piece/(CivVines::Shoots::square*CivVines::Shoots::square));}
            if(seen<=0)continue;
            all+=seen;up+=seen*rise*rise/std::max(1e-9,inWall*inWall);const Vec b=barkOf(way,q.out,q.radius,.4f);paint2[0]+=seen*b.x*b.x;paint2[1]+=seen*b.y*b.y;paint2[2]+=seen*b.z*b.z;
            for(int k=0;k<sizes;k++)left[k]+=seen*(1-drawn(q.radius/(.001f*std::pow(1.5f,float(k)))));
        }
        if(all>0){bark={float(std::sqrt(paint2[0]/all)),float(std::sqrt(paint2[1]/all)),float(std::sqrt(paint2[2]/all))};upright=float(up/all);for(int k=0;k<sizes;k++)gone[k]=float(left[k]/all);}
        for(size_t k=0;k<to.size();k++)between[k]=to[k]>.98f?0.f:limit(between[k]/(1.f-to[k]));
        return to;
    }
    static constexpr int ways=8;Vec way[ways]{};float part[ways]{};               // directions of the real leaves in u, up, n of the wall, and their share
    float depth=0,spread=0;                                                       // of the leaves before the wall, metres
    static constexpr int steps=12;float shade[steps]{};                          // mean loss of the leaves one sees, for area = 0.5 * 1.5^k
    static void directions(const civ::Vine& v,const CivVines::Shoots& s,
                           Vec (&way)[ways],float (&part)[ways]){
        // Eight mean directions instead of all leaves: each leaf counts with its arch and its curl, sorted by which side of the mean it faces.
        const Vec U=CivBeds::small(v.face.u),W=CivBeds::small(v.face.up),N=CivBeds::small(v.face.n);Vec mean{};
        const auto each=[&](auto use){for(const auto& l:s.leaves){const Vec side=cross3(l.way,l.out);for(int k=0;k<4;k++){const Vec q=unit(step(step(l.out,l.way,(k&1?.588f:-.588f)*l.arch),side,k&2?.2f:-.2f));use(Vec{dot3(q,U),dot3(q,W),dot3(q,N)},CivVines::area(l));}}};
        float all=0;each([&](Vec q,float a){mean=step(mean,q,a);all+=a;});mean=scale(mean,1.f/all);
        each([&](Vec q,float a){const int k=(q.x>mean.x)+2*(q.y>mean.y)+4*(q.z>mean.z);way[k]=step(way[k],q,a);part[k]+=a;});
        for(int k=0;k<ways;k++){part[k]/=all;way[k]=part[k]>0?unit(way[k]):Vec{0,0,1};}
    }
    static Veil leafVeil(size_t k,const civ::Vine& v,const CivVines::Shoots& s,Vec sun,float day){
        // An external image, including a deliberately absent one, stays authoritative.
        const auto& b=book();
        if(b.all||b.only)return of(k).veil(sun,day);
        const bool present=!s.leaves.empty();
        if(present)std::call_once(s.directionsReady,[&]{directions(v,s,s.leafAxis,s.leafArea);});
        return projectedVeil(sun,day,present,s.leafAxis,s.leafArea);
    }
    Veil veil(Vec s,float day)const{return projectedVeil(s,day,some,way,part);}
    static Veil projectedVeil(Vec s,float day,bool some,const Vec (&way)[ways],const float (&part)[ways]){                                              // s = the sun in u, up, n of the wall
        Veil q;q.slope=1.f/std::max(.15f,std::abs(s.z));float to=0,front=0;
        for(int k=0;k<ways;k++){to+=part[k]*std::abs(dot3(way[k],s));front+=part[k]*std::abs(way[k].z);}
        q.area=to/std::max(1e-6f,front)*q.slope;q.day=some?day:0.f;return q;
    }
    float leaves(const Veil& q)const{
        const float x=std::clamp(std::log(std::max(1e-6f,q.area/.5f))/std::log(1.5f),0.f,float(steps-1)-.001f);const int k=int(x);return q.day*(shade[k]+(shade[k+1]-shade[k])*(x-k));
    }
    IN_PLANTING void make(const civ::Vine& v,std::vector<uint8_t>* keep=nullptr)
#ifdef PART_PLANTING
    {
        // File creation and validation require new geometry rays and the exact scan bytes.
        // On a draw use the same immutable grown plant as the near pass. Far-only
        // requests get the lowest retention priority in the existing bounded store.
        CivVines::Shoots scan;
        if(keep)scan.sow(v,keep);
        const auto plant=keep?std::shared_ptr<const CivVines::Shoots>{}:CivVines::shoots(v,1.e6f);
        const CivVines::Shoots& s=plant?*plant:scan;
        low=s.low;some=!s.leaves.empty();if(!some)return;
        const CivVines::Tones tone(s.pigment,CivVines::hue(v));
        // Mean of the colours civVines gives its leaves. Light goes with the square of paint, so it is the root of the mean square.
        double sum2[3]{},weight2=0;for(const auto& l:s.leaves){
            const auto d=CivVines::dye(tone,l,s.life);const Vec bright=colorLeaves(d.fresh,s.dry),dark=colorLeaves(d.old,s.dry),mid=blend(bright,dark,.15f);const double a=CivVines::area(l);weight2+=a;
            const auto add2=[&](int k,float x,float y,float z){sum2[k]+=a*.25*(double(x)*x+2.*y*y+double(z)*z);};add2(0,dark.x,mid.x,bright.x);add2(1,dark.y,mid.y,bright.y);add2(2,dark.z,mid.z,bright.z);
        }
        paint={float(std::sqrt(sum2[0]/weight2)),float(std::sqrt(sum2[1]/weight2)),float(std::sqrt(sum2[2]/weight2))};
        std::call_once(s.directionsReady,[&]{directions(v,s,s.leafAxis,s.leafArea);});
        for(int i=0;i<ways;i++){way[i]=s.leafAxis[i];part[i]=s.leafArea[i];}
        double weight=0,sum=0,far2=0;for(const auto& l:s.leaves){const Vec half=scale(l.way,.5f*l.size);const double z=civ::dot(l.at+civ::D3{half.x,half.y,half.z}-v.face.o,v.face.n),a=CivVines::area(l);weight+=a;sum+=a*z;far2+=a*z*z;}
        depth=float(sum/weight);spread=float(std::sqrt(std::max(0.,far2/weight-double(depth)*depth)));
        for(int k=0;k<steps;k++){                                                 // the leaves behind others count less: one does not see them
            Veil q;q.day=1;q.area=.5f*std::pow(1.5f,float(k));q.slope=std::max(1.f,q.area);double w=0,lost=0;
            for(const auto& l:s.leaves){const float front=limit(.5f+(l.ahead-.025f)/(.054f+2.39f*l.spread));const double a=CivVines::area(l)*std::exp(-l.mass*front);w+=a;lost+=a*q.loss(l.mass,l.ahead,l.spread);}
            shade[k]=float(lost/w);
        }
        Map m;m.across=s.across;m.down=s.down;std::vector<float> between;const auto straight=counted(s,v.face,between);lean(s,v.face,straight);for(float c:straight)m.cover.push_back(uint8_t(std::lround(255*limit(c))));for(float c:between)m.wood.push_back(uint8_t(std::lround(255*c)));
        maps.push_back(m);
        coarser();
    }
#else
    ;
#endif
    void coarser(){
        while(maps.back().across>1||maps.back().down>1){
            const Map& a=maps.back();Map b;b.across=(a.across+1)/2;b.down=(a.down+1)/2;b.cover.resize(size_t(b.across)*b.down);b.wood.resize(b.cover.size());
            for(int j=0;j<b.down;j++)for(int i=0;i<b.across;i++){
                int sum=0,stems=0;for(int k=0;k<4;k++){const int x=2*i+(k&1),y=2*j+(k>>1);if(x<a.across&&y<a.down){sum+=a.cover[size_t(y)*a.across+x];stems+=a.wood[size_t(y)*a.across+x];}}
                b.wood[size_t(j)*b.across+i]=uint8_t((stems+2)/4);
                b.cover[size_t(j)*b.across+i]=uint8_t((sum+2)/4);
            }
            maps.push_back(std::move(b));
        }
    }
    float level(int k,double a,double b,std::vector<uint8_t> Map::* what)const{
        const Map& m=maps[size_t(k)];const double c=CivVines::Shoots::square*(1<<k),x=a/c-.5,y=(b-low)/c-.5;
        const int i=int(std::floor(x)),j=int(std::floor(y));const float u=float(x-i),w=float(y-j);
        const auto at=[&](int p,int q){return p<0||q<0||p>=m.across||q>=m.down?0.f:(m.*what)[size_t(q)*m.across+p]*(1.f/255.f);};
        return (at(i,j)*(1-u)+at(i+1,j)*u)*(1-w)+(at(i,j+1)*(1-u)+at(i+1,j+1)*u)*w;
    }
    float cover(double a,double b,double pixel,std::vector<uint8_t> Map::* what=&Map::cover)const{
        const double want=std::max(0.,std::log2(std::max(1e-6,pixel/CivVines::Shoots::square)));
        const int k=std::min(int(want),int(maps.size())-1),n=std::min(k+1,int(maps.size())-1);const float f=float(std::min(1.,want-int(want)));
        return level(k,a,b,what)*(1-f)+level(n,a,b,what)*f;
    }
    // Far images of the town's walls; index = number in growth().vines. An image depends on its wall alone, so it is the same whenever and by whomever it is made
    // or read, and no picture depends on what was kept. At most 8,192 stay in memory, the least used goes first, however far a player walks.
    struct Store {size_t count=0;std::atomic<size_t> times{0},read{0};std::atomic<int64_t> spent{0};size_t size()const{return count;}};
    static Store& store(){static Store s;return s;}
    // All far images of a town in one file, so that a worker reads them before it joins and makes none during a request. level 0 only, the coarser ones follow from it.
    //   PERI_CIV_FAR=FILE            opened before the first picture; a missing, broken or foreign file is refused and said so: then walls stay bare from afar, none is made
    //   PERI_CIV_FAR_MAKE=THREADS    no such file: make all of them now with so many threads and write it
    static constexpr uint64_t mark=0x3430524146564943ull;
    static uint64_t knot(uint64_t h,const void* p,size_t n){const auto* c=static_cast<const uint8_t*>(p);while(n){uint64_t w=0;const size_t m=std::min(n,sizeof w);std::memcpy(&w,c,m);h=civ::mix64(h^w)+0x9e3779b97f4a7c15ull;c+=m;n-=m;}return h;}
    static uint64_t town(){                                                       // the walls, their roots and seeds, and the lists the town was built from
        uint64_t h=mark;for(const auto& v:civ::growth().vines){const double q[]={v.face.o.x,v.face.o.y,v.face.o.z,v.face.n.x,v.face.n.y,v.face.n.z,v.face.wide,v.face.high,v.root.middle.x,v.root.middle.y,v.root.middle.z,double(v.root.w.depth)};h=knot(h,q,sizeof q);h=knot(h,&v.seed,sizeof v.seed);}
        if(std::FILE* f=std::fopen(civ::plantedFrom().c_str(),"rb")){std::vector<char> b(size_t(1)<<20);for(size_t n;(n=std::fread(b.data(),1,b.size(),f))>0;)h=knot(h,b.data(),n);std::fclose(f);}
        // Switches can change walls without a word in the place file: nine rays on every wall, as Scan sends them, low above the soil, at 1 m and half way up.
        const auto& all=civ::growth().vines;std::vector<uint64_t> each(all.size(),0);std::atomic<size_t> next{0};std::vector<std::thread> pool;const int threads=int(std::min(16u,std::max(1u,std::thread::hardware_concurrency())));
        for(int j=0;j<threads;j++)pool.emplace_back([&]{for(size_t from;(from=next.fetch_add(256))<all.size();)for(size_t k=from;k<std::min(all.size(),from+256);k++){
            const auto& v=all[k];const auto& f=v.face;if(!v.world||!v.world->hit)continue;uint64_t q=k+1;
            for(double a:{.15,.5,.85}){
                const civ::D3 foot=f.o+f.u*(a*f.wide)+f.n*.15;const double soil=v.world->land?v.world->land(civ::unit(foot))-std::sqrt(civ::dot(foot,foot)):0;
                for(double b:{soil+.3,soil+1.,.5*(soil+f.high)}){double t;civ::D3 n;bool wall=false;const bool hit=v.world->hit(f.o+f.u*(a*f.wide)+f.up*b+f.n*civ::Scan::start,f.n*-1,civ::Scan::start+.8,t,n,wall)&&wall&&t>.35&&civ::dot(n,f.n)>.7;
                    const float d=hit?civ::Scan::even(civ::Scan::start-t):1e9f;q=knot(q,&d,sizeof d);}}
            each[k]=q;}});
        for(auto& t:pool)t.join();h=knot(h,each.data(),each.size()*8);
        return h;
    }
    struct Flat {Vec bark;float upright,gone[sizes];double low;Vec paint;float askew[4][2];Vec way[8];float part[8],depth,spread,shade[12];int32_t across,down;};
    void pack(std::vector<uint8_t>& to)const{
        const auto raw=[&](const void* p,size_t n){const auto* c=static_cast<const uint8_t*>(p);to.insert(to.end(),c,c+n);};const uint32_t yes=some?1:0;raw(&yes,4);if(!some)return;
        Flat q;std::memset(static_cast<void*>(&q),0,sizeof q);q.bark=bark;q.upright=upright;std::memcpy(q.gone,gone,sizeof gone);q.low=low;q.paint=paint;std::memcpy(q.askew,askew,sizeof askew);for(int k=0;k<8;k++){q.way[k]=way[k];q.part[k]=part[k];}
        q.depth=depth;q.spread=spread;std::memcpy(q.shade,shade,sizeof shade);q.across=maps[0].across;q.down=maps[0].down;raw(&q,sizeof q);raw(maps[0].cover.data(),maps[0].cover.size());raw(maps[0].wood.data(),maps[0].wood.size());
    }
    bool unpack(const uint8_t*& c,const uint8_t* end){
        uint32_t yes;if(end-c<4)return false;std::memcpy(&yes,c,4);c+=4;some=yes==1;if(!some)return yes==0;
        Flat q;if(size_t(end-c)<sizeof q)return false;std::memcpy(static_cast<void*>(&q),c,sizeof q);c+=sizeof q;if(q.across<1||q.down<1||q.across>4096||q.down>4096)return false;const size_t n=size_t(q.across)*q.down;if(size_t(end-c)<2*n)return false;
        bark=q.bark;upright=q.upright;std::memcpy(gone,q.gone,sizeof gone);low=q.low;paint=q.paint;std::memcpy(askew,q.askew,sizeof askew);for(int k=0;k<8;k++){way[k]=q.way[k];part[k]=q.part[k];}depth=q.depth;spread=q.spread;std::memcpy(shade,q.shade,sizeof shade);
        Map m;m.across=q.across;m.down=q.down;m.cover.assign(c,c+n);m.wood.assign(c+n,c+2*n);c+=2*n;maps.push_back(std::move(m));coarser();return true;
    }
    // The file: mark, town, walls, bytes of all images and scans; where each begins (2 * walls + 1 numbers: image 0, scan 0, image 1 ...); the data; checksum.
    // Mapped, not loaded: the system may drop its pages at any time.
    struct Book {const uint8_t* all=nullptr;const uint64_t* from=nullptr;bool only=false;std::atomic<size_t> scans{0},rays{0},missing{0};};
    static Book& book(){static Book b;return b;}
    // The wall as it stands. With PERI_CIV_FAR no ray is sent during a picture: a wall without a stored scan stays bare and is counted.
    static void survey(const civ::Vine& v,civ::Scan& scan){
        auto& b=book();const auto& all=civ::growth().vines;if(!v.world||!v.world->hit){scan.take(v.face,v.world,2);return;}
        const bool ours=!all.empty()&&!std::less<const civ::Vine*>()(&v,all.data())&&std::less<const civ::Vine*>()(&v,all.data()+all.size());
        if(b.all&&ours){const size_t k=2*size_t(&v-all.data())+1;if(b.from[k+1]>b.from[k]&&scan.unpack(b.all+b.from[k],b.all+b.from[k+1],v.face,2)){b.scans++;return;}}
        if(b.only){b.missing++;scan.none(v.face);return;}
        b.rays++;scan.take(v.face,v.world,2);
    }
    static bool open(const char* file,uint64_t id){
        const int f=::open(file,O_RDONLY);if(f<0)return false;struct stat s{};const uint64_t n=store().count,m2=2*n+1;const uint8_t* m=nullptr;
        if(!::fstat(f,&s)&&uint64_t(s.st_size)>=40+8*m2){void* q=::mmap(nullptr,size_t(s.st_size),PROT_READ,MAP_PRIVATE,f,0);if(q!=MAP_FAILED)m=static_cast<const uint8_t*>(q);}::close(f);
        uint64_t h[4]{},sum=0;bool good=m!=nullptr;if(good){std::memcpy(h,m,32);good=h[0]==mark&&h[1]==id&&h[2]==n&&h[3]<=uint64_t(s.st_size)&&40+8*m2+h[3]==uint64_t(s.st_size);}
        const uint64_t* from=nullptr;const uint8_t* all=nullptr;
        if(good){from=reinterpret_cast<const uint64_t*>(m+32);all=m+32+8*m2;std::memcpy(&sum,m+s.st_size-8,8);good=sum==knot(id,m+32,size_t(s.st_size)-40)&&from[0]==0&&from[2*n]==h[3];for(uint64_t k=0;good&&k<2*n;k++)good=from[k]<=from[k+1];}
        // 64 walls are scanned and made again, by rays, and must be the same to the last byte: so a file from before a change to houses, leaves or this code is noticed.
        for(uint64_t j=0;good&&j<std::min<uint64_t>(64,n);j++){const uint64_t k=j*n/std::min<uint64_t>(64,n);CivFar one;std::vector<uint8_t> now,scan;one.make(civ::growth().vines[size_t(k)],&scan);one.pack(now);
            const auto same=[&](uint64_t a,const std::vector<uint8_t>& v){return v.size()==from[a+1]-from[a]&&(v.empty()||!std::memcmp(v.data(),all+from[a],v.size()));};good=same(2*k,now)&&same(2*k+1,scan);}
        if(good){                                                                     // the check has touched every page: give them back, later only the pages of walls in sight are read
            ::madvise(const_cast<uint8_t*>(m),size_t(s.st_size),MADV_DONTNEED);::madvise(const_cast<uint8_t*>(m),size_t(s.st_size),MADV_RANDOM);book().from=from;book().all=all;}
        else{if(m)::munmap(const_cast<uint8_t*>(m),size_t(s.st_size));std::fprintf(stderr,"PERI_CIV vines: %s belongs to another town, to older code, or is broken: not used\n",file);}
        return good;
    }
    static bool makeAll(const char* file,uint64_t id,int threads){
        const size_t n=store().count;std::vector<std::vector<uint8_t>> each(2*n);std::atomic<size_t> next{0},wrong{0};std::vector<std::thread> pool;
        for(int j=0;j<threads;j++)pool.emplace_back([&]{for(size_t k;(k=next.fetch_add(1))<n;){
            const auto& v=civ::growth().vines[k];CivFar one;one.make(v,&each[2*k+1]);one.pack(each[2*k]);auto& q=each[2*k+1];
            if(!q.empty()){civ::Scan s;std::vector<uint8_t> again;if(s.unpack(q.data(),q.data()+q.size(),v.face,2))s.pack(again);if(again!=q)wrong++;}
            for(int i:{0,1})each[2*k+i].shrink_to_fit();}});
        for(auto& t:pool)t.join();
        if(wrong){std::fprintf(stderr,"PERI_CIV vines: %zu scans do not come back as they went in: no file written\n",wrong.load());return false;}
        std::vector<uint8_t> all((2*n+1)*8);uint64_t at=0,far=0;for(size_t k=0;k<=2*n;k++){std::memcpy(all.data()+8*k,&at,8);if(k<2*n){at+=each[k].size();if(!(k&1))far+=each[k].size();}}
        all.reserve(all.size()+at);for(auto& e:each){all.insert(all.end(),e.begin(),e.end());std::vector<uint8_t>().swap(e);}
        std::fprintf(stderr,"PERI_CIV vines: %.1f MB far images, %.1f MB scans\n",far/1e6,(at-far)/1e6);
        const uint64_t h[4]={mark,id,n,at},sum=knot(id,all.data(),all.size());
        const std::string part=std::string(file)+".part";std::FILE* f=std::fopen(part.c_str(),"wb");if(!f)return false;const bool good=std::fwrite(h,8,4,f)==4&&std::fwrite(all.data(),1,all.size(),f)==all.size()&&std::fwrite(&sum,8,1,f)==1;return !std::fclose(f)&&good&&!std::rename(part.c_str(),file);
    }
    static void ahead(){
        const char* file=std::getenv("PERI_CIV_FAR");if(!file||!store().count)return;const auto begin=std::chrono::steady_clock::now();const uint64_t id=town();const char* make=std::getenv("PERI_CIV_FAR_MAKE");const char* how="mapped";
        bool good=::access(file,R_OK)==0&&open(file,id);if(!good&&make&&std::atoi(make)>0){good=makeAll(file,id,std::min(256,std::atoi(make)))&&open(file,id);how="made, written and mapped";}
        book().only=true;std::fprintf(stderr,"PERI_CIV vines: far images of %zu walls %s, %.2f s\n",store().count,good?how:"NOT ready: climbers stay bare from afar",std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count());
    }
    // The reference holds until this thread has asked for another wall whose number has the same last six bits.
    static const CivFar& of(size_t k){
        static Store& s=store();
        if(k>=s.count){std::fprintf(stderr,"civ-vines: civPrepare() was not called after the town was published\n");std::exit(9);}
        struct Hand {size_t wall=~size_t(0);std::shared_ptr<const CivFar> image;};thread_local Hand hands[64];Hand& h=hands[k&63];if(h.wall==k)return *h.image;
        using Images=TreeRange::Cache<CivFar,32,0,8>;const uint64_t m=civ::mix64(k);const int x=int(uint32_t(m)),y=int(uint32_t(m>>32));
        h.image=Images::bank(x,y).get(x,y,[&](const CivFar& q){return q.wall==k;},[&](CivFar& q){
            const Book& b=book();if(b.all){const uint8_t* c=b.all+b.from[2*k];if(q.unpack(c,b.all+b.from[2*k+1])){q.wall=k;s.read++;return;}std::fprintf(stderr,"PERI_CIV vines: far image %zu is broken\n",k);std::exit(9);}
            if(b.only){q.some=false;q.wall=k;return;}                               // PERI_CIV_FAR is set but its file can't be used: the wall stays bare, nothing is made during a request
            const auto begin=std::chrono::steady_clock::now();q.make(civ::growth().vines[k]);q.wall=k;
            s.times++;s.spent+=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin).count();});
        h.wall=k;return *h.image;
    }
};
// Once, after civ::publish() and before the first picture; civ::plant() calls it by itself. It only makes the empty places.
IN_PLANTING static void civPrepare()
#ifdef PART_PLANTING
{
    const auto& v=civ::growth().vines;auto& s=CivFar::store();if(s.count&&s.count==v.size())return;
    CivFar::relief();CivFar::rim(1.f);s.count=v.size();CivFar::ahead();if(std::getenv("PERI_CIV_PLANTSKY"))civ::PlantSky::prepare(civ::plantWorld(),CivFar::town());
    if(std::getenv("PERI_CIV_VINES"))std::atexit([]{auto& s=CivFar::store();std::fprintf(stderr,"PERI_CIV vines: %zu climber walls in the town, %zu far images made, %zu read, %.2f thread s; walls scanned: %zu from the file, %zu by rays, %zu missing\n",s.count,s.times.load(),s.read.load(),s.spent.load()*1e-6,CivFar::book().scans.load(),CivFar::book().rays.load(),CivFar::book().missing.load());});
}
#else
;
#endif
inline static const bool civListens=(civ::afterPlanting()=&civPrepare,true);
// Grows ahead what a viewer near this place will need: leaves of climbers, roots of beds and strips. place = planet metres, radius in metres
// around it. Draws nothing, needs no camera, may run on spare threads while pictures are drawn; part of parts = this thread's share.
// What is still missing in a picture is grown there and looks the same. Returns how many it looked after.
static size_t civAhead(civ::D3 place,double radius,int part=0,int parts=1){
    const auto& g=civ::growth();size_t done=0;if(!g.near(&place.x,radius))return 0;
    const auto close=[&](const auto& groups,const auto& all,auto grow){
        for(const uint32_t i:civ::Growth::pick(groups,[&](civ::D3 m,double r){const civ::D3 d=m-place;return civ::dot(d,d)<(radius+r)*(radius+r);})){
            const civ::D3 d=all[i].middle-place;const double r=radius+all[i].bound;if(civ::dot(d,d)>=r*r||int(i%uint32_t(parts))!=part)continue;grow(all[i]);done++;}
    };
    close(g.bedGroups,g.beds,[](const civ::Bed& b){CivBeds::roots(b);});
    close(g.edgeGroups,g.edges,[](const civ::Curb& q){CivBeds::verge(q);});
    close(g.vineGroups,g.vines,[](const civ::Vine& v){CivVines::shoots(v);});
    return done;
}
// The green that is too small to be drawn as leaves, laid on built surfaces. Call after a building is lit, before civReceive.
//   metres, width as in render(); built > 0 where the surface is ours. all, main, second: its LINEAR light, and the parts straight
//   from the suns; replaced where leaves cover it. seenMain, seenSecond, open: free share of suns and sky at the point.
// Up to 3.8 m, and where nothing climbs, it changes nothing. From there on the wall keeps the mean shade of its leaves. Leaves and this meet: what one fades out, the other fades in.
static void civGreen(V d,F metres,F width,F built,F seenMain,F seenSecond,F open,V& all,V& main,V& second){
    constexpr int lanes=int(sizeof(F)/sizeof(float));
    const auto& g=civ::growth();if(g.vines.empty())return;
    alignas(64) float t[lanes],px[lanes],on[lanes],way[3][lanes],cover[lanes]{},paint[3][lanes]{},face[CivFar::ways][3][lanes]{},part[CivFar::ways][lanes]{};
    std::memcpy(t,&metres,sizeof t);std::memcpy(on,&built,sizeof on);const F size=metres*width;std::memcpy(px,&size,sizeof px);
    std::memcpy(way[0],&d.x,sizeof t);std::memcpy(way[1],&d.y,sizeof t);std::memcpy(way[2],&d.z,sizeof t);
    alignas(64) float sunX[lanes],sunY[lanes],sunZ[lanes],high[lanes],dim[lanes],lost[lanes],stem[lanes]{},dye[3][lanes]{},round[4][3][lanes]{},turned[lanes]{};
    {const auto& q=foliage::flux;const F up=dot(q.normal,q.sun);std::memcpy(sunX,&q.sun.x,sizeof sunX);std::memcpy(sunY,&q.sun.y,sizeof sunY);std::memcpy(sunZ,&q.sun.z,sizeof sunZ);std::memcpy(high,&up,sizeof high);}
    for(int i=0;i<lanes;i++)dim[i]=lost[i]=1.f;
    const auto& eye=civEye();bool some=false,green=false,woody=false;
    thread_local uint32_t last=0;
    for(int i=0;i<lanes;i++){
        if(!(on[i]>0.f)||!(t[i]>0.f)||!std::isfinite(t[i]))continue;
        if(t[i]<=3.8f&&CivVines::share(1.f/std::max(1e-6f,px[i])).seen>=1.f)continue;
        const civ::D3 p=eye+civ::D3{way[0][i],way[1][i],way[2][i]}*double(t[i]);
        const int k=g.wallAt(p,last);if(k<0)continue;last=uint32_t(k);
        const auto& v=g.vines[size_t(k)];const float rest=1.f-CivVines::share(CivVines::kind(v).size/std::max(1e-6f,px[i])).seen;if(rest<=0.f&&t[i]<=3.8f)continue;const auto& f=CivFar::of(size_t(k));if(!f.some)continue;
        const civ::D3 q=p-v.face.o;
        const float c=f.cover(civ::dot(q,v.face.u),civ::dot(q,v.face.up),px[i]),thin=f.missing(px[i])*(1.f-Veil::near(t[i])),w=thin>0.f?f.cover(civ::dot(q,v.face.u),civ::dot(q,v.face.up),px[i],&CivFar::Map::wood):0.f;if(c<=0.f&&w<=0.f)continue;
        const Vec N=CivBeds::small(v.face.n),W=CivBeds::small(v.face.up),S=CivBeds::small(v.face.u);
        if(w>0.f){                                                                      // round stems: from the side they hide more of the wall, each by its own direction
            const Vec D{way[0][i],way[1][i],way[2][i]};const float a=dot3(W,D),b=dot3(S,D),wider=(f.upright*std::sqrt(std::max(0.f,1.f-a*a))+(1.f-f.upright)*std::sqrt(std::max(0.f,1.f-b*b)))/std::max(.08f,std::abs(dot3(N,D)));
            stem[i]=1.f-std::pow(1.f-std::min(w,.995f),wider*thin);dye[0][i]=f.bark.x;dye[1][i]=f.bark.y;dye[2][i]=f.bark.z;turned[i]=.5f*f.upright;woody=true;some=true;
            for(int j=0;j<4;j++){const Vec r=step(scale(N,.8165f),j<2?S:W,j&1?.57735f:-.57735f);round[j][0][i]=r.x;round[j][1][i]=r.y;round[j][2][i]=r.z;}      // a half round seen from the front: two directions at 1/root 3 give its mean exactly (Gauss)
        }
        if(c<=0.f)continue;
        const Vec star{sunX[i],sunY[i],sunZ[i]};const Veil veil=f.veil({dot3(star,S),dot3(star,W),dot3(star,N)},Veil::dawn(high[i]));
        const float mean=1.f-Veil::near(t[i]);dim[i]=1.f-mean*veil.loss(-std::log(1.f-std::min(c,.995f)),f.depth,f.spread);some=true;
        if(rest<=0.f)continue;
        lost[i]=1.f-mean*f.leaves(veil);
        // Seen aslant the same leaves hide more of the wall.
        const Vec D{way[0][i],way[1][i],way[2][i]};
        float seen=0,front=0,each[CivFar::ways];
        for(int j=0;j<CivFar::ways;j++){
            const Vec q=add(add(scale(S,f.way[j].x),scale(W,f.way[j].y)),scale(N,f.way[j].z));
            face[j][0][i]=q.x;face[j][1][i]=q.y;face[j][2][i]=q.z;each[j]=f.part[j]*std::abs(dot3(q,D));seen+=each[j];front+=f.part[j]*std::abs(f.way[j].z);
        }
        if(!(seen>0.f))continue;
        const float across=std::max(.08f,std::abs(dot3(N,D))),slant=seen/std::max(1e-6f,front)/across*f.sideways(-dot3(S,D)/across,-dot3(W,D)/across);
        // Leaves overlap by chance: what shows through is (1-c)^seen behind the drawn leaves and (1-c)^rest behind these, together 1-c.
        cover[i]=1.f-std::pow(1.f-std::min(c,.995f),slant*rest);
        for(int j=0;j<CivFar::ways;j++)part[j][i]=each[j]/seen;                          // a leaf seen from its edge shows little of itself
        const Vec pale=CivFar::whole(f.paint);
        paint[0][i]=pale.x;paint[1][i]=pale.y;paint[2][i]=pale.z;green=true;
    }
    if(!some)return;
    const auto load=[](const float* p){F v;std::memcpy(&v,p,sizeof v);return v;};
    {const V less=main*(1.f-load(dim));all=all-less;main=main-less;}                     // the wall between the leaves
    if(woody){                                                                         // the stems that civVines no longer draws lie on the wall, under the leaves
        auto& field=foliage::flux;const auto before=field.sample;V total(0.f);foliage::Field::Contribution lit;const V tone(load(dye[0]),load(dye[1]),load(dye[2]));const F half=load(turned),w=load(stem);
        const metropolis::LampWanted lampsFor_(w>0.f,15);for(int k=0;k<4;k++){const V q(load(round[k][0]),load(round[k][1]),load(round[k][2]));const F share=k<2?half:.5f-half;total=total+field.shade<0>(tone,sel(dot(q,q)>0.f,q,-d),-d,d*metres,.91f,.213f)*share;lit.sum(field.sample,share);}
        field.sample=before;const V sun=lit.main*seenMain,red=lit.second*seenSecond,rest=total-lit.main-lit.second-lit.sky;const auto has=w>0.f;
        all=sel(has,mix(all,sun+red+lit.sky*open+rest,w),all);main=sel(has,mix(main,sun,w),main);second=sel(has,mix(second,red,w),second);
    }
    if(!green)return;
    const V tone(load(paint[0]),load(paint[1]),load(paint[2]));const F c=load(cover);
    auto& field=foliage::flux;const auto before=field.sample;
    // The same light on a leaf as near by, for the mean directions of the leaves that really grow here.
    V total(0.f);foliage::Field::Contribution lit;
    const metropolis::LampWanted lampsFor_(c>0.f,16);
    for(int k=0;k<CivFar::ways;k++){
        const V q(load(face[k][0]),load(face[k][1]),load(face[k][2]));const F share=load(part[k]);
        total=total+field.shade<1>(tone,sel(dot(q,q)>0.f,q,-d),-d,d*metres,.785f,.30f)*share;lit.sum(field.sample,share);
    }
    field.sample=before;
    const F blocked=1.f-load(lost);total=total-lit.main*blocked;lit.main=lit.main*(1.f-blocked);
    const V sun=lit.main*seenMain,red=lit.second*seenSecond;
    const V rest=total-lit.main-lit.second-lit.sky;                                       // lamps
    const auto has=c>0.f;
    all=sel(has,mix(all,sun+red+lit.sky*open+rest,c),all);main=sel(has,mix(main,sun,c),main);second=sel(has,mix(second,red,c),second);
}
// The eye of the picture this thread draws, planet metres. Set it once per picture and thread, before the first civGreen.
static civ::D3& civEye(){thread_local civ::D3 eye;return eye;}
