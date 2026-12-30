// Dielectric breakdown on a local 25^3 grid. A connected conductor grows
// into the prescribed potential between two charge decks. Its boundary is
// grounded each step. A short warm-started Jacobi relaxation approximates
// the potential change around the last addition to the conductor.
//
// The resulting tree is shared by the path integrator and straight camera
// rays. Only the small tree and a low-pass volume leave the simulation VM.
struct Breakdown {
    static constexpr int side=25,slab=side*side,N=side*slab;
    static constexpr int count=atmosphere::channels;
    static constexpr float step=2.75f; // km
    float potential[N],temp[N],free[N],weight[N],strength[count];
    int node[count],owner[N],list[count*26],back[count];
    float pdf[count*26],energy[count];
    atmosphere::Conductor channel[count];
    int end=0;
    static int index(int x,int y,int z){return x+y*side+z*slab;}
    static Vec offset(int i){return {float(i%side-12),float((i/side)%side-12),float(i/slab-12)};}
    void relax(){
        auto sweep=[this](const float* __restrict__ src,float* __restrict__ dst){
            for(int z=1;z<side-1;z++)for(int y=1;y<side-1;y++){
                const int start=z*slab+y*side;
                #pragma omp simd
                for(int j=1;j<side-1;j++){
                    int i=start+j;
                    dst[i]=free[i]*((src[i-1]+src[i+1])+(src[i-side]+src[i+side])+(src[i-slab]+src[i+slab]));
                }
            }
        };
        sweep(potential,temp);
        sweep(temp,potential);
    }
    void expose(int num,int i){
        node[num]=i;
        potential[i]=temp[i]=free[i]=0;
        owner[i]=-1;
        for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
            int t=i+index(x,y,z);
            if(owner[t])continue;
            owner[t]=num+1;
            weight[t]=1.f/sqrtf(float(x*x+y*y+z*z));
            list[end++]=t;
        }
    }
    void grow(Vec normal,Dice& rng,const float* cloud,uint32_t* dst){
        Vec force=unit(normal+rng.isotropic()*.34f);
        for(int i=0;i<N;i++){
            int x=i%side,y=(i/side)%side,z=i/slab;
            bool rim=x==0||x==24||y==0||y==24||z==0||z==24;
            owner[i]=rim?-1:0;
            Vec p=offset(i);
            // Outer boundary follows an imposed local charge separation.
            float axis=dot(force,p);
            potential[i]=temp[i]=clamp(.341f-.049f*axis,.007f,1.f);
            free[i]=1.f/6;
        }
        auto start=[](float d){return 12+int(std::round(d*6.2f));};
        back[0]=0;
        expose(0,index(start(force.x),start(force.y),start(force.z)));
        int main=0;
        float best=0;
        for(int n=1;n<count;++n){
            relax();
            float total=0;
            int k=0;
            for(int i=0;i<end;i++){
                int cell=list[i];
                if(owner[cell]<1)continue;
                Vec p=offset(cell);
                // Bias propagation toward wet charged pockets. Current
                // flows across the resolved potential drop per unit length.
                auto voxel=[](float x){return int(12+x*(step/pitch));};
                const int q=voxel(p.x)+24*(voxel(p.y)+24*voxel(p.z));
                const float drive=weight[cell]*potential[cell]*(.91f+3.1f*cloud[q]);
                total+=sq(sq(drive));
                pdf[k]=total;
                list[k++]=cell;
            }
            end=k;
            assert(total>0&&end>0);
            const float selected=rng.draw()*total;
            k=0;
            while(k+1<end&&pdf[k]<selected)k++;
            const int cell=list[k];
            back[n]=owner[cell]-1;
            assert(back[n]<n);
            expose(n,cell);
            float score=-dot(offset(cell),force);
            if(score>best){best=score;main=n;}
        }
        // Currents on dangling side branches decay toward their tips.
        // The channel spanning the greatest potential drop receives a
        // bright return stroke. Use exactly the stored positions below.
        for(int i=0;i<count;i++)strength[i]=.047f+.091f*rng.draw();
        for(int i=count-1;i>0;i--)strength[back[i]]=min(.77f,strength[back[i]]+.78f*strength[i]);
        for(int i=main;i;i=back[i])strength[i]=1;
        strength[0]=1;
        float sum=0;
        atmosphere::Fork tip[count];
        for(int i=0;i<count;i++){
            Vec p=(offset(node[i])+rng.isotropic()*(.31f*rng.draw()))*step;
            auto pack=[](float x){return int16_t(std::round(x*262.144f));};
            atmosphere::Fork link{pack(p.x),pack(p.y),pack(p.z),uint8_t(back[i]),uint8_t(strength[i]*255.f+.5f)};
            std::memcpy(dst+2*i,&link,8);
            tip[i]=link;
            if(i){
                channel[i].subdivide(link,tip[back[i]]);
                auto& p=channel[i].p;
                for(int s=0;s<atmosphere::splinters;s++){
                    Vec delta{p[s].x-p[s+1].x,p[s].y-p[s+1].y,p[s].z-p[s+1].z};
                    sum+=sqrtf(dot(delta,delta))*(link.current/255.f);
                }
            }
            energy[i]=sum;
        }
    }
    Vec point(Dice& rng)const{
        float x=rng.draw()*energy[count-1];
        int l=1,r=count-1;
        while(l<r){
            int m=(l+r)/2;
            if(energy[m]<x)l=m+1;
            else r=m;
        }
        const auto& p=channel[l].p;
        const float u=atmosphere::splinters*rng.draw();
        int j=int(u);
        float t=u-j;
        return Vec{lerp(p[j].x,p[j+1].x,t),lerp(p[j].y,p[j+1].y,t),lerp(p[j].z,p[j+1].z,t)}*(1000.f/pitch);
    }
};
