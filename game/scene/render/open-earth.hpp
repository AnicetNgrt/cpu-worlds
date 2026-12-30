#pragma once
// Open earth between the houses of a town, drawn on the land itself: loose dark soil with grain and small stones, paler and firmer where people walk.
// The town maker writes one map a town (open-earth.bin: metres to the border of the built part, and how much a spot is walked, cells of 1 m). Colours come from terrestrial::workedSoil (the place's own soil, as damp as the place) and the rock under the point.
//   PERI_OPEN_EARTH=1            unset: nothing is read, asked or changed. Works only together with PERI_CIV_EARTH_SOIL=1
//   PERI_OPEN_EARTH_FILES=A:B    the maps. One that is missing or damaged is named once on the error output and left out.
// Everything finer than the pixel goes into its mean: each pattern is centred and only its strength fades, so near and far have the same colour.
namespace openEarth {             // terrain.hpp includes this inside peri::geo, as its neighbours; the standard headers stand at its top
struct Map {
    static constexpr int side=32,area=side*side;double o[3]{},e[3]{},n[3]{},far=0;float cell=1;std::unordered_map<std::uint64_t,std::uint32_t> at;std::vector<unsigned char> cells;
    static std::uint64_t key(int x,int z){return std::uint64_t(std::uint32_t(x))<<32|std::uint32_t(z);}
    static int down(int i){return i>=0?i/side:-((-i-1)/side)-1;}
    bool read(const std::string& name){
        std::FILE* f=std::fopen(name.c_str(),"rb");if(!f)return false;char head[8];std::int32_t v[3];double w[12];
        bool ok=std::fread(head,8,1,f)==1&&!std::memcmp(head,"PEREARTH",8)&&std::fread(v,4,3,f)==3&&std::fread(&cell,4,1,f)==1&&std::fread(w,8,12,f)==12;
        ok=ok&&v[0]==2&&v[1]==side&&v[2]>0&&v[2]<=100000&&cell>.01f&&cell<100.f;if(ok)for(double x:w)ok=ok&&std::isfinite(x);
        if(ok){cells.resize(size_t(v[2])*2*area);for(int i=0;ok&&i<v[2];++i){std::int32_t t[2];ok=std::fread(t,4,2,f)==2&&std::abs(t[0])<100000&&std::abs(t[1])<100000&&std::fread(&cells[size_t(i)*2*area],2*area,1,f)==1;
            if(ok){at[key(t[0],t[1])]=std::uint32_t(i);far=std::max(far,cell*side*std::hypot(std::abs(t[0])+1.,std::abs(t[1])+1.));}}}
        std::fclose(f);if(ok){std::copy(w,w+3,o);std::copy(w+3,w+6,e);std::copy(w+9,w+12,n);}else{at.clear();cells.clear();}return ok;
    }
    void one(int i,int j,double& in,double& walk)const{
        const auto k=at.find(key(down(i),down(j)));if(k==at.end()){in=-8;walk=0;return;}
        const unsigned char* c=&cells[size_t(k->second)*2*area+size_t(j&(side-1))*side+size_t(i&(side-1))];in=(*c-128)/16.;walk=c[area]/255.;
    }
    void look(double x,double z,double& in,double& walk)const{
        const double a=x/cell-.5,b=z/cell-.5;const int i=int(std::floor(a)),j=int(std::floor(b));const double u=a-i,v=b-j;in=walk=0;
        if((i&(side-1))<side-1&&(j&(side-1))<side-1){      // all four cells in one tile: one search
            const auto k=at.find(key(down(i),down(j)));if(k==at.end()){in=-8;return;}
            const unsigned char* c=&cells[size_t(k->second)*2*area+size_t(j&(side-1))*side+size_t(i&(side-1))];
            for(int q=0;q<4;++q){const unsigned char* p=c+(q&1)+(q>>1)*side;const double s=((q&1)?u:1-u)*((q>>1)?v:1-v);in+=s*((*p-128)/16.);walk+=s*(p[area]/255.);}return;}
        for(int q=0;q<4;++q){double g,w;one(i+(q&1),j+(q>>1),g,w);const double s=((q&1)?u:1-u)*((q>>1)?v:1-v);in+=s*g;walk+=s*w;}
    }
};
inline const std::vector<Map>& maps(){
    static const std::vector<Map> all=[]{
        std::vector<Map> r;const char* on="1";if(!on||*on!='1')return r;const char* q=std::getenv("PERI_OPEN_EARTH_FILES");const std::string list=q?q:"";
        for(size_t a=0;a<list.size();){size_t b=list.find(':',a);if(b==std::string::npos)b=list.size();
            if(b>a){Map m;if(m.read(list.substr(a,b-a)))r.push_back(std::move(m));else std::fprintf(stderr,"open earth: left out, missing or damaged: %s\n",list.substr(a,b-a).c_str());}a=b+1;}
        return r;}();
    return all;
}
// For any planet point in metres: the town, metres to the border of its built part (positive inside), how much the spot is walked (0..1), and the level metres there. Null: no town here.
// Growth may ask this too; every map is read once.
inline const Map* look(const double* p,double& in,double& walk,double& x,double& z){
    for(const Map& m:maps()){const double d[3]={p[0]-m.o[0],p[1]-m.o[1],p[2]-m.o[2]};if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>1.1*m.far*m.far+1.e6)continue;
        x=d[0]*m.e[0]+d[1]*m.e[1]+d[2]*m.e[2];z=d[0]*m.n[0]+d[1]*m.n[1]+d[2]*m.n[2];m.look(x,z,in,walk);if(in>-7.9)return &m;}
    in=-8;walk=x=z=0;return nullptr;
}
// --- the pattern: the trodden earth of the towns' paths (civ/worlds/engine/track.hpp), on level metres ---
inline double rnd(int a,int b,unsigned c){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
inline double soft(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double keep(double size,double px){return soft(1.5-2*px/size);}
struct Wave {double h,s,t;};
inline Wave wave(double s,double t,double size,unsigned k){
    const double x=s/size,y=t/size;const int i=int(std::floor(x)),j=int(std::floor(y));const double a=x-i,b=y-j,u=a*a*(3-2*a),v=b*b*(3-2*b),A=rnd(i,j,k),B=rnd(i+1,j,k),C=rnd(i,j+1,k),D=rnd(i+1,j+1,k),e=B-A,f=C-A,g=A-B-C+D;
    return {A+e*u+f*v+g*u*v,6*a*(1-a)*(e+g*v)/size,6*b*(1-b)*(f+g*u)/size};
}
inline double noise(double s,double t,double size,unsigned k){return wave(s,t,size,k).h-.5;}
struct Pebble {double in=0,tone=.5,s=0,t=0;};
inline Pebble pebble(double x_,double z_,double size,double share,unsigned k){
    static const std::array<double,14> way=[]{std::array<double,14> w{};for(int i=0;i<7;++i){w[2*i]=std::cos(.61+1.7*i);w[2*i+1]=std::sin(.61+1.7*i);}return w;}();
    const double C=way[2*(k%7)],S=way[2*(k%7)+1],s=x_*C+z_*S,t=z_*C-x_*S;const int i=int(std::floor(s/size)),j=int(std::floor(t/size));Pebble r;
    const double fs=s/size-i,ft=t/size-j;      // a stone's middle keeps .04 of a cell from the cell's side and reaches at most .69 cells
    for(int a=fs<.66?-1:0,ae=fs>.34?1:0;a<=ae;++a)for(int b=ft<.66?-1:0,be=ft>.34?1:0;b<=be;++b){
        const int m=i+a,n=j+b;if(rnd(m,n,k)>=share)continue;
        const double g=rnd(m,n,k+1),ra=size*(.17+.36*g*g+.05*g),x=s-(m+.5+.92*(rnd(m,n,k+4)-.5))*size,y=t-(n+.5+.92*(rnd(m,n,k+5)-.5))*size;if(x*x+y*y>=1.4143*ra*ra)continue;      // the farthest point of u^4+v^4=1
        const double rb=ra*(.6+.4*rnd(m,n,k+2)),w=6.2832*rnd(m,n,k+3),c=std::cos(w),e=std::sin(w);
        const double u=(x*c+y*e)/ra,v=(y*c-x*e)/rb,q=1-u*u*u*u-v*v*v*v;if(q<=r.in)continue;r.in=q;r.tone=rnd(m,n,k+6);r.s=-(4*u*u*u*c/ra-4*v*v*v*e/rb);r.t=-(4*u*u*u*e/ra+4*v*v*v*c/rb);
    }
    const double a=r.s*C-r.t*S;r.t=r.s*S+r.t*C;r.s=a;return r;
}
// In: soil and rock here (linear). Out: colour (linear), slope along x and z, share of the ground that is this earth.
struct Look {double c[3]={0,0,0},x=0,z=0,cover=0;};
// Only a real track stays bare. walk is how much a spot is walked. The seeds of the garden ask the same function.
inline double trail(double walk){return soft((walk-.30)*(1./.35));}
inline Look at(double x,double z,double in,double go,double px,const double* soil,const double* rock){
    Look r;px=std::max(px,1e-5);constexpr unsigned k=700;
    // The three noises of the rim move it by at most 1.525 m and the fine ones the cover by at most .65: well inside there is only earth, well outside none.
    const double wide=std::hypot(1.1,px);if((in-1.3+1.525)/wide+.65<=-.5)return r;
    if((in-1.3-1.525)/wide>=1.16)r.cover=1;
    else{const double edge=in-1.3+1.7*noise(x,z,6.1,61)*keep(6.1,px)+.9*noise(x,z,2.3,62)*keep(2.3,px)+.45*noise(x,z,.7,63)*keep(.7,px),q=keep(.09,px),n=.75*noise(x,z,.16,64)*keep(.16,px)+.55*noise(x,z,.055,65)*q;r.cover=soft(.5+(edge/wide+n)/(1-.62*q));}
    r.cover*=trail(go);
    if(r.cover<=0)return r;
    const double off=1-go,kb=keep(1.7,px),km=keep(.42,px),ks=keep(.21,px),kg=keep(.016,px),kl=keep(.05,px);const Wave none{.5,0,0},step=ks>0?wave(x,z,.21,k+3):none,grit=kg>0?wave(x,z,.016,k+4):none,lump=kl>0?wave(x,z,.05,k+5):none;
    const double tone=1+.26*(kb>0?noise(x,z,1.7,k+1)*kb:0)+.22*(km>0?noise(x,z,.42,k+2)*km:0)+.20*(step.h-.5)*ks+.34*(grit.h-.5)*kg+.22*(lump.h-.5)*kl;
    double body[3];for(int i=0;i<3;++i){const double loose=soil[i]*.86,packed=.80*soil[i]*1.42+.20*rock[i];body[i]=(loose+(packed-loose)*go)*tone;}
    const double a=.020*(.5+.5*off),b=.0022,c=.006*(.35+.65*off);r.x=a*step.s*ks+b*grit.s*kg+c*lump.s*kl;r.z=a*step.t*ks+b*grit.t*kg+c*lump.t*kl;
    const double size[3]={.019,.052,.19},share[3]={.22+.20*off,.14+.14*off,.03+.05*off},high[3]={.003,.007,.019};
    for(int i=0;i<3;++i){
        const double kp=keep(size[i],px),mean=share[i]*(.3125-.0210*share[i]);Pebble p;if(kp>0)p=pebble(x,z,size[i],share[i],k+20+unsigned(i)*9);
        const double inside=std::clamp(p.in*3,0.,1.),there=kp*inside+(1-kp)*mean,light=(i?1.02:1.08)*(1+.55*(p.tone-.5)*kp),dust=.25+.25*go;
        for(int j=0;j<3;++j){const double s=rock[j]*light;body[j]+=(s+(body[j]-s)*dust-body[j])*there;}
        const double rise=high[i]*(1-.5*go);if(inside>0){r.x=r.x*(1-inside*kp)+rise*std::clamp(p.s,-90.,90.)*kp*(1-p.in);r.z=r.z*(1-inside*kp)+rise*std::clamp(p.t,-90.,90.)*kp*(1-p.in);}
    }
    for(int j=0;j<3;++j)r.c[j]=std::clamp(body[j],.002,.6);return r;
}
// --- the call of the scene ---
inline bool on(){static const bool yes=!maps().empty();return yes;}
constexpr int lanes=int(sizeof(F)/4);
// Where the rays of a packet meet a town.
struct Spot {double in[lanes],walk[lanes],x[lanes],z[lanes];const Map* town=nullptr;bool any=false;};
inline Spot spot(const Frame& f,const Intersection& hit,V d){
    Spot s;if(!on()||f.id!=0)return s;
    const size_t bytes=sizeof(F);const V p=d*(hit.t*1.e6f)+V(f.up)*f.clearance;alignas(64) float P[3][lanes];std::memcpy(P[0],&p.x,bytes);std::memcpy(P[1],&p.y,bytes);std::memcpy(P[2],&p.z,bytes);
    const double* e=f.crust.xyz;const double l=(planets[0][0]*1.e6+double(f.level))/std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
    for(int i=0;i<lanes;++i){
        const double g[3]={e[0]*l+P[0][i],e[1]*l+P[1][i],e[2]*l+P[2][i]};const Map* m=look(g,s.in[i],s.walk[i],s.x[i],s.z[i]);if(m)s.town=m;
        s.any=s.any||s.in[i]>-1.5;
    }
    return s;
}
// turf::surface, which draws the ground nearer than 480 m, takes its colour from column.soil, the open relief from exposed: both get the earth.
// The map alone says where earth lies. wild: the ground before turf::tilled changed it; room: how much turf may cover the spot.
template<class Column>
inline void lay(const Spot& q,const Column& wild,const V& wildExposed,F wildGrowth,F& room,F pixel,F footprint,Column& column,V& exposed,V& ng,F& growth){
    const auto& [in,walk,x,z,town,any]=q;if(!any||!town)return;
    const size_t bytes=sizeof(F);const F fine=sqrtF(pixel*footprint);
    // Inside the rim the pieces only hold the plants back. Their straight sides must not show in the ground, so what they did to its colour is taken back first.
    alignas(64) float inner[lanes];for(int i=0;i<lanes;++i)inner[i]=in[i]>0.?1.f:0.f;F back;std::memcpy(&back,inner,bytes);
    column.albedo=mix(column.albedo,wild.albedo,back);column.soil=mix(column.soil,wild.soil,back);column.herb=mix(column.herb,wild.herb,back);column.foliage=mix(column.foliage,wild.foliage,back);exposed=mix(exposed,wildExposed,back);
    column.sward=mix(column.sward,wild.sward,back);column.grass=mix(column.grass,wild.grass,back);column.trees=mix(column.trees,wild.trees,back);column.crowns=mix(column.crowns,wild.crowns,back);column.cover=mix(column.cover,wild.cover,back);growth=mix(growth,wildGrowth,back);room=mix(room,F(1.f),back);alignas(64) float w[lanes];std::memcpy(w,&fine,bytes);
    const V s=terrestrial::workedSoil(column),b=column.bedrock,soil=s*s,rock=b*b;
    alignas(64) float S[3][lanes],R[3][lanes],C[4][lanes],X[lanes],Z[lanes];
    std::memcpy(S[0],&soil.x,bytes);std::memcpy(S[1],&soil.y,bytes);std::memcpy(S[2],&soil.z,bytes);std::memcpy(R[0],&rock.x,bytes);std::memcpy(R[1],&rock.y,bytes);std::memcpy(R[2],&rock.z,bytes);
    for(int i=0;i<lanes;++i){
        C[0][i]=C[1][i]=C[2][i]=C[3][i]=X[i]=Z[i]=0;if(in[i]<=-1.5)continue;const double so[3]={S[0][i],S[1][i],S[2][i]};
        // The rock can be far brighter or darker than the soil. Stones lying in earth are dusty, so they stay near its brightness.
        double ro[3];const double ys=.2126*so[0]+.7152*so[1]+.0722*so[2],yr=std::max(1e-4,.2126*R[0][i]+.7152*R[1][i]+.0722*R[2][i]),lift=std::clamp(yr,1.10*ys,1.65*ys)/yr;for(int j=0;j<3;++j)ro[j]=.35*R[j][i]*lift+.65*so[j]*lift*yr/ys;      // and take most of its hue
        const Look o=at(x[i],z[i],in[i],walk[i],w[i],so,ro);for(int j=0;j<3;++j)C[j][i]=float(std::sqrt(o.c[j]));C[3][i]=float(o.cover);
        double a=-o.x,c=-o.z;const double lean=std::hypot(a,c);if(lean>1.2){a*=1.2/lean;c*=1.2/lean;}X[i]=float(a*o.cover);Z[i]=float(c*o.cover);
    }
    V colour;F cover,ax,az;std::memcpy(&colour.x,C[0],bytes);std::memcpy(&colour.y,C[1],bytes);std::memcpy(&colour.z,C[2],bytes);std::memcpy(&cover,C[3],bytes);std::memcpy(&ax,X,bytes);std::memcpy(&az,Z,bytes);
    const F left=1.f-cover;room=room*left;column.albedo=mix(column.albedo,colour,cover);column.soil=mix(column.soil,colour,cover);exposed=mix(exposed,colour,cover);column.herb=mix(column.herb,colour,cover);column.foliage=mix(column.foliage,colour,cover);column.sward=column.sward*left;      // else the light mixes the green of the wild growth back in
    
    column.grass=column.grass*left;column.trees=column.trees*left;column.crowns=column.crowns*left;column.cover=column.cover*left;growth=growth*left;
    column.frost=mix(column.frost,column.frost*smooth(.45f,.8f,column.frost),cover);      // a thin dusting would turn dark earth blue
    const V east(float(town->e[0]),float(town->e[1]),float(town->e[2])),north(float(town->n[0]),float(town->n[1]),float(town->n[2]));
    ng=sel(cover>0.f,norm(ng+east*ax+north*az),ng);
}
// For ground whose colours were laid and stored before: only the slope and the room for turf, exactly as lay() gives them.
inline void bend(const Spot& q,F& room,F pixel,F footprint,V& ng){
    const auto& [in,walk,x,z,town,any]=q;if(!any||!town)return;
    const size_t bytes=sizeof(F);const F fine=sqrtF(pixel*footprint);alignas(64) float w[lanes],inner[lanes],C[lanes],X[lanes],Z[lanes];std::memcpy(w,&fine,bytes);const double none[3]={.05,.05,.05};
    for(int i=0;i<lanes;++i){
        inner[i]=in[i]>0.?1.f:0.f;C[i]=X[i]=Z[i]=0;if(in[i]<=-1.5)continue;const Look o=at(x[i],z[i],in[i],walk[i],w[i],none,none);C[i]=float(o.cover);
        double a=-o.x,c=-o.z;const double lean=std::hypot(a,c);if(lean>1.2){a*=1.2/lean;c*=1.2/lean;}X[i]=float(a*o.cover);Z[i]=float(c*o.cover);
    }
    F back,cover,ax,az;std::memcpy(&back,inner,bytes);std::memcpy(&cover,C,bytes);std::memcpy(&ax,X,bytes);std::memcpy(&az,Z,bytes);room=mix(room,F(1.f),back)*(1.f-cover);
    const V east(float(town->e[0]),float(town->e[1]),float(town->e[2])),north(float(town->n[0]),float(town->n[1]),float(town->n[2]));
    ng=sel(cover>0.f,norm(ng+east*ax+north*az),ng);
}
}
