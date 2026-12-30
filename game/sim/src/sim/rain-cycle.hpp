#pragma once
// Prognostic condensed water on Pelagos' native pressure cells. All
// transfers below use one mass per phase in the parent forcing's reference
// units. Only coupling to the resolved reservoir, evaporation and surface
// precipitation can change the total. This extension never writes Grid.
struct RainCycle {
    static constexpr int W=160,H=80,D=18,N=W*H,total=N*D,cycle=64;
    static constexpr uint32_t signature=0x31564d48u;
    struct Phase {
        float cloud,ice,rain,snow;
        Phase operator+(Phase b)const{return {cloud+b.cloud,ice+b.ice,rain+b.rain,snow+b.snow};}
        Phase operator-(Phase b)const{return {cloud-b.cloud,ice-b.ice,rain-b.rain,snow-b.snow};}
        Phase operator*(float t)const{return {cloud*t,ice*t,rain*t,snow*t};}
        Phase operator*(Phase b)const{return {cloud*b.cloud,ice*b.ice,rain*b.rain,snow*b.snow};}
        float sum()const{return cloud+ice+rain+snow;}
        bool sane()const{
            return std::isfinite(sum())&&min(min(cloud,ice),min(rain,snow))>=0.f&&
                max(max(cloud,ice),max(rain,snow))<128.f;
        }
    };
    struct Pair {Vec a,b;};
    struct Column {Pair back[3];float rain,snow;};
    static_assert(sizeof(Phase)==16&&sizeof(Column)==80);
    vector<Phase> state,stage,next;
    vector<Column> sheet,shifted;
    struct Geometry {Vec e,n;float horizontal,vertical,cold;int bed;};
    vector<Geometry> geometry;
    static constexpr float middle[3]={10.32f,15.46f,22.07f},reach[3]={4.2f,5.75f,8.35f};
    float weight[3][D];
    uint32_t tick=0;
#ifdef PERI_WATER_BUDGET
    double supplied=0,evaporated=0,delivered=0;
#endif
    explicit RainCycle(const Grid& g):state(total),stage(total),next(total),sheet(N),shifted(N),geometry(N){
        assert(g.id==0&&g.s.w==W&&g.s.h==H&&g.s.d==D);
        for(int j=0;j<H;++j)for(int i=0;i<W;++i){
            const auto& s=g.grid[g.cell(i,j)];
            float a=(float(i)/W-.5f)*(2*pi);
            auto east=Vec{cosf(a),0,-sinf(a)};
            // Ground cells drain to the surface. The pressure terrain and
            // the suspended species always use the same vertical datum.
            int first=std::clamp(int(ceilf((s.height-g.s.z0)/g.dz)),0,D-1);
            geometry[i+W*j]={east,cross(s.normal,east),.001f/s.dx,.001f/s.dy,
                18.63f-36.5f*sq(s.normal.y)+2.46f*max(0.f,s.sunlight),first};
        }
        for(int l=0;l<3;l++)for(int k=0;k<D;k++){
            float z=g.s.z0+g.dz*k;
            weight[l][k]=sat(1-std::abs(z-middle[l])/reach[l]);
        }
    }
    static inline Vec line(Vec a,Vec b,float t){
        return {lerp(a.x,b.x,t),lerp(a.y,b.y,t),lerp(a.z,b.z,t)};
    }
    static inline Pair blend(Pair a,Pair b,float t){return {line(a.a,b.a,t),line(a.b,b.b,t)};}
    inline Pair prior(int k,float x,float y)const{
        if(x<0)x+=W;
        if(x>=W)x-=W;
        int i=std::clamp(int(x),0,W-1),j=std::clamp(int(y),0,H-2);
        int a=i+j*W,b=a+(i+1==W?1-W:1);
        auto row=[&](int dy){return blend(sheet[a+dy].back[k],sheet[b+dy].back[k],clamp(x-i));};
        return blend(row(0),row(W),clamp(y-j));
    }
    // Finite volume donor-cell transport. Adjacent columns use the same
    // normal face velocity and the same face area, including at the seam.
    // The parent solver bounds u/v to 245/198 m/s. At the 32 s timestep
    // outgoing horizontal fractions sum to less than .73 even near a pole.
    void move(const Grid& g,float dt){
        #pragma omp parallel for collapse(2) schedule(static)
        for(int k=0;k<D;++k)for(int j=0;j<H;++j){
            int row=j*W,idx=row+k*N;
            int base=g.cell(0,j,k),off=g.s.stride();
            const auto& pt=g.grid[g.cell(0,j)];
            float dx=dt*.0005f/pt.dx,dy=dt*.0005f/pt.dy;
            int down=j?W:0,up=j+1<H?W:0;
            float upper=up?dy*(.5f+.5f*g.grid[g.cell(0,j+1)].dx/pt.dx):0.f;
            float lower=down?dy*(.5f+.5f*g.grid[g.cell(0,j-1)].dx/pt.dx):0.f;
            for(int i=0;i<W;++i){
                int z=base+i,q=idx+i;
                int a=i?-1:W-1,b=i+1<W?1:1-W;
                float u=g.state[z].u,v=g.state[z].v;
                float left=dx*(u+g.state[z+a].u),right=dx*(u+g.state[z+b].u);
                float bottom=lower*(v+g.state[z-(down?off:0)].v);
                float top=upper*(v+g.state[z+(up?off:0)].v);
                float stay=1-(max(0.f,-left)+max(0.f,right)+max(0.f,-bottom)+max(0.f,top));
                stage[q]=state[q]*stay+state[q+a]*max(0.f,left)+state[q+b]*max(0.f,-right)+
                        state[q-down]*max(0.f,bottom)+state[q+up]*max(0.f,-top);
            }
        }
    }
    void advance(const Grid& g,float dt,uint32_t step){
        assert(dt>0&&dt<=32.f);
        move(g,dt);
        if(ephemeris::enabled()){
            // Freeze/melt responds to the same irradiated pressure
            // column as the prognostic warm and cold droplets.
            const insolation::Drive lamp(0,double(step)-.5);
            #pragma omp parallel for schedule(static)
            for(int j=0;j<H;j++)for(int i=0;i<W;i++){
                int cell=g.cell(i,j);
                const auto& n=g.grid[cell].normal;
                float incident=lamp.power(n);
                geometry[i+W*j].cold=18.63f-36.5f*sq(n.y)+2.46f*incident+.49f*g.layer[cell].energy;
            }
        }
        tick=step;
        // The inverse flow maps have staggered epochs. Reset a material
        // coordinate at zero weight to bound shear over long sessions.
        bool startA=(step-1)%cycle==0,startB=(step-1)%cycle==cycle/2;
        float dz=dt*.001f/g.dz;
#ifdef PERI_WATER_BUDGET
        double addition=0,loss=0,runoff=0;
        #pragma omp parallel for schedule(static) reduction(+:addition,loss,runoff)
#else
        #pragma omp parallel for schedule(static)
#endif
        for(int p=0;p<N;p++){
            int i=p%W,j=p/W;
            int z=g.cell(i,j);
            const auto& bed=g.grid[z];
            const auto& geo=geometry[p];
            Phase wet[D]{},ground{};
            // Air motion and terminal velocity act on each species.
            // Each transfer removes exactly what its neighbour receives.
            for(int k=0;k<D;k++){
                const auto& a=stage[p+k*N];
                if(k<geo.bed){
                    ground=ground+a;
                    continue;
                }
                const float w=g.state[z+g.s.plane()*k].w;
                float drop=4.92f+3.68f*min(1.f,sqrtf(a.rain));
                float flake=.74f+1.24f*min(1.f,sqrtf(a.snow));
                Phase f{w,w-.124f,w-drop,w-flake};
                auto scale=[&](float t){return a*Phase{max(0.f,t*f.cloud),max(0.f,t*f.ice),
                                                      max(0.f,t*f.rain),max(0.f,t*f.snow)};};
                Phase up=k==D-1?Phase{}:scale(dz);
                Phase down=scale(-dz);
                wet[k]=wet[k]+(a-up-down);
                if(k+1<D)wet[k+1]=wet[k+1]+up;
                if(k>geo.bed)wet[k-1]=wet[k-1]+down;
                else ground=ground+down;
            }
            auto& o=shifted[p];
            float density[3]{},u[3]{},v[3]{},w[3]{};
#ifdef PERI_WATER_BUDGET
            runoff+=double(ground.sum())*bed.dx;
#endif
            for(int k=0;k<geo.bed;++k)next[p+k*N]={};
            for(int k=geo.bed;k<D;++k){
                const auto& a=g.state[z+k*g.s.plane()];
                float altitude=g.s.z0+k*g.dz;
                float theta=geo.cold-6.15f*(altitude-7.79f)+a.t;
                float frozen=sat((2.3f-theta)*(.04761904762f));
                float vaporLimit=clamp(.49f+.24f*(1.f-k*(1.f/(D-1)))+.022f*a.t,.16f,.92f);
                float dry=clamp((vaporLimit-a.q)/(vaporLimit+.001f));
                auto q=wet[k];
                float combined=q.cloud+q.ice;
                // The resolved humidity solve is an open reservoir.
                // Relax airborne condensed water to its local supply.
                float source=(max(0.f,a.c)-combined)*(dt/711.f);
                if(source>=0){
                    q.cloud+=source*(1-frozen);
                    q.ice+=source*frozen;
                }else{
                    float fraction=source/(combined+.0000001f);
                    q.cloud+=q.cloud*fraction;q.ice+=q.ice*fraction;
                }
                auto move=[](float& donors,float& receivers,float rate){
                    float transfer=min(donors,max(0.f,rate));
                    donors-=transfer;receivers+=transfer;
                };
                move(q.cloud,q.ice,q.cloud*frozen*(dt/174.f));
                move(q.ice,q.cloud,q.ice*sat((theta+.82f)*.16f)*(dt/134.f));
                // Autoconversion above a warm/cold threshold, collection
                // of cloud droplets, freezing of drops and melting of snow.
                float convert=(max(0.f,q.cloud-.295f)*.00092f+
                    .00142f*q.cloud*sqrtf(q.rain))*dt;
                float aggregate=(max(0.f,q.ice-.193f)*.00054f+
                    .00075f*q.ice*sqrtf(q.snow))*dt;
                move(q.cloud,q.rain,convert);
                move(q.ice,q.snow,aggregate);
                move(q.rain,q.snow,q.rain*frozen*(dt/243.f));
                move(q.snow,q.rain,q.snow*sat((theta-.21f)*.18f)*(dt/96.f));
                float evaporate=q.rain*(dt/293.f)*dry;
                float sublime=q.snow*(dt/583.f)*dry;
                q.rain-=evaporate;q.snow-=sublime;
#ifdef PERI_WATER_BUDGET
                addition+=double(source)*bed.dx;
                loss+=double(evaporate+sublime)*bed.dx;
#endif
                next[p+k*N]=q;
                for(int l=0;l<3;l++){
                    float weightHere=weight[l][k]*(.16f+q.cloud+q.ice);
                    density[l]+=weightHere;u[l]+=a.u*weightHere;
                    v[l]+=a.v*weightHere;w[l]+=a.w*weightHere;
                }
            }
            // Surface rainfall is the actual outgoing flux, time averaged
            // to avoid a stair step as a layer crosses a steep slope.
            float scale=1.f/dz;
            o.rain=lerp(sheet[p].rain,ground.rain*(scale/6.1f),dt/152.f);
            o.snow=lerp(sheet[p].snow,ground.snow*(scale/1.26f),dt/152.f);
            for(int l=0;l<3;l++){
                float denom=1.f/max(.00001f,density[l]);
                float east=u[l]*denom,north=v[l]*denom,rise=w[l]*denom;
                auto back=prior(l,i-dt*east*geo.horizontal,j-dt*north*geo.vertical);
                Vec dx=(geo.e*east+geo.n*north+bed.normal*rise)*dt;
                o.back[l]={startA?dx:(back.a+dx),startB?dx:(back.b+dx)};
            }
        }
        sheet.swap(shifted);state.swap(next);
#ifdef PERI_WATER_BUDGET
        supplied=addition;evaporated=loss;delivered=runoff;
#endif
    }
    void step(const Grid& g,float dt){advance(g,dt,uint32_t(g.steps));}
    void equilibrate(const Grid& g,float dt){
        std::fill(sheet.begin(),sheet.end(),Column{});
        for(int z=0;z<D;z++)for(int j=0;j<H;j++)for(int i=0;i<W;i++){
            const auto& c=g.state[g.cell(i,j,z)];
            state[i+j*W+z*N]={c.c,0,0,0};
        }
        uint32_t end=uint32_t(g.steps)+128;
        for(uint32_t t=end-63;t<=end;t++)advance(g,dt,t);
        tick=uint32_t(g.steps);
    }
    bool sane()const{
        for(auto q:state)if(!q.sane())return false;
        for(auto& col:sheet){
            if(!std::isfinite(col.rain+col.snow)||col.rain<0||col.snow<0||col.rain+col.snow>256)return false;
            for(auto& p:col.back)for(Vec q:{p.a,p.b}){
                if(!std::isfinite(q.x+q.y+q.z)||max(max(std::abs(q.x),std::abs(q.y)),std::abs(q.z))>=775000)return false;
            }
        }
        return true;
    }
    static uint32_t velocity(float x){
        return uint32_t(std::clamp(int(std::nearbyint(x*(1.f/24.f))),-32767,32767)+32768);
    }
    static uint32_t optical(float x){
        // Rational companding retains thin condensate and leaves
        // headroom for intense local precipitation. Invert per sample
        // before interpolating in either space or time.
        float s=sqrtf(x);
        return uint32_t(std::nearbyint(255.f*s/(.625f+s)));
    }
    void pack(vector<uint32_t>& image)const{
        using namespace atmosphere;
        assert(int(image.size())>=maritime&&sane());
        image[boreal]=tick;
        constexpr int plane=mixed.plane();
        #pragma omp parallel for schedule(static)
        for(int j=0;j<H;j++){
            for(int i=0;i<W;++i){
                int z=i+j*W;
                const auto& o=sheet[z];
                for(int l=0;l<3;l++){
                    Phase a{};float inv=0;
                    for(int k=0;k<D;k++){
                        a=a+state[z+k*N]*weight[l][k];inv+=weight[l][k];
                    }
                    a=a*(1.f/inv);
                    if(!l){a.rain=o.rain;a.snow=o.snow;}
                    int p=mixed.offset+i+j*mixed.stride()+l*plane;
                    // Three optical profiles, followed by their inverse
                    // trajectories in the unrotated Cartesian world basis.
                    image[p]=optical(a.cloud)|(optical(a.ice)<<8)|
                        (optical(a.rain)<<16)|(optical(a.snow)<<24);
                    auto pair=[](float a,float b){return velocity(a)|(velocity(b)<<16);};
                    const auto& q=o.back[l];
                    image[p+3*plane]=pair(q.a.x,q.b.x);
                    image[p+6*plane]=pair(q.a.y,q.b.y);
                    image[p+9*plane]=pair(q.a.z,q.b.z);
                }
            }
            for(int k=0;k<mixed.d;k++){
                int p=mixed.offset+j*mixed.stride()+k*plane;
                image[p+W]=image[p];
            }
        }
    }
    uint32_t fingerprint(const Grid& g)const{
        return fold(fold(0,g.state.data(),g.state.size()*sizeof(Cell)),g.layer.data(),g.layer.size()*sizeof(Boundary));
    }
    bool persist(const char* path,const Grid& g)const{
        std::string name=std::string(path)+".clouds",temp=name+".part";
        auto* f=std::fopen(temp.c_str(),"wb");
        if(!f)return false;
        uint32_t h[]={signature,uint32_t(g.steps),fingerprint(g),W,H,D,sizeof(Phase),sizeof(Column)};
        auto a=total*sizeof(Phase),b=N*sizeof(Column);
        uint32_t sum=fold(fold(fold(0,h,sizeof(h)),state.data(),a),sheet.data(),b);
        bool ok=std::fwrite(h,sizeof(h),1,f)==1&&std::fwrite(state.data(),a,1,f)==1&&
            std::fwrite(sheet.data(),b,1,f)==1&&std::fwrite(&sum,sizeof(sum),1,f)==1;
        ok=std::fclose(f)==0&&ok;
        if(ok&&std::rename(temp.c_str(),name.c_str())==0)return true;
        std::remove(temp.c_str());
        return false;
    }
    bool recoverClouds(const char* path,const Grid& g){
        auto* f=std::fopen((std::string(path)+".clouds").c_str(),"rb");
        if(!f)return false;
        uint32_t h[8],sum=0;auto a=total*sizeof(Phase),b=N*sizeof(Column);
        bool ok=std::fread(h,sizeof(h),1,f)==1&&h[0]==signature&&h[1]==uint32_t(g.steps)&&
            h[2]==fingerprint(g)&&h[3]==W&&h[4]==H&&h[5]==D&&h[6]==sizeof(Phase)&&h[7]==sizeof(Column)&&
            std::fread(next.data(),a,1,f)==1&&std::fread(shifted.data(),b,1,f)==1&&
            std::fread(&sum,sizeof(sum),1,f)==1&&sum==fold(fold(fold(0,h,sizeof(h)),next.data(),a),shifted.data(),b)&&
            std::fgetc(f)==EOF;
        std::fclose(f);
        if(ok){
            state.swap(next);sheet.swap(shifted);tick=uint32_t(g.steps);
            if(sane())return true;
            state.swap(next);sheet.swap(shifted);
        }
        return false;
    }
};
