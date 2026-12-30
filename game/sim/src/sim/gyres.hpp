// Diagnostic inverse flow through the pressure column, in the coordinates
// of MaterialFlow. Long-lived structures experience the integrated wind,
// including differential rotation and shear at the condensation levels.
// Each output depends only on the present solver state. Readers and
// checkpoint files never hold a second copy of this history.
struct Gyres {
    static constexpr int w=MaterialFlow::w,h=MaterialFlow::h,n=w*h;
    static constexpr float step=pi/h;
    struct Wind {Vec velocity,shear;};
    struct Map {float u,v;};
    const Grid& globe;
    const Grid& patch;
    const MaterialFlow& material;
    static Vec blend(Vec a,Vec b,float t){return a*(1.f-t)+b*t;}
    static Wind read(const Grid& g,float x,float y,Vec east,Vec north,Vec up){
        x=clamp(x,0,g.patch?float(g.s.w-1):float(g.s.w)-.000031f);
        y=clamp(y,0,float(g.s.h-1));
        const int i=min(int(x),g.s.w-(g.patch?2:1)),j=min(int(y),g.s.h-2);
        x-=i;y-=j;
        const Cell* p=g.state.data()+g.cell(i,j);
        const int plane=g.s.plane(),row=g.s.stride();
        auto sample=[&](float altitude){
            float z=clamp((altitude-g.s.z0)/g.dz,0,float(g.s.d-1));
            const int k=min(int(z),g.s.d-2);
            auto face=[&](int layer){
                const Cell* q=p+layer*plane;
                return mix(mix(q[0],q[1],x),mix(q[row],q[row+1],x),y);
            };
            return mix(face(k),face(k+1),z-k);
        };
        auto map=[&](const Cell& a){return east*a.u+north*a.v+up*a.w;};
        // Three pressure intervals around the reference ammonia deck.
        // Air with larger condensate loading contributes more strongly.
        const auto deep=sample(-12),mid=sample(51),high=sample(102),anvil=sample(157);
        const float a=.10f+.40f*deep.c,b=.21f+mid.c,c=.18f+high.c,d=.06f+.64f*anvil.c;
        const Vec under=blend(map(deep),map(mid),b/(a+b));
        const Vec above=blend(map(high),map(anvil),d/(c+d));
        return {blend(under,above,(c+d)/(a+b+c+d)),above+under*(-1.f)};
    }
    inline Wind column(Vec n)const{
        // Blend velocities on the same overlapping volume as the
        // stellar characteristic. The component bases differ.
        const float a=dot(n,sx)*(globe.R/3800.f),b=dot(n,sy)*(globe.R/2700.f);
        const float weight=sat((.996f-max(std::abs(a),std::abs(b)))/.201f)*sat((dot(n,center)-.81f)/.12f);
        Wind detail{};
        if(weight>0){
            detail=read(patch,(.5f+.5f*a)*(patch.s.w-1),(.5f+.5f*b)*(patch.s.h-1),sx,sy,n);
            if(weight>=1)return detail;
        }
        const float lng=std::atan2(n.x,n.z);
        const Vec east{std::cos(lng),0,-std::sin(lng)};
        const float x=(.5f+lng*(.5f/pi))*globe.s.w;
        const float y=(.5f+std::asin(clamp(n.y,-1,1))/pi)*(globe.s.h-1);
        const Wind base=read(globe,x,y,east,cross(n,east),n);
        return {blend(base.velocity,detail.velocity,weight),blend(base.shear,detail.shear,weight)};
    }
    static Map advect(const std::vector<Map>& q,float i,float j){
        j=clamp(j,0,h-1);
        int x=int(std::floor(i)),y=min(int(j),h-2);
        float u=i-x,v=j-y;
        int a=y*w+(x&(w-1)),b=y*w+((x+1)&(w-1));
        auto row=[&](float Map::*field){
            return lerp(lerp(q[a].*field,q[b].*field,u),lerp(q[a+w].*field,q[b+w].*field,u),v);
        };
        return {row(&Map::u),row(&Map::v)};
    }
    void pack(std::vector<uint32_t>& out)const{
        constexpr auto& shape=atmosphere::gyre;
        static_assert(shape.w==w&&shape.h==h&&shape.d==3);
        assert(out.size()==atmosphere::circulating);
        std::vector<Map> current(n),next(n);
        std::vector<Vec> shear(n);
        const float radius=globe.R*1000.f;
        constexpr int rounds=6;
        constexpr float lifetime=25700.000000f;
        const float dt=lifetime/(1<<rounds);
        // The two resetting maps contain actual integrated tracer winds.
        // Give each a smooth zero contribution on the reset boundary.
        int tick=material.tick&(MaterialFlow::cycle-1);
        int other=(tick+MaterialFlow::cycle/2)&(MaterialFlow::cycle-1);
        auto weight=[](int age){return sat(1.f-std::abs(age*(2.f/MaterialFlow::cycle)-1.f));};
        const float wa=weight(tick),wb=weight(other);
        const float norm=1.f/(256.f*(tick*wa+other*wb));
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            const float scale=std::cos((j+.5f)*step-pi*.5f);
            const float gate=sat((scale-.027f)/.22f);
            const float factor=gate*dt/(step*radius);
            for(int i=0;i<w;++i){
                const int z=i+w*j;
                const auto& m=material;
                const auto wind=column(m.radial[z]);
                const auto q=m.state[z];
                const Vec tracer=(q.a*wa+q.b*wb)*norm;
                const Vec u=blend(wind.velocity,tracer,0.350000f);
                current[z]={factor*dot(u,m.east[z])/max(scale,.04f),factor*dot(u,m.north[z])};
                shear[z]=wind.shear*gate;
            }
        }
        // Long-lived deformation is a coarse circulation mode.
        // Remove subcell strain before exponentiating the velocity. A
        // meridional metric factor keeps polar longitudinal components
        // regular. The original upper and lower winds still drive the
        // shorter resolved lifetime and differential displacement.
        const int passes=12;
        for(int pass=0;pass<passes;++pass){
            #pragma omp parallel for schedule(static)
            for(int j=0;j<h;++j){
                const float cos0=std::cos((j+.5f)*step-pi*.5f);
                const float low=std::cos((max(0,j-1)+.5f)*step-pi*.5f);
                const float high=std::cos((min(h-1,j+1)+.5f)*step-pi*.5f);
                for(int i=0;i<w;++i){
                    const int z=i+j*w,a=((i-1)&(w-1))+w*j,b=((i+1)&(w-1))+w*j;
                    const float t=0.2300000f;
                    auto scale=[&](float Map::*field){
                        const auto row=[&](int k){
                            return (1.f-2.f*t)*(current[z+k].*field)+t*((current[a+k].*field)+(current[b+k].*field));
                        };
                        const float center=row(0);
                        const float top=row(j<h-1?w:0),bottom=row(j>0?-w:0);
                        if(field==&Map::u)return (1.f-2.f*t)*center+t*(low*bottom+high*top)/max(.04f,cos0);
                        return (1.f-2.f*t)*center+t*(bottom+top);
                    };
                    next[z]={scale(&Map::u),scale(&Map::v)};
                }
            }
            next.swap(current);
        }
        // Exponentiate the upstream map by repeated composition. A
        // midpoint starting step suppresses streamline spiralling from
        // the first-order Euler approximation to rigid rotation.
        for(int k=-1;k<rounds;++k){
            #pragma omp parallel for schedule(static)
            for(int j=0;j<h;++j){
                for(int i=0;i<w;++i){
                    const int z=i+j*w;
                    const auto a=current[z];
                    if(k<0)next[z]=advect(current,i-.5f*a.u,j-.5f*a.v);
                    else{
                        const auto b=advect(current,i-a.u,j-a.v);
                        next[z]={a.u+b.u,a.v+b.v};
                    }
                }
            }
            next.swap(current);
        }
        // Coordinates in the rotating barycentric axes avoid a tangent
        // frame seam at the dateline. Retain the component parallel to
        // the local vertical as well as both transverse components.
        auto quant=[](float v){return uint32_t(std::clamp(int(std::nearbyint(v)),-32767,32767)+32768);};
        auto encode=[&](float distance,float du){return quant(distance*(1.f/256.f))|(quant(du*64.f)<<16);};
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j){
            for(int i=0;i<=w;++i){
                const int z=(i&(w-1))+w*j;
                const auto a=current[z];
                const float phi=(j+.5f-a.v)*step-pi*.5f;
                const float dl=-a.u*step;
                const float cosPhi=std::cos(phi),sinPhi=std::sin(phi);
                const auto& m=material;
                const Vec meridian=unit(cross(m.east[z],pole));
                const Vec before=pole*sinPhi+(meridian*std::cos(dl)+m.east[z]*std::sin(dl))*cosPhi;
                const Vec delta=(m.radial[z]+before*(-1.f))*radius;
                const auto du=shear[z];
                int address=shape.offset+i+j*shape.stride();
                out[address]=encode(delta.x,du.x);
                out[address+shape.plane()]=encode(delta.y,du.y);
                out[address+2*shape.plane()]=encode(delta.z,du.z);
            }
        }
    }
};
