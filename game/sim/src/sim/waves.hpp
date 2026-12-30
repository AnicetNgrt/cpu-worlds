#pragma once
// Spectral action in two deep-water period bins on Pelagos. At each
// fixed frequency energy is proportional to action. Transport is
// conservative even where the east basis rotates around the poles.
// The resolved pressure winds provide one-way forcing. There is no
// dependence on active pilots, clocks on individual workers or view LOD.
struct SurfaceWeather {
    static constexpr int W=atmosphere::swell.w,H=atmosphere::swell.h,N=W*H,count=N;
    static constexpr double tau=6.2831853071795864769,gravity=9.80665;
    static constexpr double radius=1.e7,dl=tau/W,dy=tau/(2*H);
    static constexpr double periods[2]={5.5,12.1};
    static constexpr int sectors=8;
    static constexpr uint32_t signature=0x31525753u; // SWR1
    struct alignas(64) State {float m[2][sectors];};
    struct Wind {float u,v;};
    struct Spectrum {float gain[2],u,v;};
    struct Latitude {
        double area;
        struct Bin {float x,y,clockwise,counter;};
        Bin rates[2][sectors];
    };
    float east[sectors],north[sectors];
    Latitude rows[H];
    vector<float> depth;
    vector<State> state,next;
    vector<Wind> boundary;
    vector<Spectrum> source;
    float maxRate=0;

    explicit SurfaceWeather(const Grid& g):depth(N),state(N),next(N),
        boundary(g.s.plane()),source(N){
        static_assert(sizeof(State)==64);
        assert(g.id==0&&W==2*g.s.w&&H==2*g.s.h);
        constexpr double da=tau/sectors;
        for(int d=0;d<sectors;d++){
            east[d]=d==2||d==6?0.f:float(std::cos(d*da));
            north[d]=d==0||d==4?0.f:float(std::sin(d*da));
        }
        for(int j=0;j<H;j++){
            auto& row=rows[j];
            double south=(j-H*.5)*dy,upper=south+dy;
            row.area=radius*radius*dl*(std::sin(upper)-std::sin(south));
            for(int f=0;f<2;f++){
                double cg=gravity*periods[f]/(2*tau);
                double x=cg*dy*radius/row.area;
                double sy=j?cg*dl*radius*std::cos(south)/row.area:0;
                double ny=j+1<H?cg*dl*radius*std::cos(upper)/row.area:0;
                // The angular-face flux closes the convergence of
                // northward spatial transport exactly. Its cell
                // difference is (sy-ny)*sin(theta). This preserves an
                // isotropic sea as well as integral wave energy.
                auto turn=[&](int side){
                    return -(sy-ny)*std::cos((side%sectors+.5)*da)/(2*std::sin(.5*da));
                };
                for(int d=0;d<sectors;d++){
                    auto& q=row.rates[f][d];
                    q.x=float(std::abs(east[d])*x);
                    q.y=float(std::abs(north[d])*(north[d]>0?sy:ny));
                    q.clockwise=float(max(0.,turn((d+sectors-1)%sectors)));
                    q.counter=float(max(0.,-turn(d)));
                    maxRate=max(maxRate,q.x+q.y+q.clockwise+q.counter);
                }
            }
        }
        assert(maxRate*128.f<1.f);
        // Query the same radial field as the renderer, above the
        // small-scale river routing range. Dry cells absorb incident
        // energy. The separate metre-scale shoal solver resolves runup.
        #pragma omp parallel for schedule(static)
        for(int j=0;j<H;j++){
            double lat=(j+.5-H*.5)*dy;
            double cy=std::cos(lat)*10.08,sy=std::sin(lat)*10.08;
            peri::geo::Frame bed;
            for(int i=0;i<W;i++){
                double a=(i-W*.5)*dl;
                bed.init(0,std::sin(a)*cy,sy,std::cos(a)*cy);
                depth[j*W+i]=max(0.f,7790.f-bed.level-bed.raw);
            }
        }
    }
    void wind(const Grid& g){
        #pragma omp parallel for schedule(static)
        for(int y=0;y<g.s.h;y++){
            for(int x=0;x<g.s.w;x++){
                int p=g.cell(x,y);
                int k=std::clamp(int(std::ceil((g.grid[p].height-g.s.z0)/g.dz)),0,g.s.d-3);
                const auto& a=g.state[g.cell(x,y,k)];
                const auto& b=g.state[g.cell(x,y,k+1)];
                const auto& c=g.state[g.cell(x,y,k+2)];
                auto mean=[](float p,float q,float r){return .62f*p+.28f*q+.1f*r;};
                boundary[p]={mean(a.u,b.u,c.u),mean(a.v,b.v,c.v)};
            }
            boundary[g.cell(g.s.w,y)]=boundary[g.cell(0,y)];
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<H;j++){
            float y=(j+.5f)*float(g.s.h-1)/H;
            int k=int(y);
            float wy=y-k;
            for(int i=0;i<W;i++){
                int p=j*W+i;
                if(depth[p]<=0.f)continue;
                int a=g.cell(i/2,k),b=a+g.s.stride();
                float wx=(i&1)*.5f;
                auto mean=[&](float Wind::*m){
                    return lerp(lerp(boundary[a].*m,boundary[a+1].*m,wx),
                                lerp(boundary[b].*m,boundary[b+1].*m,wx),wy);
                };
                source[p]=target(mean(&Wind::u),mean(&Wind::v));
            }
        }
    }
    static Spectrum target(float u,float v){
        float speed=std::sqrt(u*u+v*v);
        float inv=1.f/max(.01f,speed);
        // Fully developed sea envelope, split around a nine-second
        // peak period. Normalizing the discrete downwind cos^2 / cos^4
        // fans yields 2 and 3/2 for all headings at eight sectors.
        float U=min(28.f,.85f*speed);
        float Hs=.21f*U*U/float(gravity);
        float variance=sq(.25f*Hs);
        float t=U*(.798f/9.f),t5=sq(sq(t))*t;
        float swell=t5/(1+t5);
        return {{.5f*variance*(1-swell),(2.f/3.f)*variance*swell},u*inv,v*inv};
    }
    // A donor-cell update on the sphere and direction circle. In
    // difference form each term exchanges a positive fraction with
    // its upwind neighbour. The total incoming fraction is below one.
    // The test build can separately audit unforced transport.
    template<bool driven=true> void advance(float dt){
        assert(dt>0&&dt*maxRate<1.f);
        #pragma omp parallel for schedule(static)
        for(int j=0;j<H;j++){
            const auto& row=rows[j];
            for(int i=0;i<W;i++){
                int p=j*W+i;
                if(driven&&depth[p]<=0.f){next[p]=State{};continue;}
                int west=i?p-1:p+W-1,eastward=i<W-1?p+1:p-W+1;
                int south=j?p-W:p,northward=j<H-1?p+W:p;
                float total=0;
                for(int f=0;f<2;f++){
                    const auto& a=state[p].m[f];
                    auto& b=next[p].m[f];
                    const auto& w=source[p];
                    // Wind input adjusts the short waves rapidly.
                    // Separated swell survives local wind reversals.
                    float depthLoss=driven?(.0016f*max(0.f,1.f-depth[p]/(f?30.f:11.f))):0.f;
                    float gain=dt/(f?11700.f:2880.f),loss=dt/(f?44100.f:9600.f);
                    #pragma omp simd reduction(+:total)
                    for(int d=0;d<sectors;d++){
                        auto k=row.rates[f][d];
                        float x=state[(d<2||d>6)?west:eastward].m[f][d];
                        float y=state[d<4?south:northward].m[f][d];
                        float l=a[(d+7)&7],r=a[(d+1)&7];
                        float change=k.x*(x-a[d])+k.y*(y-a[d]);
                        change+=k.clockwise*(l-a[d])+k.counter*(r-a[d]);
                        float m=a[d]+dt*change;
                        if constexpr(driven){
                            float align=max(0.f,east[d]*w.u+north[d]*w.v);
                            float forced=w.gain[f]*(f?sq(sq(align)):sq(align));
                            m+=(forced-m)*(forced>m?gain:loss);
                            m*=1.f-dt*depthLoss;
                            total+=m;
                        }
                        b[d]=m;
                    }
                }
                if constexpr(driven){
                    // Battjes-style depth limit and positive implicit
                    // dissipation with increasing whitecap steepness.
                    float cap=sq(.78f*.25f*depth[p]);
                    float attenuation=1.f/(1.f+dt*.000008f*total);
                    if(total*attenuation>cap)attenuation=cap/total;
                    for(auto& bin:next[p].m)for(float& m:bin)m*=attenuation;
                }
            }
        }
        state.swap(next);
    }
    void step(const Grid& g,float dt){wind(g);advance(dt);}
    void equilibrate(const Grid& g){
        wind(g);
        for(int it=0;it<72;it++)advance(128.f);
    }
    bool sane()const{
        for(int i=0;i<N;i++)for(auto& bin:state[i].m)for(float m:bin)
            if(!(m>=0.f&&m<128.f)||(depth[i]<=0.f&&m>0.f))return false;
        return true;
    }
    uint32_t word(const State& a,bool cap=false)const{
        float x=0,y=0,s=0,t=0;
        for(int d=0;d<sectors;d++){
            float m=a.m[0][d]+a.m[1][d];
            s+=a.m[0][d];t+=m;
            x+=m*east[d];y+=m*north[d];
        }
        float inv=t>1.e-12f?1.f/t:0;
        auto direction=[&](float x){
            float q=cap?0.f:clamp(x*inv,-1.f,1.f);
            return uint32_t(128.5f+127.f*q);
        };
        // Red and green hold mean east/north propagation weighted by
        // energy. Blue is sqrt(significant height / 20 metres), alpha
        // is the fraction in the short period bin.
        float Hs=4*std::sqrt(t);
        uint32_t h=uint32_t(clamp(std::sqrt(Hs*.05f))*255.f+.5f);
        uint32_t wind=uint32_t(clamp(s*inv)*255.f+.5f);
        return direction(x)|(direction(y)<<8)|(h<<16)|(wind<<24);
    }
    void pack(vector<uint32_t>& image)const{
        assert(sane()&&image.size()>=size_t(atmosphere::swells));
        auto* dst=image.data()+atmosphere::swell.offset;
        #pragma omp parallel for schedule(static)
        for(int j=0;j<H;j++){
            int first=j*atmosphere::swell.stride();
            if(j==0||j==H-1){
                State mean{};
                for(int i=0;i<W;i++)for(int f=0;f<2;f++)for(int k=0;k<sectors;k++)
                    mean.m[f][k]+=state[j*W+i].m[f][k]*(1.f/W);
                std::fill(dst+first,dst+first+W,word(mean,true));
            }else{
                for(int i=0;i<W;i++)dst[first+i]=word(state[j*W+i]);
            }
            dst[first+W]=dst[first];
        }
    }
    // Keep an independent restart alongside the unchanged atmospheric
    // checkpoint. Verify time, dimensions and a checksum of the parent
    // state, rejecting a missing or stale companion on rolling upgrades.
    uint32_t fingerprint(const Grid& g)const{
        uint32_t key=fold(0,g.state.data(),g.state.size()*sizeof(Cell));
        return fold(key,g.layer.data(),g.layer.size()*sizeof(Boundary));
    }
    bool persist(const char* path,const Grid& g)const{
        std::string name=std::string(path)+".surf",temp=name+".part";
        auto* f=std::fopen(temp.c_str(),"wb");
        if(!f)return false;
        uint32_t header[]={signature,uint32_t(g.steps),fingerprint(g),W,H,sizeof(State)};
        auto n=count*sizeof(State);
        uint32_t sum=fold(fold(0,header,sizeof(header)),state.data(),n);
        bool ok=std::fwrite(header,sizeof(header),1,f)==1&&
                std::fwrite(state.data(),n,1,f)==1&&
                std::fwrite(&sum,sizeof(sum),1,f)==1;
        ok=std::fclose(f)==0&&ok;
        if(ok&&std::rename(temp.c_str(),name.c_str())==0)return true;
        std::remove(temp.c_str());
        return false;
    }
    bool recoverSurf(const char* path,const Grid& g){
        auto* f=std::fopen((std::string(path)+".surf").c_str(),"rb");
        if(!f)return false;
        uint32_t header[6]{},sum=0;
        auto n=count*sizeof(State);
        bool ok=std::fread(header,sizeof(header),1,f)==1&&header[0]==signature&&
            header[1]==uint32_t(g.steps)&&header[2]==fingerprint(g)&&
            header[3]==W&&header[4]==H&&header[5]==sizeof(State)&&
            std::fread(next.data(),n,1,f)==1&&
            std::fread(&sum,sizeof(sum),1,f)==1&&sum==fold(fold(0,header,sizeof(header)),next.data(),n)&&
            std::fgetc(f)==EOF;
        std::fclose(f);
        if(ok){
            state.swap(next);
            if(sane())return true;
            state.swap(next);
        }
        return false;
    }
};
