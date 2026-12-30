#pragma once
#include "sliding-gravity.hpp"
namespace braid {
// Direct near neighbours supply the vertical force and replace the
// softened Fourier kernel by the 3-D inverse square law. No pair can
// change either body during this pass. Eight independent interactions in
// each AVX2 packet, including the sliding radial boundary cells.
struct LocalGravity : Cells<7,10> {
    static constexpr float cutoff=58.f,core=45.24f;
    static_assert(dx>cutoff&&dy>cutoff);
    alignas(64) float rx[count+8]{},ry[count+8]{},rz[count+8]{},rw[count+8]{},rr[count+8]{};
    using F=__m256;
    static F fill(float v){return _mm256_set1_ps(v);}
    static F cube(F x){
        F v=_mm256_rsqrt_ps(x);
        v=v*(fill(1.5f)-fill(.5f)*x*v*v);
        return v*v*v;
    }
    static double reduce(F v){
        __m128 t=_mm_add_ps(_mm256_extractf128_ps(v,0),_mm256_extractf128_ps(v,1));
        t=_mm_add_ps(t,_mm_movehl_ps(t,t));
        return _mm_cvtss_f32(_mm_add_ss(t,_mm_shuffle_ps(t,t,0x55)));
    }
    void apply(const Body* a,Force* acc,double shift){
        rebuild(a);
        for(int i=0;i<count;i++){
            int k=indices[i];
            rx[i]=float(a[k].x);ry[i]=float(a[k].y);rz[i]=float(a[k].z);
            rw[i]=float(sizes.weight[k]);rr[i]=float(sizes.r[k]);
        }
        double mean=0;
        for(int i=0;i<count;i++)mean+=a[i].z*sizes.weight[i];
        mean/=count;
        // Outside the direct interaction sphere, integrate an infinite
        // uniform sheet with the same mean height and surface density.
        constexpr double b=.5*(cutoff+core);
        #pragma omp parallel for schedule(static)
        for(int c=0;c<7*10;c++){
            for(int i=start[c];i<start[c+1];i++){
                F sx{},sy{},sz{};
                near(c,shift,[&](int first,int end,double dw,double dt){
                    F xi=fill(rx[i]-float(dw)),yi=fill(ry[i]-float(dt)),zi=fill(rz[i]);
                    F lane=_mm256_setr_ps(0,1,2,3,4,5,6,7);
                    for(int j=first;j<end;j+=8){
                        F x=_mm256_loadu_ps(rx+j)-xi,y=_mm256_loadu_ps(ry+j)-yi;
                        F z=_mm256_loadu_ps(rz+j)-zi;
                        F r=x*x+y*y;
                        F edge=fill(cutoff*cutoff)-r;
                        if(_mm256_movemask_ps(edge)==255)continue;
                        F t=_mm256_max_ps(fill(0),_mm256_min_ps(fill(1),edge*fill(1.f/(cutoff*cutoff-core*core))));
                        F weight=_mm256_and_ps(t*t*(fill(3)-fill(2)*t),_mm256_cmp_ps(lane,fill(float(end-j)),_CMP_LT_OQ));
                        F size=fill(rr[i])+_mm256_loadu_ps(rr+j);
                        weight*=_mm256_loadu_ps(rw+j);
                        F full=cube(_mm256_max_ps(size*size,r+z*z));
                        F pm=cube(r+fill(Mesh<>::soft*Mesh<>::soft));
                        F f=weight*(full-pm);
                        sx+=x*f;sy+=y*f;sz+=z*(weight*full);
                    }
                });
                int id=indices[i];
                auto& f=acc[id];
                double h=a[id].z-mean;
                f.x+=G*mass*reduce(sx);f.y+=G*mass*reduce(sy);
                f.z+=G*mass*reduce(sz)-2*pi*G*sigma*h/std::sqrt(b*b+h*h);
            }
        }
        // The unresolved vertical sheet and float pair sums can introduce
        // a common acceleration. Keep the centre of mass in free fall.
        Force impulse{};
        for(int i=0;i<count;i++){
            double w=sizes.weight[i];
            impulse.x+=acc[i].x*w;impulse.y+=acc[i].y*w;impulse.z+=acc[i].z*w;
        }
        for(int i=0;i<count;i++){
            acc[i].x-=impulse.x/count;acc[i].y-=impulse.y/count;acc[i].z-=impulse.z/count;
        }
    }
};
struct Contact {
    uint32_t hits=0;
    double lost=0,peak=0,penetration=0;
};
struct Contacts : Cells<44,58> {
    static_assert(dx>10.1&&dy>10.1);
    // Two deterministic Gauss-Seidel sweeps at contact. Accumulate normal
    // impulses only for closing ice. Use the measured ice restitution law
    // or a constant restitution control. Tangential motion is unchanged.
    static void resolve(Body& a,Body& b,double x,double y,double z,Contact& stats,double epsilon,double range=diameter,double w0=1,double w1=1){
        double r2=x*x+y*y+z*z;
        if(r2>=range*range||r2<1.e-16)return;
        double r=std::sqrt(r2);
        double speed=((b.u-a.u)*x+(b.v-a.v-shear*x)*y+(b.w-a.w)*z)/r;
        double overlap=range-r;
        stats.penetration=std::max(stats.penetration,overlap);
        double inv=1/(w0+w1);
        double s=overlap*inv/r;
        double sa=s*w1,sb=s*w0;
        a.x-=x*sa;a.y-=y*sa;a.z-=z*sa;
        b.x+=x*sb;b.y+=y*sb;b.z+=z*sb;
        // Correct positions without changing either physical velocity.
        a.v-=shear*x*sa;b.v+=shear*x*sb;
        if(speed>=0)return;
        double e=epsilon>=0?epsilon:std::pow(std::max(1.,-speed/.000077),-.234);
        double impulse=-inv*(1+e)*speed/r;
        double ja=w1*impulse,jb=w0*impulse;
        a.u-=x*ja;a.v-=y*ja;a.w-=z*ja;
        b.u+=x*jb;b.v+=y*jb;b.w+=z*jb;
        stats.hits++;stats.lost+=.5*mass*w0*w1*inv*(1-e*e)*speed*speed;
        stats.peak=std::max(stats.peak,-speed);
    }
    void collide(Body* a,double shift,Contact& stats,double epsilon,int passes=2){
        for(int pass=0;pass<passes;pass++){
            rebuild(a);
            for(int c=0;c<44*58;c++){
                if(start[c]==start[c+1])continue;
                near(c,shift,[&](int first,int end,double dx,double dy){
                    if(first<start[c])return;
                    for(int i=start[c];i<start[c+1];i++){
                        Body& p=a[indices[i]];
                        for(int j=std::max(i+1,first);j<end;j++){
                            Body& q=a[indices[j]];
                            int ix=indices[i],jx=indices[j];
                            resolve(p,q,q.x+dx-p.x,q.y+dy-p.y,q.z-p.z,stats,epsilon,
                                    sizes.r[ix]+sizes.r[jx],sizes.weight[ix],sizes.weight[jx]);
                        }
                    }
                });
            }
            for(int i=0;i<count;i++)normalize(a[i],shift);
        }
    }
};
}
