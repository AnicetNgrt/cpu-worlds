// A probe represents the outgoing radiance of a patch of the ocean toward
// the current eye. Its directions are anchored to the planet, never the
// crop. Store linear reflected light and the corresponding sky occlusion
// separately. Wind, wave normals and Fresnel still vary pixel by pixel.
struct WetProbe {
    struct Flux {float r,g,b,coverage;};
    std::once_flag done,blur;
    struct Pass {Flux flux[9];};
    Pass filtered;
    float depth=0,cosine=0;
    Flux flux[9];
    static constexpr float spacing=.119f;
    struct Sample {float x,y,inv;};
    static Sample direction(int i,int count,double turn,double rank){
        double u=(i+rank)/count;
        double radius=.122*std::sqrt(u/(1.012-u));
        double phi=2.399963229728653*i+turn;
        // Reciprocal proposal density, up to a common factor.
        return {float(radius*std::cos(phi)),float(radius*std::sin(phi)),float(std::pow(.122*.122+radius*radius,2))};
    }
    struct Pattern {
        Sample angle[16][48];
        explicit Pattern(int n){
            for(int row=0;row<16;row++){
                const double turn=2.399963229728653*(row+1);
                const double rank=(((7*row)&15)+.5)/16.;
                for(int j=0;j<n;j++)angle[row][j]=direction(j,n,turn,rank);
            }
        }
    };
    void trace(const Skyline& town,float x,float y,int count,int row){
        static const Pattern pattern(count); // waterMode is immutable for this process
        for(auto& q:flux)q={0,0,0,0};
        // Inverse stereographic hemisphere. x,z are a regular grid
        // in the local terrestrial frame. Flipping the camera never
        // changes the probes, even if a different CPU draws this region.
        const double a2=double(x)*x+double(y)*y;
        const double q2=1./(1.+a2);
        const Pt ray{2*x*q2,(a2-1.)*q2,2*y*q2};
        // Intersect the reference sphere from the substellar terminal.
        // This stable form retains millimetres just above the waterline.
        constexpr double R=10007790.;
        const Pt center{0,-R,0};
        const Pt origin=town.eye-center;
        double h=-ray.dp(origin);
        double k=town.eye.dp(town.eye)+2*R*town.eye.y;
        if(h<=0||h*h<k||k<0)return;
        double range=k/(h+std::sqrt(h*h-k));
        auto where=town.eye+ray*range;
        if(where.dp(where)>35500.*35500.)return;
        depth=float(range);cosine=float((h-range)/R);
        V p(where.f()),v((ray*(-1)).f()),up((where-center).unit().f());
        auto rawN=unitOrZero(cross(up,V(0,0,1)));
        auto rawT=cross(rawN,up);
        float denom[9]={};
        static constexpr int lanes=sizeof(F)/sizeof(float);
        static_assert(lanes==8||lanes==16);
        auto load=[](const float* a){F v;std::memcpy(&v,a,sizeof(F));return v;};
        auto store=[](float* a,F v){std::memcpy(a,&v,sizeof(F));};
        for(int i=0;i<count;i+=lanes){
            Sample samples[lanes];
            float dx[lanes],dy[lanes],weight[lanes],red[lanes],green[lanes],blue[lanes],cover[lanes];
            for(int j=0;j<lanes;j++){
                samples[j]=pattern.angle[row][i+j];
                dx[j]=samples[j].x;dy[j]=samples[j].y;
            }
            V m=unitOrZero(up+rawN*load(dx)+rawT*load(dy));
            F a=sat(dot(m,v));
            V d=m*(a*2)-v;
            F elevation=dot(up,d);
            F cosL=sat(elevation);
            F ct=sqrtF(.4375f+.5625f*sq(a));
            F fresnel=.5f*(sq((.75f*a-ct)/(.75f*a+ct))+sq((a-.75f*ct)/(a+.75f*ct)));
            F smith=2*cosL/hi(.00001f,cosL+sqrtF(.0059f+.9941f*sq(cosL)));
            store(weight,fresnel*smith*a/hi(.01f,dot(m,up)));
            Surface hit(mask(lo(5400.f,520.f/hi(.001f,d.y)),elevation>0));
            town.rays.trace<true>(hit,p,d);
            auto valid=(elevation>0)&(hit.skin>.5f)&(hit.t>.002f);
            V tint(0);F amount=0;
            if(any(valid)){
                F dist=mask(hit.t,valid);
                V target=p+d*dist;
                F cone=sqrtF(sq(F(float(range/town.zoom)))+sq(.0173f*dist));
                F light=town.rays.visibility(target,unitOrZero(hit.n),cone);
                yard::paths::Contact bounce{&town.rays,target};
                V L=Glaze{true,0,town.sky.get()}.shade(hit,d,cone,light,true,&bounce);
                V shaded=displayMetal(L*1.59f);
                amount=mask(smooth(5360.f,2380.f,dist)*smooth(0,.027f,elevation),valid);
                tint=mask((shaded*shaded)*amount,valid);
            }
            store(red,tint.x);store(green,tint.y);store(blue,tint.z);store(cover,amount);
            for(int j=0;j<lanes;j++){
                const float source=weight[j]*samples[j].inv;
                for(int l=0;l<9;l++){
                    const float x=dx[j]-spacing*(l%3-1),y=dy[j]-spacing*(l/3-1);
                    const float scale=.0069f+x*x+y*y,contribution=source/(scale*scale);
                    denom[l]+=contribution;
                    auto& q=flux[l];
                    q.r+=contribution*red[j];q.g+=contribution*green[j];
                    q.b+=contribution*blue[j];q.coverage+=contribution*cover[j];
                }
            }
        }
        for(int l=0;l<9;l++){
            auto& q=flux[l];
            const float a=1.f/std::max(1.e-12f,denom[l]);
            q.r*=a;q.g*=a;q.b*=a;q.coverage*=a;
        }
    }
    inline V light(V ambient,const F* w)const{
        V power(0);F lost=0;
        for(int i=0;i<9;++i){
            const auto& q=filtered.flux[i];
            power=power+V(q.r,q.g,q.b)*w[i];
            lost=lost+q.coverage*w[i];
        }
        return power-ambient*lost;
    }
};
mutable std::once_flag probeLatch;
struct OceanBlock {
    std::once_flag opened;
    std::unique_ptr<WetProbe[]> page;
};
mutable std::unique_ptr<OceanBlock[]> probes;
__attribute__((noinline)) V interpolate(V point,V direction,V normal,V original,F spread,int mode)const{
    const int half=mode==18?60:mode==19?74:mode==20?90:mode==21?116:mode==22?124:96;
    const int pad=half+4,cols=2*pad+1,rows=cols;
    const int count=mode==21||mode==22?16:mode==23?32:48;
    // The full disk covers a sphere, but this worker may draw only a
    // small strip of it. Allocate just the 8 by 8 blocks it touches.
    const int stride=(cols+7)/8;
    std::call_once(probeLatch,[&]{probes.reset(new OceanBlock[stride*stride]);});
    auto find=[&](int i,int j)->WetProbe&{
        auto& b=probes[(j/8)*stride+i/8];
        std::call_once(b.opened,[&]{b.page.reset(new WetProbe[64]);});
        return b.page[(j%8)*8+i%8];
    };
    auto record=[&](int i,int j)->WetProbe&{
        auto& q=find(i,j);
        std::call_once(q.done,[&]{
            const int row=((i+3*j)&3)+((j&3)<<2);
            q.trace(*this,float(i-pad)/half,float(j-pad)/half,count,row);
        });
        return q;
    };
    // The projected kernel of a specular return narrows toward the
    // horizon along the azimuthal axis. Rotate that kernel into the
    // actual camera basis. Use unnormalized spatial power and filter
    // sky blockage with exactly the same weights. Only the raw
    // integrals depend on BVH traversal, and neighbors can never wait
    // on each other's filtered result.
    auto sample=[&](int i,int j)->const WetProbe&{
        auto& q=record(i,j);
        std::call_once(q.blur,[&]{
            for(auto& col:q.filtered.flux)col={};
            if(!q.depth)return;
            const float dxu=float(i-pad),dyu=float(j-pad)+(i==pad&&j==pad);
            const float inv=1.f/std::sqrt(std::max(.0001f,dxu*dxu+dyu*dyu));
            const float east=inv*dxu,north=inv*dyu;
            const int radius=mode==21||mode==22||mode==23?4:3;
            const float high=radius*.53f+.30f;
            const float thin=high*(.56f+.44f*q.cosine);
            float total=0;
            for(int y=std::max(0,j-radius);y<=std::min(j+radius,rows-1);y++)
            for(int x=std::max(0,i-radius);x<=std::min(i+radius,cols-1);x++){
                const auto& g=record(x,y);
                if(!g.depth)continue;
                const float along=(x-i)*east+(y-j)*north,across=(x-i)*north-(y-j)*east;
                const float relative=(g.depth-q.depth)/(g.depth+q.depth);
                const float a=along/high,b=across/thin;
                const float weight=std::exp(-.5f*(a*a+b*b)-8.f*relative*relative);
                total+=weight;
                for(int l=0;l<9;l++){
                    auto& o=q.filtered.flux[l];
                    const auto& z=g.flux[l];
                    o.r+=weight*z.r;o.g+=weight*z.g;o.b+=weight*z.b;o.coverage+=weight*z.coverage;
                }
            }
            const float norm=1.f/std::max(total,.0001f);
            for(auto& o:q.filtered.flux){
                o.r*=norm;o.g*=norm;o.b*=norm;o.coverage*=norm;
            }
        });
        return q;
    };
    F inv=float(half)/hi(.00001f,sqrtF(dot(point,point))-point.y);
    F x=lo(float(cols-1)-.001f,hi(0,float(pad)+inv*point.x));
    F y=lo(float(rows-1)-.001f,hi(0,float(pad)+inv*point.z));
    auto aspect=unitOrZero(direction-unitOrZero(point));
    float size=WetProbe::spacing;
    F radius=1/hi(size*.25f,(size+spread*.41f)*dot(aspect,normal));
    F sx=lo(1,hi(-1,(aspect.x-normal.x)*radius)),sy=lo(1,hi(-1,(aspect.z-normal.z)*radius));
    F ix[3]={hi(0,-sx),1-absF(sx),hi(0,sx)};
    F iy[3]={hi(0,-sy),1-absF(sy),hi(0,sy)};
    F w[9];
    for(int k=0;k<9;k++)w[k]=ix[k%3]*iy[k/3];
    // Use identical half-open cells on AVX2, AVX-512 and all worker crops.
    constexpr int lanes=sizeof(F)/sizeof(float);
    float ax[lanes],ay[lanes];
    std::memcpy(ax,&x,sizeof x);std::memcpy(ay,&y,sizeof y);
    V answer(0);
    for(int k=0;k<lanes;++k){
        if(!(ax[k]>=0&&ay[k]>=0&&ax[k]<cols-1&&ay[k]<rows-1))continue;
        int i=int(ax[k]),j=int(ay[k]);
        if(k&&ax[k-1]>=i&&ay[k-1]>=j&&ax[k-1]<i+1&&ay[k-1]<j+1)continue;
        if(i<0||i>=cols-1||j<0||j>=rows-1)continue;
        auto get=[&](int a,int b){return sample(a,b).light(original,w);};
        V a=mix(get(i,j),get(i+1,j),x-i);
        V b=mix(get(i,j+1),get(i+1,j+1),x-i);
        V candidate=sel((x<float(i))|(y<float(j)),answer,mix(a,b,y-j));
        answer=sel((x<float(i+1))&(y<float(j+1)),candidate,answer);
    }
    return answer;
}
