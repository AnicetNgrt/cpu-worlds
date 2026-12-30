#pragma once
// Each hot foundation samples the *emitted* part of its surroundings.
// Positions are on the body, lengths are metres. Tipping the lens cannot
// steer these rays. The camera shutter belongs to primary sight lines.
namespace effusion {

struct Moment {
    Vec zeroth{},x{},y{},z{};
    float fourth=0;
};
struct Field : Moment {
    Moment far;
    float weight=0;
    std::once_flag once;

    // Integrate an azimuthal ring just beyond the exposed material, over
    // a footprint commensurate with the neighbouring angular quadrature.
    // A wide packet evaluates both annuli together. An eight-lane
    // packet uses two calls with the same reduction order on pillars.
    void integrate(const Frame& f,const Block& b){
        ring(f,b,false);
        if constexpr(sizeof(F)==32)if(b.family==3)ring(f,b,true);
    }
    void ring(const Frame& f,const Block& b,bool second){
        constexpr float diag=.7071067811865475f;
        constexpr float a[16]={1,diag,0,-diag,-1,-diag,0,diag,1,diag,0,-diag,-1,-diag,0,diag};
        constexpr float c[16]={0,diag,1,diag,0,-diag,-1,-diag,0,diag,1,diag,0,-diag,-1,-diag};
        F east,north;
        static_assert(sizeof(F)==32||sizeof(F)==64);
        std::memcpy(&east,a,sizeof(east));
        std::memcpy(&north,c,sizeof(north));
        V eye(f.up),centre(b.centre);
        V pole=norm(eye+centre*(1.f/f.eye));
        V u=norm(V(b.east)-pole*dot(V(b.east),pole));
        V v=cross(pole,u);
        V tangent=u*east+v*north;
        F reach=3.f;
        for(auto& face:b.planes){
            F cosine=dot(tangent,V(face.axis));
            reach=lo(reach,face.extent/hi(.00001f,cosine));
        }
        // The radial support begins outside the polytope cross-section.
        // On narrow pillars the hot apron wraps closely around the feet.
        F span=second?2.87000f:.534f;
        if constexpr(sizeof(F)==64){
            if(b.family==3){
                constexpr float radius[16]={.534f,.534f,.534f,.534f,.534f,.534f,.534f,.534f,
                        2.87000f,2.87000f,2.87000f,2.87000f,2.87000f,2.87000f,2.87000f,2.87000f};
                std::memcpy(&span,radius,sizeof(span));
            }
        }
        F r=(reach+span)*b.scale;
        // Half-chord of a pi/4 sector. The three-dimensional sampler
        // already filters on both sides of the reported aperture.
        F width=hi(.0075f,r*.38268343236f);
        V site=centre+tangent*r;
        F distance=hi(.0001f,len(site));
        Point ground=Ray(f,site*(1.f/distance),width).at(distance);
        Intersection hit{};
        hit.dp=ground.dp;
        hit.up=norm(eye+ground.dp*(1.f/f.r));
        hit.t=distance*1.e-6f;
        hit.coverage=1.f;
        hit.field=planetSurface<true,3>(f,hit.dp,distance,width);
        auto& s=hit.field;
        V n=hit.up;
        V g=s.normal-n*dot(n,s.normal);
        F slope=len(g);
        V normal=norm(n-g);
        F rough=s.slopeVariance/(1+sq(slope));
        slope=sqrtF(sq(slope)+.71f*s.slopeVariance);
        F grain=s.grain*.783f+s.sediment*.41f;
        F vein=sat(s.veinMean+s.veinVariance/hi(.00001f,s.veinMean));
        F fraction=sat(s.veinMean/hi(.00001f,vein));
        F layer=(f.level-7790.f)+s.raw;
        F folded=.05271f*layer+s.sediment*2.7f+grain*1.6f;
        F step=width*hi(.023f,slope);
        F band=sediment::band(folded,4117)*.17f*smooth(38.f,5.f,step);
        if(any(step<3.9f))
            band=band+sediment::band(.5811f*layer+s.sediment*7.7f,29781)*.16f*smooth(3.9f,.4f,step);
        if(any(step<.28f))
            band=band+sediment::band(6.081f*layer+grain*5.7f,7481)*.22f*smooth(.28f,.05f,step);
        if(any(step<.044f))
            band=band+sediment::band(36.7f*layer+s.sediment*13.8f,5183)*.21f*smooth(.044f,.006f,step);

        F moment;
        V power=igneous::lava<true>(f,hit,-normal,normal,width,slope,rough,s.pigmentVariance,
                                     vein,fraction,1,0,0,0,0,0,grain,band,f.level+s.raw,f.now,nullptr,&moment);
        // Project RGB independently. Clamp the first angular moment to
        // the zeroth to keep the reconstructed incident field positive.
        auto bandMoment=[&](F value,int start,float& base,float& dx,float& dy,float& dz){
            float lanes[16],cx=0,cy=0;
            std::memcpy(lanes,&value,sizeof(F));
            for(int i=0;i<8;i++){
                base+=lanes[start+i];
                cx+=lanes[start+i]*a[i];
                cy+=lanes[start+i]*c[i];
            }
            base*=.125f;
            float m=std::min(.25f,base/std::sqrt(1.e-20f+cx*cx+cy*cy));
            auto component=[&](F p,F q){
                float e,k;
                std::memcpy(&e,&p,sizeof(e));
                std::memcpy(&k,&q,sizeof(k));
                return m*(cx*e+cy*k);
            };
            dx=component(u.x,v.x);dy=component(u.y,v.y);dz=component(u.z,v.z);
        };
        float heat[16];std::memcpy(heat,&moment,sizeof(F));
        auto assign=[&](Moment& m,int start){
            bandMoment(power.x,start,m.zeroth.x,m.x.x,m.y.x,m.z.x);
            bandMoment(power.y,start,m.zeroth.y,m.x.y,m.y.y,m.z.y);
            bandMoment(power.z,start,m.zeroth.z,m.x.z,m.y.z,m.z.z);
            for(int i=0;i<8;i++)m.fourth+=heat[start+i]*.125f;
        };
        assign(second?far:static_cast<Moment&>(*this),0);
        if constexpr(sizeof(F)==64)if(b.family==3)assign(far,8);
    }
};

struct Incident {
    V mean=V(0),x=V(0),y=V(0),z=V(0);
    F fourth=0,weight=0;
    template<class Selection> inline void gather(const Field& f,Selection selected){
        mean=sel(selected,V(f.zeroth),mean);
        x=sel(selected,V(f.x),x);
        y=sel(selected,V(f.y),y);
        z=sel(selected,V(f.z),z);
        fourth=sel(selected,f.fourth,fourth);
        weight=sel(selected,f.weight,weight);
    }
    template<class Selection> inline void column(const Field& f,Selection selected,F elevation,F upright){
        // For a diffuse vertical face at height h above the plane,
        // the radial form factor scales as h r²/(r²+h²)². Integrate
        // the tail beyond R. This partitions the projected solid
        // angle even when the height is smaller than the first ring.
        F h=hi(0.f,elevation);
        F R=1.55000f;
        F inv=1.f/(sq(h)+sq(R));
        F tail=.63661977236758f*(met::angle(h,R)+h*R*inv);
        // A downward-facing ledge receives most flux from directly
        // below. An upward-tilted face loses the inner part first.
        tail=mix(tail,sq(h)*inv,sat(-upright));
        tail=sat(mix(tail,F(1),sat(upright)));
        auto blend=[&](Vec near,Vec far,V previous){
            return sel(selected,mix(V(near),V(far),tail),previous);
        };
        mean=blend(f.zeroth,f.far.zeroth,mean);
        x=blend(f.x,f.far.x,x);y=blend(f.y,f.far.y,y);z=blend(f.z,f.far.z,z);
        fourth=sel(selected,mix(F(f.fourth),F(f.far.fourth),tail),fourth);
        weight=sel(selected,f.weight,weight);
    }
    inline V toward(V w)const{return x*w.x+y*w.y+z*w.z;}
    inline V receive(V up,V n,V ray,F mu,V albedo,F alpha,F vesicles,F cavity,F& temperature)const{
        F cosUp=hi(-1.f,lo(1.f,dot(n,up)));
        F aperture=.5f-.5f*cosUp;
        // Integral of (n.w) over the lower hemisphere clipped to the
        // receiver equals pi*aperture. Its first tangential moment is
        // 2/3 times the angle from the zenith, along n's projection.
        F sector=met::angle(sqrtF(sat(1.f-sq(cosUp))),cosUp);
        V diffuse=mean*aperture+toward(n)*(.2122065907891938f*sector);
        F albedoLoss=.038f+.962f*(1.f-mu)*pow4(1.f-mu);
        // A finite angular lobe through the same contact horizon.
        V w=ray+n*(2.f*mu);
        F rise=dot(up,w);
        F disk=.5f-.5f*rise/sqrtF(sq(rise)+sq(alpha)*sat(1.f-sq(rise)));
        V reflected=(mean+toward(w))*disk;
        F shadow=2.f*mu/hi(.01f,mu+sqrtF(sq(alpha)+(1.f-sq(alpha))*sq(mu)));
        F lens=shadow*albedoLoss*(1.f-.651f*vesicles);
        // The external longwave bath also bounds the lowest surface
        // temperature in radiative equilibrium. No direct source is
        // attenuated. Surface emission is computed once by the caller.
        F absorbed=aperture*fourth*cavity;
        F equilibrium=1423.f*sqrtF(sqrtF(hi(0.f,absorbed)));
        temperature=mix(temperature,hi(temperature,equilibrium),weight);
        V result=(diffuse*albedo*(1.f-albedoLoss)+reflected*lens)*cavity;
        return V(hi(0.f,result.x),hi(0.f,result.y),hi(0.f,result.z));
    }
};
} // namespace effusion
