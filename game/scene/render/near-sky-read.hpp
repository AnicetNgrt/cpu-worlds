// Reading the file of near-sky.hpp. planets/simulate/near_sky.hpp says what lies where; these heads are the same.
// Every cell of the weather is one piece of sky: a tile laid on the ground there, turned with the wind, drifting with it,
// with its base at the height where the air of that place makes cloud. Beside its cell a piece fades: its clouds shrink
// one after the other, the weakest first, while those of the next piece stand already. The same rule leaves as many
// clouds as the weather has cover.
namespace nearsky {
// The cube pushed onto a sphere, as in planets/state/sphere.hpp.
namespace cube {
struct D {double x,y,z;};
inline D operator+(D a,D b){return {a.x+b.x,a.y+b.y,a.z+b.z};}inline D operator-(D a,D b){return {a.x-b.x,a.y-b.y,a.z-b.z};}inline D operator*(D a,double s){return {a.x*s,a.y*s,a.z*s};}
inline double dot(D a,D b){return a.x*b.x+a.y*b.y+a.z*b.z;}inline D cross(D a,D b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}inline D unit(D a){return a*(1/std::sqrt(dot(a,a)));}
constexpr D out[6]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}},right[6]={{0,1,0},{0,-1,0},{-1,0,0},{1,0,0},{0,1,0},{0,1,0}},up[6]={{0,0,1},{0,0,1},{0,0,1},{0,0,1},{-1,0,0},{1,0,0}};
inline D direction(int f,double a,double b){return unit(out[f]+right[f]*std::tan(M_PI/4*a)+up[f]*std::tan(M_PI/4*b));}
struct Spot {int face;double a,b;};
inline Spot locate(D d){const double x=std::fabs(d.x),y=std::fabs(d.y),z=std::fabs(d.z);const int f=x>=y&&x>=z?(d.x>0?0:1):y>=z?(d.y>0?2:3):(d.z>0?4:5);const double n=dot(d,out[f]);return {f,4/M_PI*std::atan(dot(d,right[f])/n),4/M_PI*std::atan(dot(d,up[f])/n)};}
}
struct Kind {int32_t n,m,levels,span;float wide,step,floor,most,cover,high;int32_t N,M;int64_t bricks[6],cells[6],light,columns;uint8_t need[256];};
struct Head {char magic[8];int32_t kinds,weather;int64_t map,bytes;double time;Kind kind[16];int64_t eddies;};
struct Place {uint8_t kind,cover,base,turn,highCover,highBase,stretch,highThick;int8_t wind[4];};
constexpr float sea=.00779f,ball=10.f+sea,cell=15.35e3f,widest=.26f;   // m to a cell of the weather; in cells, how far beyond its own a piece may reach
// A piece: its middle, the way its x runs in cells for each 1000 km, where in the tile its middle lies, how that moves
// each second, how many of its clouds stand in the 3 x 3 cells round it, height of the base over the
// sea, cells upward for each 1000 km.
struct alignas(64) Piece {float middle[3],along[3],from[2],drift[2];uint8_t cover[9],none;int8_t turn[2];float base,rise;uint32_t tag;};
static_assert(sizeof(Piece)==64);
struct Sky {
    const uint8_t* data=nullptr;Head head{};size_t bytes=0;Piece* pieces=nullptr;
    alignas(64) int bricks[128]={},cells[128]={},n[16]={},m[16]={},N[16]={},M[16]={},columns[16]={},deepest[16]={};
    alignas(64) float gain[16]={},fade[16]={},low[16]={},reach[16]={},inside[16]={},wide[16]={},step[16]={},soft[16]={},most[16]={},first[16]={};float roof=0;std::vector<uint32_t> room,veil,weather;
    alignas(64) float rank[16*256+1]={};
    alignas(64) int light[16]={};
    // A vertical beam traverses a fixed column of the finest voxels. Multiply
    // within that column before averaging equal areas: averaging slabs first
    // would let a beam change columns between them. Quantise only for reading.
    // Preserve the signed clearance in air and the original rain column.
    static void filter(const Kind& q,uint8_t* file){
        if(!q.n||q.levels<2)return;
        float beam[128];
        const float unit=q.most*q.step/(127.f*127.f);
        for(int i=0;i<128;i++){const float t=float(i)+16.f*std::min(1.f,float(i)*.25f);beam[i]=std::exp(-unit*t*t);}
        int n=q.n,m=q.m;
        std::vector<float> prior(size_t(n)*n*m,1.f);
        const auto voxel=[&](int level,int id){return reinterpret_cast<int8_t*>(file+q.cells[level])+1458*id;};
        const auto bricks=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        for(int z=0;z<m;z++)for(int y=0;y<n;y++)for(int x=0;x<n;x+=8){
            const int id=bricks[(z/8*(n/8)+y/8)*(n/8)+x/8];if(id<0)continue;
            const auto v=voxel(0,id)+2*((z%8)*9+y%8)*9;
            float* row=prior.data()+(z*n+y)*n+x;
            for(int j=0;j<8;j++)row[j]=beam[std::max(0,int(v[2*j]))];
        }
        const int plane=q.n*q.n;
        for(int l=1;l<q.levels;l++){
            const int w=n/2,h=(m+1)/2,side=1<<l;
            std::vector<int8_t> density(size_t(w)*w*h);
            for(int z=0;z<h;z++){
                // Keep one beam per finest column, in place. The top slab can be
                // thinner than the others and has no cloud above it.
                float* slab=prior.data()+z*plane;
                const float* a=prior.data()+(2*z)*plane;
                if(z*2+1<m)for(int i=0;i<plane;i++)slab[i]=a[i]*a[i+plane];
                else if(a!=slab)std::copy_n(a,plane,slab);
                const float length=unit*float(std::min(side,q.m-z*side));
                for(int y=0;y<w;y++)for(int x=0;x<w;x++){
                    float sum=0;
                    for(int j=0;j<side;j++){
                        const float* row=slab+(y*side+j)*q.n+x*side;
                        for(int i=0;i<side;i++)sum+=row[i];
                    }
                    const float t=std::min(1.f,sum/float(side*side));
                    const float d=std::sqrt(-std::log(std::max(t,1.e-24f))/length);
                    density[(z*w+y)*w+x]=int8_t(std::min(127.f,(d>=20.f?d-16.f:.2f*d)+.5f));
                }
            }
            // Write the periodic halo as well. This is a private mapping sealed before publication.
            const auto map=reinterpret_cast<const int32_t*>(file+q.bricks[l]);
            for(int k=0;k<h;k+=8)for(int j=0;j<w;j+=8)for(int i=0;i<w;i+=8){
                const int id=map[(k/8*(w/8)+j/8)*(w/8)+i/8];if(id<0)continue;
                auto v=voxel(l,id);
                for(int z=0;z<=8&&k+z<h;z++)for(int y=0;y<=8;y++){
                    const int r=((k+z)*w+((j+y)&(w-1)))*w;
                    for(int x=0;x<=8;x++,v+=2)if(*v>0)*v=density[r+((i+x)&(w-1))];
                }
            }
            n=w;m=h;
        }
    }
    explicit Sky(const char* path){
        if(!path||!*path)return;
        const int fd=::open(path,O_RDONLY);struct stat st{};
        if(fd<0||fstat(fd,&st)||size_t(st.st_size)<sizeof head)throw std::runtime_error("PERI_NEAR_SKY cannot be read");
        void* all=mmap(nullptr,size_t(st.st_size),PROT_READ|PROT_WRITE,MAP_PRIVATE,fd,0);::close(fd);if(all==MAP_FAILED)throw std::runtime_error("PERI_NEAR_SKY cannot be mapped");
        std::memcpy(&head,all,sizeof head);bytes=size_t(st.st_size);madvise(all,bytes,22);   // MADV_POPULATE_READ: the pages are there before 16 threads ask for them one by one
        if(std::memcmp(head.magic,"CWNEAR05",8)||head.bytes!=st.st_size){munmap(all,bytes);throw std::runtime_error("PERI_NEAR_SKY is no file of this version");}
        for(int k=0;k<16;k++){
            const Kind& q=head.kind[k];n[k]=std::max(q.n,1);m[k]=std::max(q.m,1);N[k]=std::max(q.N,1);M[k]=std::max(q.M,2);deepest[k]=std::max(q.levels-1,0);columns[k]=int(q.columns/4);
            for(int i=0;i<256;i++)rank[256*k+i]=q.need[i]*(2.f/255.f);
            gain[k]=std::sqrt(q.most*1.e6f)/127.f;soft[k]=q.cover>=1?widest:.03f;low[k]=q.floor*1.e-6f;reach[k]=q.high*1.e-6f;inside[k]=q.step>0?-q.floor/q.step:0;wide[k]=q.wide*1.e-6f;step[k]=q.step*1.e-6f;
            for(int l=0;l<8;l++){const int e=std::min(l,deepest[k]);bricks[k*8+l]=int(q.bricks[e]/4);cells[k*8+l]=int(q.cells[e]/2);}
            light[k]=int(q.light);filter(q,static_cast<uint8_t*>(all));
            // How far nine tenths of the clouds of a kind reach from their middles, in cells of the weather; and how much of the sky all of them cover.
            int far=0;{const int8_t* way=reinterpret_cast<const int8_t*>(all)+q.columns;int many[128]={},sum=0;for(int c=0;c<q.N*q.N;c++)many[std::min(127,std::max(std::abs(int(way[4*c])),std::abs(int(way[4*c+1]))))]++;while(far<127&&(sum+=many[far])<q.N*q.N*9/10)far++;}
            fade[k]=std::min(soft[k]+float(far)*4*q.wide*(1/cell)+.01f,widest);int seen=1;while(seen<250&&q.need[seen]<127)seen++;most[k]=q.cover>=1?1:float(seen)/255;   // a sheet is everywhere, in places too thin to be seen

            // The lowest layer of bricks with cloud or rain in it, in cells.
            if(q.n){const int32_t* brick=reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(all)+q.bricks[0]);const int one=(q.n/8)*(q.n/8),layers=(q.m+7)/8;int z=0;while(z<layers-1&&std::none_of(brick+z*one,brick+(z+1)*one,[](int32_t b){return b>=0;}))z++;first[k]=float(z*8)-.5f;}
            roof=std::max(roof,q.high*1.7e-6f+.0045f);
        }
        if(mprotect(all,bytes,PROT_READ))throw std::runtime_error("PERI_NEAR_SKY protection failed");
        auto blank=[](size_t size){void* p=mmap(nullptr,size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);if(p==MAP_FAILED)throw std::runtime_error("no room for the near clouds");return p;};
        pieces=static_cast<Piece*>(blank(2*size_t(count())*sizeof(Piece)));data=static_cast<const uint8_t*>(all);
        // Between which heights cloud and rain can be, for squares of 4 x 4 cells and two cells round them, in 4 m: a ray above or below all of it need not look at each cell.
        const int w=head.weather,W=w/4;std::vector<uint32_t> own(6*size_t(w)*size_t(w),0xffffu);
        for(int f=0;f<6;f++)for(int y=0;y<w;y++)for(int x=0;x<w;x++){
            const Place& q=place(f,x,y);float from=1e6,to=0;
            for(int deck=0;deck<2;deck++){const int k=deck?q.kind>>4:q.kind&15;if(k==15||!head.kind[k].n)continue;const Kind& t=head.kind[k];const float base=deck?q.highBase*80.f:std::max(q.base*40.f,40.f),rise=deck?1.f:q.stretch*(1.f/64);
                from=std::min(from,first[k]<inside[k]?(deck?base-(inside[k]-first[k])*t.step:base*std::max(first[k],0.f)/inside[k]):base);to=std::max(to,base+(float(t.m)-inside[k])*t.step*rise);}
            own[(size_t(f)*size_t(w)+size_t(y))*size_t(w)+size_t(x)]=uint32_t(std::clamp(from*.25f-30,0.f,65535.f))|uint32_t(std::min(to>0?to*.25f+60:0.f,65535.f))<<16;}
        // Over each cell and those beyond the edges: how thick the high deck is, and how much of the light on it such a deck sends back,
        // with what comes up through it from the low clouds, the ground and the sea; then what it lets through downward, and how much of the light
        // of an open sky the low clouds under it have, holes counted. Ice of all shapes turns three quarters of its light on ahead.
        veil.resize(size_t(count()));weather.resize(size_t(count()));
        for(int id=0;id<count();id++){
            const int row=line(),f=id/(row*row),y=id/row%row,x=id%row;const auto up=cube::direction(f,(2*x-1)/double(w)-1,(2*y-1)/double(w)-1);const auto o=cube::locate(up);
            // Put this corner on the live weather grid once. The result is a pair of angular coordinates, not weather saved from an old frame.
            const cube::D p=to_game(up);
            const auto code=[](double t){return uint32_t(std::lround(65535.*std::clamp(t,0.,1.)));};
            weather[size_t(id)]=code(.5+std::atan2(p.x,p.z)/(2*M_PI))|(code(.5+std::asin(std::clamp(p.y,-1.,1.))/M_PI)<<16);
            const Place& q=place(o.face,int((o.a+1)*.5*w),int((o.b+1)*.5*w));const float depth=.5f*std::exp2((float(q.highThick)-128)*(1/32.f)),turned=.1875f*depth,own=turned/(1+turned),under=.08f+.5f*float(q.cover)*(1/255.f);
            const float all=own+under*std::max(0.f,(1-own)*(1-own)/(1-own*under)-std::exp(-2*depth));veil[size_t(id)]=uint32_t(q.highThick)|uint32_t(std::lround(255*std::min(all,1.f)))<<8|uint32_t(std::lround(255*(1-own)/(1-own*under)*(1-std::exp(-2*turned))))<<16|uint32_t(std::lround(255*(1-float(q.highCover)*(1/255.f)*(1-(1-own)/(1-own*under)))))<<24;
        }
        room.assign(6*size_t(W)*size_t(W),0);
        for(int f=0;f<6;f++)for(int Y=0;Y<W;Y++)for(int X=0;X<W;X++){uint32_t from=65535,to=0;
            if(!X||!Y||X==W-1||Y==W-1)from=0,to=65535;           // the next face lies beyond
            else for(int y=Y*4-2;y<Y*4+6;y++)for(int x=X*4-2;x<X*4+6;x++){const uint32_t q=own[(size_t(f)*size_t(w)+size_t(y))*size_t(w)+size_t(x)];from=std::min(from,q&0xffff);to=std::max(to,q>>16);}
            room[(size_t(f)*size_t(W)+size_t(Y))*size_t(W)+size_t(X)]=from|to<<16;}
    }
    int line()const{return head.weather+2;}
    int count()const{return 6*line()*line();}
    const Place& place(int f,int x,int y)const{const int w=head.weather;return reinterpret_cast<const Place*>(data+head.map)[(size_t(f)*w+std::clamp(y,0,w-1))*w+std::clamp(x,0,w-1)];}
    // A wide storm has ONE transform, even if it occupies only a corner of
    // its footprint. The owning cell must always take part. Looking only in
    // the centre 3 by 3 can miss it entirely and put the cloud at sea level.
    // For a one-cell piece retain the neighbourhood smoothing.
    void profile(Piece& q,int face,int deck,int kind,int X0,int Y0,int span)const{
        const int lo=span>1?-span/2:-1,hi=span>1?lo+span:2;
        float base=0,rise=0;
        int many=0;
        for(int y=Y0+lo;y<Y0+hi;y++)for(int x=X0+lo;x<X0+hi;x++){
            const Place& p=place(face,x,y);
            if((deck?p.kind>>4:p.kind&15)!=kind)continue;
            base+=deck?p.highBase*80.e-6f:p.base*40.e-6f;
            rise+=deck?1.f:p.stretch*(1.f/64);
            many++;
        }
        q.base=std::max(base/float(many),40.e-6f);
        q.rise=1.e6f*float(many)/(head.kind[kind].step*std::max(rise,.1f));
    }
    // The piece of a cell, made when the first ray meets it. x, y count from the cell beyond the edge of the face.
    // Write the tag last, after all the values that readers share.
    void make(int deck,int id)const{
        const int row=line(),f=id/(row*row),y=id/row%row,x=id%row,w=head.weather;Piece& out=pieces[size_t(deck)*size_t(count())+size_t(id)];
        // All cameras share the material map. Only one thread may publish a given cell.
        uint32_t empty=0;
        if(!__atomic_compare_exchange_n(&out.tag,&empty,1u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
            while(!(__atomic_load_n(&out.tag,__ATOMIC_ACQUIRE)&0x80000000u))_mm_pause();
            return;
        }
        // Only the one-cell border needs a trip over the cube to locate its neighbour.
        const double ax=(2*x-1)/double(w)-1,ay=(2*y-1)/double(w)-1;
        const auto own=(x>=1&&x<=w&&y>=1&&y<=w)?cube::Spot{f,ax,ay}:cube::locate(cube::direction(f,ax,ay));
        const int X=std::clamp(int((own.a+1)*.5*w),0,w-1),Y=std::clamp(int((own.b+1)*.5*w),0,w-1);const Place& own_=place(own.face,X,Y);
        const int kind=deck?own_.kind>>4:own_.kind&15;
        const int span=kind<15?std::max(head.kind[kind].span,1):1,X0=X/span*span+span/2,Y0=Y/span*span+span/2;const Place& p=place(own.face,X0,Y0);
        const int turn=deck?p.turn>>4:p.turn&15;const Kind& k=head.kind[kind];Piece q{};
        if(kind<15&&k.n){
            const cube::D up=cube::direction(own.face,(2*X0+1)/double(w)-1,(2*Y0+1)/double(w)-1),flat=cube::unit(cube::D{-up.y,up.x,1e-12}),east=cube::unit(flat-up*cube::dot(flat,up)),north=cube::cross(up,east);
            const double angle=turn*M_PI/8,c=std::cos(angle),s=std::sin(angle),size=1e6/k.wide;const cube::D along=(east*c+north*s)*size;
            const cube::D a=to_game(up*double(ball)),b=to_game(along);
            auto dice=[&](uint32_t salt){uint32_t h=uint32_t(own.face)*0x9E3779B1u^uint32_t(X0)*0x85EBCA77u^uint32_t(Y0)*0xC2B2AE3Du^salt*0x27D4EB2Fu;h^=h>>15;h*=0x2C1B3C6Du;h^=h>>12;h*=0x297A2D39u;h^=h>>15;return double(h)/4294967296.;};
            const double we=p.wind[deck*2]*.5,wn=p.wind[deck*2+1]*.5,dx=(we*c+wn*s)/k.wide,dy=(wn*c-we*s)/k.wide,start=head.time;
            auto from=[&](double at,double speed){const double v=std::fmod(at-speed*start,double(k.n));return float(v<0?v+k.n:v);};
            q.middle[0]=float(a.x);q.middle[1]=float(a.y);q.middle[2]=float(a.z);q.along[0]=float(b.x);q.along[1]=float(b.y);q.along[2]=float(b.z);
            q.from[0]=from(dice(deck*2+1)*k.n,dx);q.from[1]=from(dice(deck*2+2)*k.n,dy);q.drift[0]=float(-dx);q.drift[1]=float(-dy);
            for(int e=0;e<9;e++){                               // beyond an edge it is a cell of the next face
                const int a=x+e%3-1,b=y+e/3-1;auto o=own;if(a<1||a>w||b<1||b>w)o=cube::locate(cube::direction(f,(2*a-1)/double(w)-1,(2*b-1)/double(w)-1));else o={f,(2*a-1)/double(w)-1,(2*b-1)/double(w)-1};
                const Place& n=place(o.face,int((o.a+1)*.5*w),int((o.b+1)*.5*w));q.cover[e]=deck?n.highCover:n.cover;
            }
            {   // the tile's x in the directions of the cells
                const cube::D u=cube::unit(cube::direction(own.face,(2*X0+3)/double(w)-1,(2*Y0+1)/double(w)-1)-up);const double c=cube::dot(u,along)/size,s=cube::dot(cube::cross(up,u),along)/size,l=126/std::max(std::hypot(c,s),1e-9);
                q.turn[0]=int8_t(std::lround(c*l));q.turn[1]=int8_t(std::lround(s*l));
            }
            profile(q,own.face,deck,kind,X0,Y0,span);
        }
        // Which cells beside it, x - 1, x + 1, y - 1, y + 1, belong to the same piece of a wider tile.
        uint32_t one=0;for(int e=0;e<4;e++){const int a=X+(e<2?e*2-1:0),b=Y+(e<2?0:e*2-5);if(a<0||a>=w||b<0||b>=w||a/span!=X/span||b/span!=Y/span)continue;const Place& n=place(own.face,a,b);if((deck?n.kind>>4:n.kind&15)==kind)one|=1u<<e;}
        if(own.face!=f)one=0;
        const uint32_t tag=uint32_t(kind)|uint32_t(turn)<<4|one<<27|0x80000000u;
        std::memcpy(static_cast<void*>(&out),&q,60);__atomic_store_n(&out.tag,tag,__ATOMIC_RELEASE);
    }
    static cube::D to_game(cube::D d){
        static const cube::D pole{.4300017810761546,-.793849441986747,-.4300017810761546},side=cube::unit(cube::cross(cube::D{0,1,0},pole)),third=cube::cross(pole,side);
        return side*d.x+third*d.y+pole*d.z;
    }
    struct Axes {V side,third,pole;};
    static const Axes& axes(){
        static const Axes a=[]{auto v=[](cube::D q){return V(float(q.x),float(q.y),float(q.z));};return Axes{v(to_game({1,0,0})),v(to_game({0,1,0})),v(to_game({0,0,1}))};}();return a;
    }
};
inline const Sky& sky(){static const Sky s(std::getenv("PERI_NEAR_SKY"));return s;}
bool there(){return sky().data!=nullptr;}
static inline F pick(const float* all,I k){return F(_mm512_permutexvar_ps(k,_mm512_load_ps(all)));}
static inline I pick(const int* all,I k){return _mm512_permutexvar_epi32(k,_mm512_load_si512(all));}
static inline F byte(I w,int s){return toF(_mm512_and_si512(_mm512_srli_epi32(w,s),ivec(255)));}
static inline I band(I a,I b){return _mm512_and_si512(a,b);}
static inline F one(float v){return F(v);}
// Sixteen rows of sixteen numbers, one for each ray, turned to sixteen packets.
static inline void turned(const float* from,I at,Mask who,__m512* o){
    alignas(64) int row[16];_mm512_store_si512(row,at);__m512 a[16],b[16];
    for(int i=0;i<16;i++)a[i]=who>>i&1?_mm512_loadu_ps(from+row[i]):_mm512_setzero_ps();
    for(int i=0;i<16;i+=2){b[i]=_mm512_unpacklo_ps(a[i],a[i+1]);b[i+1]=_mm512_unpackhi_ps(a[i],a[i+1]);}
    for(int i=0;i<16;i+=4)for(int k=0;k<2;k++){a[i+2*k]=_mm512_shuffle_ps(b[i+k],b[i+2+k],0x44);a[i+2*k+1]=_mm512_shuffle_ps(b[i+k],b[i+2+k],0xee);}
    for(int i=0;i<16;i+=8)for(int k=0;k<4;k++){b[i+k]=_mm512_shuffle_f32x4(a[i+k],a[i+4+k],0x88);b[i+4+k]=_mm512_shuffle_f32x4(a[i+k],a[i+4+k],0xdd);}
    for(int k=0;k<8;k++){o[k]=_mm512_shuffle_f32x4(b[k],b[8+k],0x88);o[8+k]=_mm512_shuffle_f32x4(b[k],b[8+k],0xdd);}
}
// The pieces round 16 rays. Fetched when a ray comes near one, and again only where it enters another cell of the weather.
struct Round {
    const Sky& s;double time;float elapsed,since;I cell=ivec(-1),face=ivec(0);F x=0,y=0;                       // where the rays are: in cells from the corner of a face
    struct Held {
        F q[15]={},corner[4]={},tx=0,ty=0;I kind=ivec(0),turn=ivec(0);Mask there=0,known=0,ranked=0,oneX=0,oneY=0;V side;
    } held[2][4];
    F thick[4]={F(0),F(0),F(0),F(0)},white[4]={F(0),F(0),F(0),F(0)},grey[4]={F(0),F(0),F(0),F(0)},under[4]={F(0),F(0),F(0),F(0)};Mask veiled=0;                          // the high deck over the four cells
    Mask current=0;F moisture[2][4]={};
    void readWeather(Mask m){
        // Bilinear reconstruction at the same four material cells for rain, sunlight and every camera.
        if(const Mask new_=m&~current){
            for(int j=0;j<4;j++){
                const I at=addi(cell,ivec((j&1)+(j&2?s.line():0)));
                const I uv=_mm512_mask_i32gather_epi32(ivec(0),new_,at,s.weather.data(),4);
                F low,high;condensed(uv,time,low,high);
                moisture[0][j]=sel(new_,low,moisture[0][j]);
                moisture[1][j]=sel(new_,high,moisture[1][j]);
            }
            current|=new_;
        }
    }
    Round(const Sky& sky,double t):s(sky),time(t),elapsed(float(t-sky.head.time)),since(float(t-sky.head.time-double(elapsed))){}
    void enter(I next,Mask m){cell=_mm512_mask_mov_epi32(cell,m,next);for(auto& deck:held)for(auto& h:deck){h.known&=~m;h.ranked&=~m;}veiled&=~m;current&=~m;}
    // The high deck changes evenly from the middle of one cell to that of the next.
    void above(Mask m){
        if(const Mask w=m&~veiled){readWeather(w);for(int k=0;k<4;k++){const I q=_mm512_mask_i32gather_epi32(ivec(0),w,addi(cell,ivec((k&1)+(k&2?s.line():0))),s.veil.data(),4);thick[k]=sel(w,byte(q,0),thick[k]);white[k]=sel(w,byte(q,8)*(1/255.f),white[k]);grey[k]=sel(w,byte(q,16)*(1/255.f),grey[k]);under[k]=sel(w,mix(F(1.f),byte(q,24)*(1/255.f),moisture[1][k]),under[k]);}veiled|=w;}
    }
    F dim(Mask m,F u,F v){above(m);return mix(mix(under[0],under[1],u),mix(under[2],under[3],u),v);}
    void veil(Mask m,F u,F v,F up,F& much,F& light){
        above(m);
        much=4.f*daylight::transmission((256.f-mix(mix(thick[0],thick[1],u),mix(thick[2],thick[3],u),v))*(.6931472f/64));light=mix(mix(mix(white[0],white[1],u),mix(white[2],white[3],u),v),mix(mix(grey[0],grey[1],u),mix(grey[2],grey[3],u),v),sat(.5f+up*5.f));   // seen from above, from below
    }

    // The rank curve was measured from the columns of the finest tile. Apply it to the
    // requested cover after accounting for the liquid or ice that is actually in the air.
    void ranks(int deck,int k,Mask who){
        Held& h=held[deck][k];const Mask m=who&~h.ranked;if(!m)return;
        readWeather(m);
        for(int j=0;j<4;j++){
            const int e=((j>>1)-(k>>1)+1)*3+(j&1)-(k&1)+1;
            const F wanted=moisture[deck][j]*byte(_mm512_castps_si512(h.q[10+e/4].v),e%4*8);
            const F index=floorF(wanted);const I loc=addi(_mm512_slli_epi32(h.kind,8),toI(index));
            const F low=F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),m,loc,s.rank,4));
            const F high=F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),m,loc,s.rank+1,4));
            h.corner[j]=sel(m,mix(low,high,wanted-index),h.corner[j]);
        }
        h.ranked|=m;
    }
    const Held& at(int deck,int k,Mask who){
        Held& h=held[deck][k];const Mask m=who&~h.known;if(!m)return h;
        const I id=addi(cell,ivec((k&1)+(k&2?s.line():0)));
        const Piece* pieces=s.pieces+size_t(deck)*size_t(s.count());
        const float* from=reinterpret_cast<const float*>(pieces);
        alignas(64) int ids[16];_mm512_store_si512(ids,id);
        const auto ready=[&](int i){const uint32_t tag=__atomic_load_n(&pieces[i].tag,__ATOMIC_ACQUIRE);if(!(tag&0x80000000u))s.make(deck,i);};
        // Most rays close to the ground enter one weather cell together. Read
        // that piece once, retaining the same acquire as in the scattered case.
        const int first=ids[__builtin_ctz(m)];__m512 q[16];
        if(!(m&_mm512_cmpneq_epi32_mask(id,ivec(first)))){
            ready(first);
            for(int j=0;j<16;j++)q[j]=_mm512_set1_ps(from[16*first+j]);
        }else{
            for(unsigned b=m;b;b&=b-1)ready(ids[__builtin_ctz(b)]);
            turned(from,_mm512_slli_epi32(id,4),m,q);
        }
        for(int f=0;f<15;f++)h.q[f]=_mm512_mask_mov_ps(h.q[f].v,m,q[f]);
        const I tag=_mm512_castps_si512(q[15]);h.kind=_mm512_mask_mov_epi32(h.kind,m,band(tag,ivec(15)));h.turn=_mm512_mask_mov_epi32(h.turn,m,band(_mm512_srli_epi32(tag,4),ivec(15)));
        // Advance the immutable phase to this ray's instant. Reduce the product modulo the power-of-two
        // tile period before restoring the low bits so long flights keep sub-metre precision.
        const F period=toF(pick(s.n,h.kind));
        for(int j=6;j<8;j++){
            const F rate=h.q[j+2],run=rate*elapsed;
            const F residual=F(_mm512_fmsub_ps(rate.v,F(elapsed).v,run.v));
            h.q[j]=sel(m,h.q[j]+(run-floorF(run/period)*period+residual),h.q[j]);
        }
        h.there=(h.there&~m)|(m&(h.q[14]>0.f));h.known|=m;
        const Mask X=_mm512_test_epi32_mask(tag,ivec(1<<(k&1?27:28))),Y=_mm512_test_epi32_mask(tag,ivec(1<<(k&2?29:30)));h.oneX=(h.oneX&~m)|(m&X);h.oneY=(h.oneY&~m)|(m&Y);
        const I turn=_mm512_castps_si512(h.q[12].v);h.tx=toF(_mm512_srai_epi32(_mm512_slli_epi32(turn,8),24))*(1/126.f);h.ty=toF(_mm512_srai_epi32(turn,24))*(1/126.f);
        h.side=cross(V(h.q[0],h.q[1],h.q[2]),V(h.q[3],h.q[4],h.q[5]))*F(1.f/ball);return h;
    }
};
// What stands at a place. thick: its square is the light lost for each 1000 km; below 0 clear air. free: how far the ray
// may go before anything can come. The rest says where in which tile, to look up its light.
// Subgrid entrainment advected in the same periodic frame as the resolved cloud.
static inline F eddy(const Sky& s,F x,F y,F z,Mask m){
    const F fx=floorF(x),fy=floorF(y),fz=floorF(z),u=x-fx,v=y-fy,w=z-fz;const I wrap=ivec(127);auto line=[&](F q,int up){return _mm512_slli_epi32(band(toI(q),wrap),up);};
    const I x0=line(fx,0),y0=line(fy,7),y1=line(fy+1.f,7),z0=line(fz,14),z1=line(fz+1.f,14);
    const Mask seam=m&_mm512_cmpeq_epi32_mask(x0,wrap);
    const uint8_t* all=s.data+s.head.eddies;F a[4];
    // Both x samples fit in one word except across the periodic seam.
    auto sample=[](I q){return toF(_mm512_srai_epi32(_mm512_slli_epi32(q,24),24));};
    for(int k=0;k<4;k++){
        const I row=addi(k&1?y1:y0,k&2?z1:z0);
        const I left=_mm512_mask_i32gather_epi32(ivec(0),m,addi(row,x0),all,1);
        I right=_mm512_srli_epi32(left,8);
        if(seam)right=_mm512_mask_i32gather_epi32(right,seam,row,all,1);
        a[k]=mix(sample(left),sample(right),u);
    }
    return mix(mix(a[0],a[1],v),mix(a[2],a[3],v),w);
}
static inline F ln(F x){const F e=_mm512_getexp_ps(x.v),m=F(_mm512_getmant_ps(x.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero)),u=(m-1.f)/(m+1.f),w=u*u;return e*.6931472f+u*(2.f+w*(.6666667f+w*.44f));}
// cell: how far the ray goes through one cell, which is lower than wide.
struct Here {F thick,rain,free,x=0,y=0,z=0,cell,white=0,dim=1,extra=0;I kind=ivec(0),turn=ivec(0);Mask found,high;};
// Most packets of rays are in one kind of tile at one width: then nothing needs to be gathered.
static inline I same(const int* all,I k,Mask m){
    const I first=_mm512_broadcastd_epi32(_mm512_castsi512_si128(_mm512_maskz_compress_epi32(m,k)));
    if(!(m&_mm512_cmpneq_epi32_mask(k,first)))return ivec(all[_mm_cvtsi128_si32(_mm512_castsi512_si128(first))]);
    return _mm512_mask_i32gather_epi32(ivec(0),m,k,all,4);
}
static inline F cells(const Sky& s,I kind,I level,F x,F y,F z,Mask m,F& wet,I& brick,bool fine,F& variance){
    const I kl=addi(_mm512_slli_epi32(kind,3),level),n=_mm512_srlv_epi32(pick(s.n,kind),level),deep=_mm512_srlv_epi32(addi(pick(s.m,kind),_mm512_sub_epi32(_mm512_sllv_epi32(ivec(1),level),ivec(1))),level);
    const F less=F(_mm512_castsi512_ps(_mm512_slli_epi32(_mm512_sub_epi32(ivec(127),level),23)));
    const I bz=_mm512_srli_epi32(addi(deep,ivec(7)),3);const F X=x*less-.5f,Y=y*less-.5f,Z=lo(hi(z*less-.5f,0.f),toF(_mm512_slli_epi32(bz,3))-.01f);
    const F fx=floorF(X),fy=floorF(Y),fz=floorF(Z),u=X-fx,v=Y-fy,w=Z-fz;const I wrap=addi(n,ivec(-1)),ix=band(toI(fx),wrap),iy=band(toI(fy),wrap),iz=toI(fz),nb=_mm512_srli_epi32(n,3),seven=ivec(7);
    const I at=addi(_mm512_mullo_epi32(addi(_mm512_mullo_epi32(_mm512_srli_epi32(iz,3),nb),_mm512_srli_epi32(iy,3)),nb),_mm512_srli_epi32(ix,3));
    brick=_mm512_mask_i32gather_epi32(ivec(-40),m,addi(same(s.bricks,kl,m),at),s.data,4);
    const Mask full=m&_mm512_cmpge_epi32_mask(brick,ivec(0));wet=F(0);variance=F(0);if(!full)return F(-60.f);
    const I c=addi(addi(same(s.cells,kl,full),muli(brick,729)),addi(muli(addi(muli(band(iz,seven),9),band(iy,seven)),9),band(ix,seven)));
    auto small=[](I q,int up){return toF(_mm512_srai_epi32(_mm512_slli_epi32(q,up),24));};F a[4],r[4],b[4];
    for(int k=0;k<4;k++){const I q=_mm512_mask_i32gather_epi32(ivec(0),full,addi(c,ivec((k&1?9:0)+(k&2?81:0))),s.data,2);b[k]=small(q,8)-small(q,24);a[k]=small(q,24)+b[k]*u;r[k]=mix(small(q,16),small(q,0),u);}
    // The local subgrid variance is continuous across voxel faces. At a face
    // both polynomials reduce to the same four samples, unlike a cell slope.
    const F y0=mix(a[0],a[1],v),y1=mix(a[2],a[3],v);
    if(fine)variance=u*(1.f-u)*mix(mix(sq(b[0]),sq(b[1]),v),mix(sq(b[2]),sq(b[3]),v),w)
        +v*(1.f-v)*mix(sq(a[1]-a[0]),sq(a[3]-a[2]),w)+w*(1.f-w)*sq(y1-y0);
    wet=mask(mix(mix(r[0],r[1],v),mix(r[2],r[3],v),w),full);
    return sel(full,mix(y0,y1,w),F(-60.f));
}
// How much of a cloud is gone. A cloud stands or not as a whole, by its rank among all of the tile and by the cover at
// its middle. Where two pieces meet both leave out clouds, so that together they cover as much as each does alone: with
// w and 1 - w as their shares, 1 - (1 - c)^w and 1 - (1 - c)^(1 - w). Below 0 it has grown.
// Where decks of two kinds meet, the kind that pulls most on a cloud's middle has it. Each cell pulls with its own
// strength, less with distance: the border bends from cell to cell and runs between clouds.
struct Border {Mask same[4],mixed=0;F score[4][4],pull[4];};
static inline Border border(const Sky& s,Round& r,int deck,int k,Mask m){
    Border b;const auto& all=r.held[deck];
    for(int j=0;j<4;j++){
        r.at(deck,j,m);
        b.same[j]=_mm512_cmpeq_epi32_mask(all[j].kind,all[k].kind);b.mixed|=m&~b.same[j];
    }
    if(!b.mixed)return b;
    const float row=float(s.line());const F at=toF(r.cell),y=floorF((at+.5f)*(1/row)),fy=y-floorF((y+.5f)*(1/row))*row,x=at-y*row;
    for(int j=0;j<4;j++){
        const I id=addi(r.cell,ivec((j&1)+(j&2?s.line():0)));const F X=x+float(j&1),Y=fy+float(j>>1);
        // Even at the edges of a face, where the same cell has another number on the next one.
        const I h=_mm512_mullo_epi32(_mm512_xor_si512(id,_mm512_srli_epi32(id,7)),ivec(int(0x9E3779B1u)));
        b.pull[j]=sel((X<1.5f)|(Y<1.5f)|(X>row-2.5f)|(Y>row-2.5f),1.f,.6f+toF(_mm512_srli_epi32(h,24))*(.8f/255));
    }
    for(int i=0;i<4;i++)for(int j=0;j<4;j++)b.score[i][j]=mask(b.pull[j],_mm512_cmpeq_epi32_mask(all[i].kind,all[j].kind));
    return b;
}
static inline F held(const Border& b,const Round::Held* all,int k,F U,F V_){
    const F p=sat(U),q=sat(V_),near_[4]={(1.f-p)*(1.f-q),p*(1.f-q),(1.f-p)*q,p*q};F own=0,other=0,box=0,group=0;
    for(int j=0;j<4;j++){
        F sum=0;for(int i=0;i<4;i++)sum=sum+near_[i]*b.score[j][i];
        if(j==k)own=sum;else other=hi(other,mask(sum,Mask(~b.same[j])));
        // Pieces of one kind share what their kind has.
        const F dx=absF(U-float(j&1)),dy=absF(V_-float(j>>1));const auto& h=all[j];
        const F w=sel(h.oneX,1.f,sat(.5f+(.5f-dx)*(.5f/widest)))*sel(h.oneY,1.f,sat(.5f+(.5f-dy)*(.5f/widest)));
        if(j==k)box=w,group=group+w;
        else{const Mask tile=(j^k)==1?all[k].oneX:(j^k)==2?all[k].oneY:Mask(all[k].oneX&all[k].oneY);group=group+mask(w,Mask(b.same[j]&~tile&~(h.oneX&(dx>.5f))&~(h.oneY&(dy>.5f))));}
    }
    return sat(.5f+(own-other)*2.5f)*box/hi(group,1.e-4f);
}
// Fade the extra margin at full cover. Otherwise the highest ranks lose
// up to 42 density units one float below saturation and regain them all
// on the next float. Keep the original curve wherever the threshold fits.
static inline F rankLoss(F rank,F c){
    const F onset=rank*(1/255.f)+.06f;
    const F limit=onset-hi(0.f,onset-1.f)*smooth(.94f,1.f,c);
    return sel(c<1.f,hi(0.f,limit-c)*700.f,hi(F(-24.f),(1.f-c)*24.f));
}
static inline F gone(const Sky& s,Round& r,int deck,int k,F x,F y,F u,F v,F off,Mask m){
    r.ranks(deck,k,m);const Round::Held& h=r.held[deck][k];const F soft=pick(s.soft,h.kind);
    if(deck){
        // The ice concentration follows a continuous saturation deficit fitted
        // to the projected columns. A crystal trail thins along its own path.
        const F deficit=1.f-mix(mix(h.corner[0],h.corner[1],u),mix(h.corner[2],h.corner[3],u),v);
        return sel(deficit>0.f,128.f*sq(deficit),24.f*deficit);
    }
    const Mask detail=m&((off>0.f-widest)|(h.corner[0]<1.f)|(h.corner[1]<1.f)|(h.corner[2]<1.f)|(h.corner[3]<1.f));
    const F simple=hi(F(-24.f),(1.f-mix(mix(h.corner[0],h.corner[1],u),mix(h.corner[2],h.corner[3],u),v))*24.f);
    if(!detail)return simple;
    m=detail;
    const F X=x*.25f-.5f,Y=y*.25f-.5f,fx=floorF(X),fy=floorF(Y),a=X-fx,b=Y-fy,most=pick(s.most,h.kind),size=pick(s.wide,h.kind)*(4.e6f/cell);const I N=pick(s.N,h.kind),wrap=addi(N,ivec(-1)),at=pick(s.columns,h.kind);F o[4];
    const Mask sheet=m&~(soft<widest);Border edge;if(sheet)edge=border(s,r,deck,k,sheet);
    for(int e=0;e<4;e++){
        const I q=_mm512_mask_i32gather_epi32(ivec(0),m,addi(at,addi(_mm512_mullo_epi32(band(toI(fy+float(e>>1)),wrap),N),band(toI(fx+float(e&1)),wrap))),s.data,4);
        const F dx=(toF(_mm512_srai_epi32(_mm512_slli_epi32(q,24),24))+float(e&1)-a)*size,dy=(toF(_mm512_srai_epi32(_mm512_slli_epi32(q,16),24))+float(e>>1)-b)*size;
        const F U=u+dx*h.tx-dy*h.ty,V_=v+dx*h.ty+dy*h.tx,p=sat(U);F c=mix(mix(h.corner[0],h.corner[1],p),mix(h.corner[2],h.corner[3],p),sat(V_));
        F w=sel(h.oneX,1.f,sat(.5f+(k&1?U-.5f:.5f-U)*.5f/soft))*sel(h.oneY,1.f,sat(.5f+(k&2?V_-.5f:.5f-V_)*.5f/soft));if(edge.mixed)w=sel(edge.mixed,held(edge,r.held[deck],k,U,V_),w);const Mask part=m&(w<1.f);
        if(part)c=sel(part,(1.f-daylight::transmission(0.f-w*ln(1.f-lo(.998f,lo(c,1.f)*most))))/most+hi(c-1.f,0.f)*sel(soft<widest,w,sat(4.f*w))-.2f*sat(1.f-w*10.f),c);
        o[e]=rankLoss(byte(q,16),c);
    }
    return sel(detail,mix(mix(o[0],o[1],a),mix(o[2],o[3],a),b)+mask(sat((off-pick(s.fade,h.kind)+.05f)*20.f)*150.f,soft<widest),simple);
}
// The cell of the weather under a place, and where in it: fetches its pieces.
static inline void stand(const Sky& s,Round& r,V pos,Mask who,F& u,F& v){
    const auto& a=Sky::axes();const float n=float(s.head.weather);
    const auto p=[&]{                                          // face and cell, as in cloud-globe-read.hpp
        const V q(dot(pos,a.side),dot(pos,a.third),dot(pos,a.pole));const F ax=absF(q.x),ay=absF(q.y),az=absF(q.z);const Mask X=~((ax<ay)|(ax<az)),Y=~X&~(ay<az),Z=~(X|Y);
        const F side=sel(X,q.x,sel(Y,q.y,q.z)),over=1.f/absF(side);const Mask back=side<0.f;const F u=sel(X,sel(back,0.f-q.y,q.y),sel(Y,sel(back,q.x,0.f-q.x),q.y))*over,v=sel(Z,sel(back,q.x,0.f-q.x),q.z)*over;
        auto angle=[](F t){const F w=t*t;return t*(1.2732106f+w*(-.4235090f+w*(.2464272f+w*(-.1482469f+w*(.0670403f-w*.0149239f)))));};
        const I f=_mm512_mask_mov_epi32(_mm512_mask_mov_epi32(ivec(4),Y,ivec(2)),X,ivec(0));struct {I face;F x,y;} o{_mm512_mask_add_epi32(f,back,f,ivec(1)),(angle(u)+1.f)*(n*.5f)+.5f,(angle(v)+1.f)*(n*.5f)+.5f};return o;}();
    const F fx=lo(hi(floorF(p.x),0.f),n),fy=lo(hi(floorF(p.y),0.f),n),zero=0;u=p.x-fx;v=p.y-fy;r.face=p.face;r.x=p.x-.5f;r.y=p.y-.5f;const int row=s.line();
    const I id=addi(muli(addi(muli(p.face,row),toI(fy)),row),toI(fx));const Mask fresh=who&_mm512_cmpneq_epi32_mask(id,r.cell);if(fresh)r.enter(id,fresh);
}
static inline void find(const Sky& s,Round& r,V pos,F height,F up,V way,F size,Mask who,Here& out){
    F u,v;stand(s,r,pos,who,u,v);
    const F high=height-sea,steep=absF(up)+.012f;out.thick=F(-1.e4f);out.rain=F(0);out.found=out.high=0;out.cell=F(1.f);
    // Sheets that overlap pass into one another: how much light all of them take, and their shares.
    F sheet[2]={F(0),F(0)},shares[2]={F(0),F(0)},most=F(-1.e4f),lid=F(1.f);                  // lid: height of the base of the high deck
    {   // above or below all cloud round here: to the end of the square, or to the height of the clouds
        const int W=s.head.weather/4;const F X=r.x*.25f,Y=r.y*.25f,fx=lo(hi(floorF(X),0.f),float(W-1)),fy=lo(hi(floorF(Y),0.f),float(W-1));const I q=_mm512_i32gather_epi32(addi(muli(addi(muli(r.face,W),toI(fy)),W),toI(fx)),s.room.data(),4);
        const F over=high-toF(_mm512_srli_epi32(q,16))*4.e-6f,under=toF(band(q,ivec(65535)))*4.e-6f-high;const Mask out_=who&((over>0.f)|(under>0.f));
        const F side=.5f-hi(absF(X-fx-.5f),absF(Y-fy-.5f));out.free=sel(out_,lo(hi(side,0.f)*.05f+.01f,hi(over,under)/steep+.00004f),F(.0060f));who&=~out_;if(!who)return;
    }
    for(int k=0;k<4;k++){
        const F dx=u-float(k&1),dy=v-float(k>>1),off=hi(absF(dx),absF(dy))-.5f;const Mask near_=who&(off<widest);
        // A ray already outside the cloud layers must keep its own safe step even
        // while another lane is still inside. The bank may extend that lane later.
        out.free=sel(who&~near_,lo(out.free,(off-widest)*.0125f+.0001f),out.free);if(!near_)continue;
        for(int deck=0;deck<2;deck++){
            const auto& h=r.at(deck,k,near_);const F fade=pick(s.fade,h.kind);const Mask on=near_&h.there&(off<fade)&~(h.oneX&(absF(dx)>.5f))&~(h.oneY&(absF(dy)>.5f));if(!on)continue;
            if(deck)lid=sel(on,lo(lid,h.q[13]),lid);
            const F over=high-h.q[13],inside=pick(s.inside,h.kind);
            // Below the base the rain has the way to the ground that it had in the tile.
            const F z=inside+sel(over<0.f,over*(deck?h.q[14]:inside/h.q[13]),over*h.q[14]),top=toF(pick(s.m,h.kind));
            const F first=pick(s.first,h.kind),heightCell=1.f/h.q[14];
            const F gap=hi(over-(top-inside)*heightCell,(first-z)/sel(over<0.f,deck?h.q[14]:inside/h.q[13],h.q[14]));
            const Mask in=on&~(gap>0.f);
            // A large angular footprint can cover the entire depth of a
            // cloud. Bound the vertical distance by the physical layer
            // even then, including empty bricks near its illuminated top.
            // One ray must cross at least three intervals in every layer.
            const F slab=(top-first)*heightCell*0.33333333f;
            out.free=sel(on,lo(out.free,sel(in,slab/steep,gap/steep+.00004f)),out.free);
            if(!in)continue;
            const V rel=pos-V(h.q[0],h.q[1],h.q[2]);const V along(h.q[3],h.q[4],h.q[5]);
            const F x=dot(rel,along)+h.q[6]+h.q[8]*r.since,y=dot(rel,h.side)+h.q[7]+h.q[9]*r.since,wide=pick(s.wide,h.kind);
            const F fit=hi(1.f,size*1.4f/wide),octave=floorF(F(_mm512_getexp_ps(fit.v)));const I deepest=pick(s.deepest,h.kind),level=_mm512_min_epi32(toI(octave),deepest);
            I brick;F wet,variance;F t=cells(s,h.kind,level,x,y,z,in,wet,brick,!deck&&s.head.eddies&&(in&(size<21.e-6f)),variance);Mask full=in&_mm512_cmpge_epi32_mask(brick,ivec(0));
            // The stored quantities are signed square roots of extinction. Interpolate the actual extinction where the cloud is present.
            const F next=F(_mm512_getmant_ps(fit.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1.f;
            // Even an empty fine brick can border the support of a nonempty parent.
            if(const Mask two=in&(next>0.f)&_mm512_cmpge_epi32_mask(brick,ivec(-1))&_mm512_cmplt_epi32_mask(level,deepest)){
                I b2;F w2,s2;const F t2=cells(s,h.kind,addi(level,ivec(1)),x,y,z,two,w2,b2,false,s2);
                full|=two&_mm512_cmpge_epi32_mask(b2,ivec(0));
                const auto average=[&](F a,F b){
                    const F depth=mix(sq(hi(a,0.f)),sq(hi(b,0.f)),next);
                    return sel(two,sel(depth>0.f,sqrtF(depth),mix(a,b,next)),a);
                };
                t=average(t,t2);wet=average(wet,w2);
            }
            const Mask clear=in&~full;const F lacks=0.f-t;
            const F spacing=lo(fit,F(_mm512_castsi512_ps(_mm512_slli_epi32(addi(deepest,ivec(127)),23))));
            const F scale=F(_mm512_castsi512_ps(_mm512_slli_epi32(addi(level,ivec(127)),23)));
            if(clear){                                         // out of this empty brick, and over the empty ones behind it
                const F vx=dot(way,along),vy=dot(way,h.side),vz=up*h.q[14],b=scale*8.f,ib=1.f/b;
                auto wall=[&](F q,F speed){const F e=q*ib-.0625f,f=e-floorF(e);return sel(speed>0.f,1.f-f,f)*b/hi(absF(speed),1.e-3f);};
                const F leave=lo(lo(wall(x,vx),wall(y,vy)),wall(z,vz)),more=(toF(_mm512_sub_epi32(ivec(-1),brick)))*b/hi(hi(absF(vx),absF(vy)),hi(absF(vz),1.e-3f));
                out.free=sel(clear,lo(out.free,leave+more+wide*.05f),out.free);
            }
            if(!full)continue;
            F much(1.f);if(deck)r.veil(full,u,v,up,much,out.white);const F gain=pick(s.gain,h.kind)*much;const Mask some=full&((t>-26.f)|(wet>0.f));if(some){const F less=gone(s,r,deck,k,x,y,u,v,off,some);t=sel(some,t-less,t);wet=sel(some,wet*sat(1.f-less*(1/90.f)),wet);}
            F extra(0.f);
            const F close=s.head.eddies?sat(1.5f-size*(1.e6f/14.f)):F(0);const Mask fine=deck?0:some&(close>0.f)&(t>-26.f)&(t<70.f);
            if(fine){
                // An orthogonal lattice with integer coefficients. Its rows have
                // length three, so successive samples stay correlated. The
                // wind may wrap by a whole tile without a phase jump.
                const F w=eddy(s,x+2.f*(y+z),y+2.f*(x-z),2.f*(y-x)-z,fine);
                // Fade at both the sparse support boundary and the weather-adjusted edge.
                const F edge=sat((26.f-hi(lacks,0.f-t))*(1.f/22.f))*sat((70.f-absF(t))*(1/54.f));
                const F delta=mask(close*w*sqrtF(lo(variance,F(1024.f)))*(1.05f/40.f)*edge,fine);
                t=t+delta;
                // Correlated path to the sun-facing side of this eddy. The
                // smooth part of the density is already in the solar field.
                extra=delta*gain*gain*wide*(1.f/3.f)*hi(t+16.f,0.f);
            }
            const F state=(t+mask(F(16.f)*sat(t*.25f),t>0.f))*gain;const Mask flat=full&~(pick(s.soft,h.kind)<widest);
            const F part=sel(h.oneX,1.f,sat(.5f-(absF(dx)-.5f)*(.5f/widest)))*sel(h.oneY,1.f,sat(.5f-(absF(dy)-.5f)*(.5f/widest)))*sat(t*.05f);
            if(flat){sheet[deck]=sheet[deck]+mask(part*state*state,flat);shares[deck]=shares[deck]+mask(part,flat);}
            const F weighed=sel(flat&(state>0.f),state*part,state);const Mask best=full&((weighed>most)|~out.found);most=sel(best,weighed,most);out.thick=sel(best&~flat,hi(state,out.thick),out.thick);
            out.extra=sel(best,extra,out.extra);
            out.rain=sel(full,hi(out.rain,wet*gain*.1f),out.rain);out.x=sel(best,x,out.x);out.y=sel(best,y,out.y);out.z=sel(best,z,out.z);out.kind=_mm512_mask_mov_epi32(out.kind,best,h.kind);out.turn=_mm512_mask_mov_epi32(out.turn,best,h.turn);
            // Grow the step smoothly only in dry air, beginning 16 units
            // below saturation. Crossing zero must not change its length.
            out.cell=sel(full,lo(out.cell,(1.f+2.f*sat(lacks*(1/40.f)-.4f)*sat(2.f-spacing))*spacing/hi(hi(absF(dot(way,along)),absF(dot(way,h.side))),absF(up)*h.q[14])),out.cell);out.found|=best;out.high=deck?out.high|best:out.high&~best;
        }
    }
    // Missing neighbours are clear air. Dividing by just the cloudy
    // weights cancels the last piece's fade and cuts a hard square in
    // the sky. Renormalise only when corners overlap by more than one.
    for(int d=0;d<2;d++){const Mask any=shares[d]>0.f;if(any)out.thick=sel(any,hi(out.thick,F(_mm512_sqrt_ps((sheet[d]/hi(shares[d],1.f)).v))),out.thick);}
    out.thick=sel(out.found&~(out.thick>0.f),lo(most,0.f),out.thick);
    if(const Mask low=out.found&~out.high)out.dim=mix(r.dim(low,u,v),F(1),sat((high-lid)*1000.f+1.f));   // tops that reach the high deck stand in the open
}
struct Glow {F straight,young,old,sky;};
// The stored sun samples belong to the tile. Read its four enclosing directions at
// the point being lit, not at the eye. A player, a second camera, and the surface
// below therefore see the same continuous lighting. There is no view-keyed cache.
template<bool beam=false>
static inline Glow glow(const Sky& s,V pos,V sun,I kind,I turn,F x,F y,F z,Mask m){
    const V up=norm(pos),side=cross(Sky::axes().pole,up);
    const V east=side*(1.f/sqrtF(hi(1.e-14f,dot(side,side)))),north=cross(up,east);
    const F sunUp=hi(dot(sun,up),0.f);
    // Signed atan2 in eighths of a turn, using the same reduced interval as stand().
    const auto angle=[](F y,F x){
        const F ax=absF(x),ay=absF(y),t=lo(ax,ay)/hi(hi(ax,ay),1.e-14f),q=t*t;
        F a=t*(1.2732106f+q*(-.4235090f+q*(.2464272f+q*(-.1482469f+q*(.0670403f-q*.0149239f)))));
        a=sel(ay>ax,2.f-a,a);a=sel(x<0.f,4.f-a,a);return sel(y<0.f,0.f-a,a);
    };
    const F e=angle(sunUp,sqrtF(hi(0.f,1.f-sunUp*sunUp)))*45.f;
    const F a=angle(dot(sun,north),dot(sun,east))-.5f*toF(turn)+16.f,base=floorF(a),f=a-base;
    const I i=band(toI(base),ivec(7)),j=band(addi(i,ivec(1)),ivec(7));
    const F blend=sat(sel(e>50.f,(90.f-e)*(1/40.f),sel(e>22.f,(50.f-e)*(1/28.f),(22.f-e)*(1/16.f))));
    const I inner=_mm512_mask_mov_epi32(ivec(9),e>22.f,ivec(1));
    const I outer=_mm512_mask_mov_epi32(addi(inner,ivec(8)),e>50.f,ivec(1));
    const I offsets[4]={_mm512_maskz_mov_epi32(~(e>50.f),muli(addi(inner,i),3)),
                        _mm512_maskz_mov_epi32(~(e>50.f),muli(addi(inner,j),3)),
                        muli(addi(outer,i),3),muli(addi(outer,j),3)};
    const F weights[4]={(1.f-blend)*(1.f-f),(1.f-blend)*f,blend*(1.f-f),blend*f};
    const I N=pick(s.N,kind),M=pick(s.M,kind),wrap=addi(N,ivec(-1));const F X=x*.25f-.5f,Y=y*.25f-.5f,Z=lo(hi(z*.25f-.5f,0.f),toF(M)-1.001f),fx=floorF(X),fy=floorF(Y),fz=floorF(Z),u=X-fx,v=Y-fy,w=Z-fz;
    const I first=_mm512_mullo_epi32(_mm512_mullo_epi32(toI(fz),N),N),plane=_mm512_mullo_epi32(N,N),x0=band(toI(fx),wrap),x1=band(toI(fx+1.f),wrap),y0=_mm512_mullo_epi32(band(toI(fy),wrap),N),y1=_mm512_mullo_epi32(band(toI(fy+1.f),wrap),N);
    F o[4]={F(0),F(0),F(0),F(0)};
    const I start=pick(s.light,kind);
    for(int k=0;k<8;k++){
        const I cell=addi(addi(first,k&4?plane:ivec(0)),addi(k&2?y1:y0,k&1?x1:x0));
        const I at=addi(start,muli(cell,77));
        const F g=(k&1?u:1.f-u)*(k&2?v:1.f-v)*(k&4?w:1.f-w);
        for(int l=0;l<4;l++){
            const I q=_mm512_mask_i32gather_epi32(ivec(0),m,addi(at,offsets[l]),s.data,1);
            const F part=g*weights[l];o[0]=o[0]+part*byte(q,0);
            if constexpr(!beam){o[1]=o[1]+part*byte(q,8);o[2]=o[2]+part*byte(q,16);}
        }
        if constexpr(!beam){
            const I a=_mm512_mask_i32gather_epi32(ivec(0),m,at,s.data+73,1);
            o[2]=o[2]+g*byte(a,24)*.1f*sunUp;o[3]=o[3]+g*byte(a,16);
        }
    }
    // The light samples are at the centres of four-voxel blocks.
    // The sun sees no more cloud above the physical top. Complete the
    // last half-block there in the same eighth-root transmission space,
    // for both cloud scattering and the shadow on a receiving surface.
    const F direct=o[0]*(1/255.f);
    const F clear=sat(1.f+.5f*(z-4.f*toF(M)));
    return {mix(direct,F(1),clear),o[1]*.01f,o[2]*.01f,o[3]*.01f};
}
void look(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to){
    const Sky& s=sky();Round round(s,time);constexpr float R=10.f;
    const pelagic::Radial shell(R,_mm512_cvtss_f32(eyeHeight.v),-dot(eye,way));const V foot=eye+way*shell.pivot;const F impact=dot(foot,foot);const float top=sea+s.roof;
    const F crown=shell.root(top,impact),ground=shell.root(sea,impact);F t=hi(F(0),shell.enter(top,crown));const F end=lo(shell.exit(top,crown),sel((impact<sq(F(ball)))&(shell.pivot>0.f),shell.enter(sea,ground),F(1.e3f)));
    F sum[fields]={F(0),F(0),F(0),F(0),F(1),F(0)};const I lane=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);I next=ivec(0);F nextAt=at[0];
    auto store=[&](Mask due,const F* v){const I base=addi(muli(next,16*fields),lane);for(int k=0;k<fields;k++)_mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*k)),v[k].v,4);next=_mm512_mask_add_epi32(next,due,next,ivec(1));nextAt=sel(due,F(_mm512_i32gather_ps(addi(_mm512_slli_epi32(_mm512_min_epi32(next,ivec(to)),4),lane),reinterpret_cast<const float*>(at),4)),nextAt);};
    F was=F(-1.f),wasRain=0,wasAt=t;Glow light{F(0),F(0),F(0),F(0)};Mask live=(t<end)&(t<at[to])&(impact<sq(F(R+top)));
    Mask known=0,even=0,ice=0,once=0,twice=0;F veil=0;I kind=ivec(-1);
    for(int n=0;n<1500&&live;n++){
        const V pos=eye+way*t;const F height=shell.height(pos,t),up=(t-shell.pivot)/(R+height),size=width*t;Here h;find(s,round,pos,height,up,way,size,live,h);
        Mask cloud=h.found&((h.thick>0.f)|(h.rain>0.f));Glow now=light;
        // A ray whose first place in a cloud lies deep in it goes back, twice at most: the outermost part of a cloud gives most of its light.
        const F first=hi(h.thick,0.f);const Mask back=live&cloud&~known&~twice&(first*first*(t-wasAt)>2.5f),all=live;twice=back&once;once=back;cloud&=~back;live&=~back;
        if(back){t=sel(back,wasAt+(t-wasAt)*.35f,t);if(!live){live=all;continue;}}
        // The light of a cloud is looked up at every second place of a ray in it, in a new cloud or another kind at once.
        const Mask ask=cloud&~(known&even&_mm512_cmpeq_epi32_mask(h.kind,kind));even=cloud&ask;kind=_mm512_mask_mov_epi32(kind,cloud,h.kind);
        if(ask){
            const Glow g=glow(s,pos,sun,h.kind,h.turn,h.x,h.y,h.z,ask);
            // The atlas stores the unscattered solar beam in eighth-root space.
            F straight=sq(sq(sq(lo(1.f,g.straight*1.02f))));
            if(ask&(absF(h.extra)>0.f)){
                const F pass=daylight::transmission(absF(h.extra));
                straight=lo(F(1),straight*sel(h.extra>0.f,pass,2.f-pass));
            }
            // Ice is mostly thicker than that of its tile (depth .5): then it sends back what its place in the weather says.
            const F old=g.old+mask(hi(dot(pos,sun)*(1/R),0.f)*2.f*h.white*mix(F(1),lo(1.7f,hi(.3f,g.young*3.f)),F(.4f)),h.high);
            // Under a high deck: less light, and of what comes straight or nearly so least.
            const F dim=sel(h.high,1.f,h.dim),most=dim*dim*dim;
            now={sel(ask,straight*most,now.straight),sel(ask,g.young*most,now.young),sel(ask,old*dim,now.old),sel(ask,g.sky*dim,now.sky)};
        }
        known=cloud;ice=(cloud&h.high)|(~cloud&ice);
        const F ds=t-wasAt,A=hi(was,0.f),B=hi(mask(h.thick,h.found),0.f),wet=mask(h.rain,h.found);F state=sel(h.found,h.thick,F(-1.f));
        const F both=A+B,loss=(sel((was*state<0.f),both*both*both/hi(1.e-9f,both-lo(was,state)),A*A+A*B+B*B)*(1/3.f)+.5f*(wet*wet+wasRain*wasRain))*ds;const Mask some=live&(loss>1.e-7f);
        F old[fields];for(int k=0;k<fields;k++)old[k]=sum[k];
        if(some){
            const F took=mask(sum[4]*(1.f-daylight::transmission(loss)),some),a=A*A+wasRain*wasRain,b=B*B+wet*wet,e=b/hi(1.e-9f,a+b);
            // A veil of ice turns light forward and hardly takes any: bright cloud under it lights it from below.
            const F lit_=took*(1.f+mask(veil*.8f/hi(.02f,1.f-veil)*sat((1.f-veil)*12.f-.1f),~ice));veil=veil+mask(took,ice);
            sum[0]=sum[0]+lit_*mix(light.straight,now.straight,e);sum[1]=sum[1]+lit_*mix(light.young,now.young,e);sum[2]=sum[2]+lit_*mix(light.old,now.old,e);sum[3]=sum[3]+lit_*mix(light.sky,now.sky,e);sum[4]=sum[4]-took;sum[5]=sum[5]+took*(wasAt+.5f*ds);
        }
        for(Mask due;(due=live&~(nextAt>t)&_mm512_cmple_epi32_mask(next,ivec(to)));){const F x=sat((nextAt-wasAt)/hi(ds,1.e-9f));F v[fields];for(int k=0;k<fields;k++)v[k]=mix(old[k],sum[k],x);store(due,v);}
        was=sel(live,state,was);wasRain=sel(live,wet,wasRain);wasAt=sel(live,t,wasAt);light.straight=sel(cloud,now.straight,light.straight);light.young=sel(cloud,now.young,light.young);light.old=sel(cloud,now.old,light.old);light.sky=sel(cloud,now.sky,light.sky);
        // Interpolate the last stop on the same step as any earlier stop. Clamping
        // the step to the last requested row made a shared ray depend on request order.
        const Mask on=live&(t<end)&(sum[4]>.008f)&_mm512_cmple_epi32_mask(next,ivec(to));
        // Far away a step may be longer, but never more than a part of a cloud's height: a flat ray meets hundreds of clouds.
        // Keep the near step independent of density. A long jump after
        // crossing a thin edge can otherwise skip the rest of that cloud.
        // Ice is thin and smooth: a step there may be several cells.
        const F stride=lo(t*.004f,.00005f/(absF(up)+.007f));
        const F go=lo(h.free,sel(h.found,hi(stride,h.cell*sel(h.high,2.3f,.77f)),F(1.f)));t=sel(on,lo(end,t+hi(go,.00001f)),t);live=on|back;
    }
    while(const Mask due=_mm512_cmple_epi32_mask(next,ivec(to)))store(due,sum);
}
F shade(V /*eye*/,V pos,F height,V sun,double time){
    const Sky& s=sky();Round round(s,time);const F mu=hi(dot(pos,sun)*(1/10.f),.04f);F left=1;
    // Where the ray to the sun meets the base of the clouds: the base of this place, then of that place.
    for(int deck=0;deck<2;deck++){
        F far=0,u,v;V at=pos;stand(s,round,at,0xffff,u,v);far=hi(0.f,round.at(deck,0,0xffff).q[13]+sea-height)/mu;at=pos+sun*far;stand(s,round,at,0xffff,u,v);F best=1;
        for(int k=0;k<4;k++){
            const F dx=absF(u-float(k&1)),dy=absF(v-float(k>>1)),off=hi(dx,dy)-.5f;const Mask by=off<widest;if(!by)continue;
            const auto& q=round.at(deck,k,by);const Mask in=by&q.there&(off<pick(s.fade,q.kind))&~(q.oneX&(dx>.5f))&~(q.oneY&(dy>.5f));if(!in)continue;const V rel=at-V(q.q[0],q.q[1],q.q[2]);const F x=dot(rel,V(q.q[3],q.q[4],q.q[5])),y=dot(rel,q.side);
            const F tx=x+q.q[6]+q.q[8]*round.since,ty=y+q.q[7]+q.q[9]*round.since,z=pick(s.inside,q.kind)+hi(0.f,height-sea-q.q[13])*q.q[14];
            const Mask under=in&(z<toF(pick(s.m,q.kind)));if(!under)continue;const F l=glow<true>(s,at,sun,q.kind,q.turn,tx,ty,z,under).straight,stay=sat(1.f-gone(s,round,deck,k,tx,ty,u,v,off,under)*(1/90.f)),l2=l*l,l8=sq(sq(l2));
            best=sel(under,lo(best,mix(F(1),l8,stay)),best);
        }
        left=left*best;
    }
    return left;
}
F falls(V n,F height,double time){
    const Sky& s=sky();Round round(s,time);Here h;find(s,round,norm(n)*(10.f+height),height,F(1),n,F(6.e-5f),Mask(0xffff),h);
    // Marshall and Palmer: R mm an hour take .74 x .00018 R^.63 of the light in each metre, as in rain-profile.hpp.
    const F loss=mask(h.rain,h.found);alignas(64) float v[16];_mm512_store_ps(v,(loss*loss*1.e-6f).v);for(float& x:v)x=x>1.e-7f?std::min(150.f,std::pow(x/(.74f*.00018233f),1.5873f)):0.f;return F(_mm512_load_ps(v));
}
}
