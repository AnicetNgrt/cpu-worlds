// The same geocentric seed columns support plants and talus. Generate
// several columns at once, then visit the survivors in the original
// column and radial order. The original jitter is a 24-bit dyadic,
// exactly representable in both precisions.
struct SeedShell {
    static constexpr int lanes=sizeof(I)/sizeof(double);
    static_assert(8%lanes==0&&5*lanes<64);
    using Real=double __attribute__((vector_size(lanes*sizeof(double))));
    using Int=int __attribute__((vector_size(lanes*sizeof(int))));
    using Hash=uint32_t __attribute__((vector_size(lanes*sizeof(uint32_t))));
    static inline Hash scramble(Hash x){
        x^=x>>16; x*=0x7feb352du; x^=x>>15;
        x*=0x846ca68bu;return x^(x>>16);
    }
    // A clonal tiller is displaced by the spread of the root mat. Use
    // body-space offsets before the bed test so the planted point has
    // its own slope, substrate, moisture and altitude at every range.
    static inline void tiller(double *dir,double cell,double R,double reach){
        constexpr auto p=::ephemeris::polar;
        double scale=R/cell;
        double lift=(p.x*dir[0]+p.y*dir[1]+p.z*dir[2])*.178;
        double x=(dir[0]*.139+p.x*lift)*scale;
        double y=(dir[1]*.139+p.y*lift)*scale;
        double z=(dir[2]*.139+p.z*lift)*scale;
        community::Grain grain(x,y,z);
        const double r=reach/scale;
        double a=dir[0]+r*grain.here();
        grain.code+=0x6412b95fu;
        double b=dir[1]+r*grain.here();
        grain.code+=0x81d7393du;
        double c=dir[2]+r*grain.here();
        const double length=std::sqrt(a*a+b*b+c*c);
        dir[0]=a/length;dir[1]=b/length;dir[2]=c/length;
    }
    template<bool stone, class Accept>
    static void visit(int axis,int a,int b,double eye,double R,double cell,int x0,int last,
                      int step,int j,int layer,int body,Accept accept){
        const uint32_t salt=stone?1770431u*(1+body*7+layer):uint32_t(1934721*layer+498357);
        const uint32_t chance=layer>=3?15u:layer==0?13u:10u;
        const double cutoff=body==2?.71f:.673f;
        const bool meadow=!stone&&body==0&&layer>=3;
        const double db=(j+.5)*cell;
        for(int x=x0;x<=last;x+=step*lanes){
            Int column[3],base;
            int first[lanes],end[lanes];
            for(int p=0;p<lanes;p++){
                int i=x+step*p;
                double da=(i+.5)*cell;
                double radial=std::sqrt(std::max(0.,R*R-da*da-db*db));
                double shell=std::copysign(radial,eye)/cell;
                int k=int(std::floor(shell));
                column[a][p]=i;column[b][p]=j;
                column[axis][p]=base[p]=k-2;
                if constexpr(!stone){
                    // Expand only the radial guard when the jitter covers
                    // each entire cell. The tangential shift comes later.
                    double span=(.413*R+(meadow?.501:.441)*(std::abs(da)+std::abs(db)+radial))/std::max(1.,radial);
                    first[p]=int(std::ceil(shell-.5-span));
                    end[p]=int(std::floor(shell-.5+span));
                }
            }
            struct Batch {Hash code,state;Real xyz[3],r2;};
            Batch cloud[5];
            uint64_t active=0;
            for(int h=0;h<5;h++){
                auto& q=cloud[h];
                Hash s=scramble(Hash(column[0])*uint32_t(pitchX)+Hash(column[1])*uint32_t(pitchY)+
                                Hash(column[2])*uint32_t(pitchZ)+salt);
                if constexpr(stone)s=scramble(s+2992727u);
                q.code=s;
                for(int t=0;t<3;t++){
                    s=scramble(s+2992727u);
                    Real draw=__builtin_convertvector(s>>8,Real)*(1./16777216.);
                    q.xyz[t]=cell*(__builtin_convertvector(column[t],Real)+.5+(draw-.5)*(stone?.903:meadow?1.:.88));
                }
                q.state=s;
                q.r2=q.xyz[0]*q.xyz[0]+q.xyz[1]*q.xyz[1]+q.xyz[2]*q.xyz[2];
                // The loose interval rejects radial neighbours only. A
                // surviving point still passes the exact scalar tests.
                double pad=(stone?.453:.411)*cell;
                auto inside=(q.r2>=(R-pad)*(R-pad))&(q.r2<=(R+pad)*(R+pad));
                for(int p=0;p<lanes;p++)active|=(uint64_t(inside[p])&1)<<(5*p+h);
                column[axis]+=1;
            }
            if(x+(lanes-1)*step>last)active&=(1ull<<(5*((last-x)/step+1)))-1;
            while(active){
                int bit=__builtin_ctzll(active);
                active&=active-1;
                int p=bit/5,h=bit%5,k=base[p]+h;
                const auto& q=cloud[h];
                float onset=0;
                if constexpr(stone){
                    onset=float(q.code[p]>>8)*(1.f/16777216.f);
                    if(onset>cutoff)continue;
                }else if(k<first[p]||k>end[p]||(q.code[p]&15u)>chance||
                         std::abs(q.r2[p]-R*R)>.821*cell*R)continue;
                double l=std::sqrt(q.r2[p]);
                if(std::abs(l-R)>(stone?.452:.41)*cell)continue;
                double dir[3]={q.xyz[0][p]/l,q.xyz[1][p]/l,q.xyz[2][p]/l};
                if(meadow&&layer==5)tiller(dir,cell,R,1.361);
                int index[3];index[a]=x+p*step;index[b]=j;index[axis]=k;
                accept(index,dir,Dice{q.state[p]},onset);
            }
        }
    }
};
