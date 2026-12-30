// A small angular patch resolves the narrow dawn and dusk lighting
// that a low-order hemispherical spectrum cannot represent. The
// radiance is integrated through the current weather from sea level.
// The footprint covers the projected spectrum of unresolved waves.
struct SeaArc {
    static constexpr int width=48,height=18;
    static constexpr float step=.027f;
    alignas(64) int sharp[width*height],rough[width*height];
    Vec up,side,along;
    float solar;
    static int encode(D c){
        auto code=[](double x){return int(std::sqrt(std::clamp(x,0.,1.44))*852.5+.5);};
        return (code(c.x)<<20)|(code(c.y)<<10)|code(c.z);
    }
    static constexpr int packets=height*width/lanes;
    struct Grid {
        D rays[height][width];
        void sample(const Weather& atmosphere,D axis,int k){
            D y=axis.cross(shadeworld::solar).unit(),x=y.cross(axis);
            int i=k/(width/lanes),first=k*lanes%width;
            alignas(64) float dx[lanes],dy[lanes],dz[lanes];
            alignas(64) float red[lanes],green[lanes],blue[lanes];
            for(int j=0;j<lanes;++j){
                double a=(first+j-.5*(width-1))*step,b=i*step;
                D q=axis*b+y*a+x*std::sqrt(1-a*a-b*b);
                dx[j]=float(q.x);dy[j]=float(q.y);dz[j]=float(q.z);
            }
            V d(packet(dx),packet(dy),packet(dz));
            V light=energy(trace(atmosphere,d,step));
            extract(red,light.x);extract(green,light.y);extract(blue,light.z);
            for(int j=0;j<lanes;++j)rays[i][first+j]={red[j],green[j],blue[j]};
        }
    };
    static Grid tracePatch(D axis,float time){
        Weather atmosphere=medium(0,axis,7793.f,time);
        Grid q;
        for(int i=0;i<packets;i++)q.sample(atmosphere,axis,i);
        return q;
    }
    SeaArc(D axis,float time):SeaArc(axis,tracePatch(axis,time)){}
    SeaArc(D axis,const Grid& field){
        const D lamp=shadeworld::solar;
        solar=float(lamp.scalar(axis));
        D y=axis.cross(lamp).unit(),x=y.cross(axis);
        up=axis.single();side=y.single();along=x.single();
        const auto& radiance=field.rays;
        for(int i=0;i<height;++i)for(int j=0;j<width;++j)
            sharp[i*width+j]=encode(radiance[i][j]);
        // Separable binomial lobe, including a clamped mirror of the
        // horizon in order to retain the finite radiance at grazing.
        auto kernel=[](double x){return std::exp(-.10*x*x);};
        D horiz[height][width];
        double w[13],sum=0;
        for(int j=-6;j<=6;++j){double q=kernel(j);w[j+6]=q;sum+=q;}
        for(double& q:w)q/=sum;
        for(int i=0;i<height;++i)for(int j=0;j<width;++j){
            D q{};
            for(int n=-6;n<=6;++n)q=q+radiance[i][std::clamp(j+n,0,width-1)]*w[n+6];
            horiz[i][j]=q;
        }
        for(int i=0;i<height;++i)for(int j=0;j<width;++j){
            D q{};
            for(int n=-6;n<=6;++n)q=q+horiz[std::clamp(i+n,0,height-1)][j]*w[n+6];
            rough[i*width+j]=encode(q);
        }
    }
    inline V specular(V sky,V dir,F widthN,F h)const{
        F y=hi(0,dot(dir,V(up))),x=dot(dir,V(side));
        F fade=smooth(.602f,.393f,absF(x))*smooth(.45f,.329f,y)*smooth(.45f,.782f,dot(dir,V(along)))*
               smooth(.229f,.08f,widthN)*smooth(10480.f,8060.f,h)*smooth(.51f,.21f,solar)*smooth(-.206f,-.062f,solar);
        if(!any(fade>0))return sky;
        x=lo(width-1,hi(0,x*(1/step)+.5f*(width-1)));
        y=lo(height-1,y*(1/step));
        F u=lo(width-2,floorF(x)),v=lo(height-2,floorF(y));
        F id=u+v*width;
        auto at=[&](const int* page,F cell){
#ifdef __AVX512F__
            I word=_mm512_i32gather_epi32(toI(cell),page,4);
#else
            I word=_mm512_i32gather_epi32(page,toI(cell),4);
#endif
            return V(toF(shr(word,20)),toF(shr(muli(word,4096),22)),toF(shr(muli(word,4194304),22)));
        };
        auto lookup=[&](const int* page){
            auto row=[&](F cell){return mix(at(page,cell),at(page,cell+1),x-u);};
            V s=mix(row(id),row(id+width),y-v)*(1.f/852.5f);
            return s*s;
        };
        V resolved=mix(lookup(sharp),lookup(rough),smooth(.014f,.073f,widthN));
        return mix(sky,resolved,fade);
    }
};
