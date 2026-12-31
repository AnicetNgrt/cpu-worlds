#pragma once
#include <filesystem>
#include <memory>
#include <string>
// Part of land-sheet.hpp: the land of a whole world, in tiles on the cube grid.
// What the simulations know stands in cause tiles (planets/state/tile.hpp, contracts/ready-tiles.md), 256 x 256 cells with 8 more on each side, each level half as wide as the one before.
// A ray reads the tiles whose cells are as wide as itself, mixed smoothly between two levels. Where no such tile exists it reads the next wider one, and the finer land fades out before its last tile ends.
// A layer that a tile lacks comes from the next wider tile that has it.
namespace peri::landsheet {
constexpr int SPAN=256,RIM=8,PITCH=SPAN+2*RIM,INDEXED=8,DEEPEST=15;      // INDEXED: tiles down to this level have a table, finer ones hang below them
constexpr float FADE=1.f/64;      // a finer land fades out over this many of its cells
struct Tilt {double n[6][3],u[6][3],v[6][3];};
// The six faces in the game's axes: the cube turns round the planet's spin axis (planets/live/frame.hpp).
inline Tilt turned(const double (&axis)[3]){
    static constexpr int N[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}},U[6][3]={{0,1,0},{0,-1,0},{-1,0,0},{1,0,0},{0,1,0},{0,1,0}},W[6][3]={{0,0,1},{0,0,1},{0,0,1},{0,0,1},{-1,0,0},{1,0,0}};
    const double l=std::hypot(axis[2],axis[0]),side[3]={axis[2]/l,0,-axis[0]/l};double third[3];for(int i=0;i<3;i++)third[i]=axis[(i+1)%3]*side[(i+2)%3]-axis[(i+2)%3]*side[(i+1)%3];
    Tilt t;const auto put=[&](const int* q,double* to){for(int i=0;i<3;i++)to[i]=side[i]*q[0]+third[i]*q[1]+axis[i]*q[2];};
    for(int f=0;f<6;f++){put(N[f],t.n[f]);put(U[f],t.u[f]);put(W[f],t.v[f]);}
    return t;
}
struct Stored {uint32_t type=0;float scale=1.f,offset=0.f;};      // value = stored * scale + offset
struct Node {      // one tile
    const char* of[LAYERS]{};      // the first cell inside; ground: the coefficients of a cubic B-spline, metres over the sea
    const Node* up=nullptr;const Node* down[4]{};int face=0,level=0,x=0,y=0;float cell=0.f;      // cell: how wide its cells are, metres
    uint8_t alone=0;      // which of the 8 tiles round it do not exist: west, east, south, north, then south-west, south-east, north-west, north-east
};
// How far a tile counts where the land of its level ends: x, y in cells from the middle of its first.
template<class T> inline T counts(const Node& q,T x,T y){
    const auto near=[](T d){if constexpr(sizeof(T)==8){const double t=std::clamp(d*double(FADE),0.,1.);return t*t*(3-2*t);}else return ease(sat(d*FADE));};const auto far=[](T a,T b){if constexpr(sizeof(T)==8)return std::max(a,b);else return hi(a,b);};
    const T w=x+T(.5f),s=y+T(.5f),e=T(float(SPAN))-w,n=T(float(SPAN))-s;T out(1.f);
    if(q.alone&1)out=out*near(w);if(q.alone&2)out=out*near(e);if(q.alone&4)out=out*near(s);if(q.alone&8)out=out*near(n);
    if(q.alone&16)out=out*near(far(w,s));if(q.alone&32)out=out*near(far(e,s));if(q.alone&64)out=out*near(far(w,n));if(q.alone&128)out=out*near(far(e,n));
    return out;
}
struct World {
    static constexpr double AXIS[3]={.4300017810761546,-.793849441986747,-.4300017810761546},RADIUS=1.e7;
    const Tilt cube=turned(AXIS);Stored form[LAYERS];int coarsest=99,finest=-1;
    std::vector<const Node*> table[INDEXED+1];std::vector<std::unique_ptr<Node>> nodes;std::vector<std::unique_ptr<char[]>> bytes;
    bool on()const{return finest>=0;}
    double wide(int level)const{return RADIUS*1.57079632679489661923/double(int64_t(SPAN)<<level);}      // of a cell in the middle of a face
    static size_t place(int face,int level,int x,int y){return (((size_t(face)<<level)+size_t(y))<<level)+size_t(x);}
    // The tile that covers this one, at its level or the next wider that exists.
    const Node* find(int face,int level,int x,int y)const{
        const int n=1<<level;if(x<0||y<0||x>=n||y>=n)return nullptr;
        if(level<=INDEXED)return table[level][place(face,level,x,y)];
        const int more=level-INDEXED;const Node* q=table[INDEXED][place(face,INDEXED,x>>more,y>>more)];if(!q||q->level<INDEXED)return q;
        for(int l=more-1;l>=0;l--){const Node* next=q->down[(x>>l&1)+2*(y>>l&1)];if(!next)break;q=next;}
        return q;
    }
    // The tile beside a tile, across the edges of the cube too. Two sides out at once at a corner of the cube: nothing is missing there.
    bool there(int face,int level,int x,int y)const{
        const int n=1<<level;const bool ox=x<0||x>=n,oy=y<0||y>=n;if(ox&&oy)return true;
        if(ox||oy){
            const double a=std::clamp((2.*x+1)/n-1,-1.-.5/n,1.+.5/n)*.78539816339744830962,b=std::clamp((2.*y+1)/n-1,-1.-.5/n,1.+.5/n)*.78539816339744830962;double d[3],best=-9;
            for(int i=0;i<3;i++)d[i]=cube.n[face][i]+cube.u[face][i]*std::tan(a)+cube.v[face][i]*std::tan(b);
            const auto dot=[&](const double* q){return q[0]*d[0]+q[1]*d[1]+q[2]*d[2];};for(int f=0;f<6;f++)if(dot(cube.n[f])>best)best=dot(cube.n[f]),face=f;
            x=tile(.5+std::atan(dot(cube.u[face])/best)*.63661977236758134308,level);y=tile(.5+std::atan(dot(cube.v[face])/best)*.63661977236758134308,level);
        }
        const Node* q=find(face,level,x,y);return q&&q->level==level;
    }
    struct Head {char magic[8];uint8_t planet,face,level,zero;uint32_t x,y;uint16_t cells,border;double base;uint32_t layers,first;};
    struct Entry {uint16_t id;uint8_t type,zero[5];double scale,offset;uint64_t start;};
    void add(const char* path){
        static constexpr uint32_t types[]={F32,U8,I8,U16,I16};const auto wrong=[&]{throw std::runtime_error(std::string("not a cause tile: ")+path);};
        std::FILE* f=std::fopen(path,"rb");if(!f)wrong();std::fseek(f,0,SEEK_END);const size_t size=size_t(std::ftell(f));std::rewind(f);auto data=std::make_unique<char[]>(size+64);const bool read=std::fread(data.get(),1,size,f)==size;std::fclose(f);
        Head h;if(!read||size<sizeof h)wrong();std::memcpy(&h,data.get(),sizeof h);
        if(std::memcmp(h.magic,"CWTILE01",8)||h.cells!=SPAN||h.border!=RIM||h.face>5||h.level>DEEPEST||h.x>>h.level||h.y>>h.level||h.layers>1000||sizeof h+h.layers*sizeof(Entry)>size)wrong();
        const float *high=nullptr,*wet=nullptr;Entry deep{};      // the heights; water as it is stored
        auto node=std::make_unique<Node>();node->face=h.face;node->level=h.level;node->x=int(h.x);node->y=int(h.y);
        for(uint32_t k=0;k<h.layers;k++){
            Entry e;std::memcpy(&e,data.get()+sizeof h+k*sizeof e,sizeof e);if(e.id>=LAYERS||e.type>4)continue;
            const size_t one=e.type==0?4:e.type>2?2:1;if(e.start>size||size-e.start<one*PITCH*PITCH||e.start%one)wrong();
            char* from=data.get()+e.start;if(e.id==ground){from=heights(from,e,h.base);high=reinterpret_cast<float*>(from);}else if(e.type==0&&(e.id==loose||e.id==ice))from=steps(from,e);else if(e.type==0){if(e.id==water)wet=reinterpret_cast<float*>(from),deep=e;continue;}      // the game reads no other layer of plain numbers
            const Stored is=e.id==ground?Stored{F32,1.f,0.f}:e.type==0?Stored{U16,step(e.id),0.f}:Stored{types[e.type],float(e.scale),float(e.offset)};Stored& form_=form[e.id];
            if(form_.type&&(form_.type!=is.type||form_.scale!=is.scale||form_.offset!=is.offset))wrong();form_=is;node->of[e.id]=from+(e.id==ground?4:e.type==0?2:one)*(RIM*PITCH+RIM);
        }
        if(high&&wet&&!node->of[lake])lakes(*node,high,wet,deep);
        if(high)smooth(const_cast<float*>(high));
        bytes.push_back(std::move(data));nodes.push_back(std::move(node));
    }
    // Still water over the sea: its share of a cell and the height of its surface, which the cells round it know too.
    void lakes(Node& to,const float* high,const float* wet,const Entry& e){
        bytes.push_back(std::make_unique<char[]>(PITCH*PITCH*3+64));uint16_t* level=reinterpret_cast<uint16_t*>(bytes.back().get());uint8_t* share=reinterpret_cast<uint8_t*>(level+PITCH*PITCH);bool some=false;
        for(int i=0;i<PITCH*PITCH;i++){const double w=wet[i]*e.scale+e.offset;if(w>.02&&high[i]+w>.1){share[i]=255;level[i]=uint16_t(std::min(65535.,std::round((high[i]+w)*8)));some=true;}}
        if(!some)return;
        std::vector<uint16_t> own(level,level+PITCH*PITCH);for(int y=1;y<PITCH-1;y++)for(int x=1;x<PITCH-1;x++)if(!share[y*PITCH+x])for(int k=0;k<9;k++)level[y*PITCH+x]=std::max(level[y*PITCH+x],own[size_t((y+k/3-1)*PITCH+x+k%3-1)]);
        form[lake]={U8,1.f/255,0.f};form[lake_level]={U16,.125f,0.f};to.of[lake]=reinterpret_cast<char*>(share+RIM*PITCH+RIM);to.of[lake_level]=reinterpret_cast<char*>(level+RIM*PITCH+RIM);
    }
    // Depths in metres that come as plain numbers are kept as whole steps: 2 mm of loose ground up to 131 m, 10 cm of ice up to 6.5 km.
    static float step(int layer){return layer==loose?.002f:.1f;}
    char* steps(const char* at,const Entry& e){
        bytes.push_back(std::make_unique<char[]>(sizeof(uint16_t)*PITCH*PITCH+64));uint16_t* to=reinterpret_cast<uint16_t*>(bytes.back().get());
        for(int i=0;i<PITCH*PITCH;i++){float q;std::memcpy(&q,at+4*i,4);to[i]=uint16_t(std::clamp(std::round((q*e.scale+e.offset)/step(e.id)),0.,65535.));}
        return bytes.back().get();
    }
    char* heights(const char* at,const Entry& e,double base){
        bytes.push_back(std::make_unique<char[]>(sizeof(float)*PITCH*PITCH));float* z=reinterpret_cast<float*>(bytes.back().get());
        for(int i=0;i<PITCH*PITCH;i++){double v=0;if(e.type==0){float q;std::memcpy(&q,at+4*i,4);v=q;}else if(e.type==4){int16_t q;std::memcpy(&q,at+2*i,2);v=q;}else throw std::runtime_error("heights of a cause tile are f32 or i16");z[i]=float(v*e.scale+e.offset+base);}
        return bytes.back().get();
    }
    // Heights become the coefficients of the cubic B-spline through them.
    static void smooth(float* z){
        float c[PITCH];c[0]=0;for(int i=1;i<PITCH;i++)c[i]=1.f/(4.f-c[i-1]);
        const auto line=[&](float* q,int step){for(int i=1;i<PITCH-1;i++)q[i*step]=(6*q[i*step]-q[(i-1)*step])*c[i];for(int i=PITCH-2;i>0;i--)q[i*step]-=c[i]*q[(i+1)*step];};
        for(int i=0;i<PITCH;i++)line(z+i*PITCH,1);for(int i=0;i<PITCH;i++)line(z+i,PITCH);
    }
    void join(){
        for(const auto& q:nodes)coarsest=std::min(coarsest,q->level),finest=std::max(finest,q->level);
        for(int l=0;l<=INDEXED;l++)table[l].assign(size_t(6)<<2*l,nullptr);
        std::sort(nodes.begin(),nodes.end(),[](const auto& a,const auto& b){return a->level<b->level;});
        for(const auto& q:nodes){
            Node& a=*q;const int l=a.level;if(l>coarsest){a.up=find(a.face,l-1,a.x>>1,a.y>>1);if(!a.up||a.up->level!=l-1){a.level=-1;continue;}}      // without its wider one a tile cannot be reached
            if(l<=INDEXED)for(int k=l;k<=INDEXED;k++)for(int y=a.y<<(k-l);y<(a.y+1)<<(k-l);y++)for(int x=a.x<<(k-l);x<(a.x+1)<<(k-l);x++)table[k][place(a.face,k,x,y)]=&a;
            else const_cast<Node*>(a.up)->down[(a.x&1)+2*(a.y&1)]=&a;
            const double q4=.78539816339744830962,s=std::tan(((2.*a.x+1)/(1<<l)-1)*q4),t=std::tan(((2.*a.y+1)/(1<<l)-1)*q4);a.cell=float(wide(l)*std::sqrt((1+s*s)*(1+t*t)/std::pow(1+s*s+t*t,1.5)));
        }
        static constexpr int way[8][2]={{-1,0},{1,0},{0,-1},{0,1},{-1,-1},{1,-1},{-1,1},{1,1}};
        nodes.erase(std::remove_if(nodes.begin(),nodes.end(),[](const auto& q){return q->level<0;}),nodes.end());
        for(const auto& q:nodes)for(int k=0;k<8;k++)if(!there(q->face,q->level,q->x+way[k][0],q->y+way[k][1]))q->alone|=uint8_t(1<<k);
    }
    static int tile(double s,int level){return std::clamp(int(s*(1<<level)),0,(1<<level)-1);}
    int spot(const double* d,double& s,double& t)const{      // the face a place is on, and how far along it, 0 to 1
        const auto dot=[&](const double* q){return q[0]*d[0]+q[1]*d[1]+q[2]*d[2];};int face=0;for(int f=1;f<6;f++)if(dot(cube.n[f])>dot(cube.n[face]))face=f;
        const double high=dot(cube.n[face]);s=.5+std::atan(dot(cube.u[face])/high)*.63661977236758134308;t=.5+std::atan(dot(cube.v[face])/high)*.63661977236758134308;return face;
    }
    // The ground at a place in metres over the sea, and how much it counts there. d: of length 1.
    double height(const double* d,double& inside)const{
        inside=0;if(!on())return 0;
        double s,t;const int face=spot(d,s,t);double rest=1,sum=0,known_=0;
        for(const Node* q=find(face,finest,tile(s,finest),tile(t,finest));q&&rest>0;q=q->up){
            const double x=(s*(1<<q->level)-q->x)*SPAN-.5,y=(t*(1<<q->level)-q->y)*SPAN-.5,w=rest*counts(*q,x,y);if(!(w>0)||!q->of[ground])continue;
            const double i=std::floor(x),j=std::floor(y);double a[4],b[4],h=0;ranges::weights(x-i,a);ranges::weights(y-j,b);const float* c=reinterpret_cast<const float*>(q->of[ground])+(int(j)-1)*PITCH+int(i)-1;
            for(int m=0;m<4;m++)for(int l=0;l<4;l++)h+=a[l]*b[m]*double(c[m*PITCH+l]);
            sum+=w*h;known_+=w*share(q,x,y);rest-=w;
        }
        if(rest>=1)return 0;
        inside=known_;return sum/(1-rest);
    }
    float cell(const Node* q,Layer layer,double i,double j)const{
        const char* p=q->of[layer];const Stored& f=form[layer];const ptrdiff_t k=ptrdiff_t(j)*PITCH+ptrdiff_t(i);
        return (f.type==U8?float(reinterpret_cast<const uint8_t*>(p)[k]):f.type==I8?float(reinterpret_cast<const int8_t*>(p)[k]):f.type==U16?float(reinterpret_cast<const uint16_t*>(p)[k]):float(reinterpret_cast<const int16_t*>(p)[k]))*f.scale+f.offset;
    }
    // One layer at one place from the finest tile that has it: between the four cells round it, or the nearest one for a kind.
    float value(const double* d,Layer layer,bool kind)const{
        if(!on())return 0.f;
        double s,t;const int face=spot(d,s,t);const Node* q=find(face,finest,tile(s,finest),tile(t,finest));while(q&&!q->of[layer])q=q->up;if(!q||layer==ground)return 0.f;
        const double x=(s*(1<<q->level)-q->x)*SPAN-.5,y=(t*(1<<q->level)-q->y)*SPAN-.5;
        if(kind)return cell(q,layer,std::floor(x+.5),std::floor(y+.5));
        const double i=std::floor(x),j=std::floor(y);const float a=float(x-i),b=float(y-j);return (cell(q,layer,i,j)*(1.f-a)+cell(q,layer,i+1,j)*a)*(1.f-b)+(cell(q,layer,i,j+1)*(1.f-a)+cell(q,layer,i+1,j+1)*a)*b;
    }
    // The layer `known` at a place of a tile.
    double share(const Node* q,double x,double y)const{
        while(q&&!q->of[known]){x=(x+.5+(q->x&1)*SPAN)*.5-.5;y=(y+.5+(q->y&1)*SPAN)*.5-.5;q=q->up;}if(!q)return 1;
        const double i=std::floor(x+.5),j=std::floor(y+.5),t=x-i,v=y-j,a[3]={.5*(.5-t)*(.5-t),.75-t*t,.5*(.5+t)*(.5+t)},b[3]={.5*(.5-v)*(.5-v),.75-v*v,.5*(.5+v)*(.5+v)};double sum=0;
        for(int m=0;m<3;m++)for(int l=0;l<3;l++)sum+=a[l]*b[m]*double(cell(q,known,i+l-1,j+m-1));
        return std::min(1.,sum);
    }
    explicit World(const char* folder){
        if(!folder||!*folder)return;
        std::vector<std::string> list;for(const auto& f:std::filesystem::directory_iterator(folder))if(f.path().extension()==".tile")list.push_back(f.path().string());
        std::sort(list.begin(),list.end());for(const auto& f:list)add(f.c_str());join();
    }
};
inline const World world(std::getenv("PERI_WORLD"));
inline F arc(F y,F x){      // the angle whose tangent is y / x, for x > 0
    const F a=absF(y);const Mask steep=a>x;const F q=sel(steep,x,a)/hi(sel(steep,a,x),1.e-30f),z=q*q;
    const F t=q*(1.f+z*(-.3333314528f+z*(.1999355085f+z*(-.1420889944f+z*(.1065626393f+z*(-.0752896400f+z*(.0429096138f+z*(-.0161657367f+z*.0028662257f))))))));      // Abramowitz and Stegun 4.4.49
    const F out=sel(steep,1.5707963268f-t,t);return sel(y<0.f,0.f-out,out);
}
// Where the rays of one eye are on one face: how far along it from a place `at`, 0 to 1, as the angle of (c + e.p) / (d + g.p).
struct Face {
    static constexpr float NEAR=.63661977236758f,CURVE=.21220659078919f;      // the first two terms of the angle, as a share of the face
    double at[2];float c[2],d[2];Vec e[2],g[2],n;float up;
    void init(int face,const double* foot){      // foot: of length 1
        const auto dot3=[&](const double* q){return q[0]*foot[0]+q[1]*foot[1]+q[2]*foot[2];};const double *N=world.cube.n[face],r=1/World::RADIUS,high=dot3(N);n={float(N[0]*r),float(N[1]*r),float(N[2]*r)};up=float(high);
        for(int k=0;k<2;k++){
            const double *U=k?world.cube.v[face]:world.cube.u[face],s=dot3(U);
            if(high>.3){const double w=r/(high*high+s*s);at[k]=.5+std::atan2(s,high)*.63661977236758134308;c[k]=0.f;d[k]=1.f;e[k]={float((U[0]*high-N[0]*s)*w),float((U[1]*high-N[1]*s)*w),float((U[2]*high-N[2]*s)*w)};g[k]={float((N[0]*high+U[0]*s)*w),float((N[1]*high+U[1]*s)*w),float((N[2]*high+U[2]*s)*w)};}
            else{at[k]=.5;c[k]=float(s);d[k]=float(high);e[k]={float(U[0]*r),float(U[1]*r),float(U[2]*r)};g[k]=n;}
        }
    }
    F along(int k,V p)const{      // from at[k]
        const F y=F(c[k])+dot(V(e[k]),p),x=F(d[k])+dot(V(g[k]),p);if(!any(absF(y)>.01f*x)){const F q=y/x;return q*(NEAR-CURVE*q*q);}      // near the eye the next term is under a millimetre
        return arc(y,x)*.63661977236758f;
    }
    V slope(int k,V p)const{const F y=F(c[k])+dot(V(e[k]),p),x=F(d[k])+dot(V(g[k]),p);return (V(e[k])*x-V(g[k])*y)*(.63661977236758f/(x*x+y*y));}      // its change in one metre
};
// A tile and where some rays are in it, in cells from the middle of its first.
struct Leaf {const Node* node;F x,y,weight;};      // weight: 0 for the rays that are not in it
// The same place in the wider tile that has this layer, or null.
inline const Node* holder(const Node* q,Layer layer,F& x,F& y){
    int l=0;const Node* a=q;while(a&&!a->of[layer])a=a->up,l++;if(!a||!l)return a;
    const float s=1.f/float(1<<l);x=(x+float((q->x&((1<<l)-1))*SPAN)+.5f)*s-.5f;y=(y+float((q->y&((1<<l)-1))*SPAN)+.5f)*s-.5f;return a;
}
}
