// Reading the clouds of cloud-globe.hpp. The file: this head, filled up to 4096 bytes; then the columns of each level, six
// faces of (cells + 2)^2 columns of `layers` pairs of bytes, one more column on every side than the face has; then for the
// finest level one byte to a column: exp(-depth / 8) * 255 of all its cloud.
//   first byte, signed: light lost per metre is most * (v / 127)^2; below 0 is clear air, the further from cloud the lower.
//   second byte: b = v / 255. b^2 is the share of light the cloud sends back here, b^8 of straight sunlight arrives.
// Then the shapes, as planets writes them (contracts/ready-tiles.md): eight bytes to a piece of low cloud, 256 along a face:
// where in its square its middle lies, where in the tile that is, its turn, its kind, the cover of the high deck. The same
// for ice. A byte to a column of the finest level: cover of the low deck. For each width of column, 240 m and twice as wide
// each time, a tile for each kind with two more rows and columns than it has, read as a smooth curve
// (quadratic B-spline) that passes through the simulated values. Last, for each width, kind, 64 covers and 64
// ranks, how many times the light loss of the weather the column has; then the same for the light: pairs of 16 bits, this
// rank and the next. `lost`: the rank a piece loses for each 1000 km that its middle is further than the nearest.
// Faces lie like those of valley-file.hpp, on axes whose third is the planet's own.
namespace cloudglobe {
struct Head {
    char magic[8];uint32_t cells,layers,levels,pieces,kinds,widths;float radius,floor,step,wide,axes[3][3],most[8],period,lost[8],thickest,brightest;uint64_t at[8],shadow,piece[2],cover,tile[8],form,bytes;
};
struct Globe {
    const uint8_t* data=nullptr;size_t bytes=0;Head head{};
    alignas(64) float cells[16]={},gain[16]={},wide[16]={};alignas(64) float lost[16]={};alignas(64) int first[16]={},row[16]={},tile[16]={},line[16]={};
    explicit Globe(const char* path){
        if(!path||!*path)return;
        const int fd=::open(path,O_RDONLY);struct stat st{};
        if(fd<0||fstat(fd,&st)||size_t(st.st_size)<4096)throw std::runtime_error("PERI_CLOUD_GLOBE cannot be read");
        void* all=mmap(nullptr,size_t(st.st_size),PROT_READ,MAP_SHARED,fd,0);::close(fd);
        if(all==MAP_FAILED)throw std::runtime_error("PERI_CLOUD_GLOBE cannot be mapped");
        std::memcpy(&head,all,sizeof head);bytes=size_t(st.st_size);
        if(std::memcmp(head.magic,"CWGLOBE3",8)||head.bytes!=bytes||head.layers!=8||head.levels<1||head.levels>8||head.widths<1||head.widths>8||head.kinds<2||head.kinds>8){munmap(all,bytes);throw std::runtime_error("PERI_CLOUD_GLOBE is no file of this version");}
        data=static_cast<const uint8_t*>(all);
        for(int i=0;i<16;i++){const int l=std::min(i,int(head.levels)-1),n=int(head.cells)>>l;cells[i]=float(n);row[i]=n+2;gain[i]=std::sqrt(head.most[l]*1.e6f)/127.f;wide[i]=head.wide*float(1<<l)*1.e-6f;first[i]=int(head.at[l]/4);}
        for(int i=0;i<16;i++){const int w=std::min(i,int(head.widths)-1);tile[i]=int(head.tile[w]);line[i]=(512>>w)+2;lost[i]=i<8?head.lost[i]:0;}
    }
    ~Globe(){if(data)munmap(const_cast<uint8_t*>(data),bytes);}
    // From the game's axes to those of the faces.
    inline V turned(V v)const{const auto& a=head.axes;return V(v.x*a[0][0]+v.y*a[0][1]+v.z*a[0][2],v.x*a[1][0]+v.y*a[1][1]+v.z*a[1][2],v.x*a[2][0]+v.y*a[2][1]+v.z*a[2][2]);}
};
inline const Globe& globe(){static const Globe g(std::getenv("PERI_CLOUD_GLOBE"));return g;}
// The column a direction meets: its face and where on it, in columns counted from the one beyond the edge.
struct Place {I face;F x,y;};
inline Place place(V q,F cells){
    const F ax=absF(q.x),ay=absF(q.y),az=absF(q.z);const Mask X=~((ax<ay)|(ax<az)),Y=~X&~(ay<az),Z=~(X|Y);
    const F side=sel(X,q.x,sel(Y,q.y,q.z)),over=1.f/absF(side);const Mask back=side<0.f;
    const F u=sel(X,sel(back,0.f-q.y,q.y),sel(Y,sel(back,q.x,0.f-q.x),q.y))*over,v=sel(Z,sel(back,q.x,0.f-q.x),q.z)*over;
    auto angle=[](F t){const F w=t*t;return t*(1.2732106f+w*(-.4235090f+w*(.2464272f+w*(-.1482469f+w*(.0670403f-w*.0149239f)))));};
    const I face=_mm512_mask_add_epi32(_mm512_mask_mov_epi32(_mm512_mask_mov_epi32(ivec(4),Y,ivec(2)),X,ivec(0)),back,_mm512_mask_mov_epi32(_mm512_mask_mov_epi32(ivec(4),Y,ivec(2)),X,ivec(0)),ivec(1));
    const F half=cells*.5f;return {face,(angle(u)+1.f)*half+.5f,(angle(v)+1.f)*half+.5f};
}
// The shapes of the clouds, in columns about two pixels wide: how thick and how bright they are beside what the weather holds
// there, and how fast their tops rise toward the sun, for each 1000 km: from 0 at the rim to 1 where the air is best.
// cover: the share of the ground that this deck has here.
// size: of the pixel. sun: along the ground. ice: the high deck. Pieces flow into each
// other with the contrast of one, so no cloud is cut and none stands twice; low pieces over a short way, ice over the whole.
struct Form {F thick,light,rise,cover;};
inline Form form(V q,F size,V sun,Mask who,bool ice){
    const auto& g=globe();const Head& h=g.head;Form out{F(1),F(1),F(0),F(0)};
    const F texel=h.period/512,width=lo(hi(airbank::ln(hi(1.f,size*2.f/texel))*1.44269504f,0.f),float(h.widths)-.0001f),finest=floorF(width),coarser=width-finest;
    if(!any(who))return out;
    const V d=norm(q);const float cells=float(h.pieces);const int line=int(h.pieces)+2;const uint8_t* all=g.data+h.piece[ice];const Place p=place(d,F(cells));
    const F fx=lo(hi(floorF(p.x),0.f),cells),fy=lo(hi(floorF(p.y),0.f),cells),u=sat(p.x-fx),v=sat(p.y-fy);
    // East and north of one step along the face, in units of 1000 km.
    const Mask X=_mm512_cmple_epi32_mask(p.face,ivec(1)),Z=_mm512_cmpge_epi32_mask(p.face,ivec(4)),Y=~(X|Z);
    const F side=sel(X,d.x,sel(Y,d.y,d.z)),sign=sel(side<0.f,F(-1.f),F(1.f)),flat=hi(1.e-6f,sqrtF(sq(d.x)+sq(d.y)));
    const V east(0.f-d.y/flat,d.x/flat,F(0)),north(0.f-d.z*d.x/flat,0.f-d.z*d.y/flat,flat);
    const F reach=absF(side),half=1.f/cells,a=(p.x-.5f)*(2*half)-1.f,b=(p.y-.5f)*(2*half)-1.f;
    auto widen=[](F t){const F w=t*t*.6168503f,c=1.f-.5f*w*(1.f-w*(1/12.f)*(1.f-w*(1/30.f)));return 1.f/(c*c);};
    const F long_=reach*(h.radius*1.5707963f)*half,du=widen(a)*long_,dv=widen(b)*long_;
    const F eu=sel(X,sign*east.y,sel(Y,0.f-sign*east.x,east.y))*du,ev=sel(Z,0.f-sign*east.x,F(0))*dv;
    const F nu=sel(X,sign*north.y,sel(Y,0.f-sign*north.x,north.y))*du,nv=sel(Z,0.f-sign*north.x,north.z)*dv;
    const F ahead=dot(sun,east),up=dot(sun,north);
    auto byte=[](I w,int s){return toF(_mm512_and_si512(_mm512_srli_epi32(w,s),ivec(255)));};auto small=[](I w,int up){return toF(_mm512_srai_epi32(_mm512_slli_epi32(w,up),24));};
    // The simulated ice is four times as long as wide along the wind, which looks smeared from above: half of that is enough.
    // Cells are not of one size everywhere: each piece has its own scale, ice between 1/2 and 2, low clouds between 2/3 and 3/2.
    const float along=ice?1.4f:1.f,across=ice?.6f:1.f,vary=ice?2.f:1.17f;
    // Four pieces have their middle near.
    const I at=addi(muli(addi(muli(p.face,line),toI(fy)),line),toI(fx));
    struct Piece {F tileX,tileY,c,s,share;I kind;} piece[4];F cover=0,near_=1.e9f,far[4];
    for(int k=0;k<4;k++){
        const I i=_mm512_slli_epi32(addi(at,ivec((k&1)+(k&2?line:0))),1);auto& o=piece[k];
        const I w=_mm512_mask_i32gather_epi32(ivec(0),who,i,all,4),kind=_mm512_mask_i32gather_epi32(ivec(0),who,addi(i,ivec(1)),all,4);
        const F x=(k&1?u-1.f:u)-small(w,24)*(.35f/127),y=(k&2?v-1.f:v)-small(w,16)*(.35f/127),e=x*eu+y*ev,n=x*nu+y*nv;
        const F angle=byte(kind,0)*(6.2831853f/256);o.c=sine(angle+1.5707963f);o.s=sine(angle);
        const F two=(byte(w,16)*(1/256.f)-.5f)*vary,scale=(1.f+two*(.6931f+two*(.2402f+two*(.0555f+two*.0096f))))*(1/h.period);      // 2^two
        o.tileX=byte(w,16)*(1/256.f)+(e*o.c+n*o.s)*(scale*along);o.tileY=byte(w,24)*(1/256.f)+(n*o.c-e*o.s)*(scale*across);
        o.kind=_mm512_and_si512(_mm512_srli_epi32(kind,8),ivec(15));far[k]=sqrtF(e*e+n*n);near_=lo(near_,far[k]);
        const F su=u*u*(3.f-2.f*u),sv=v*v*(3.f-2.f*v);o.share=(k&1?su:1.f-su)*(k&2?sv:1.f-sv);
        cover=cover+byte(kind,16)*(k&1?u:1.f-u)*(k&2?v:1.f-v);
    }
    if(!ice){
        for(int k=0;k<4;k++)piece[k].share=sq(hi(0.f,1.f-(far[k]-near_)*F(_mm512_permutexvar_ps(piece[k].kind,_mm512_load_ps(g.lost)))));
        const float n=float(h.cells);const int row=int(h.cells)+2;const Place p=place(d,F(n));const F fx=lo(hi(floorF(p.x),0.f),n),fy=lo(hi(floorF(p.y),0.f),n),u=sat(p.x-fx),v=sat(p.y-fy);
        const I i=addi(muli(addi(muli(p.face,row),toI(fy)),row),toI(fx));const uint8_t* all=g.data+h.cover;
        const I a=_mm512_mask_i32gather_epi32(ivec(0),who,i,all,1),b=_mm512_mask_i32gather_epi32(ivec(0),who,addi(i,ivec(row)),all,1);
        cover=mix(mix(byte(a,0),byte(a,8),u),mix(byte(b,0),byte(b,8),u),v);
    }
    F square=0;for(const auto& o:piece)square=square+sq(o.share);
    const F full=1.f/sqrtF(square),even_=1.f/square;
    const F co=lo(hi(cover*(64/255.f)-.5f,0.f),62.999f),ci=floorF(co),cf=co-ci;
    F thick=0,light=0,rise=0;
    for(int step=0;step<2;step++){
        const F part=step?coarser:1.f-coarser,wide=finest+float(step);const Mask even=who&(wide>float(h.widths)-.5f),m=who&~even&(part>0.f);
        thick=sel(even,thick+part,thick);light=sel(even,light+part,light);if(!any(m))continue;      // wider than the widest all is even
        const I level=toI(wide),start=_mm512_permutexvar_epi32(level,_mm512_load_si512(g.tile)),rows=_mm512_permutexvar_epi32(level,_mm512_load_si512(g.line));
        const I wrap=_mm512_sub_epi32(rows,ivec(3)),whole=_mm512_mullo_epi32(rows,rows);const F n=toF(_mm512_sub_epi32(rows,ivec(2)));
        auto look=[&](const Piece& o,Mask m,F& slope){
            // Between cells a line would show their grid in the outlines and in the light.
            const F tx=o.tileX*n-1.f,ty=o.tileY*n-1.f,ix=floorF(tx),iy=floorF(ty),r=tx-ix,t=ty-iy;
            const F x[3]={.5f*sq(1.f-r),.5f+r*(1.f-r),.5f*sq(r)},y[3]={.5f*sq(1.f-t),.5f+t*(1.f-t),.5f*sq(t)},gx[3]={r-1.f,1.f-2.f*r,r},gy[3]={t-1.f,1.f-2.f*t,t};
            I i=addi(addi(start,_mm512_mullo_epi32(whole,o.kind)),addi(_mm512_mullo_epi32(_mm512_and_si512(toI(iy),wrap),rows),_mm512_and_si512(toI(ix),wrap)));
            F value=0,east_=0,north_=0;
            for(int j=0;j<3;j++,i=addi(i,rows)){
                const I w=_mm512_mask_i32gather_epi32(ivec(0),m,i,g.data,1);const F a=byte(w,0),b=byte(w,8),c=byte(w,16),line=a*x[0]+b*x[1]+c*x[2];
                value=value+line*y[j];north_=north_+line*gy[j];east_=east_+(a*gx[0]+b*gx[1]+c*gx[2])*y[j];
            }
            slope=(east_*(ahead*o.c+up*o.s)+north_*(up*o.c-ahead*o.s))*(n/(256*h.period));
            return value*(1/256.f);
        };
        F rank=0,slope=0;
        for(const auto& o:piece){
            const Mask due=m&(o.share>0.f);if(!any(due))continue;
            F s;const F r=look(o,due,s);rank=rank+mask(o.share*(r-.5f),due);slope=slope+mask(o.share*s,due);
        }
        rank=.5f+rank*full;slope=slope*full;
        const F ro=lo(hi(rank*64.f-.5f,0.f),62.999f),ri=floorF(ro),rf=ro-ri;const I place_=addi(_mm512_slli_epi32(toI(ci),6),toI(ri));
        auto pair=[&](I cell,Mask m,int table,float most){
            const uint8_t* all=g.data+h.form+size_t(table)*4*4096*h.widths*h.kinds;const I P=_mm512_mask_i32gather_epi32(ivec(0),m,cell,all,4),Q=_mm512_mask_i32gather_epi32(ivec(0),m,addi(cell,ivec(64)),all,4);
            const I low=ivec(65535);const F here=mix(toF(_mm512_and_si512(P,low)),toF(_mm512_and_si512(Q,low)),cf),there=mix(toF(_mm512_srli_epi32(P,16)),toF(_mm512_srli_epi32(Q,16)),cf);
            return mix(here,there,rf)*(most/65535);
        };
        // Each kind has its own table. Pieces of the kind of the first are read with it.
        F deep=0,bright=0;
        for(int k=0;k<4;k++){
            Mask due=m&(piece[k].share>0.f);F s=sq(piece[k].share);
            for(int j=0;j<4;j++)if(j!=k){
                const Mask same=due&(piece[j].share>0.f)&_mm512_cmpeq_epi32_mask(piece[j].kind,piece[k].kind);
                if(j<k)due=due&~same;else s=s+mask(sq(piece[j].share),same);
            }
            if(!any(due))continue;
            const I cell=addi(_mm512_slli_epi32(addi(muli(level,int(h.kinds)),piece[k].kind),12),place_);s=s*even_;
            deep=deep+mask(s*pair(cell,due,0,h.thickest),due);bright=bright+mask(s*pair(cell,due,1,h.brightest),due);
        }
        thick=thick+mask(part*deep,m);light=light+mask(part*bright,m);
        rise=sel(m,rise-part*slope/hi(.19f,cover*(1/255.f)),rise);
    }
    out.thick=sel(who,thick,1.f);out.light=sel(who,light,1.f);out.rise=mask(rise,who);out.cover=mask(cover*(1/255.f),who);return out;
}
I kind(V pos){
    const auto& g=globe();const float cells=float(g.head.pieces);const int line=int(g.head.pieces)+2;const Place p=place(g.turned(pos),F(cells));
    const F fx=lo(hi(floorF(p.x),0.f),cells),fy=lo(hi(floorF(p.y),0.f),cells),u=sat(p.x-fx),v=sat(p.y-fy);
    const I at=addi(muli(addi(muli(p.face,line),toI(fy)),line),toI(fx));I o=ivec(0);F near_=1.e9f;
    for(int k=0;k<4;k++){                                        // the piece whose middle is nearest has the greatest share
        const I i=_mm512_slli_epi32(addi(at,ivec((k&1)+(k&2?line:0))),1),w=_mm512_i32gather_epi32(i,g.data+g.head.piece[0],4),kind=_mm512_i32gather_epi32(addi(i,ivec(1)),g.data+g.head.piece[0],4);
        auto small=[](I w,int up){return toF(_mm512_srai_epi32(_mm512_slli_epi32(w,up),24));};
        const F far=sq((k&1?u-1.f:u)-small(w,24)*(.35f/127))+sq((k&2?v-1.f:v)-small(w,16)*(.35f/127));const Mask first=far<near_;
        near_=sel(first,far,near_);o=_mm512_mask_mov_epi32(o,first,_mm512_and_si512(_mm512_srli_epi32(kind,8),ivec(15)));
    }
    return o;
}
// What the clouds along a ray send to the eye, in shares of the light that falls on them: straight light, light turned
// many times, light of the sky. Then what they let through, and the distance weighted by what they took.
struct Seen {F straight,many,sky,clear,moment;};
// p: the eye. from, to: distances. width: of a pixel at distance one.
inline Seen look(V eye,V way,V light,F from,F to,F width){
    const auto& g=globe();const V e=g.turned(eye),d=g.turned(way),sun=g.turned(light);
    const float bottom=g.head.radius+g.head.floor*1.e-6f,step=g.head.step*1.e-6f,top=bottom+step*float(g.head.layers);
    Seen s{F(0),F(0),F(0),F(1),F(0)};
    const F near_=-dot(e,d);const V foot=e+d*near_;const F r2=dot(foot,foot),chord=sqrtF(hi(0.f,sq(top)-r2)),ground=sqrtF(hi(0.f,sq(bottom)-r2));
    F t=hi(from,near_-chord);const F end=lo(lo(to,near_+chord),sel((r2<sq(bottom))&(near_>0.f),near_-ground,F(1.e9f)));
    Mask go=(t<end)&(r2<sq(top));if(!any(go))return s;
    const I level=_mm512_min_epi32(_mm512_max_epi32(_mm512_cvtps_epi32(_mm512_getexp_ps(hi(1.f,width*t*(1.7f/g.wide[0])).v)),ivec(0)),ivec(int(g.head.levels)-1));
    auto pick=[&](const float* all){return F(_mm512_permutexvar_ps(level,_mm512_load_ps(all)));};
    const F cells=pick(g.cells),gain=pick(g.gain),wide=pick(g.wide);const I row=_mm512_permutexvar_epi32(level,_mm512_load_si512(g.row)),first=_mm512_permutexvar_epi32(level,_mm512_load_si512(g.first));
    // Two layers of a column lie together: four looks for eight cells. A column is four words. The finest level has the shape of single towers.
    struct Air {F thick,light;};
    auto read=[&](V q,F r,F height,Mask who){
        const Place p=place(q,cells);
        const F fx=lo(hi(floorF(p.x),0.f),cells),fy=lo(hi(floorF(p.y),0.f),cells),u=sat(p.x-fx),v=sat(p.y-fy);
        const F z=lo(hi((height-bottom)*(1/step)-.5f,0.f),float(g.head.layers)-1.001f),fz=floorF(z),o=z-fz;
        const I at=addi(first,_mm512_slli_epi32(addi(_mm512_mullo_epi32(addi(_mm512_mullo_epi32(p.face,row),toI(fy)),row),toI(fx)),2)),layer=toI(fz);F thick[4],light[4];
        for(int k=0;k<4;k++){
            const I c=addi(at,_mm512_slli_epi32(k&2?addi(row,ivec(k&1)):ivec(k&1),2));
            const I w=_mm512_mask_i32gather_epi32(ivec(0),who,addi(_mm512_slli_epi32(c,1),layer),g.data,2);
            const F t0=toF(_mm512_srai_epi32(_mm512_slli_epi32(w,24),24)),l0=toF(_mm512_and_si512(_mm512_srli_epi32(w,8),ivec(255))),t1=toF(_mm512_srai_epi32(_mm512_slli_epi32(w,8),24)),l1=toF(_mm512_srli_epi32(w,24));
            thick[k]=mix(t0,t1,o);light[k]=mix(l0,l1,o);
        }
        return Air{mix(mix(thick[0],thick[1],u),mix(thick[2],thick[3],u),v),mix(mix(light[0],light[1],u),mix(light[2],light[3],u),v)*(1/255.f)};
    };
    // What the clouds toward the sun take from this place, beside what the same clouds straight above it would: more in the
    // shade of a higher neighbour, less on a side that faces the sun. An even sheet gives 1.
    auto shaded=[&](V q,F r,F high,Mask who){
        const F rise=hi(0.f,top-r),mu=hi(high,.08f);F toward=0,above=0;const V up=q*(1.f/r);
        constexpr float part[3]={.10f,.35f,.75f},share[3]={.2f,.35f,.45f};
        for(int k=0;k<3;k++){
            const F s=rise*part[k],height=r+s;const V there=q+sun*(s/mu);
            const F a=hi(0.f,read(there,r,height,who).thick)*gain,b=hi(0.f,read(q+up*s,r,height,who).thick)*gain;
            toward=toward+a*a*(rise*share[k]/mu);above=above+b*b*(rise*share[k]/mu);
        }
        return lo(1.3f,(1.f+.12f*above)/(1.f+.12f*toward));
    };
    F was=0,wasLight=0,wasAt=t;Form shape[2]={{F(1),F(1),F(0),F(0)},{F(1),F(1),F(0),F(0)}};Mask shaped[2]={0,0};
    for(int n=0;n<400;n++){
        const V q=e+d*t;const F r=len(q),up=dot(q,d)/r,z=(r-bottom)*(1/step)-.5f;
        const Air here=read(q,r,r,go);const F state=here.thick;
        // Clouds up to 3 km have the shapes of heaps and cells, those from 7 km up the shapes of ice. Between, towers of the
        // low deck and the feet of the high one stand at the same height: each counts by its share of the ground. One look at
        // each for a ray: these layers are far thinner than a cell is wide.
        const F low_=sat(1.5f-.5f*z);
        for(int ice=0;ice<2;ice++){
            const Mask due=go&~shaped[ice]&((ice?1.f-low_:low_)>0.f)&(state>0.f);if(!any(due))continue;
            // What rises toward the sun is turned from it. The lower the sun, the more that shows. Ice lets light through and has no such sides.
            const F high=dot(q,sun)/r;const Form f=form(q,width*t/sqrtF(hi(.1f,absF(up)))*(ice?1.2f:.8f),sun-q*(high/r),due,ice);
            const F side=ice?F(1):lo(1.4f,hi(.5f,1.f-.0003f*f.rise/hi(.2f,high)));
            shape[ice].thick=sel(due,f.thick,shape[ice].thick);shape[ice].light=sel(due,f.light*side*shaded(q,r,high,due),shape[ice].light);shape[ice].cover=sel(due,f.cover,shape[ice].cover);shaped[ice]|=due;
        }
        const F heaps=low_*(shape[0].cover+.004f),veils=(1.f-low_)*(shape[1].cover+.004f),low=heaps/(heaps+veils);
        const F next=state*gain*sqrtF(mix(shape[1].thick,shape[0].thick,low)),lit=sat(here.light*mix(shape[1].light,shape[0].light,low));
        // Between two looks the cloud changes evenly.
        const F ds=t-wasAt,A=hi(was,0.f),B=hi(next,0.f),sum=A+B;const Mask cloud=go&(sum>0.f)&(ds>0.f);
        if(any(cloud)){
            const F loss=sel(was*next<0.f,sum*sum*sum/hi(1.e-9f,sum-lo(was,next)),A*A+A*B+B*B)*(1/3.f)*ds,b=(wasLight*A+lit*B)/hi(1.e-9f,sum);
            const F took=mask(s.clear*daylight::taken(loss),cloud),b2=b*b;
            s.straight=s.straight+took*sq(sq(b2));s.many=s.many+took*b2;s.sky=s.sky+took*(.2f+.8f*b2);s.moment=s.moment+took*(wasAt+.5f*ds);s.clear=s.clear-took;
        }
        was=next;wasLight=lit;wasAt=t;go=go&(t<end)&(s.clear>.004f);
        if(!any(go))break;
        t=lo(end,t+lo(.7f*wide/hi(.001f,sqrtF(hi(0.f,1.f-up*up))),step/hi(.001f,absF(up))));
    }
    return s;
}
}
