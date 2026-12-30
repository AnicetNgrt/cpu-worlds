// Prognostic shallow tracer layer on top of the deep solver and QG jets.
// Expressed in the same rotating frame as Jets. The deep globe exchanges
// momentum with QG and supplies moist convection. A high-resolution tracer
// sheet captures narrow stretched filaments below the jet grid spacing.
// The cloud material remains a volume. None of these variables are colors.
struct Filaments {
    using Plane=atmosphere::Shape;
    static constexpr Plane dims=atmosphere::plume;
    static constexpr int w=dims.w,h=dims.h,n=w*h;
    static constexpr float step=pi/h,length=Jets::rad*step;
    struct Parcel{
        float wet,soot,omega,top;
        static Parcel mix(Parcel a,Parcel b,float f){
            return {lerp(a.wet,b.wet,f),lerp(a.soot,b.soot,f),
                    lerp(a.omega,b.omega,f),lerp(a.top,b.top,f)};
        }
        // Limited MacCormack correction applied to each field separately.
        static Parcel correct(Parcel x,Parcel r,Parcel p,Parcel a,Parcel b,Parcel c,Parcel d){
            auto confine=[&](float Parcel::*f){
                return clamp(x.*f+.5f*(p.*f-r.*f),min(min(a.*f,b.*f),min(c.*f,d.*f)),
                    max(max(a.*f,b.*f),max(c.*f,d.*f)));
            };
            return {confine(&Parcel::wet),confine(&Parcel::soot),confine(&Parcel::omega),confine(&Parcel::top)};
        }
    };
    struct Source{float u,v,jet,wet,soot,spin,front,storm;};
    struct Velocity{float u,v,rise,dye;};
    struct Band{float scale,gate,coriolis;};
    struct Corner{int a,b;float x,y;};
    vector<Parcel> state,forward,updated;
    vector<Source> src;
    vector<Velocity> flow;
    vector<float> row,stream;
    Band band[h];
    static int wrap(int x){return x&(w-1);}
    static int index(int i,int j){return wrap(i)+w*std::clamp(j,0,h-1);}
    static inline Corner sample(float x,float y){
        int i=int(floorf(x)),j=min(h-2,int(clamp(y,0,h-1)));
        return {j*w+wrap(i),j*w+wrap(i+1),x-i,clamp(y-j)};
    }
    static inline Parcel read(const vector<Parcel>& field,Corner z){
        return Parcel::mix(Parcel::mix(field[z.a],field[z.b],z.x),
            Parcel::mix(field[z.a+w],field[z.b+w],z.x),z.y);
    }
    explicit Filaments(const Jets& jets):state(n),forward(n),updated(n),src(n),flow(n),row(n),stream(n){
        static_assert(w==4*Jets::w&&h==4*Jets::h&&!(w&(w-1)));
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            float phi=(j+.5f)*step-pi*.5f,c=cosf(phi),s=sinf(phi);
            float gate=sat((c-.027f)/.22f);
            band[j]={max(.052f,c),gate,s};
            for(int i=0;i<w;++i){
                const int z=i+j*w;
                float angle=i*step-pi;
                Vec base=jets.east*sinf(angle)+jets.zero*cosf(angle);
                Vec eastward=jets.east*cosf(angle)+jets.zero*(-sinf(angle));
                Vec north=pole*c+base*(-s);
                Vec pos=pole*s+base*c;
                float a=noise(pos,14.4f,472),b=noise(pos,35.6f,19);
                float e=noise(pos,68.3f,96),d=noise(pos,148.f,423);
                const float x=dot(pos,sx)*(16.f/1.82f),y=dot(pos,sy)*(16.f/1.09f);
                const float r=sqrtf(x*x+y*y+12*max(0.f,-dot(pos,center)));
                const float wall=r+.080f*b+.041f*e+.016f*d;
                const float swirl=1-sat((r-.76f)/1.07f);
                Vec circular=(sx*(-y)+sy*(x*.648f))*(304.f/(1+sq(r)));
                float front=blur((wall-1.10f)*7.19f);
                float storm=sat((1.12f-wall)/.24f);
                auto m=Jets::locate(i*.25f,(j+.5f)*.25f-.5f);
                auto dye=Jets::read(jets.state,m,Jets::mixP).dye;
                const float belt=Jets::belts(s+.021f*a+.008f*b);
                // Bias the lower boundary toward alternating rising zones
                // but allow the tracers to travel independently of latitude.
                float wet=lerp(.13f+.73f*belt+.16f*b+.11f*e,.39f+.32f*b+.28f*e,storm);
                wet=clamp(wet+.31f*front);
                float soot=clamp(.19f+.58f*(1-belt)+.18f*a+.18f*e+.34f*storm-.24f*front);
                float spin=clamp(.77f*e+.42f*d+.42f*b,-1,1);
                src[z]={lerp(Jets::basic(s)*c,dot(circular,eastward),swirl)*gate,
                    dot(circular,north)*swirl,1-swirl,wet,soot,spin,front,storm};
                state[z]={clamp(lerp(wet,dye,.46f*(1-swirl))+.20f*d),
                    clamp(soot+.24f*e+.13f*d),spin,clamp(.74f*b+.39f*e+.28f*d,-1,1)};
            }
        }
        // Seed both signs of compact vorticity without prescribing later
        // positions. Advection and shear determine each oval's survival.
        for(int k=0;k<1103;k++){
            float r=2.6f+5.9f*(1+hash(k,57,1,811))*.5f;
            float x0=.5f*w*(1+hash(k,77,8,7)),y0=.5f*h+.39f*h*hash(k,92,5,3);
            float a=(k&1?1:-1)*(.93f+.27f*hash(k,16,19,58));
            for(int j=int(y0)-22;j<=int(y0)+22;j++)for(int i=int(x0)-42;i<=int(x0)+42;i++){
                float d=sq((i-x0)*band[j].scale/r)+sq((j-y0)/r);
                float q=std::exp(-.79f*d);
                auto& p=state[index(i,j)];
                p.omega=clamp(p.omega+a*(1-.64f*d)*q,-1,1);
                p.wet=clamp(p.wet+a*.65f*q);
                p.soot=clamp(p.soot-a*.31f*q);
                p.top=clamp(p.top+a*.81f*q,-1,1);
            }
        }
    }
    // A compact smoothed streamfunction for the unresolved component.
    // The global inverse PV operator remains on the coarse grid.
    void velocity(const Jets& jets,float dt){
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            int k=j*w;
            for(int i=0;i<w;++i){
                float a=state[k+i].omega*6;
                a+=(state[k+wrap(i-1)].omega+state[k+wrap(i+1)].omega)*4;
                row[k+i]=(a+state[k+wrap(i-2)].omega+state[k+wrap(i+2)].omega)*.0625f;
            }
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){
            int k=i+j*w;
            stream[k]=(row[k]*6+4*(row[index(i,j-1)]+row[index(i,j+1)])+
                row[index(i,j-2)]+row[index(i,j+2)])*.0625f;
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            auto m=band[j];
            const float factor=m.gate*dt/length;
            for(int i=0;i<w;++i){
                int z=i+j*w;
                const auto& g=src[z];
                auto p=Jets::locate(i*.25f,(j+.5f)*.25f-.5f);
                auto wind=Jets::read(jets.velocity,p,Jets::mixV);
                auto dye=Jets::read(jets.state,p,Jets::mixP).dye;
                auto rise=Jets::read(jets.convective,p,lerp);
                float u=-(stream[index(i,j+1)]-stream[index(i,j-1)])*67.f;
                float v= (stream[index(i+1,j)]-stream[index(i-1,j)])*(67.f/max(.38f,m.scale));
                u+=g.u+wind.u*g.jet*1.54f;
                v+=g.v+wind.v*g.jet*1.54f;
                flow[z]={factor*clamp(u,-268,268)/m.scale,factor*clamp(v,-176,176),clamp(rise,-1,1),dye};
            }
        }
    }
    // Paired compact PV injection. Updrafts are stochastic subgrid forcing,
    // seeded by simulation tick. Each event ramps over sixteen time steps.
    // The eyewall is a kilometer-scale source of repeated overshooting tops.
    void storms(int tick){
        const float eyeY=h*(.5f+asinf(clamp(dot(center,pole),-1.f,1.f))/pi)-.5f;
        for(int k=0;k<16;k++){
            float t=(k+.5f)/16;
            float env=2*sq(sinf(pi*t))/16;
            for(int j=0;j<19;++j){
                int id=(tick-k)*19+j;
                bool local=j==0;
                float r=2.18f+2.53f*(1+hash(id,71,0,15));
                float x=.5f*w*(1+hash(id,53,13,3));
                float y=h*(.5f+asinf(.966f*hash(id,12,4,91))/pi)-.5f;
                if(local){
                    float a=hash(id,53,2,47)*pi,rad=.87f+.42f*hash(id,37,8,90);
                    x=.5f*w+rad*cosf(a)*(1820.f/49.08f)/band[int(eyeY)].scale;
                    y=eyeY+rad*sinf(a)*(1090.f/49.08f);
                    r*=.66f;
                }
                float c=band[int(y)].scale;
                int height=int(2.84f*r+1),width=int(2.84f*r/c+1);
                float amp=env*(1.22f+.4f*hash(id,56,1,1));
                float sign=hash(id,12,85,5)<0?-1.f:1.f;
                for(int yy=int(y)-height;yy<=int(y)+height;yy++)for(int xx=int(x)-width;xx<=int(x)+width;xx++){
                    float d=sq((xx-x)*c/r)+sq((yy-y)/r);
                    if(d>=7.8f)continue;
                    int z=index(xx,yy);
                    float a=amp*sq(1-d/7.8f)/(1+.42f*d);
                    Parcel& p=state[z];
                    float delta=sign*a*(1-.79f*d);
                    p.omega=clamp(p.omega+delta,-1,1);
                    p.wet=clamp(p.wet+a*(.57f*(1-p.wet)-.29f*d*p.wet));
                    p.soot=clamp(p.soot-.22f*a*(1-.69f*d));
                    p.top=clamp(p.top+a*(.76f-.48f*d),-1,1);
                }
            }
        }
    }
    void advance(const Jets& jets,float dt,int tick,bool forced=true){
        velocity(jets,dt);
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){
            int z=i+j*w;
            const auto v=flow[z];
            forward[z]=read(state,sample(i-v.u,j-v.v));
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){
            int z=i+j*w;
            const auto v=flow[z];
            const auto& g=src[z];
            const auto p=sample(i-v.u,j-v.v);
            Parcel a=Parcel::correct(forward[z],read(forward,sample(i+v.u,j+v.v)),state[z],
                state[p.a],state[p.b],state[p.a+w],state[p.b+w]);
            if(forced){
                float wet=lerp(g.wet,v.dye,.57f*g.jet);
                float up=clamp(.79f*v.rise+.18f*g.spin+.64f*g.front-.19f*g.storm,-1,1);
                // Lifetime of a narrow cloud gap is shorter than that of
                // its absorbing aerosols. Precipitation scavenges soot.
                a.omega=clamp(lerp(a.omega,.76f*g.spin-.23f*up*band[j].coriolis,dt/46200.f),-1,1);
                a.top=clamp(lerp(a.top,up+.88f*a.omega,dt/25300.f),-1,1);
                a.wet=clamp(lerp(a.wet,wet+.26f*up+.15f*a.top,dt/54100.f));
                a.soot=clamp(lerp(a.soot,g.soot-.37f*(a.wet-.5f)-.15f*a.top,dt/118500.f));
            }
            updated[z]=a;
        }
        state.swap(updated);
        if(forced)storms(tick);
    }
    void pack(vector<uint32_t>& out)const{
        assert(int(out.size())==atmosphere::extended||int(out.size())>=atmosphere::radiant);
        auto u8=[](float x){return uint32_t(clamp(x)*255.f+.5f);};
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            int start=dims.offset+j*dims.stride();
            for(int i=0;i<w;++i){
                const auto& a=state[j*w+i];
                assert(std::isfinite(a.wet+a.soot+a.omega+a.top));
                out[start+i]=u8(a.wet)|(u8(a.soot)<<8)|(u8(.5f+.5f*a.omega)<<16)|(u8(.5f+.5f*a.top)<<24);
            }
            out[start+w]=out[start];
        }
    }
};
