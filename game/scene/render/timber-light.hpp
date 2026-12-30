// Included from Garden. Project the same tapered branches that occlude
// camera rays into the plane normal to starlight. Bins hold candidates
// only. The receiver tests the true continuous limb, including penumbra
// and distance along the ray, without quantizing the visible contour.
struct SolarWood {
    static constexpr int side=96;
    static constexpr float step=36.f/side;
    static constexpr float half=.5f*side;
    struct Beam {
        float x,y,z,dx,dy,dz,radius,inv,weight;
        inline F opacity(F u,F v,F w,F pixel)const {
            F a=u-x,b=v-y;
            // Minimize |(a,b) - t*(dx,dy)|^2 - R(t)^2 where
            // R(t) = R(0)*(1-.256*t), the taper in woody.hpp.
            F t=sat((a*dx+b*dy-.256f*radius*radius)*inv);
            F d2=sq(a-dx*t)+sq(b-dy*t);
            F r=radius*(1.f-.256f*t);
            F path=z+dz*t-w;
            // The maximum angular support excludes most projected bins
            // before the exact edge integral. Preserve the same function
            // on both SIMD widths when the packet crosses this boundary.
            F halo=.0055f*hi(0.f,path)+.51f*pixel+.000832f;
            if(!any((d2<sq(r+halo))&(path>-.21f*(.0011f+r))))return 0;
            F d=sqrtF(d2);
            F front=smooth(-.21f,.31f,(path-.71f*pixel)/(r+.001f));
            F width=sqrtF(sq(.0055f*hi(0.f,path))+sq(.51f*pixel)+.00000069f);
            auto segment=[](F gap){
                F p=hi(-1,lo(1,gap));
                F u=sq(p);
                return .5f+p*(.5f+(1-u)*(.13293457f+.05236816f*u));
            };
            // Project both boundaries. Twigs narrower than the apparent
            // star transmit the portion either side of the silhouette.
            F inverse=1.f/width;
            F cover=segment((r-d)*inverse)-segment((-r-d)*inverse);
            return weight*front*cover;
        }
    };
    struct Link {int index,next;};
    std::vector<Beam> rays;
    std::vector<Link> links;
    std::vector<float> heads;
    void begin(){
        rays.clear();
        links.clear();
    }
    void merge(const SolarWood& other){
        rays.insert(rays.end(),other.rays.begin(),other.rays.end());
    }
    void add(const SolarMap<8>& map,Vec start,Vec end,float radius){
        if(!map.light||map.burst<=0.f||radius<.006f)return;
        Vec d=diff(end,start);
        float extent=radius+.5f*std::sqrt(dot3(d,d));
        if(!map.reaches(blend(start,end,.5f),extent+1.f))return;
        float z=dot3(start,map.sun),dz=dot3(d,map.sun);
        if(z+std::max(0.f,dz)+radius< -17.5f)return;
        float u=dot3(d,map.a),v=dot3(d,map.b);
        float inv=1.f/std::max(.0000001f,u*u+v*v-.065536f*radius*radius);
        float visibility=map.burst*smooth1((radius-.006f)/.009f);
        rays.push_back({dot3(start,map.a),dot3(start,map.b),z,u,v,dz,radius,inv,visibility});
    }
    void prepare(){
        links.clear();
        if(rays.empty())return;
        heads.assign(side*side,-1.f);
        for(int i=0;i<int(rays.size());++i){
            const auto& beam=rays[i];
            float reach=17.6f+std::max(0.f,beam.z+std::max(0.f,beam.dz));
            float support=beam.radius+.0055f*reach+.063f;
            float ax=beam.x,bx=ax+beam.dx,ay=beam.y,by=ay+beam.dy;
            int x0=std::max(0,int(half+(std::min(ax,bx)-support)/step));
            int x1=std::min(side-1,int(half+(std::max(ax,bx)+support)/step));
            int y0=std::max(0,int(half+(std::min(ay,by)-support)/step));
            int y1=std::min(side-1,int(half+(std::max(ay,by)+support)/step));
            float inv=1.f/std::max(.0000001f,beam.dx*beam.dx+beam.dy*beam.dy);
            float cap=support+.708f*step;
            for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                float a=(x+.5f-half)*step-ax,b=(y+.5f-half)*step-ay;
                float t=std::clamp((a*beam.dx+b*beam.dy)*inv,0.f,1.f);
                a-=t*beam.dx;b-=t*beam.dy;
                if(a*a+b*b>cap*cap)continue;
                int cell=y*side+x;
                links.push_back({i,int(heads[cell])});
                heads[cell]=float(links.size()-1);
            }
        }
    }
    inline F opacity(const SolarMap<8>& map,V d,F dist,F pixel,F weight)const {
        if(links.empty()||!any(weight>0.f))return 0;
        V p=d*lo(17.5f,dist);
        F u=dot(p,V(map.a)),v=dot(p,V(map.b));
        auto index=[](F a){return toI(hi(lo(side-1.f,half+a*(1.f/step)),0.f));};
        I keys=addi(index(u),muli(index(v),side));
        F start=SunBrush::gather(heads.data(),keys);
        if(!any(start>-.5f))return 0;
        F z=dot(p,V(map.sun));
        F width=hi(.00001f,dist*pixel);
        // All lanes taking the same bin share its exact candidates.
        // Discontinuous geometry may put adjacent lanes in other bins.
        F answer=0;
        constexpr int lanes=sizeof(F)/4;
        alignas(64) float sequence[lanes];
        __builtin_memcpy(sequence,&start,sizeof(start));
        for(int lane=0;lane<lanes;lane++){
            int first=int(sequence[lane]);
            if(first<0||(lane&&sequence[lane-1]==sequence[lane]))continue;
            bool repeated=false;
            for(int j=0;j+1<lane;++j)if(sequence[j]==sequence[lane]){repeated=true;break;}
            if(repeated)continue;
            F coverage=0;
            for(int j=first;j>=0;j=links[j].next){
                auto& beam=rays[links[j].index];
                coverage=hi(coverage,beam.opacity(u,v,z,width));
            }
            auto chosen=absF(start-float(first))<.5f;
            if(!lane&&all(chosen))return coverage;
            answer=sel(chosen,coverage,answer);
        }
        return answer;
    }
};
