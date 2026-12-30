// Embedded in sim::Grid. Photon source iteration over the solved density.
// The sun path has already been traced in pack(). The remaining integral
// is the diffuse, isotropic component, in relative irradiance units. Use
// six antipodal ordinates per order and integrate the entire outgoing segment
// with successively longer steps. Previous orders stay fixed during a pass.
// No temporal accumulation or camera state. One solve serves every view.
struct Optical {float sigma,source;};
struct Transport {
    vector<Optical> primary;
    vector<float> light,indirect;
    explicit Transport(int n):primary(n),light(n),indirect(n){}
};
std::unique_ptr<Transport> rays;
void scatter(vector<uint32_t>& out){
    if(!rays)rays=std::make_unique<Transport>(s.size());
    auto& p=rays->primary;
    auto& q=rays->light;
    auto& diffuse=rays->indirect;
    const int plane=s.plane();
    const float kappa=giant?.087f:id==3?.155f:.38f;
    const float albedo=giant?.862f:id==3?.65f:.938f;
    auto split=[](Optical a,Optical b,float t){
        return Optical{lerp(a.sigma,b.sigma,t),lerp(a.source,b.source,t)};
    };
    #pragma omp parallel for collapse(2) schedule(static)
    for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
        int xy=cell(i,j),ix=xy+k*plane;
        const auto& g=grid[xy];
        const float amount=clamp(state[ix].c);
        const float solar=sat((g.sunlight+.065f)*5.56f);
        const float direct=((out[ix+s.offset]>>8)&255)*(1.f/255.f);
        p[ix]={amount*kappa,solar*direct*(.46f+.54f*max(0.f,g.sunlight))};
        diffuse[ix]=0;
    }
    for(int order=0;order<2;++order){
        for(int k=0;k<s.d;++k)for(int j=0;j<s.h;++j)
            p[cell(s.w,j,k)]=p[cell(patch?s.w-1:0,j,k)];
        // Spherical quadrature. Rotate the strata between scattering orders.
        Vec directions[6];
        for(int a=0;a<3;++a){
            float phi=2.39996323f*a+1.285f*order,z=(a+.5f)/3.f,r=std::sqrt(1-z*z);
            directions[2*a]={r*std::cos(phi),r*std::sin(phi),z};
            directions[2*a+1]=directions[2*a]*(-1.f);
        }
        #pragma omp parallel for collapse(2) schedule(static)
        for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
            int xy=cell(i,j),ix=xy+k*plane;
            const auto& g=grid[xy];
            float incoming=0;
            // Keep a halo in clear regions for interpolation at cloud edges.
            if(state[ix].c>.003f||(k>0&&state[ix-plane].c>.05f)||(k+1<s.d&&state[ix+plane].c>.05f)){
                const float cover=order==0?(.055f+.32f*max(0.f,g.sunlight)):0;
                for(auto& d:directions){
                    float fx=d.x/g.dx,fy=d.y/g.dy,fz=d.z/dz;
                    float left=1,flux=0,t=0;
                    float ds=.567f*dz;
                    for(int step=0;step<6;++step){
                        float mid=t+.5f*ds;
                        float z=k+mid*fz;
                        if(z<0||z>=s.d-1.f)break;
                        Optical l=interpolate(p,i+mid*fx,j+mid*fy,z,split);
                        float a=l.sigma*ds;
                        // Positive Padé-type transmittance used by the renderer.
                        float tr=1/(1+a*(1+a*(.48f+a*.235f)));
                        flux+=left*(1-tr)*l.source;
                        left*=tr;
                        if(left<.006f)break;
                        t+=ds;ds*=1.563f;
                    }
                    if(d.z>0)flux+=left*cover;
                    incoming+=flux;
                }
            }
            q[ix]=incoming*(albedo/6.f);
        }
        #pragma omp parallel for collapse(2) schedule(static)
        for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
            int ix=cell(i,j,k);
            p[ix].source=q[ix];
            diffuse[ix]+=q[ix];
        }
    }
    auto quant=[](float x,int m){return uint32_t(clamp(x)*m+.5f);};
    for(int j=0;j<s.h;++j)for(int k=0;k<s.d;++k){
        for(int i=0;i<s.w;++i){
            int ix=cell(i,j,k);
            auto& bits=out[ix+s.offset];
            // Leave density and visibility at full precision. Optical
            // integration smooths the 6/5/5-bit compositional channels.
            float dye=float((bits>>16)&255)*(1.f/255.f),hot=float(bits>>24)*(1.f/255.f);
            bits=(bits&0xffffu)|(quant(dye,63)<<16)|(quant((hot-.16f)/.72f,31)<<22)|
                (quant(std::sqrt(diffuse[ix]),31)<<27);
        }
        out[s.offset+cell(s.w,j,k)]=out[s.offset+cell(patch?s.w-1:0,j,k)];
    }
}
