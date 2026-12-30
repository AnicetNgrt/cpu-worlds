#pragma once
// Reconstruct moist air mass boundaries on the committed S3 sphere.
namespace airmass {
inline bool enabled(){
    static const bool active=[](){
        const char* s="1";
        return s&&*s=='1'&&!s[1];
    }();
    return active;
}
struct Moisture {
    float theta,liquid,ice;
    Moisture operator+(Moisture q)const{return {theta+q.theta,liquid+q.liquid,ice+q.ice};}
    Moisture operator*(float v)const{return {theta*v,liquid*v,ice*v};}
};
struct Exchange {float low,high,water,frozen;};
inline void solve(const uint32_t* flow,const uint32_t* clouds,const uint32_t* wind,std::vector<uint32_t>& sorted){
    constexpr int W=width,H=height,P=pitch;
    constexpr double rad=3.141592653589793/(H-1);
    // The projected east/north Jacobian loses rank at the pole.
    // Taper both ends of a transfer equally before exchanging area.
    float zonal[H];
    for(int y=0;y<H;y++){
        float t=std::min(1.f,float(std::sin(y*rad))/.122f);
        zonal[y]=t*t*(3.f-2.f*t);
    }
    zonal[0]=zonal[H-1]=0.f;
    float air[256],water[256];
    for(int k=0;k<256;k++){
        float t=(k-127.5f)*(1.f/(255.f*.00916f));
        air[k]=3.88f*std::exp(t*(.071f-.000248f*t));
        float r=.63f*k/(k==255?1:255-k);
        water[k]=r*r;
    }
    auto m=std::unique_ptr<Moisture[]>(new Moisture[cells*2]);
    auto exchange=std::unique_ptr<Exchange[]>(new Exchange[cells]);
    sorted.resize(cells);
    auto a=m.get(),b=a+cells;
    auto d=exchange.get();
    auto edge=[](float x){return std::max(-1.f,std::min(1.f,x));};
    auto wrap=[](int x){return x<0?x+W:x>=W?x-W:x;};
    #ifdef _OPENMP
    #pragma omp parallel
    #endif
    {
        #ifdef _OPENMP
        #pragma omp for schedule(static)
        #endif
        for(int i=0;i<int(cells);i++){
            uint32_t u=flow[i],q=clouds[i];
            float t=(float(u>>24)-127.5f)*(1.f/(255.f*.00916f));
            float p=(float((u>>16)&255u)-127.5f)*(1.f/(255.f*.866f));
            float humid=(q&255u)*(1.f/(255.f*.684f));
            // Moist equivalent temperature relative to the reference.
            a[i]={t-80.f*p+2.35f*humid*air[u>>24],water[(q>>16)&255u],water[q>>24]};
        }
        // Compare local parcels to a broader air mass at common physical spacing.
        #ifdef _OPENMP
        #pragma omp for schedule(static)
        #endif
        for(int y=0;y<H;y++){
            int k=int(1.63f/std::max(.122f,float(std::sin(y*rad)))+.5f);
            for(int x=0;x<W;x++){
                int i=y*P+x;
                auto row=a+y*P;
                auto q=row[wrap(x-k)]+row[wrap(x+k)]+a[std::max(0,y-2)*P+x]+a[std::min(H-1,y+2)*P+x];
                b[i]=a[i]*.32f+q*.17f;
            }
            b[y*P+W]=b[y*P];
        }
        #ifdef _OPENMP
        #pragma omp for schedule(static)
        #endif
        for(int y=0;y<H;y++){
            float cs=std::max(.000001f,float(std::sin(y*rad)));
            float polar=std::min(1.f,cs/.122f);
            float area=cs*polar;
            float radius=std::max(.122f,cs);
            float curvature=float(-std::cos(y*rad))*.01f/radius;
            int k=int(2.f/radius+.5f),q=int(6.6f/radius+.5f);
            float gx=.5093f/(radius*k),gy=.25385f;
            for(int x=0;x<W;x++){
                int i=y*P+x;
                int e=y*P+wrap(x+k),w=y*P+wrap(x-k);
                int n=std::min(y+2,H-1)*P+x,s=std::max(y-2,0)*P+x;
                auto u=[&](int j){return float(wind[j]&65535u)*(1.f/256.f)-128.f;};
                auto v=[&](int j){return float(wind[j]>>16)*(1.f/256.f)-128.f;};
                float xx=gx*(u(e)-u(w))-curvature*v(i),xy=gy*(u(n)-u(s));
                float yy=gy*(v(n)-v(s)),yx=gx*(v(e)-v(w))+curvature*u(i);
                float tx=gx*(b[e].theta-b[w].theta),ty=gy*(b[n].theta-b[s].theta);
                // Jacobian projected onto the moist isentrope. Include the
                // connection terms for east and north on the sphere.
                float front=-((tx*tx)*xx+(ty*ty)*yy+tx*ty*(xy+yx))/(.32f+tx*tx+ty*ty);
                // Resolve only the synoptic part of convergence. Most of the
                // local lift is already included in the live condensate.
                constexpr float response=.27f;
                float compress=edge(3.2f*(-xx-yy)*polar*response);
                float sharpen=edge(response*2.5f*front*polar);
                float lift=(float((clouds[i]>>8)&255u)-127.5f)*(1.f/(255.f*.143f));
                float ascent=std::max(0.f,std::min(1.f,lift*3.f+.04f));
                auto local=b[i];
                auto ref=(b[y*P+wrap(x+q)]+b[y*P+wrap(x-q)]+b[std::min(y+7,H-1)*P+x]+b[std::max(y-7,0)*P+x])*.25f;
                auto anomaly=[&](float x,float ref){return edge(3.33f*polar*(x-ref)/(.033f+x+ref));};
                d[i]={edge(.73f*compress+.37f*sharpen+anomaly(local.liquid,ref.liquid)+.23f*ascent),
                      edge(.51f*compress+.71f*sharpen+anomaly(local.ice,ref.ice)+.31f*ascent),
                      (.011f+local.liquid)*area,(.011f+local.ice)*area};
            }
        }
        // Each transfer is paired with an equal and opposite flux at the
        // neighbor, weighted by cell area and available water or ice.
        #ifdef _OPENMP
        #pragma omp for schedule(static)
        #endif
        for(int y=0;y<H;y++){
            for(int x=0;x<W;x++){
                int i=y*P+x;
                auto m=d[i];
                float lo=0,hi=0;
                auto pair=[&](int dx,int dy){
                    if(y+dy<0||y+dy>=H)return;
                    auto u=d[(y+dy)*P+wrap(x+dx)];
                    const float support=zonal[y]*zonal[y+dy];
                    lo+=(m.low-u.low)*(u.water/(m.water+u.water))*support;
                    hi+=(m.high-u.high)*(u.frozen/(m.frozen+u.frozen))*support;
                };
                for(int sign:{-1,1}){
                    pair(sign*7,0);pair(0,sign*7);
                    pair(sign*5,sign*5);pair(sign*5,-sign*5);
                }
                auto code=[&](float gradient,float exchange){
                    float shift=.383f*edge(exchange*.07f)+.072f*gradient*zonal[y]-.018f;
                    return uint32_t(32768.5f+32768.f*shift);
                };
                sorted[i]=code(m.low,lo)|(code(m.high,hi)<<16);
            }
            sorted[y*P+W]=sorted[y*P];
        }
    }
    // A centred [1 2 1] binomial filter suppresses checkerboard strain
    // while preserving the original endpoints, longitude wrap and poles.
    {
        std::vector<uint32_t> forcing=sorted;
        #ifdef _OPENMP
        #pragma omp parallel for schedule(static)
        #endif
        for(int y=1;y<H-1;y++){
            for(int x=0;x<P;x++){
                int k=x<W?x:0;
                auto blurred=[&](int bit){
                    int q=0;
                    for(int j:{-1,0,1}){
                        auto row=forcing.data()+(y+j)*P;
                        auto v=[&](int a){return int((row[wrap(k+a)]>>bit)&65535u);};
                        q+=(2*v(0)+v(-1)+v(1))*(j?1:2);
                    }
                    return uint32_t((q+8)>>4);
                };
                sorted[y*P+x]=blurred(0)|(blurred(16)<<16);
            }
        }
    }
}
}

// Frozen-flow map for upper-air transport. Compose short displacements
// instead of multiplying the last point velocity by a long lifetime.
// The map is rebuilt from one absolute atmosphere, never a camera.
namespace airmass {
struct Shift {
    float x,y;
    Shift operator+(Shift t)const{return {x+t.x,y+t.y};}
    Shift operator*(float t)const{return {x*t,y*t};}
};
inline void backward(const uint32_t* flow,std::vector<uint32_t>& origin,double seconds){
    constexpr int W=width,H=height,P=pitch;
    constexpr double rad=3.141592653589793/(H-1);
    origin.resize(cells);
    auto memory=std::unique_ptr<Shift[]>(new Shift[cells*2]);
    // Distances in Mm. Four successive map compositions integrate
    // a smoothed wind over at most 81,000 seconds of model time.
    constexpr float dx=62.83185307179586f/W,dy=31.41592653589f/(H-1);
    constexpr int exponent=4;
    // The deformation memory can never exceed accumulated dynamic time.
    // Spin up to a finite memory without a discontinuity at its limit.
    constexpr double life=81000.;
    float span=float(life*1.e-6)*float(-std::expm1(-std::max(0.,seconds)/life));

    float cosine[H],attenuate[H];
    for(int y=0;y<H;y++){
        float f=float(std::sin(y*rad));
        cosine[y]=std::max(.03f,f);
        float t=std::clamp(f*3.84f,0.f,1.f);
        attenuate[y]=t*t*(3-2*t);
    }
    #ifdef _OPENMP
    #pragma omp parallel
    #endif
    {
        auto a=memory.get(),b=a+cells;
        #ifdef _OPENMP
        #pragma omp for schedule(static)
        #endif
        for(int y=0;y<H;y++){
            float s=(-span/(1<<exponent))*attenuate[y];
            float vx=s/(dx*cosine[y]),vy=s/dy;
            for(int x=0;x<P;x++){
                int i=y*P+x;
                uint32_t v=flow[i];
                float u=float(v&65535u)*(1.f/256.f)-128.f;
                float n=float(v>>16)*(1.f/256.f)-128.f;
                auto speed=[&](int row,int col){
                    auto w=flow[row*P+col];
                    return Shift{float(w&65535u)*(1.f/256.f)-128.f,float(w>>16)*(1.f/256.f)-128.f};
                };
                int xi=(x==W?0:x);
                auto v0=speed(y,xi>=2?xi-2:xi+W-2);
                auto v1=speed(y,xi+2<W?xi+2:xi+2-W);
                auto v2=speed(std::max(0,y-2),xi);
                auto v3=speed(std::min(H-1,y+2),xi);
                auto smooth=(v0+v1+v2+v3)*.125f;
                a[i]={vx*(.5f*u+smooth.x),vy*(.5f*n+smooth.y)};
            }
        }
        for(int k=0;k<exponent;k++){
            #ifdef _OPENMP
            #pragma omp for schedule(static)
            #endif
            for(int y=0;y<H;y++){
                for(int x=0;x<W;x++){
                    int i=y*P+x;
                    float p=x+a[i].x,q=std::max(0.f,std::min(float(H-1),y+a[i].y));
                    if(p<0.f)p+=W;
                    if(p>=W)p-=W;
                    int u=std::clamp(int(p),0,W-1),v=std::min(H-2,int(q));
                    float fy=q-v,fx=std::clamp(p-u,0.f,1.f);
                    auto line=[&](int dy){
                        auto row=a+(v+dy)*P+u;
                        return row[0]*(1-fx)+row[1]*fx;
                    };
                    b[i]=a[i]+line(0)*(1-fy)+line(1)*fy;
                }
                b[y*P+W]=b[y*P];
            }
            std::swap(a,b);
        }
        #ifdef _OPENMP
        #pragma omp for schedule(static)
        #endif
        for(int y=0;y<H;y++){
            auto code=[](float d){return uint32_t(std::clamp(d*4096.f+32768.5f,.5f,65535.5f));};
            for(int x=0;x<P;x++){
                int i=y*P+x;
                auto q=a[i];
                // Project the departure point onto the tangent plane at
                // the receiving column. Keep one map for both hemispheres.
                const float dlon=q.x*(dx*.1f),dlat=q.y*(dy*.1f);
                const float latitude=float(y*rad-1.5707963267948966);
                const float cz=std::cos(latitude),sz=std::sin(latitude);
                const float cs=std::cos(latitude+dlat),ss=std::sin(latitude+dlat);
                const float column=cs*std::cos(dlon);
                const float g=10.f/std::max(.25f,column*cz+ss*sz);
                origin[i]=code(g*(cs*std::sin(dlon)))|(code(g*(ss*cz-column*sz))<<16);
            }
        }
    }
}
}
