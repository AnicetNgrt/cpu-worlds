    // Small plants, leaf litter and loose stones by their size on screen (PERI_BY_PIXEL part "cover"). Included inside Garden.
    // They are the same seeds in the same places at every distance and zoom; only the search for them differs. Near the eye the
    // old rings are walked. Further away the picture itself says where ground is seen: a coarse grid of its rays finds the ground,
    // and only cells under those rays are visited. So the work follows the ground in the picture, never the distance or the zoom.
    static bool coverBySize(){static const bool on=screen::by("cover");return on;}
    // How much nearer things look than through the usual lens; exactly 1 there and when the part is off.
    static float coverLens(const Camera& c){return coverBySize()&&!afloat?std::min(1.f,c.tanHalf/.55f):1.f;}
    static double plantCell(int layer){return layer==5?1.779:layer==3?.139:layer==4?.674:layer==0?.227:layer==1?.713:1.63;}
    static double plantRange(int layer){return layer==5?111.:layer==3?6.8:layer==4?38.:layer==0?9.8:layer==1?(Colony::enabled()?27.:18.):(Colony::enabled()?62.:34.);}
    static double stoneCell(int layer){return layer==4?61.:layer==3?14.7:layer==2?3.72:layer==1?.978:.319;}
    static double stoneRange(int layer,bool known=false){return stones::range(layer,known);}
    // How far beside the ground a ray saw the search still marks seeds, in metres. Kinds 0-5 are plants, 6-10 stones.
    static double coverBeside(int kind){return kind==5?2.4*plantCell(5):kind<6?plantCell(kind):stoneCell(kind-6);}
    // Square pixels one cell of ground must fill before its plant is worth a visit, and from where it stands in full.
    static constexpr double cellFrom=8.,cellFull=24.;
    static float cellShare(const Camera& c,double cell,Vec base,Vec up,Vec slope,float real,float range){
        const Vec n=unit(diff(up,slope));const double px=cell/screen::metres(c,real);
        const float seen=screen::share(px*px*std::abs(dot3(base,n))/std::max(1.e-6f,real),cellFrom,cellFull);
        return std::max(seen,smooth1(1.f-(real/range-1.f)*2.f));          // no step where the rings end
    }
    struct CoverStrip {int64_t key;int j,x0;int8_t axis;bool back;uint32_t mask;float left=1.e9f,right=-1.e9f,top=1.e9f,bottom=-1.e9f,near=1.e12f;};      // pixels in which its ground was seen, metres to the nearest of it
    struct CoverView {
        Camera key{};int body=0;std::vector<CoverStrip> strips[11];      // 0-5 plants, 6-10 stones
        struct Table {std::vector<CoverStrip> slot;size_t used=0;
            Table():slot(1024,CoverStrip{-1,0,0,int8_t(0),false,0u}){}
            CoverStrip& at(int64_t key){
                if(2*used>slot.size()){std::vector<CoverStrip> old(2*slot.size(),CoverStrip{-1,0,0,int8_t(0),false,0u});old.swap(slot);for(const auto& q:old)if(q.key>=0)place(q.key)=q;}
                auto& q=place(key);if(q.key<0){q.key=key;++used;}return q;
            }
            CoverStrip& place(int64_t key){size_t h=size_t((uint64_t(key)*0x9e3779b97f4a7c15ull)>>20);for(;;++h){auto& q=slot[h&(slot.size()-1)];if(q.key<0||q.key==key)return q;}}
        };
        // Every thread that needs the search takes rows of it until none is left. Marks are only joined by or, least and most, so
        // it does not matter which thread found what.
        std::atomic<int> next{0};std::mutex lock;std::condition_variable ready;int done=0;bool finished=false;std::exception_ptr failed;Table merged[11];
        void share(const Camera& c,const Frame& given){
            if(std::max(0.,double(given.clearance)-10010.)*(c.tanHalf/.55f)>stoneRange(4))return;      // too high for any of them
            {std::lock_guard<std::mutex> hold(lock);if(failed)std::rethrow_exception(failed);if(finished)return;}
            const int rows=(c.h+160)/8+5;std::unique_ptr<Table[]> found;int mine=0;
            try{
                std::unique_ptr<Frame> land;
                for(int r;(r=next.fetch_add(1))<rows;++mine){
                    if(!land){land=std::make_unique<Frame>(given);land->riverImage=nullptr;land->lakeTrees=nullptr;land->wind=nullptr;found=std::make_unique<Table[]>(11);}
                    look(c,*land,found.get(),r-4);
                }
            }catch(...){std::lock_guard<std::mutex> hold(lock);if(!failed)failed=std::current_exception();ready.notify_all();throw;}
            std::unique_lock<std::mutex> hold(lock);
            if(mine)for(int k=0;k<11;k++)for(const auto& q:found[k].slot)if(q.key>=0){
                auto& to=merged[k].at(q.key);to.j=q.j;to.x0=q.x0;to.axis=q.axis;to.back=q.back;to.mask|=q.mask;
                to.left=std::min(to.left,q.left);to.right=std::max(to.right,q.right);to.top=std::min(to.top,q.top);to.bottom=std::max(to.bottom,q.bottom);to.near=std::min(to.near,q.near);
            }
            done+=mine;
            if(done==rows){
                for(int k=0;k<11;k++){
                    for(const auto& q:merged[k].slot)if(q.key>=0)strips[k].push_back(q);
                    std::sort(strips[k].begin(),strips[k].end(),[](const CoverStrip& a,const CoverStrip& b){return a.key<b.key;});
                    std::vector<CoverStrip>().swap(merged[k].slot);
                }
                finished=true;ready.notify_all();
            }else ready.wait(hold,[&]{return finished||failed;});
            if(failed)std::rethrow_exception(failed);
        }
        void look(const Camera& c,const Frame& f,Table* found,int y)const{
            const float lens=c.tanHalf/.55f;const double R=planets[f.id][0]*1.e6;
            const bool blocks=body==0&&::peri::geo::canyonstrata::blocks();const int kinds=6+(blocks&&::peri::geo::canyonstrata::blockLevel()>1?5:3);
            double most=0;for(int k=0;k<kinds;k++)most=std::max(most,k<6?plantRange(k):stoneRange(k-6,f.landSheet.inside>.5));
            if(std::max(0.,double(f.clearance)-10010.)*lens>most)return;
            constexpr int across=16,down=8,lanes=sizeof(F)/sizeof(float);const float px=2.f*c.tanHalf/c.h;
            const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
            // Plants rooted a little outside still stand into the picture, most of all from below.
            const int x0=int(std::floor(-64/double(across))),x1=(c.w+64)/across;      // rows from 4 above the picture to 160 pixels below it
            alignas(64) float dx[lanes],dy[lanes],dz[lanes],t[lanes],cover[lanes],gx[lanes],gy[lanes],gz[lanes],ux[lanes],uy[lanes],uz[lanes];
            for(int x=x0;x<=x1;x+=lanes){
                for(int i=0;i<lanes;i++){
                    const float u=((x+i+.5f)*across-.5f*c.w)*px,v=(.5f*c.h-(y+.5f)*down)*px;
                    const Vec d=unit(step(step(c.forward,c.right,u),c.up,v));dx[i]=d.x;dy[i]=d.y;dz[i]=d.z;
                }
                V d;std::memcpy(&d.x,dx,sizeof(F));std::memcpy(&d.y,dy,sizeof(F));std::memcpy(&d.z,dz,sizeof(F));
                const Intersection hit=geo::trace(f,d,F(px),nullptr);
                const auto out=[](float* to,F v){std::memcpy(to,&v,sizeof v);};
                out(t,hit.t);out(cover,hit.coverage);out(gx,hit.field.normal.x);out(gy,hit.field.normal.y);out(gz,hit.field.normal.z);out(ux,hit.up.x);out(uy,hit.up.y);out(uz,hit.up.z);
                for(int i=0;i<lanes;i++){
                    if(!(cover[i]>0.f)||!(t[i]>0.f))continue;
                    const float far=t[i]*1.e6f;if(far*lens>1.1*most)continue;
                    const Vec ray{dx[i],dy[i],dz[i]},n=unit(diff(Vec{ux[i],uy[i],uz[i]},Vec{gx[i],gy[i],gz[i]}));
                    const float s=std::max(1.e-4f,std::abs(dot3(ray,n)));
                    const Vec along=unit(step(ray,n,-dot3(ray,n))),side=cross3(n,along);
                    const double grain=double(far)*px,wide=.75*across*grain,deep=.75*down*grain/s;
                    for(int k=0;k<kinds;k++){
                        const double cell=k<6?plantCell(k):stoneCell(k-6),range=k<6?plantRange(k):stoneRange(k-6,f.landSheet.inside>.5);
                        const double pad=coverBeside(k);
                        if(far*lens>range+(deep+pad)*lens||far+deep+pad<range)continue;
                        if(cell*cell*s<.5*cellFrom*grain*grain&&far>1.5*range)continue;
                        const double W=wide+pad,L=std::min(deep,40.*cell)+pad;const int nw=int(std::ceil(W/(.35*cell)/2)),nl=int(std::ceil(L/(.35*cell)/2));
                        // The rows this ray marks, before they go to the table: each is looked up there once, not at every step across it.
                        struct Seen {int64_t key;int j,x0;int axis;bool back;uint32_t mask;} seen[64];uint64_t held=0;Seen* mine=nullptr;
                        const auto hand=[&](const Seen& s){
                            auto& row=found[k].at(s.key);row.j=s.j;row.x0=s.x0;row.axis=int8_t(s.axis);row.back=s.back;row.mask|=s.mask;
                            row.left=std::min(row.left,float((x+i)*across));row.right=std::max(row.right,float((x+i+1)*across));
                            row.top=std::min(row.top,float(y*down));row.bottom=std::max(row.bottom,float((y+1)*down));row.near=std::min(row.near,float(far-deep-pad));
                        };
                        for(int q=-nl;q<=nl;q++)for(int p=-nw;p<=nw;p++){
                            const double a=W*p/nw,b=L*q/nl;
                            double at[3]={eye[0]+double(ray.x)*far+side.x*a+along.x*b,eye[1]+double(ray.y)*far+side.y*a+along.y*b,eye[2]+double(ray.z)*far+side.z*a+along.z*b};
                            const double scale=R/(cell*std::sqrt(at[0]*at[0]+at[1]*at[1]+at[2]*at[2]));
                            const int axis=std::abs(at[0])>std::abs(at[1])?(std::abs(at[0])>std::abs(at[2])?0:2):(std::abs(at[1])>std::abs(at[2])?1:2);
                            const int ci=int(std::floor(at[(axis+1)%3]*scale)),cj=int(std::floor(at[(axis+2)%3]*scale)),start=ci&~31;const bool back=at[axis]<0;
                            const int64_t key=((int64_t(axis)*2+back)<<60)|(int64_t(uint32_t(cj)&0x3fffffffu)<<30)|int64_t(uint32_t(start)&0x3fffffffu);
                            if(!mine||mine->key!=key){
                                const unsigned h=(unsigned(cj)+17u*(unsigned(start)>>5))&63u;mine=&seen[h];
                                if(!(held>>h&1u)||mine->key!=key){
                                    if(held>>h&1u)hand(*mine);
                                    *mine={key,cj,start,axis,back,0u};held|=uint64_t(1)<<h;
                                }
                            }
                            mine->mask|=1u<<(ci-start);
                        }
                        for(;held;held&=held-1)hand(seen[__builtin_ctzll(held)]);
                    }
                }
            }
        }
    };
    // All parts of one view share one search. Kept outside the threads: nothing large may live in a thread's own table.
    std::shared_ptr<CoverView> yard;
    void findCover(const Camera& c,const Frame& frame){
        yard.reset();if(!(coverLens(c)<1.f))return;
        static std::mutex gate;static std::shared_ptr<CoverView> kept[8];static unsigned turn=0;
        {
            std::lock_guard<std::mutex> hold(gate);
            // Which ground the picture shows does not follow the clock on the home planet. Eye, lens and size decide.
            const auto rests=[&](const Camera& a){
                const auto u=a.motion(),v=c.motion();
                return a.nearBody==c.nearBody&&u.x==v.x&&u.y==v.y&&u.z==v.z&&a.w==c.w&&a.h==c.h&&a.tanHalf==c.tanHalf&&
                       !std::memcmp(&a.forward,&c.forward,sizeof(Vec)*3)&&!std::memcmp(a.nearEye,c.nearEye,sizeof(a.nearEye));
            };
            for(const auto& q:kept)if(q&&q->body==body&&(body==0?rests(q->key):sameView(q->key,c))){yard=q;break;}
            if(!yard){yard=std::make_shared<CoverView>();yard->key=c;yard->body=body;kept[turn++%8]=yard;}
        }
        try{yard->share(c,frame);}
        catch(...){std::lock_guard<std::mutex> hold(gate);for(auto& q:kept)if(q==yard)q.reset();yard.reset();throw;}
    }
    // The search always covers the whole picture, so that every piece of it, on whatever machine, knows the same plants. A piece
    // leaves out only strips whose tallest plant, 3.2 m to any side, cannot reach it, wherever beside the seen ground it is rooted.
    // A stone's shadow reaches further than a plant (metres). The whole picture still decides with 3.2 m.
    bool coverHere(const CoverStrip& q,int kind,float metres=3.2f)const{
        const float scale=1.f/float(screen::metres(view,std::max(.5f,q.near))),room=16.f+3.2f*scale,far=16.f+(metres+float(coverBeside(kind)))*scale;
        return q.bottom+room>=0.f&&q.top-room<=view.h&&q.right+room>=0.f&&q.left-room<=view.w&&
               q.bottom+far>=band.first&&q.top-far<=band.last&&q.right+far>=band.left&&q.left-far<=band.right;
    }
    bool coverFar(int from,int to)const{if(yard)for(int k=from;k<to;k++)if(!yard->strips[k].empty())return true;return false;}
    Ribbon distantRow;
