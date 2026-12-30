#pragma once
#include "metro-cabin.hpp"
#include "habitat-rays.hpp"
#include "metal.hpp"
namespace peri::metropolis::metro {
// A line emitter sees its perpendicular cross-section in a one-parameter
// angular chart. Sections across the length form a depth image, shared by
// both eyes, all pixels and every render cut looking at the same car.
// The chart is vehicle-fixed. The camera never enters a shadow test.
struct RailLight {
    using Pt=colonies::Pt;
    using Form=colonies::Form;
    using Surface=colonies::Surface;
    using Primitive=colonies::Primitive;
    using Axes=yard::Axes;
    static constexpr int rows=112,columns=384;
    static constexpr float height=2.435f,offset=.754f;
    struct Projection {
        std::vector<float> depth;
        // A pixel at the centre of a cell represents a fixed azimuth.
        // Parameterize the forward half circle by sin(a)/(1+cos(a)).
        static float angle(float y,float z){
            return .5f*rows*(1.f+z/std::max(.000001f,y+std::hypot(y,z)));
        }
        void project(const std::vector<Form>& forms,float length,float z){
            depth.assign(rows*columns,4.f);
            add(forms,length,z);
        }
        void add(const std::vector<Form>& forms,float length,float z){
            float density=columns/(2.f*length);
            constexpr int lanes=sizeof(F)/4;
            static_assert(columns%lanes==0);
            V direction[rows];
            for(int j=0;j<rows;++j){
                float a=(2.f*j+1.f)/rows-1.f,k=1/(1+a*a);
                direction[j]=V(0,(a*a-1.f)*k,2.f*a*k);
            }
            F positions[columns/lanes];
            for(int k=0;k<columns;k+=lanes)
                for(int l=0;l<lanes;l++)positions[k/lanes].v[l]=(k+l+.5f)/density-length;
            for(const auto& q:forms){
                if(q.origin==Carriage::start+Carriage::shade)continue;
                auto bounds=yard::paths::Range::of(q);
                float y0=std::max(0.f,height-bounds.high.y),y1=height-bounds.low.y;
                if(y1<=0.f)continue;
                float z0=bounds.low.z-z,z1=bounds.high.z-z;
                int a=std::max(0,int(angle(z0<0?y0:y1,z0)));
                int b=std::min(rows,1+int(angle(z1<0?y1:y0,z1)));
                int l=std::max(0,int((bounds.low.x+length)*density))/lanes,r=std::min(columns,int((bounds.high.x+length)*density)+1);
                if(l*lanes>=r)continue;
                Primitive block(q,q.mid);block.p=q.mid.f();
                for(int k=l;k*lanes<r;k++){
                    V from(positions[k],height,z);
                    for(int j=a;j<b;j++){
                        float* p=depth.data()+j*columns+k*lanes;
                        Surface result(4.f);
                        std::memcpy(&result.t,p,sizeof(F));
                        result.sample<false,true>(block,direction[j],from);
                        std::memcpy(p,&result.t,sizeof(F));
                    }
                }
            }
        }
        static F read(const float* ptr,I address){
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(address,ptr,4));
#else
            return F(_mm512_i32gather_ps(ptr,address,4));
#endif
        }
        F visibility(F x,F y,F z,F distance,F slope,F density)const{
            F column=hi(0.f,lo(columns-1.0001f,x*density+(columns*.5f-.5f)));
            F row=hi(0.f,lo(rows-1.0001f,(rows*.5f-.5f)-z*(rows*.5f)/hi(.0002f,distance+y)));
            I address=addi(muli(toI(row),columns),toI(column));
            F u=column-floorF(column),v=row-floorF(row);
            F bias=hi(.005f,lo(.094f,(.022f+.011f*distance)/hi(.22f,slope)));
            F linear=1/bias;
            auto visible=[&](int nib){
                return sat(1.43f+(read(depth.data()+nib,address)-distance)*linear);
            };
            return mix(mix(visible(0),visible(1),u),mix(visible(columns),visible(columns+1),u),v);
        }
    };
    struct Bundle {
        Projection map[2];
        // Irradiance samples on an open central line. Every packet gets
        // the same first-hit flux from the actual chairs, travellers,
        // door panels and pavement. Directional colour remains separated
        // by side. These are first-bounce diffuse samples only.
        static constexpr int bins=32;
        float energy[2][3][bins]{};
        float sky[6*bins]{};
        // Measure the ambient aperture of this car, including its
        // passengers and released doors. Static world surfels cannot
        // follow an accelerating object. These samples move with it.
        void windows(const yard::paths::Tree& mesh,float length){
            constexpr int samples=64,lanes=sizeof(F)/4;
            static_assert(samples%lanes==0);
            std::array<Vec,samples> dir;
            for(int i=0;i<samples;++i){
                float y=(1+2*i)/float(samples)-1.f;
                float r=std::sqrt(1-y*y),angle=i*2.39996323f;
                dir[i]={r*std::cos(angle),y,r*std::sin(angle)};
            }
            for(int k=0;k<bins;++k){
                V eye((2*k+1-bins)*(length/bins),1.46f,0.f);
                float all[6]{},open[6]{};
                for(int j=0;j<samples;j+=lanes){
                    V d(0);
                    for(int i=0;i<lanes;i++){
                        auto v=dir[j+i];d.x.v[i]=v.x;d.y.v[i]=v.y;d.z.v[i]=v.z;
                    }
                    Surface ray(F(25.f));mesh.intersect<false>(ray,eye,d);
                    for(int i=0;i<lanes;i++){
                        auto v=dir[j+i];
                        float n[3]{v.x,v.y,v.z};
                        for(int t=0;t<3;t++){
                            int l=2*t+(n[t]>0);
                            all[l]+=std::abs(n[t]);
                            if(ray.t.v[i]>=25.f)open[l]+=std::abs(n[t]);
                        }
                    }
                }
                for(int k0=0;k0<6;k0++)sky[k0*bins+k]=open[k0]/all[k0];
            }
        }
        F aperture(F x,float length,V n)const{
            F cell=hi(0.f,lo(bins-1.0001f,x*(bins/(2.f*length))+.5f*(bins-1)));
            F u=cell-floorF(cell);
            I q=toI(cell);
            auto value=[&](int side,F axis){
                I i=addi(q,toI(mask(float(bins),axis>0)));
                auto* s=sky+side*bins;
                return mix(Projection::read(s,i),Projection::read(s+1,i),u)*sq(axis);
            };
            F open=value(0,n.x)+value(2,n.y)+value(4,n.z);
            // Spherical enclosure feedback at mean measured pigment.
            return sat(open/(.769f+.231f*open));
        }
        static V albedo(F code,F skin){
            F tag=code-Carriage::start;
            auto at=[&](int mat){return absF(tag-float(mat))<.5f;};
            V v=V(.294f,.25f,.2f);
            v=sel((skin>40.f)&(tag<0),V(.132f,.108f,.096f),v);
            v=sel(at(Carriage::iron)|at(Carriage::seal),V(.033f,.037f,.041f),v);
            v=sel(at(Carriage::wood)|at(Carriage::cork),V(.373f,.191f,.080f),v);
            v=sel(at(Carriage::teal),V(.045f,.234f,.198f),v);
            v=sel(at(Carriage::wine)|at(Carriage::sienna),V(.369f,.099f,.053f),v);
            v=sel(at(Carriage::ivory),V(.686f,.617f,.491f),v);
            return v;
        }
        void gather(const std::vector<Form>& forms,float length){
            // Uniform half-angle sampling. Radiance at range r from a
            // strip varies as 1/r. A receiving facet spans r*da/cos(theta),
            // cancelling r and the incident cosine in its return power.
            yard::paths::Tree mesh;
            mesh.build(forms);
            windows(mesh,length);
            constexpr int samples=32,lanes=sizeof(F)/4;
            static_assert(samples%lanes==0);
            float dx=2*length/bins;
            for(int side=0;side<2;side++)for(int x=0;x<bins;x++){
                float sign=side?1.f:-1.f;
                float values[3][samples];
                for(int j=0;j<samples;j+=lanes){
                    F a;
                    for(int i=0;i<lanes;i++)a.v[i]=(2.f*(i+j)+1.f)/samples-1.f;
                    F k=1/(1+sq(a));
                    V d(0,(sq(a)-1)*k,2.f*a*k);
                    V start((x+.5f)*dx-length,height,sign*offset);
                    Surface ray(F(3.63f));
                    mesh.intersect<false>(ray,start,d);
                    V n=unitOrZero(ray.n);
                    V back=V(0,1.488f,0)-V(0,height,sign*offset)-d*ray.t;
                    F d2=.24f+dot(back,back);
                    F visible=mask(sat(dot(back,n)/sqrtF(d2)),ray.skin>.5f);
                    F measure=(4.f/samples)*k*sat(-.971f*d.y-.237f*sign*d.z);
                    V v=albedo(ray.origin,ray.skin)*(visible*measure/sqrtF(d2));
                    for(int i=0;i<lanes;i++){
                        values[0][i+j]=v.x.v[i];values[1][i+j]=v.y.v[i];values[2][i+j]=v.z.v[i];
                    }
                }
                // Independent of the native lane width.
                for(int c=0;c<3;c++)for(int i=0;i<samples;i++)energy[side][c][x]+=values[c][i];
            }
            // The through-section source has finite longitudinal extent.
            // Filter by the analytic axial response to a short segment.
            for(auto& colour:energy)for(auto& channel:colour){
                float out[bins]{};
                for(int x=0;x<bins;x++)for(int y=0;y<bins;y++){
                    float a=dx*(x-y);
                    out[x]+=channel[y]*(.681f*.353f*dx/(3.141593f*(1.f+a*a)));
                }
                std::memcpy(channel,out,sizeof out);
            }
        }
        V indirect(F x,float length,V n)const{
            F at=hi(0.f,lo(bins-1.0001f,x*(bins/(2.f*length))+.5f*(bins-1)));
            F u=at-floorF(at);
            I q=toI(at);
            auto value=[&](const float* e){return mix(Projection::read(e,q),Projection::read(e+1,q),u);};
            V back(0);
            for(int sign:{0,1}){
                const auto& c=energy[sign];
                F weight=sat(.396f-.262f*n.y+(sign?.363f:-.363f)*n.z);
                back=back+V(value(c[0]),value(c[1]),value(c[2]))*weight;
            }
            return back*V(1.31f,.946f,.586f);
        }
    };
    Axes frame;
    float l=0,hand=0,release=0;
    bool aboard=false;
    bool occlude=true,receiver=false;
    std::shared_ptr<const Bundle> source;
    template<class Board>void mount(const Board& board,Pt eye,int body){
        const auto* vehicle=board.closest(eye);
        if(!vehicle||!vehicle->pose)return;
        auto& car=*vehicle;
        frame=Axes{car.p-eye}.yaw(car.yaw).roll(car.grade);
        l=float(car.length*.5-.547);
        auto observer=eye-car.p;
        hand=float(car.side);release=car.cycle;
        aboard=(board.policy()&32)&&std::abs(observer.dp(frame.x))<l-.2&&
            std::abs(observer.dp(frame.z))<1.066&&std::abs(observer.dp(frame.y)-1.37)<.938;
        occlude=(board.policy()&8)!=0;
        receiver=aboard&&(board.policy()&64)&&(board.policy()&16)&&occlude;
        if(!occlude)return;
        auto& box=*car.pose;
        std::call_once(box.light,[&]{
            yard::Kit scratch;
            car.saloon(scratch,4,body);
            auto field=std::make_shared<Bundle>();
            for(int k=0;k<2;k++)field->map[k].project(box.parts,l,k?offset:-offset);
            if(board.policy()&16)field->gather(box.parts,l);
            box.field=field;
        });
        source=box.field;
        // The shared vehicle is independent of the observing crew.
        // Include the actual platform and aisle poses in both direct
        // light charts without publishing another eye's passengers
        // back into the shared shell.
        yard::Kit riders;
        board.casters(car,frame,body,riders);
        if(!riders.parts.empty()){
            auto field=std::make_shared<Bundle>(*source);
            for(int k=0;k<2;++k)field->map[k].add(riders.parts,l,k?offset:-offset);
            source=std::move(field);
        }
    }
    template<class Next>
    bool laminate(V direction,F limit,V& color,Next&& incoming)const{
        if(!aboard)return false;
        V o=frame.local(-V(frame.base.f())),d=frame.local(direction);
        // Trace the two side apertures, the rake of the end pane and
        // both moving panes of the sliding doors in the physical car.
        auto divide=[](F a,F b){return a/signCopy(hi(.00001f,absF(b)),b);};
        float length=l+.547f;
        F sign=signCopy(1.f,d.z);
        F far=divide(sign*1.094f-o.z,d.z);
        V window=o+d*far;
        F openingX=absF(window.x)-(length-2.49f);
        auto platform=(sign*hand>.5f)&(absF(openingX)<.822f);
        F gate=divide(sign*(1.111f+.031f*std::min(1.f,release*7.f))-o.z,d.z);
        V leaf=o+d*gate;
        F slide=absF(leaf.x)-(length-2.49f);
        auto glass=(absF(window.x)<length-1.024f)&(window.y>1.112f)&(window.y<2.251f);
        auto insert=(absF(absF(slide)-(.372f+.742f*release))<.314f)&(leaf.y>1.021f)&(leaf.y<2.014f);
        F reach=sel(platform,gate,far);
        auto side=(mask(1.f,glass)+mask(1.f,platform)*(mask(1.f,insert)-mask(1.f,glass))>.5f)&(reach>.024f)&(limit>reach);
        F end=signCopy(1.f,d.x);
        F before=divide((length+.241f)-end*o.x-.38f*o.y,end*d.x+.38f*d.y);
        V face=o+d*before;
        auto nose=(before>.024f)&(before<limit)&(face.y>1.126f)&(face.y<2.339f)&
            (absF(face.z)<.936f-.063f*(face.y-1.126f));
        auto active=side|nose;
        if(!any(active))return false;
        auto front=nose&((before<reach)|(mask(1.f,side)<.5f));
        F t=mask(sel(front,before,reach),active);
        V normal=sel(front,V(end*.9347836f,.3552178f,0),V(0,0,sign));
        F cosine=sat(dot(d,normal));
        V reflected=d-normal*(2*cosine);
        V outgoing=V(frame.x.f())*reflected.x+V(frame.y.f())*reflected.y+V(frame.z.f())*reflected.z;
        V ray=sel(active,outgoing,V(0,1,0));
        V source=incoming(direction*t,ray,t,active);
        // Two air/glass boundaries, n=1.49. The attenuated surface term
        // combines the return from the second interface and the infinite
        // geometric series of internal reflections. The physical scene
        // transmitted through the pane keeps its original depth.
        F r=.0387f+.9613f*pow5(1-cosine);
        F film=(2*r)/(1+r);
        F path=1.f/sqrtF(.5496f+.4504f*sq(cosine));
        V transmitted=color*color*(V(1)-V(.053f,.019f,.029f)*path);
        color=sel(active,sqrt3(mix(transmitted,source,film)),color);
        return true;
    }
    F aperture(V relative,V normal,const Surface& s)const{
        V p=frame.local(relative-V(frame.base.f()));
        auto live=(absF(p.x)<l+.591f)&(p.y>.41f)&(p.y<2.58f)&(absF(p.z)<1.132f)&(s.origin>5299999.5f)&(s.origin<5311032.f);
        if(!any(live))return F(-1.f);
        return sel(live,source->aperture(mask(p.x,live),l,frame.local(normal)),F(-1.f));
    }
    V eval(Metal material,V relative,F footprint)const{
        V p=frame.local(relative-V(frame.base.f()));
        auto envelope=(absF(p.x)<l+.592f)&(p.y>.412f)&(p.y<height+.08f);
        auto inside=envelope&(absF(p.z)<1.132f);
        F transfer=1.f;
        if(release>.001f&&any(envelope&(p.z*hand>1.13199f)&(p.z*hand<2.872f))){
            // Integrate light through the two moving portal openings.
            // A person walking through a clear threshold should receive
            // one continuous irradiance field across the body and face.
            // Beyond the seal the visible horizontal span expands, while
            // its solid angle decreases with distance from the aperture.
            F outside=hi(0.f,p.z*hand-1.132f);
            F width=.742f*release;
            F centre=absF(absF(p.x)-(l-1.943f));
            F spread=width+.251f*outside;
            F edge=sat((spread-centre)*9.1f);
            F fall=sat(1.f-outside*.575f);
            F pass=edge*edge*(3-2*edge)*fall*fall*(3-2*fall)*width/hi(.001f,spread);
            auto spill=envelope&(p.z*hand>1.13199f)&(pass>0);
            transfer=sel(spill,pass,F(1));
            inside=inside|spill;
        }
        if(!any(inside))return V(0);
        p=sel(inside,p,V(0,1.3f,0));
        V n=frame.local(material.n);
        material.n=n;material.ray=frame.local(material.ray);
        F y=hi(.0001f,height-p.y);
        F original=material.alpha2;
        V sum(0);
        for(int k=0;k<2;k++){
            float s=k?1.f:-1.f;
            F z=s*offset-p.z,dist=sqrtF(hi(.00001f,sq(y)+sq(z)));
            F d=hi(.086f,dist);
            V axis(0.f,y/d,z/d);
            F cosine=sat(dot(n,axis));
            if(!any(cosine>0))continue;
            // Each end suppresses the missing part of the infinite-line
            // solid angle. Use a representative point for the GGX peak.
            F reach=hi(.013f,l-absF(p.x));
            F span=.5f+.5f*reach/sqrtF(sq(reach)+sq(d));
            F emission=sat(.971f*axis.y+.237f*s*axis.z);
            F open=source?source->map[k].visibility(p.x,y,z,dist,cosine,columns/(l*2.f)):F(1.);
            material.alpha2=hi(original,lo(.371f,.0017f+.0037f/sq(d)));
            V from=material.light(axis);
            F amount=span*emission*open*sat(y*.02e3f)*.353f/d;
            sum=sum+from*V(1.31f,.946f,.586f)*amount;
        }
        if(source){
            V fill=source->indirect(p.x,l,n);
            sum=sum+fill*material.albedo*(.48f+material.nonmetal*.52f);
        }
        return mask(sum*transfer,inside);
    }
};
}
