// Between the branch-scale light field and the stand-scale volume,
// each resolved tree integrates the actual wind-bent crown lobes on a
// plane perpendicular to the sun. The plane moves with the tree, not
// with the screen. The terrain is the receiver, including steep banks.
struct CrownLight {
    static constexpr int side=40;
    static constexpr float middle=(side-1)*.5f;
    float density[side*side]{};
    Vec origin,a,b,sun;
    float rate;
    CrownLight(Vec center,Vec light,float radius):
        origin(center),sun(light),rate((middle-1.f)/radius){
        a=unit(cross3(sun,{0,1,0}));b=cross3(sun,a);
    }
    void cast(Vec center,Vec axis,float radius,float height,float fade,uint32_t code){
        Vec p=diff(center,origin);
        float x=middle+rate*dot3(p,a),y=middle+rate*dot3(p,b);
        float u=dot3(axis,a),v=dot3(axis,b),w=dot3(axis,sun);
        float r=radius*rate,l=height*rate,d=l*l-r*r;
        float width=std::sqrt(std::max(.0f,r*r+u*u*d));
        float tall=std::sqrt(std::max(.0f,r*r+v*v*d));
        int left=std::max(0,int(x-width)),right=std::min(side-1,int(x+width));
        int top=std::max(0,int(y-tall)),bottom=std::min(side-1,int(y+tall));
        float h=r*r/(l*l)-1.f,metric=h/(1.f+h*w*w),inv=1.f/(r*r);
        for(int j=top;j<=bottom;j++){
            float z=j-y;
            uint32_t key=code+uint32_t(j)*pitchY;
            for(int i=left;i<=right;i++){
                float q=i-x,s=q*u+z*v;
                float length=1.f-inv*(q*q+z*z+metric*s*s);
                if(length<=0.f)continue;
                float pore=float(mixBits(key+uint32_t(i)*pitchX)>>8)*(1.f/16777216.f);
                float mass=smooth1(1.18f*length+1.28f*pore-.739f);
                density[j*side+i]+=fade*length*(.131f+2.93f*mass);
            }
        }
    }
    // Integrate a projected capsule in the same solar plane as the
    // foliage. Taper along the shaft and suppress subcell twigs.
    void branch(Vec first,Vec last,float radius,float fade){
        float r=radius*rate;
        if(r<=.084f||fade<=0.f)return;
        Vec start=diff(first,origin),delta=diff(last,first);
        float x=middle+rate*dot3(start,a),y=middle+rate*dot3(start,b);
        float u=rate*dot3(delta,a),v=rate*dot3(delta,b);
        float inv=1.f/std::max(.0001f,u*u+v*v);
        int left=std::max(0,int(std::min(x,x+u)-r-1.f));
        int right=std::min(side-1,int(std::max(x,x+u)+r+1.f));
        int top=std::max(0,int(std::min(y,y+v)-r-1.f));
        int bottom=std::min(side-1,int(std::max(y,y+v)+r+1.f));
        float strength=fade*std::min(4.3f,(r-.084f)*5.1f);
        for(int j=top;j<=bottom;j++)for(int i=left;i<=right;i++){
            float p=i-x,q=j-y,t=std::clamp((u*p+v*q)*inv,0.f,1.f);
            p-=t*u;q-=t*v;
            density[j*side+i]+=strength*smooth1(r*(1.f-.31f*t)+.64f-std::sqrt(p*p+q*q));
        }
    }
    inline F transmit(V relative)const{
        F x=lo(side-1.01f,hi(0,middle+rate*dot(relative,V(a))));
        F y=lo(side-1.01f,hi(0,middle+rate*dot(relative,V(b))));
        I base=addi(toI(x),muli(toI(y),side));
        F u=frac(x),v=frac(y);
        F m=mix(mix(SunBrush::gather(density,base),SunBrush::gather(density+1,base),u),
                mix(SunBrush::gather(density+side,base),SunBrush::gather(density+side+1,base),u),v);
        return 1.f-1.f/(1.f+m*(1.f+.51f*m));
    }
};
std::vector<CrownLight> projections;
bool projecting=false;
