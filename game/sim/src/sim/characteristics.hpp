// Included inside Grid. Backtrace a finite path in kilometres from a
// receiver in the volume to the outward atmospheric boundary. The local
// grid and the coarse sphere share one smooth spatial transition. Only
// density is interpolated, never another ray's accumulated intensity.
struct Direct {
    const Grid& globe;
    const Grid& region;
    Vec dir;
    static inline float fetch(const Grid& g,float x,float y,float h){
        x=clamp(x,0,g.patch?float(g.s.w-1):float(g.s.w)-.000031f);
        y=clamp(y,0,float(g.s.h-1));
        float z=clamp((h-g.s.z0)/g.dz,0,float(g.s.d-1));
        int a=std::min(int(x),g.s.w-(g.patch?2:1)),b=std::min(int(y),g.s.h-2);
        int c=std::min(int(z),g.s.d-2);
        x-=a;y-=b;z-=c;
        const float* p=g.shadow.data()+g.cell(a,b,c);
        auto face=[&](int dz){
            auto line=[&](int dy){return lerp(p[dy+dz],p[dy+dz+1],x);};
            return lerp(line(0),line(g.s.stride()),y);
        };
        return lerp(face(0),face(g.s.plane()),z);
    }
    inline float density(Vec n,float h)const{
        float a=dot(n,sx)*(16000.f/3800.f),b=dot(n,sy)*(16000.f/2700.f);
        float weight=sat((.996f-max(std::abs(a),std::abs(b)))/.201f)*sat((dot(n,center)-.81f)/.12f);
        float near=0;
        if(weight>0){
            near=fetch(region,(.5f+.5f*a)*(region.s.w-1),(.5f+.5f*b)*(region.s.h-1),h);
            if(weight>=1)return near;
        }
        float x=(.5f+std::atan2(n.x,n.z)*(.5f/pi))*globe.s.w;
        float y=(.5f+std::asin(clamp(n.y,-1,1))/pi)*(globe.s.h-1);
        return lerp(fetch(globe,x,y,h),near,weight);
    }
    inline float transmission(const Grid& g,int xy,int z)const{
        const auto& spot=g.grid[xy];
        const float radius=g.R+g.s.z0+g.dz*z;
        const Vec p=spot.normal*radius;
        const float along=dot(p,dir);
        const float bottom=g.R+g.s.z0;
        const float top=g.R+g.s.z1+.5f*g.dz;
        const float impact2=(radius-along)*(radius+along);
        float veil=1;
        if(along<0){
            float spread=.0055f*std::abs(along)+.001f;
            veil=sat(.5f+.5f*(impact2-sq(bottom))/(spread*(2.f*bottom)));
            if(veil==0)return 0;
        }
        const float reach=std::sqrt(max(0.f,top*top-impact2))-along;
        const float hor=g.patch?.77f*min(spot.dx,spot.dy):min(136.f,.85f*spot.dx);
        const float step=g.dz*.86f;
        float optical=0;
        for(float t=0;t<reach;){
            const float tangent=std::abs((along+t)/radius)+.003f;
            const float ds=min(reach-t,min(hor,step/tangent));
            const Vec mid=p+dir*(t+.5f*ds);
            const float r=std::sqrt(dot(mid,mid));
            optical+=ds*density(mid*(1.f/r),r-g.R);
            // Even a clear remainder would round below one byte.
            if(optical>84.f)return 0;
            t+=ds;
        }
        return veil*std::exp(-.087f*optical);
    }
};
void prepareDensity(){
    #pragma omp parallel for collapse(2) schedule(static)
    for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++){
        for(int i=0;i<s.w;i++){
            int index=cell(i,j,k);
            shadow[index]=clamp(state[index].c);
        }
        shadow[cell(s.w,j,k)]=shadow[cell(patch?s.w-1:0,j,k)];
    }
}
void longCast(const Direct& field,vector<uint32_t>& out){
    auto byte=[](float f){return uint32_t(clamp(f)*255+.5f);};
    #pragma omp parallel for collapse(2) schedule(dynamic,4)
    for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++){
        for(int i=0;i<s.w;i++){
            int ix=cell(i,j,k);
            const auto& c=state[ix];
            float heat=.5f+.056f*c.t+.016f*c.w+.18f*c.e;
            float visibility=field.transmission(*this,cell(i,j),k);
            out[ix+s.offset]=byte(std::sqrt(clamp(c.c)))|(byte(visibility)<<8)|
                    (byte(pigment(ix))<<16)|(byte(heat)<<24);
        }
        out[s.offset+cell(s.w,j,k)]=out[s.offset+cell(patch?s.w-1:0,j,k)];
    }
    scatter(out);
}
