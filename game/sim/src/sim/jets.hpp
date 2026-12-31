// A one-and-a-half-layer quasi-geostrophic circulation on the rotating body.
// The Helmholtz solve inverts the PV anomaly on a cell-centered sphere.
// Longitude is periodic. Flux through either latitude boundary vanishes.
// This file lives inside namespace sim after the scalar Vec helpers.
struct Jets {
    static constexpr int w=512,h=256,count=w*h;
    static constexpr float rad=16.e6f,dy=pi/h,length=rad*dy;
    static constexpr float deformation=1.08e6f,kappa2=(length/deformation)*(length/deformation);
    static constexpr float spinRate=.00035f;
    struct Mode {
        float a,b;
        Mode operator+(Mode z)const{return {a+z.a,b+z.b};}
        Mode operator-(Mode z)const{return {a-z.a,b-z.b};}
        Mode operator*(float v)const{return {a*v,b*v};}
        Mode operator*(Mode z)const{return {a*z.a-b*z.b,a*z.b+b*z.a};}
    };
    struct Parcel{float q,dye;};
    struct Wind{float u,v;};
    struct Latitude{float scale,down,up,coriolis,jet,gate;};
    struct Sample {int i,j;float fx,fy;};
    struct Link {Sample src;float co,si,weight;};
    struct SiteValue{float u,v,fold,spin;};
    vector<Parcel> state,forward,updated,target;
    vector<Mode> spectrum;
    vector<Wind> velocity;
    vector<float> inv,super,convective;
    Latitude band[h];
    int reverse[w];
    Mode twiddle[w/2];
    Vec east=sx,zero=unit(cross(sx,pole));
    static int wrap(int x){return x&(w-1);}
    static int index(int x,int y){return wrap(x)+w*std::clamp(y,0,h-1);}
    static Sample locate(float x,float y){
        int i=int(floorf(x)),j=min(h-2,int(clamp(y,0,h-1)));
        return {wrap(i),j,x-i,clamp(y-j)};
    }
    template<class T,class Blend> static T read(const vector<T>& data,Sample p,Blend blend){
        int i=p.j*w+p.i,l=p.j*w+wrap(p.i+1);
        return blend(blend(data[i],data[l],p.fx),blend(data[i+w],data[l+w],p.fx),p.fy);
    }
    static Parcel mixP(Parcel l,Parcel r,float t){return {lerp(l.q,r.q,t),lerp(l.dye,r.dye,t)};}
    static Wind mixV(Wind l,Wind r,float t){return {lerp(l.u,r.u,t),lerp(l.v,r.v,t)};}
    static float belts(float z){return clamp(.48f+.392f*sinf(z*38)+.225f*sinf(z*70)+.12f*sinf(z*131));}
    static float basic(float z){return 73.f*sinf(z*40)+32.f*sinf(z*87)+16.f*sinf(z*131);}
    Vec normal(int x,int y)const{
        float phi=(y+.5f)*dy-pi*.5f,angle=x*dy-pi;
        return pole*sinf(phi)+(east*sinf(angle)+zero*cosf(angle))*cosf(phi);
    }
    Jets():state(count),forward(count),updated(count),target(count),spectrum(count),
        velocity(count),inv(count),super(count),convective(count){
        for(int i=0;i<w;++i){
            int k=0;
            for(int bit=1;bit<w;bit*=2)k=k*2+bool(i&bit);
            reverse[i]=k;
            if(i<w/2)twiddle[i]={cosf(dy*i),-sinf(dy*i)};
        }
        // Eliminate latitude once per longitudinal Fourier mode. Diagonal
        // coefficients use ψ / length and q * length, both in m/s.
        for(int y=0;y<h;++y){
            float phi=(y+.5f)*dy-pi*.5f,c=cosf(phi),s=sinf(phi);
            auto& m=band[y];
            float gate=sat((c-.075f)/.22f);
            m={c,y?cosf(phi-dy*.5f)/c:0,y<h-1?cosf(phi+dy*.5f)/c:0,
               length*spinRate*s,basic(s)*c*gate,gate};
            for(int x=0;x<w;++x){
                int z=y*w+x;
                float b=m.down+m.up+kappa2+4*sq(sinf(dy*min(x,w-x)*.5f)/c);
                inv[z]=1/(b-(y?m.down*super[z-w]:0));
                super[z]=m.up*inv[z];
                Vec n=normal(x,y);
                float a=noise(n,12.7f,467);
                float b0=noise(n,29.3f,311);
                float pulse=noise(n,56.f,203);
                float q=gate*(13*a+34*b0+18*pulse);
                float dye=clamp(belts(s+.017f*a+.008f*b0)+.11f*pulse);
                target[z]={m.coriolis+q,dye};
                state[z]=target[z];
            }
        }
        // Finite energy localized pressure anomalies provide a spectrum
        // of initial vortex sizes. The time evolution is prognostic.
        for(int k=0;k<76;k++){
            float r=2.3f+2.7f*(1+hash(k,57,1,443))*.5f;
            float x0=256.f*(1+hash(k,37,8,1)),y0=128+93*hash(k,21,5,21);
            float a=(k&1?1:-1)*(49+24*hash(k,14,18,59));
            for(int y=int(y0)-18;y<=int(y0)+18;y++)for(int x=int(x0)-42;x<=int(x0)+42;x++){
                float d=sq((x-x0)*band[y].scale/r)+sq((y-y0)/r);
                state[index(x,y)].q+=a*(1-.45f*d)*std::exp(-.51f*d);
            }
        }
    }
    double mass()const{
        double q=0;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)q+=band[y].scale*state[y*w+x].dye;
        return q;
    }
    void advance(float dt,bool forcing=true){
        invert();
        // Limited MacCormack correction. Both predictions use the same
        // velocity. Bound each transported scalar by its four donors.
        const float amount=dt/length;
        auto at=[&](int i,int j,float dir){
            const auto v=velocity[j*w+i];
            return locate(i-(v.u+band[j].jet)*(dir*amount/band[j].scale),j-v.v*(dir*amount));
        };
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j)for(int i=0;i<w;++i)
            forward[j*w+i]=read(state,at(i,j,1),mixP);
        double loss[h],room[h];
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            double mismatch=0,volume=0;
            for(int i=0;i<w;++i){
                const int z=j*w+i;
                Sample p=at(i,j,1);
                const int k=p.j*w+p.i,l=p.j*w+wrap(p.i+1);
                auto a=state[k],b=state[l],c=state[k+w],d=state[l+w];
                const auto back=read(forward,at(i,j,-1),mixP);
                const auto out=forward[z],original=state[z];
                auto limit=[](float v,float a,float b,float c,float d){
                    return clamp(v,min(min(a,b),min(c,d)),max(max(a,b),max(c,d)));
                };
                float q=limit(out.q+.5f*(original.q-back.q),a.q,b.q,c.q,d.q);
                float dye=limit(out.dye+.5f*(original.dye-back.dye),a.dye,b.dye,c.dye,d.dye);
                mismatch+=double(original.dye)-dye;
                volume+=dye*(1.f-dye);
                updated[z]={q,dye};
            }
            loss[j]=mismatch*band[j].scale;
            room[j]=volume*band[j].scale;
        }
        // A semi-Lagrangian step is not mass conserving. Redistribute
        // tracer error in proportion to unsaturated volume. Sum in stable
        // row order so a change in thread count can't change the weather.
        double lossTotal=0,roomTotal=0;
        for(int j=0;j<h;++j){lossTotal+=loss[j];roomTotal+=room[j];}
        float fix=clamp(float(lossTotal/max(1e-12,roomTotal)),-1,1);
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            auto m=band[j];
            for(int i=0;i<w;++i){
                int z=j*w+i;
                auto& p=updated[z];
                p.dye+=fix*(p.dye*(1-p.dye));
                if(forcing){
                    // Slow deep restoration and column feedback on PV.
                    // Convection injects vorticity at the edge of a plume.
                    float base=target[z].q-m.coriolis;
                    // Moist plume divergence stretches or compresses a column.
                    // Subtract the four adjacent columns before injecting PV
                    // so uniform cooling cannot drive a whole latitude belt.
                    float left=convective[index(i-1,j)],right=convective[index(i+1,j)];
                    float diff=convective[z]-.25f*(left+right+convective[index(i,j-1)]+convective[index(i,j+1)]);
                    float torque=(left-right)*.00115f-diff*(m.coriolis*.000019f);
                    float force=(base*.84f-(p.q-m.coriolis))/186000.f+torque;
                    p.q=m.coriolis+m.gate*clamp(p.q-m.coriolis+dt*force,-121,121);
                    p.dye=clamp(lerp(p.dye,target[z].dye,dt/95400.f));
                }
            }
        }
        state.swap(updated);
    }
    Sample coordinates(Vec n)const{
        float x=(atan2f(dot(n,east),dot(n,zero))+pi)/dy;
        float y=(asinf(clamp(dot(n,pole),-1.f,1.f))+pi*.5f)/dy-.5f;
        return locate(x,y);
    }
    Link map(Vec n,bool local)const{
        float z=dot(n,pole);
        auto src=coordinates(n);
        Vec ex=local?sx:unit(cross(Vec{0,1,0},n));
        Vec ey=local?sy:cross(n,ex);
        Vec t=cross(pole,n);
        float len=sqrtf(dot(t,t));
        if(len>1e-6f)t=t*(1/len);
        const float q=sqrtf(sq(dot(n,sx)*(16.f/1.82f))+sq(dot(n,sy)*(16.f/1.09f))+max(0.f,-dot(n,center))*12);
        // Keep the 3D nested storm in charge of its own eyewall.
        float g=sat((q-.92f)/.79f)*sat((1.f-fabsf(z))/.038f);
        return {src,dot(t,ex),dot(t,ey),g};
    }
    SiteValue sample(Link loc)const{
        auto p=read(state,loc.src,mixP);
        auto v=read(velocity,loc.src,mixV);
        float z=lerp(band[loc.src.j].coriolis,band[loc.src.j+1].coriolis,loc.src.fy);
        float u=loc.co*v.u-loc.si*v.v;
        float b=loc.si*v.u+loc.co*v.v;
        return {u*loc.weight,b*loc.weight,p.dye,clamp((p.q-z)/68.f,-1,1)*loc.weight};
    }
    struct Quality{double error,divergence,energy,peak,saturation,mass;};
    Quality inspect()const{
        double residual=0,reference=0,energy=0,peak=0,caps=0,area=0,div=0;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            int z=y*w+x;
            const auto m=band[y];
            float a=spectrum[z].a;
            float diff=(spectrum[index(x+1,y)].a+spectrum[index(x-1,y)].a-2*a)/sq(m.scale)+
                m.down*(spectrum[index(x,y-1)].a-a)+m.up*(spectrum[index(x,y+1)].a-a)-kappa2*a;
            float q=state[z].q-m.coriolis;
            residual+=m.scale*sq(diff-q);
            reference+=m.scale*sq(q);
            const auto v=velocity[z];
            float speed2=sq(v.u)+sq(v.v);
            energy+=speed2*m.scale;
            area+=m.scale;
            peak=max(peak,sqrt(double(speed2)));
            caps+=m.scale*(fabsf(v.u)>=173.99f||fabsf(v.v)>=158.99f);
            float flux=velocity[index(x+1,y)].u-velocity[index(x-1,y)].u+
                band[min(h-1,y+1)].scale*velocity[index(x,y+1)].v-
                band[max(0,y-1)].scale*velocity[index(x,y-1)].v;
            div+=m.scale*sq(.5f*flux/m.scale);
            assert(std::isfinite(speed2+q+state[z].dye));
            assert(state[z].dye>=0&&state[z].dye<=1);
        }
        return {sqrt(residual/max(reference,1e-12)),sqrt(div/area)/length,energy/area,peak,caps/area,mass()/area};
    }
    void fft(Mode* p,bool inverse)const{
        for(int i=0;i<w;i++)if(i<reverse[i])std::swap(p[i],p[reverse[i]]);
        for(int d=1;d<w;d*=2){
            const int stride=w/(2*d);
            for(int i=0;i<w;i+=2*d)for(int j=0;j<d;j++){
                Mode v=twiddle[j*stride];
                if(inverse)v.b=-v.b;
                Mode a=p[i+j],b=p[i+j+d]*v;
                p[i+j]=a+b;p[i+j+d]=a-b;
            }
        }
        if(inverse)for(int i=0;i<w;++i)p[i]=p[i]*(1.f/w);
    }
    // Solves (laplacian - kappa2) f = source over the sphere, f is left in 'spectrum'.
    template<class Source> void solve(Source source){
        #pragma omp parallel for schedule(static)
        for(int y=0;y<h;++y){
            Mode* row=spectrum.data()+w*y;
            for(int x=0;x<w;x++)row[x]={source(x,y),0};
            fft(row,false);
        }
        // Adjacent independent modes vectorize. Fewer barriers than a
        // grid relaxation, with no iteration-order dependence.
        for(int y=0;y<h;++y){
            const float down=band[y].down;
            #pragma omp simd
            for(int i=y*w;i<(y+1)*w;++i){
                Mode b=y?spectrum[i-w]*down:Mode{0,0};
                spectrum[i]=(b-spectrum[i])*inv[i];
            }
        }
        for(int y=h-2;y>=0;--y){
            #pragma omp simd
            for(int i=y*w;i<(y+1)*w;++i)spectrum[i]=spectrum[i]+spectrum[i+w]*super[i];
        }
        #pragma omp parallel for schedule(static)
        for(int y=0;y<h;++y)fft(spectrum.data()+y*w,true);
    }
    // What rises in one place sinks in another, within about a deformation radius: the smooth part of that size is taken out,
    // and over the whole planet nothing is left. The tops of the clouds rise where the air rises and make it rise. Without
    // this whole regions sank together, and after an hour the planet was one pale haze.
    void subside(){
        solve([&](int x,int y){return convective[y*w+x];});
        #pragma omp parallel for schedule(static)
        for(int z=0;z<count;++z)convective[z]+=kappa2*spectrum[z].a;
    }
    void invert(){
        solve([&](int x,int y){return state[y*w+x].q-band[y].coriolis;});
        #pragma omp parallel for schedule(static)
        for(int y=0;y<h;++y){
            const auto m=band[y];
            for(int x=0;x<w;++x){
                const int i=y*w+x;
                float u=(spectrum[index(x,y-1)].a-spectrum[index(x,y+1)].a)*.5f;
                float v=(spectrum[index(x+1,y)].a-spectrum[index(x-1,y)].a)*(.5f/m.scale);
                velocity[i]={m.gate*clamp(u,-174,174),m.gate*clamp(v,-159,159)};
            }
        }
    }
};
