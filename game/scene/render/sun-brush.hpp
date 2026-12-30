// Local transmissive shadows from the live 3D leaf geometry. Quantize
// the two transverse solar coordinates on the planet in double precision.
// The depth coordinate is relative to the eye. Each construction shard
// owns its moments until all four have finished writing.
struct SunBrush {
    static constexpr int side=320,count=side*side;
    static constexpr float rate=22.5f;
    float x0=0,y0=0,light=0,strength=0;
    Vec a{},b{},sun{};
    bool hidden=false,active=false,filled=false,stained=false;
    int xMin=0,yMin=0,xMax=side,yMax=side;
    // The rays of a share end in a slanted wedge, not in an upright box.
    // These are the straight sides of its outline on the map. A cell beyond
    // one of them is never read: x*u+y*v>cut.
    struct Side {float x,y,cut;};
    Side sides[8];
    int sideCount=0;
    // At most seven metres of any primary ray reach this solar atlas.
    // A linear dot on the unnormalized frustum reaches its extrema
    // at corners. Projection on the forward axis supplies a lower
    // bound on the norm, including slightly nonorthogonal bases.
    // A blade also takes light from the soil at its root, which can stand beside the share: soilDifference() asks this map there.
    // No blade ends farther than 1.2 m from its root. Without this room the soil had too few casters, by the share it was kept for.
    void restrictTo(const Camera& c){
        constexpr float rootReach=rate*1.2f;
        const auto band=gardenBand.clipped(c.h,c.w);
        float pitch=c.tanHalf/c.h;
        float lx=(2.f*band.left-c.w-34.f)*pitch,rx=(2.f*band.right-c.w+34.f)*pitch;
        float ly=(c.h-2.f*band.last-4.f)*pitch,ry=(c.h-2.f*band.first+4.f)*pitch;
        auto interval=[&](Vec axis){
            float d=dot3(axis,c.forward);
            float x=dot3(axis,c.right),y=dot3(axis,c.up);
            return std::pair<float,float>{d+std::min(lx*x,rx*x)+std::min(ly*y,ry*y),
                                          d+std::max(lx*x,rx*x)+std::max(ly*y,ry*y)};
        };
        float denom=interval(c.forward).first;
        xMin=yMin=0;xMax=yMax=side;sideCount=0;
        if(!(denom>.5f&&std::abs(lx)+std::abs(rx)+std::abs(ly)+std::abs(ry)<80.f))return;
        float reach=rate*7.01f*std::sqrt(dot3(c.forward,c.forward))/denom;
        auto clip=[&](Vec axis,float start,int& first,int& last){
            auto d=interval(axis);
            first=int(std::max(0.f,start+std::min(0.f,reach*d.first)-4.f-rootReach));
            last=int(std::min(float(side),start+std::max(0.f,reach*d.second)+5.f+rootReach));
        };
        clip(a,x0,xMin,xMax);clip(b,y0,yMin,yMax);
        // The eye and the four corners at the length used above. Every point
        // that a ray of the share looks up lies between these five.
        float u[5]={x0},v[5]={y0};
        int n=1;
        for(float sx:{lx,rx})for(float sy:{ly,ry}){
            auto along=[&](Vec axis){return dot3(axis,c.forward)+sx*dot3(axis,c.right)+sy*dot3(axis,c.up);};
            u[n]=x0+reach*along(a);v[n]=y0+reach*along(b);++n;
        }
        for(int i=0;i<5;++i)for(int j=0;j<5&&sideCount<8;++j){
            const float dx=u[j]-u[i],dy=v[j]-v[i],l=std::sqrt(dx*dx+dy*dy);
            if(!(l>.01f))continue;
            const float x=dy/l,y=-dx/l;
            float far=-1.e30f;
            for(int k=0;k<5;++k)far=std::max(far,x*u[k]+y*v[k]);
            if(x*u[i]+y*v[i]<far-.01f)continue;      // not a side
            // A read and a stamp each take the next cell too. One more for rounding.
            sides[sideCount++]={x,y,far+2.f*(std::abs(x)+std::abs(y))+1.f+rootReach};
        }
    }
    // Whether a ball at p can leave anything on the part of the map in use.
    bool reaches(Vec p,float radius)const{
        const float u=x0+rate*dot3(p,a),v=y0+rate*dot3(p,b),r=rate*radius+2.f;
        if(!(u+r>xMin&&u-r<xMax&&v+r>yMin&&v-r<yMax))return false;
        for(int k=0;k<sideCount;++k)
            if(sides[k].x*u+sides[k].y*v-rate*radius>sides[k].cut)return false;
        return true;
    }
    std::vector<float> moments;
    // Squares of 16 by 16 cells that hold anything. All others are exactly
    // zero: they need no clearing, and adding them would change no bit.
    static constexpr int square=16,squares=side/square;
    static_assert(side%square==0&&squares<32);
    uint32_t touched[squares]{};
    // The cell and its three neighbours of one bilinear stamp.
    void touch(int x,int y){
        const uint32_t bits=(1u<<(x>>4))|(1u<<((x+1)>>4));
        touched[y>>4]|=bits;touched[(y+1)>>4]|=bits;
    }
    // Neighbouring squares of a row as one stretch of cells.
    template<class Use> static void stretches(uint32_t bits,Use&& use){
        while(bits){
            const int from=__builtin_ctz(bits),run=__builtin_ctz(~(bits>>from));
            bits&=~(((1u<<run)-1u)<<from);
            use(from*square,(from+run)*square);
        }
    }
    void clean(){
        for(int j=0;j<squares;j++){
            stretches(touched[j],[&](int from,int to){
                for(int p=0;p<3;p++)for(int y=j*square;y<(j+1)*square;y++){
                    float* row=moments.data()+p*count+y*side;
                    std::fill(row+from,row+to,0.f);
                }
            });
            touched[j]=0;
        }
    }
    // Whether no point of a ribbon can fall on the part of the map in use.
    // One cell of room is far more than the rounding of its samples.
    bool misses(float x,float y,float dx,float dy,float wideX,float wideY)const{
        if(std::max(x,x+dx)+wideX<xMin-1.f||std::min(x,x+dx)-wideX>xMax+1.f||
           std::max(y,y+dy)+wideY<yMin-1.f||std::min(y,y+dy)-wideY>yMax+1.f)return true;
        for(int k=0;k<sideCount;++k){
            const Side& s=sides[k];
            if(s.x*x+s.y*y+std::min(0.f,s.x*dx+s.y*dy)-std::abs(s.x)*wideX-std::abs(s.y)*wideY>s.cut)return true;
        }
        return false;
    }
    void begin(const Camera& c,const Frame& frame,Vec key,float nearBed=1.e9f){
        stained|=filled;
        strength=0;hidden=false;active=false;filled=false;detail.clear();
        light=smooth1((dot3(frame.up,key)+.043f)*5.7f)*smooth1((11.f-std::min(float(frame.clearance),nearBed))*.245f);
        if(light<.001f)return;
        active=true;
        sun=key;a=unit(cross3(sun,{0,1,0}));b=cross3(sun,a);
        auto position=[&](Vec axis){
            double x=(axis.x*c.nearEye[0]+axis.y*c.nearEye[1]+axis.z*c.nearEye[2])*(1.e6*rate);
            return .5f*side+float(x-std::floor(x));
        };
        x0=position(a);y0=position(b);
        restrictTo(c);
        if(moments.empty()){moments.resize(3*count);return;}
        if(stained)clean();
        stained=false;
    }
    void merge(const SunBrush& q){open(q);merge(q,0,1);}
    // The fine pages first, by one thread. Afterwards any thread adds one
    // of the bands.
    void open(const SunBrush& q){
        if(!active||!q.filled)return;
        if(!q.detail.empty())for(int i=0;i<tiles*tiles;++i)if(int(q.detail[tileFloats+i]))page(i);
        for(int j=0;j<squares;j++)touched[j]|=q.touched[j];
        filled=true;
    }
    void merge(const SunBrush& q,int band,int of){
        if(!active||!q.filled)return;
        if(!q.detail.empty()){
            for(int i=band;i<tiles*tiles;i+=of){
                int src=int(q.detail[tileFloats+i]);
                if(!src)continue;
                int dst=int(detail[tileFloats+i]);
                #pragma omp simd
                for(int j=0;j<tileFloats;++j)detail[dst+j]+=q.detail[src+j];
            }
        }
        const int from=yMin+(yMax-yMin)*band/of,to=yMin+(yMax-yMin)*(band+1)/of;
        for(int p=0;p<3;p++)for(int y=from;y<to;y++){
            float* to_=moments.data()+p*count+y*side;
            const float* add=q.moments.data()+p*count+y*side;
            stretches(q.touched[y>>4],[&](int left,int right){
                const int first=std::max(left,xMin),last=std::min(right,xMax);
                #pragma omp simd
                for(int x=first;x<last;x++)to_[x]+=add[x];
            });
        }
    }
    // Each tile spans 16 cells plus the positive border needed for
    // bilinear reads. A missing tile addresses a shared page of zeroes.
    // Allocate on demand, even in a strip whose roots all lie elsewhere.
    static constexpr int tilePitch=17,tilePlane=tilePitch*tilePitch,tileFloats=3*tilePlane;
    static constexpr int tiles=64,extent=tiles*16;
    static constexpr float sub=8.f;
    static_assert(tileFloats+(tileFloats+1)*tiles*tiles<(1<<24));
    std::vector<float> detail;
    int page(int tile){
        if(detail.empty())detail.resize(tileFloats+tiles*tiles);
        int start=int(detail[tileFloats+tile]);
        if(start)return start;
        start=int(detail.size());detail.resize(start+tileFloats);
        detail[tileFloats+tile]=float(start);
        return start;
    }
    void deposit(int x,int y,float mass,float z){
        int key=(y>>4)*tiles+(x>>4);
        int dx=x&15,dy=y&15;
        int local=dy*tilePitch+dx;
        auto at=[&](int id,int offset){
            int base=page(id);
            float* p=detail.data()+base+offset;
            p[0]+=mass;
            p[tilePlane]+=mass*z;
            p[2*tilePlane]+=mass*z*z;
        };
        at(key,local);
        if(dx==0)at(key-1,local+16);
        if(dy==0){
            at(key-tiles,local+16*tilePitch);
            if(dx==0)at(key-tiles-1,local+16*tilePitch+16);
        }
    }
    // A millimetre blade disappears in the ordinary 44 mm solar grid.
    // Split each chord's projected area between two planet-locked scales.
    // The finer one sees the exact same wind, widths and hinges as the eye.
    void stroke(Vec p,Vec q,Vec across,float start,float end,float fade,bool blade=false){
        float xa=x0+rate*dot3(p,a),ya=y0+rate*dot3(p,b),z=dot3(p,sun);
        Vec slope=diff(q,p);
        float dx=rate*dot3(slope,a),dy=rate*dot3(slope,b),dz=dot3(slope,sun);
        float u=rate*dot3(across,a),v=rate*dot3(across,b),w=dot3(across,sun);
        const float widest=std::max(std::abs(start),std::abs(end));
        if(misses(xa,ya,dx,dy,widest*std::abs(u),widest*std::abs(v)))return;
        float area=std::abs(dx*v-dy*u)*2.f*fade*strength;
        if(blade&&area*std::max(start,end)>.000006f){
            float X=(xa-.5f*side)*sub,Y=(ya-.5f*side)*sub;
            float midX=X+.5f*dx*sub,midY=Y+.5f*dy*sub;
            float radius=.48f*extent;
            float share=smooth1((1.f-(midX*midX+midY*midY)/(radius*radius))*1.882f);
            if(share>0.f){
                float along=std::max(std::abs(dx),std::abs(dy))*sub;
                float width=std::max(start,end)*std::max(std::abs(u),std::abs(v))*sub;
                int n=std::clamp(int(1.09f*along+1.f),1,180);
                int m=std::clamp(int(2.07f*width+1.f),1,4);
                float weight=area*(sub*sub)*share/(n*m);
                for(int j=0;j<n;++j){
                    float t=(j+.5f)/n,span=start+(end-start)*t;
                    for(int i=0;i<m;++i){
                        float s=((2*i+1.f)/m-1.f)*span;
                        float ax=xa+dx*t+s*u,ay=ya+dy*t+s*v;
                        if(ax<xMin||ay<yMin||ax>=xMax-1||ay>=yMax-1)continue;
                        float x=.5f*extent+(ax-.5f*side)*sub,y=.5f*extent+(ay-.5f*side)*sub;
                        if(x<1.f||y<1.f||x>=extent-2||y>=extent-2)continue;
                        int k=int(x),l=int(y);
                        float h=z+dz*t+s*w,c=span*weight;
                        x-=k;y-=l;
                        // The four corners usually share one page.
                        // On any tile boundary also feed the matching
                        // border cells on the neighbouring pages.
                        if(unsigned((k&15)-1)<14&&unsigned((l&15)-1)<14){
                            int row=page((l>>4)*tiles+(k>>4))+(l&15)*tilePitch+(k&15);
                            auto hit=[&](int i,float mass){
                                float* p=detail.data()+row+i;
                                p[0]+=mass;
                                p[tilePlane]+=mass*h;
                                p[2*tilePlane]+=mass*h*h;
                            };
                            hit(0,c*(1.f-x)*(1.f-y));
                            hit(1,c*x*(1.f-y));
                            hit(tilePitch,c*(1.f-x)*y);
                            hit(tilePitch+1,c*x*y);
                        }else{
                            deposit(k,l,c*(1.f-x)*(1.f-y),h);
                            deposit(k+1,l,c*x*(1.f-y),h);
                            deposit(k,l+1,c*(1.f-x)*y,h);
                            deposit(k+1,l+1,c*x*y,h);
                        }
                        filled=true;
                    }
                }
                area*=1.f-share;
            }
        }
        if(area*std::max(start,end)<.001f)return;
        int n=std::clamp(int(1.074f*std::max(std::abs(dx),std::abs(dy))+1.23f),1,25);
        int m=std::clamp(int(2.08f*std::max(start,end)*std::max(std::abs(u),std::abs(v))+1.1f),1,7);
        float weight=area/(n*m);
        for(int j=0;j<n;j++){
            float t=(j+.5f)/n,span=start+(end-start)*t;
            float coverage=span*weight;
            for(int i=0;i<m;i++){
                float s=((2*i+1.f)/m-1.f)*span;
                float x=xa+dx*t+s*u,y=ya+dy*t+s*v;
                if(x<xMin||y<yMin||x>=xMax-1||y>=yMax-1)continue;
                filled=true;
                int ax=int(x),ay=int(y),offset=ay*side+ax;
                touch(ax,ay);
                float h=z+dz*t+s*w;
                auto stamp=[&](int at,float amount){
                    moments[at]+=amount;
                    moments[count+at]+=h*amount;
                    moments[2*count+at]+=h*h*amount;
                };
                x-=ax;y-=ay;
                stamp(offset,coverage*(1.f-x)*(1.f-y));
                stamp(offset+1,coverage*x*(1.f-y));
                stamp(offset+side,coverage*(1.f-x)*y);
                stamp(offset+side+1,coverage*x*y);
            }
        }
    }
    template<class Indices> inline static F gather(const float *table,Indices index){
#if defined(__AVX512F__)
        static_assert(sizeof(Indices)==64);
        return _mm512_i32gather_ps(index,table,4);
#else
        static_assert(sizeof(Indices)==32);
        return _mm512_i32gather_ps(table,index,4);
#endif
    }
    struct Footprint {
        I index;
        F u,v;
        int first;
        bool same;
        Footprint(I base,F x,F y):index(base),u(x),v(y){
            __builtin_memcpy(&first,&base,sizeof(first));
#if defined(__AVX512F__)
            same=all(_mm512_cmpeq_epi32_mask(base,ivec(first)));
#else
            same=all(absF(toF(xori(base,ivec(first))))<.5f);
#endif
        }
        inline F read(const float* table,int pitch)const __attribute__((always_inline)){
            if(same){
                const float* p=table+first;
                return mix(mix(F(p[0]),F(p[1]),u),mix(F(p[pitch]),F(p[pitch+1]),u),v);
            }
            return mix(mix(gather(table,index),gather(table+1,index),u),
                       mix(gather(table+pitch,index),gather(table+pitch+1,index),u),v);
        }
    };
    inline F bladeMass(F px,F py,F z,F footprint)const{
        if(detail.empty())return F(0);
        F x=lo(float(extent-2),hi(0.f,.5f*extent+(px-.5f*side)*sub));
        F y=lo(float(extent-2),hi(0.f,.5f*extent+(py-.5f*side)*sub));
        I X=toI(x),Y=toI(y),i=shr(X,4),j=shr(Y,4);
        F first=gather(detail.data()+tileFloats,addi(i,muli(j,tiles)));
        if(!any(first>0.f))return F(0);
        I offset=addi(X&ivec(15),muli(Y&ivec(15),tilePitch));
        I address=addi(toI(first),offset);
        Footprint patch(address,x-toF(X),y-toF(Y));
        auto read=[&](int page) __attribute__((always_inline)){return patch.read(detail.data()+page*tilePlane,tilePitch);};
        F mass=read(0);
        if(!any(mass>.00001f))return F(0);
        F inv=1.f/hi(.00001f,mass);
        F mean=read(1)*inv,spread=sqrtF(hi(0,read(2)*inv-sq(mean)));
        F incidence=mean-z-.00375f-1.1f*footprint;
        F front=sat(.5f+incidence/(.0085f+2.39f*spread+footprint));
        return mass*front;
    }
    // A Poisson distribution of projected leaves gives a beam gap
    // exp(-area). The same reciprocal polynomial is used in the crown
    // map. A leaf's own transmitted component is evaluated in shade().
    static inline F intercepted(F area){
        const F t=hi(0.f,area);
        return 1.f-1.f/(1.f+t*(1.f+t*(.5f+t*(.16666667f+t*(.041666667f+.008333333f*t)))));
    }
    inline F blocked(V d,F range,F pixel)const {
        V offset=d*lo(7.f,range);
        F x=lo(side-1.01f,hi(x0+rate*dot(offset,V(a)),0.f));
        F y=lo(side-1.01f,hi(y0+rate*dot(offset,V(b)),0.f));
        F z=dot(offset,V(sun));
        I X=toI(x),Y=toI(y);
        Footprint patch(addi(X,muli(Y,side)),x-toF(X),y-toF(Y));
        auto read=[&](int page) __attribute__((always_inline)){return patch.read(moments.data()+page*count,side);};
        F mass=read(0),near=bladeMass(x,y,z,range*pixel);
        if(!any((mass>0.f)|(near>0.f)))return F(0);
        F blockage=near;
        if(any(mass>0.f)){
            F inv=1.f/hi(.00001f,mass);
            F mean=read(1)*inv,spread=sqrtF(hi(0,read(2)*inv-sq(mean)));
            F incidence=mean-z-.025f-2.f*range*pixel;
            F front=sat(.5f+incidence/(.054f+2.39f*spread));
            blockage=mass*front+near;
        }
        F shade=light*smooth(6.88f,3.8f,range)*intercepted(blockage);
        return shade;
    }
    inline void receive(V d,F depth,F pixel,V& color)const {
        F range=depth*1.e6f;
        if(!active||!filled)return;
        auto& field=foliage::flux;
        if(field.resolve){
            F bed=field.bedRange(range);
            if(!any(bed<6.88f))return;
            F base=blocked(d,bed,pixel);
            if(any(base>0.f)){
                V back=color*(V(1)-V(.521f,.484f,.392f)*base)+V(.008f,.014f,.021f)*base;
                field.screenBed(color,V(1),back,base,F(0),true);
            }
            return;
        }
        if(!any(range<6.88f))return;
        V offset=d*lo(7.f,range);
        F x=lo(side-1.01f,hi(x0+rate*dot(offset,V(a)),0.f));
        F y=lo(side-1.01f,hi(y0+rate*dot(offset,V(b)),0.f));
        F z=dot(offset,V(sun));
        I X=toI(x),Y=toI(y);
        Footprint patch(addi(X,muli(Y,side)),x-toF(X),y-toF(Y));
        auto read=[&](int page) __attribute__((always_inline)){return patch.read(moments.data()+page*count,side);};
        F mass=read(0),near=bladeMass(x,y,z,range*pixel);
        if(!any((mass>0.f)|(near>0.f)))return;
        F inv=1.f/hi(.00001f,mass);
        F mean=read(1)*inv,spread=sqrtF(hi(0,read(2)*inv-sq(mean)));
        F incidence=mean-z-.025f-2.f*range*pixel;
        F front=sat(.5f+incidence/(.054f+2.39f*spread));
        F blockage=mass*front+near;
        F shade=light*smooth(6.88f,3.8f,range)*intercepted(blockage);
        V background=color*(V(1)-V(.521f,.484f,.392f)*shade)+V(.008f,.014f,.021f)*shade;
        foliage::flux.intercept(color,shade,V(.921f,.887f,.948f),background);
    }
};
SunBrush brush;
