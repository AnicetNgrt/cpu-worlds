// The same terminals as the walkable tree, expressed in the crown's
// local frame. Distant forms keep the major forks and the open channels
// between buds. The atlas carries opacity over the full ray circle.
struct CrownForms {
    static constexpr int kinds=bladeBank::kinds,perKind=Scaffold::diversity;
    static constexpr float outlines[kinds]={1.011f,.965f,.951f,.977f,.918f,.921f,.998f,.909f};
    static constexpr float meanSpread=.955f;
    static float radial(int form){return (form&3)==0?.884f:1.f;}
    static float axial(int form){return (form&3)==0?.947f:1.f;}
    static constexpr int side=Sprays::side,plane=side*side;
    static constexpr float stepSize=Sprays::stepSize;
    static float offset(int form){return form==4?-.080f:0.f;}
    static float width(int species){
        constexpr float w[8]={1.57f,1.482f,1.44f,1.482f,1.693f,1.698f,1.44f,1.482f};
        return w[species];
    }
    static float span(int species){return species==4?.604f:(species&3)==0?.469f:(species&3)==2?.341f:.424f;}
    static float rise(int species){return (species&3)==0?.639f:(species&3)==2?.731f:.683f;}
    // Each terminal is a scaled, oriented ensemble of real blades.
    // For a resolvable tree reduce all these ensembles along the same
    // bundle of rays, once at birth. No detector, epoch or illumination
    // goes into this shared field.
    using Tissue=Sprays::Brick::LeafLight;
    using Aggregate=Sprays::Brick::Sample;
    struct Encounter {float t,area,offset; Tissue tissue;};
    struct Atom {
        Vec center,east,north,axis;
        const uint32_t *values,*direction;
        float gain,filter,radius,height,sky,hue;
        Vec local(Vec v)const{return {dot3(east,v),dot3(axis,v),dot3(north,v)};}
        static float evaluate(uint32_t n,Vec q){
            float a=float(n&127)*q.x*q.x+float((n>>7)&127)*q.y*q.y+float((n>>14)&127)*q.z*q.z;
            float b=float(int((n>>21)&15)-8)*q.x*q.y+float(int((n>>25)&15)-8)*q.y*q.z+
                    float(2*(int(n>>29)-4))*q.x*q.z;
            return (a+8.f*b)*(1.f/128.f);
        }
        float trace(Vec o,Vec d,Encounter& hit)const{
            Vec q=local(d);
            float inv=1.f/dot3(q,q);
            float near=-dot3(o,q)*inv;
            Vec p=step(o,q,near);
            float r=dot3(p,p);
            if(r>=1.f)return 0.f;
            p=scale(add(p,{1.f,1.f,1.f}),.5f*(side-1));
            int x=std::min(side-2,int(p.x)),y=std::min(side-2,int(p.y)),z=std::min(side-2,int(p.z));
            int index=x+y*side+z*plane;
            float u=p.x-x,v=p.y-y,w=p.z-z;
            float high=std::max(u,std::max(v,w)),low=std::min(u,std::min(v,w)),mid=u+v+w-high-low;
            int first=u>v?(u>w?1:plane):(v>w?side:plane);
            int last=u>v?(v>w?plane:side):(u>w?plane:1);
            constexpr int end=1+side+plane;
            const auto* cell=values+index;
            q=scale(q,std::sqrt(inv));
            float cover=std::clamp(evaluate(cell[0],q)*(1.f-high)+evaluate(cell[first],q)*(high-mid)
                                   +evaluate(cell[end-last],q)*(mid-low)+evaluate(cell[end],q)*low,0.f,1.f);
            float center=cover*(1.f+cover)*(1.f/3.f)*std::sqrt(std::max(0.f,(1.f-r)*inv));
            cover=cover*(2.f-cover);
            if(cover<=.001f)return 0.f;
            float body=std::clamp(.5f+(cover-.497f)*filter,0.f,1.f);
            float alpha=(cover+.426f*(body-cover))*smooth1((cover-.001f)/.108f);
            // Measure pigment and sky visibility in the actual twig
            // chart. A coarse observation sees the same aperture as
            // a bundle of rays through those individual terminals.
            auto factor=[&](int bit,int limit){
                auto t=[&](int id){return float((direction[index+id]>>bit)&limit);};
                return t(0)*(1.f-high)+t(first)*(high-mid)+t(end-last)*(mid-low)+t(end)*low;
            };
            auto pole=[&](int bit){return (factor(bit,63)-32.f)*(1.f/31.f);};
            Vec n=step(step(scale(east,radius*pole(8)),axis,height*pole(14)),north,radius*pole(20));
            auto clamp=[](float x){return std::clamp(x,0.f,1.f);};
            float angle=clamp(.5f+.337f*n.y/std::sqrt(.036f+dot3(n,n)));
            float pigment=pole(26);
            float open=clamp(.184f+.163f*angle+.604f*(factor(0,255)/255.f)+.109f*pigment);
            float scatter=clamp(.246f+.194f*angle+.337f*hue+.411f*pigment);
            hit={near,alpha,center,{n,open*sky,scatter}};
            return alpha;
        }
    };
    static uint32_t encode(float* sigma,Vec a,Vec b){
        float mean=.25f*(sigma[0]+sigma[1]+sigma[2]+sigma[3]);
        float c=.5f*(sigma[0]-sigma[2]),h=.5f*(sigma[1]-sigma[3]);
        auto term=[&](float x,float y,float p,float q){
            return c*(x*p-y*q)+h*(x*q+y*p);
        };
        auto r=[&](float x,float y){
            return uint32_t(std::clamp(.5f+128.f*(mean+term(x,y,x,y)),0.f,127.f));
        };
        auto d=[&](float x,float y,float p,float q,float s){
            return uint32_t(std::clamp(s+.5f+s*4.f*term(x,y,p,q),0.f,2.f*s-1.f));
        };
        return r(a.x,b.x)|(r(a.y,b.y)<<7)|(r(a.z,b.z)<<14)|
               (d(a.x,b.x,a.y,b.y,8.f)<<21)|(d(a.y,b.y,a.z,b.z,8.f)<<25)|
               (d(a.x,b.x,a.z,b.z,4.f)<<29);
    }
    // Both the angular field and the resolved cluster start with
    // the same ordered terminal poses and parent joints.
    struct Anatomy {
        static constexpr Vec up{0,1,0};
        Vec axis,north,east,center;
        float width,height;
        Atom atoms[89];
        int tips=0;
        Vec tip[88];
        Vec world(Vec p)const{
            return step(step(scale(east,width*p.x),axis,height*p.y),north,width*p.z);
        }
        Vec project(Vec p)const{
            return {dot3(east,p)/width,dot3(axis,p)/height,dot3(north,p)/width};
        }
        void grow(int form,uint32_t slot,uint8_t family=0,float dilation=1.f){
            const auto& tree=Scaffold::model(form,slot,family);
            bool pine=(form&3)==0;
            float spread=meanSpread*Scaffold::breadth(form,family)*dilation;
            float load=.12f;
            float span=spread*(1.f+(pine?-.157f:.183f)*load);
            constexpr Vec bend{1,0,0};
            axis=unit(step(up,bend,pine?.0141f:.1175f));
            north=unit(cross3(axis,bend));east=cross3(north,axis);
            center=scale(axis,CrownForms::rise(form)+offset(form));
            width=spread*outlines[form]*CrownForms::width(form);
            height=outlines[form]*CrownForms::span(form);
            auto plant=[&](Vec v,Vec dir,float r,float l,uint32_t code,Vec heading,int tip,float hue){
                auto pose=Garden::terminalPose(dir,.5f,form,code,heading,family);
                float width=.025f*(1.66f/r+.74f/l)+.112f;
                atoms[tips++]={v,scale(pose.east,1.f/r),scale(pose.north,1.f/r),scale(dir,1.f/l),
                               pose.shape->values,pose.shape->directions,std::max(l,r),1.f/(.069f+.817f*width),r,l,
                               1.f-crownSky+crownSky*tree.aperture(tip).sky(tree.skyArea),hue};
            };
            auto neck=[&](float t){
                float a=pine?.004f:.008f,b=pine?.017f:.045f,c=pine?.013f:.109f;
                return t<.313f?a*t/.313f:t<.603f?a+(b-a)*((t-.313f)/.29f):
                       b+(c-b)*((t-.603f)/.319f);
            };
            for(int i=0;i<tree.count;i++){
                const auto& a=tree.links[i];
                Vec parent=a.parent<0?Vec{neck(a.neck),a.neck,0}:tip[a.parent];
                Vec base=a.parent<0?Vec{0,a.neck,0}:tree.links[a.parent].p;
                Vec delta=diff(a.p,base);
                tip[i]=step(step(step(parent,bend,delta.x*span),north,delta.z*span),up,delta.y);
                if(!a.size)continue;
                Vec bearing=step(scale(bend,a.p.x),north,a.p.z);
                Vec dir=unit(step(up,bearing,a.tilt));
                float r=spread*a.size*(1.f-.161f*load);
                uint32_t code=Scaffold::branch(a,slot)&7u;
                plant(tip[i],dir,r*Garden::terminalSpan(family),r*a.aspect*(1.f-.231f*load),code,bearing,i,.3305f+.339f*a.tint);
            }
            Vec leader={pine?.013f:.109f,.922f+Arboretum::apex(form),0};
            plant(leader,up,spread*Arboretum::tuft(form),spread*Arboretum::plumb(form),slot^0x23711u,bend,tree.count,.5f);
        }
    };
    // The projected area is an integral of the same translucent shoots
    // encountered on the path through a crown. Accumulate clear fractions
    // per column before integrating. Overlapping tips do not count twice.
    template<int N,class Emit=std::nullptr_t> static double tissueArea(const Anatomy& frame,Vec x,Vec y,Vec d,Emit emit=nullptr){
        if(!frame.tips)return 0.;
        struct Box {float left,right,bottom,top;};
        Box bounds[sizeof(frame.atoms)/sizeof(*frame.atoms)];
        float x0=1.e10f,y0=x0,x1=-x0,y1=-x0;
        for(int k=0;k<frame.tips;k++){
            const auto& a=frame.atoms[k];
            const float u=dot3(a.center,x),v=dot3(a.center,y);
            auto extent=[&](Vec n){
                const float along=dot3(n,a.axis)*a.height;
                return std::sqrt(std::max(0.f,a.radius*a.radius+
                    (a.height*a.height-a.radius*a.radius)*along*along));
            };
            const float w=extent(x),h=extent(y);
            bounds[k]={u-w,u+w,v-h,v+h};
            x0=std::min(x0,u-w);x1=std::max(x1,u+w);
            y0=std::min(y0,v-h);y1=std::max(y1,v+h);
        }
        if(!(x1>x0&&y1>y0))return 0.;
        const float dx=(x1-x0)/N,dy=(y1-y0)/N;
        alignas(64) float clear[N*N];
        std::fill_n(clear,N*N,1.f);
        for(int k=0;k<frame.tips;k++){
            const auto& a=frame.atoms[k];const auto b=bounds[k];
            const int left=std::max(0,int((b.left-x0)/dx)),right=std::min(N,int((b.right-x0)/dx)+1);
            const int bottom=std::max(0,int((b.bottom-y0)/dy)),top=std::min(N,int((b.top-y0)/dy)+1);
            for(int j=bottom;j<top;j++){
                Vec row=diff(scale(y,y0+dy*(j+.5f)),a.center);
                for(int i=left;i<right;i++){
                    auto q=a.local(step(row,x,x0+dx*(i+.5f)));
                    Encounter hit;
                    clear[j*N+i]*=1.f-a.trace(q,d,hit);
                }
            }
        }
        if constexpr(!std::is_same_v<Emit,std::nullptr_t>)emit(x0,y0,dx,dy,clear);
        double projected=0.;
        for(auto t:clear)projected+=1.-t;
        return projected*double(dx)*dy;
    }
    template<int N> static void aperture(const Anatomy& tree,double& zenith,double& lateral){
        zenith=tissueArea<N>(tree,tree.east,tree.north,tree.axis);
        lateral=.5*(tissueArea<N>(tree,tree.north,tree.axis,tree.east)+
                    tissueArea<N>(tree,tree.east,tree.axis,tree.north));
    }
    static void generate(Sprays::Brick& field,int form,uint32_t code,uint8_t family=0){
        uint32_t slot=code%perKind;
        field.memory.reset(new Sprays::Brick::Slab);
        auto* storage=field.memory->words;
        field.values=storage;
        field.memoryLight.reset(new Sprays::Brick::Aperture);
        auto* light=field.memoryLight->words;
        field.directions=light;
        Anatomy frame;
        frame.grow(form,slot,family);
        Vec axis=frame.axis,north=frame.north,east=frame.east,center=frame.center,up=frame.up;
        float width=frame.width,height=frame.height;
        auto world=[&](Vec p){return frame.world(p);};
        const auto* atoms=frame.atoms;
        int tips=frame.tips;
        float dark=Sprays::dark[form&3].y;
        float intercept=dark/(Sprays::bright[form&3].y-dark);
        // A tangent circle at radius r occupies r dr on the sensor
        // and r^2 dr in this volume. Weight its visible area by 1/r
        // when reducing per-shoot observations to a tree profile.
        struct CellPower {float weight,mean,second;};
        auto spectrum=std::unique_ptr<CellPower[]>(new CellPower[side*plane]());
        // Every detector ray in the tree metric passes its closest
        // point normal to its own direction. Parameterize that tangent
        // circle in four axes. Its zeroth and second harmonics form a
        // symmetric tensor, continuous through the azimuth seam.
        for(int z=0;z<side;z++)for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int k=x+y*side+z*plane;
            Vec s={x*stepSize-1.f,y*stepSize-1.f,z*stepSize-1.f};
            float r2=dot3(s,s);
            constexpr uint32_t empty=0x4888u|(8u<<16)|(32u<<20)|(32u<<26);
            light[k]=empty;
            if(r2>=1.f){
                storage[k]=(8u<<21)|(8u<<25)|(4u<<29);
                continue;
            }
            Vec p=add(center,world(s));
            Vec out=scale(s,1.f/std::sqrt(std::max(.0001f,r2)));
            Vec u=unit(cross3(out,std::abs(out.y)>.92f?Vec{1,0,0}:up));
            Vec v=cross3(out,u);
            Vec a=world(u),b=world(v);
            Vec ray[4]={a,scale(add(a,b),.7071067812f),b,scale(diff(b,a),.7071067812f)};
            float transmission[4]={1.f,1.f,1.f,1.f};
            Encounter rays[4][Scaffold::bunches];
            int counts[4]{};
            // Every direction lies in the same tangent plane. A
            // terminal wholly outside that slab misses every chord.
            Vec pole=unit(step(step(scale(east,out.x/width),axis,out.y/height),north,out.z/width));
            for(int j=0;j<tips;j++){
                const auto& atom=atoms[j];
                Vec shift=diff(p,atom.center);
                if(std::abs(dot3(shift,pole))>=atom.gain)continue;
                Vec local=atom.local(shift);
                for(int i=0;i<4;i++){
                    Encounter hit;
                    float cover=atom.trace(local,ray[i],hit);
                    if(cover<=0.f)continue;
                    int at=counts[i]++;
                    while(at&&rays[i][at-1].t>hit.t){
                        rays[i][at]=rays[i][at-1];
                        --at;
                    }
                    rays[i][at]=hit;
                    transmission[i]*=1.f-cover;
                }
            }
            for(auto& d:transmission)d=1.f-d;
            storage[k]=encode(transmission,u,v);
            // Average both directions of each chord in first-contact
            // order. Layers hidden at one end may carry the entire
            // conditional response from the other end.
            Aggregate response{};
            Vec midpoint{};
            float recession=0.f,greenPower=0.f,sum2=0.f;
            const Vec direction[4]={u,scale(add(u,v),.7071067812f),v,scale(diff(v,u),.7071067812f)};
            float total=0.f;
            for(int i=0;i<4;i++)for(int sign:{1,-1}){
                float open=1.f,first=0.f;
                for(int j=0;j<counts[i];j++){
                    const auto& hit=rays[i][sign>0?j:counts[i]-1-j];
                    float w=open*hit.area;
                    const auto& t=hit.tissue;
                    response.add(t,w);
                    // Leaf colours are amplitudes. Preserve the second
                    // moment conditioned on visible sky rather than
                    // squaring a mean colour after the projection.
                    float g=t.age+intercept;
                    float y=t.sky*g*g;
                    greenPower+=w*y;
                    sum2+=w*y*y;
                    // The stored pole length already encodes the
                    // anisotropic share. Restore the isotropic part of
                    // its second moment before the next projection.
                    float delta=w*std::max(0.f,1.f-dot3(t.n,t.n))*(1.f/3.f);
                    response.x.x+=delta;
                    response.y.y+=delta;
                    response.z.z+=delta;
                    first+=w*(sign*hit.t-hit.offset);
                    total+=w;
                    open-=w;
                }
                // A reversed chord sees the same centre displacement
                // with opposite sign, plus the same mean recession.
                // Keep the first odd harmonic of the former and the
                // zeroth even harmonic of the latter.
                midpoint=step(midpoint,direction[i],float(sign)*first);
                recession-=first;
            }
            if(total<.001f)continue;
            float inv=1.f/total;
            Vec n=response.pole(inv);
            float dye=std::sqrt(greenPower/std::max(.000001f,response.sky))-intercept;
            spectrum[k]={total/std::sqrt(std::max(.0001f,r2)),greenPower*inv,sum2*inv};
            midpoint=scale(midpoint,2.f*inv);
            recession*=inv;
            auto shift=[](float v){return uint32_t(std::clamp(8.5f+8.f*v,0.f,15.f));};
            auto cap=[](float v){return uint32_t(std::clamp(15.f*v+.5f,0.f,15.f));};
            auto channel=[](float v){return uint32_t(std::clamp(63.f*v+.5f,0.f,63.f));};
            light[k]=shift(midpoint.x)|(shift(midpoint.y)<<4)|(shift(midpoint.z)<<8)|
                     (cap(recession)<<12)|(shift(dot3(n,axis))<<16)|
                     (channel(response.sky*inv)<<20)|(channel(dye)<<26);
        }
        // Integrate the same linear tetrahedra used at runtime. Over
        // a uniform tetrahedron E[ui uj uk] is prod(multiplicities!)
        // divided by 120. With one factor the angular aperture, this
        // gives both moments of the *visible* tissue energy. Recover
        // the contrast lost first in marginalizing through a chord,
        // then in the interpolation, without inventing any noise.
        double wt=0,one=0,two=0,raw=0,raw2=0;
        auto simplex=[&](int a,int b,int c,int d){
            auto u=spectrum[a],v=spectrum[b],w=spectrum[c],p=spectrum[d];
            float T=u.weight+v.weight+w.weight+p.weight;
            if(T==0.f)return;
            float S=u.mean+v.mean+w.mean+p.mean;
            float V=u.mean*u.mean+v.mean*v.mean+w.mean*w.mean+p.mean*p.mean;
            float h=u.weight*u.mean+v.weight*v.mean+w.weight*w.mean+p.weight*p.mean;
            float k=u.weight*u.mean*u.mean+v.weight*v.mean*v.mean+
                    w.weight*w.mean*w.mean+p.weight*p.mean*p.mean;
            wt+=T;
            one+=(T*S+h)/5.f;
            two+=(T*(S*S+V)+2.f*(S*h+k))/30.f;
            raw+=h;
            raw2+=u.weight*u.second+v.weight*v.second+w.weight*w.second+p.weight*p.second;
        };
        for(int z=0;z<side-1;z++)for(int y=0;y<side-1;y++)for(int x=0;x<side-1;x++){
            int a=x+side*y+plane*z,b=a+1,c=a+side,d=a+plane,e=b+side,f=b+plane,g=c+plane,h=e+plane;
            simplex(a,b,e,h);simplex(a,b,f,h);simplex(a,c,e,h);
            simplex(a,c,g,h);simplex(a,d,f,h);simplex(a,d,g,h);
        }
        if(!(wt>0))return;
        float centerPower=float(raw/wt),blur=float(one/wt);
        double v=std::max(0.,two/wt-double(blur)*blur);
        double reference=std::max(0.,raw2/wt-double(centerPower)*centerPower);
        float contrast=float(std::sqrt((reference+1.e-7)/(v+1.e-7)));
        for(int k=0;k<side*plane;k++)if(spectrum[k].weight>0.f){
            // Reflectance and opening are both bounded by the same
            // living-tissue endpoints as the branch shader. Carry any
            // residual power into the coincident aperture.
            float y=std::max(.000001f,centerPower+(spectrum[k].mean-blur)*contrast);
            float sky=float((light[k]>>20)&63)*(1.f/63.f);
            float dye=std::clamp(std::sqrt(y/std::max(.0001f,sky))-intercept,0.f,1.f);
            float t=intercept+dye;
            auto bits=[](float x){return uint32_t(std::clamp(63.f*x+.5f,0.f,63.f));};
            light[k]=(light[k]&0xfffffu)|(bits(y/(t*t))<<20)|(bits(dye)<<26);
        }
    }
    static const Sprays::Brick* pick(int species,uint32_t code,uint8_t family=0){
        // The voxel and the living crown must share the same terminals.
        // Generated once from this build, including the individual growth seed.
        const int slot=Scaffold::modelIndex(species,code,family);
        static Sprays::Brick grid[Scaffold::models];
        static std::once_flag done[Scaffold::models];
        std::call_once(done[slot],[&](){
            generate(grid[slot],species,code%perKind,family);
        });
        return grid+slot;
    }
    // First and second volume moments of the terminal population in
    // normalized tree space. Include the top leader and finite bud sizes.
    // The branch model already measures each terminal's obstructed
    // sky and its directional stellar visibility. A whole crown retains
    // their mean, two polar components and one spatial gradient per
    // component. The fit belongs to its inherited habit, independent of
    // the camera, selected stars, season, or wind phase.
    struct SolarGradient {
        float offset=0.f;
        Vec slope{};
        SolarGradient project(Vec x,Vec y,Vec z,float r,float h,float gain)const{
            Vec t=step(step(scale(x,slope.x/r),y,slope.y/h),z,slope.z/r);
            return {offset,scale(t,gain)};
        }
        F at(V point)const{
            // Both apertures end at one, and crownSky and crownStar bound
            // them from below, before blade filtering.
            return lo(1.f/(1.f-crownSky),hi(1.f-crownStar,offset+dot(point,V(slope))));
        }
    };
    struct SunStudy {
        SolarGradient mean,polar,x,y,z;
        SolarGradient evaluate(Vec s)const{
            float k=s.y*s.y;
            float a=mean.offset+k*polar.offset+s.x*x.offset+s.y*y.offset+s.z*z.offset;
            Vec b=step(step(step(step(mean.slope,polar.slope,k),x.slope,s.x),y.slope,s.y),z.slope,s.z);
            return {a,b};
        }
        void integrate(int form,uint32_t code,uint8_t family){
            const auto& tree=Scaffold::model(form,code,family);
            const float wide=.955f*Scaffold::breadth(form,family);
            float matrix[4][9]{};
            auto integrate=[&](int tip,Vec p,float r,float h){
                const auto& a=tree.aperture(tip);
                float diffuse=1.f-crownSky+crownSky*a.sky(tree.skyArea);
                auto opening=[&](float x,float y,float z){
                    return (1.f-crownStar+crownStar*a.direct({x,y,z},y?tree.topArea:tree.sideArea))/diffuse;
                };
                float xp=opening(1,0,0),xn=opening(-1,0,0);
                float yp=opening(0,1,0),yn=opening(0,-1,0);
                float zp=opening(0,0,1),zn=opening(0,0,-1);
                float mean=.25f*(xp+xn+zp+zn);
                float l=CrownForms::span(form),w=CrownForms::width(form);
                float point[9]={1.f,p.x/w,(p.y-rise(form)-offset(form))/l,p.z/w,
                                mean,.5f*(yp+yn)-mean,.5f*(xp-xn),.5f*(yp-yn),.5f*(zp-zn)};
                float mass=r*(r+h);
                for(int i=0;i<4;i++)for(int j=0;j<9;j++)matrix[i][j]+=mass*point[i]*point[j];
                // Second central moments of the finite terminal, not a
                // point bud. Even an axisymmetric leader has extent.
                matrix[1][1]+=.2f*mass*r*r/(w*w);
                matrix[2][2]+=.2f*mass*h*h*wide*wide/(l*l);
                matrix[3][3]+=.2f*mass*r*r/(w*w);
            };
            for(int j=0;j<tree.count;j++){
                const auto& link=tree.links[j];
                if(link.size>0.f)integrate(j,link.p,link.size*Garden::terminalSpan(family),link.size*link.aspect);
            }
            integrate(tree.count,{0,.922f+Arboretum::apex(form),0},Arboretum::tuft(form),Arboretum::plumb(form));
            // Positive definite from the finite-size contribution.
            for(int j=0;j<4;j++){
                float inv=1.f/matrix[j][j];
                for(int k=j+1;k<9;k++)matrix[j][k]*=inv;
                for(int i=0;i<4;i++)if(i!=j){
                    float coeff=matrix[i][j];
                    for(int k=j+1;k<9;k++)matrix[i][k]-=coeff*matrix[j][k];
                }
            }
            auto extract=[&](int k){
                return SolarGradient{matrix[0][k],{matrix[1][k],matrix[2][k],matrix[3][k]}};
            };
            mean=extract(4);polar=extract(5);x=extract(6);y=extract(7);z=extract(8);
        }
    };
    struct Mass {
        float x,y,z,r,h;
        SunStudy sky{};
        float topOpacity=0,edgeOpacity=0;
        float reach=0.f,width=0.f;
        footprint::Silhouette<32> profile;
        void sections(const Anatomy& frame,int form,uint8_t family,double& top,double& edge){
            width=meanSpread*Scaffold::breadth(form,family);
            auto world=[&](Vec p){return step(step(scale(frame.east,p.x),frame.axis,p.y),frame.north,p.z);};
            const Vec origin=world({x*width,y+rise(form),z*width});
            reach=0.f;
            for(int i=0;i<frame.tips;i++){
                const auto& t=frame.atoms[i];
                auto p=diff(t.center,origin);
                reach=std::max(reach,std::sqrt(dot3(p,p))+std::max(t.radius,t.height));
            }
            int image=0;
            double measures[3]{};
            profile.build([&](Vec u,Vec v,Vec w,const auto& store){
                auto a=world(u),b=world(v);
                double projected=tissueArea<64>(frame,a,b,world(w),[&](float x0,float y0,float dx,float dy,const float* clear){
                    store(x0-dot3(origin,a),y0-dot3(origin,b),64*dx,64*dy,
                          [&](unsigned i,unsigned j){
                              auto s=clear+128*j+2*i;
                              return 1.-.25*((double(s[0])+s[1])+(double(s[64])+s[65]));
                          });
                });
                if(image<3)measures[image++]=projected;
            });
            reach=std::max(reach,profile.extent());
            top=measures[1];edge=.5*(measures[0]+measures[2]);
        }
        void project(const Anatomy& frame,int form,uint8_t family){
            double top,edge;
            sections(frame,form,family,top,edge);
            constexpr double pi=3.141592653589793;
            const double radius=meanSpread*Scaffold::breadth(form,family)*r*radial(form);
            const double height=h*axial(form);
            topOpacity=radius>0.?float(top/(pi*radius*radius)):0.f;
            edgeOpacity=radius>0.&&height>0.?float(edge/(pi*radius*height)):0.f;
        }
    };
    static const Mass& moments(int species,uint32_t code,uint8_t family=0){
        int slot=Scaffold::modelIndex(species,code,family);
        static Mass groups[Scaffold::models];
        static std::once_flag done[Scaffold::models];
        std::call_once(done[slot],[&](){
            const auto& tree=Scaffold::model(species,code,family);
            const float wide=Scaffold::breadth(species,family);
            float x=0,y=0,z=0,r2=0,l2=0,all=0;
            auto add=[&](Vec p,float r,float l){
                float w=r*(r*.54f+l*(.46f/wide));
                x+=p.x*w;y+=p.y*w;z+=p.z*w;
                r2+=(p.x*p.x+p.z*p.z+.456f*r*r)*w;
                l2+=(p.y*p.y+.228f*l*l)*w;
                all+=w;
            };
            for(int i=0;i<tree.count;i++){
                const auto& a=tree.links[i];
                if(a.size>0)add(a.p,a.size*Garden::terminalSpan(family),a.size*wide*a.aspect);
            }
            add({0,.922f+Arboretum::apex(species),0},Arboretum::tuft(species),wide*Arboretum::plumb(species));
            x/=all;y/=all;z/=all;
            float width=std::sqrt(std::max(.024f,2.52f*(r2/all-x*x-z*z)));
            float thick=std::sqrt(std::max(.003f,5.04f*(l2/all-y*y)));
            groups[slot]={x,y-rise(species),z,width,thick};
            groups[slot].sky.integrate(species,code,family);
            Anatomy frame;
            frame.grow(species,code%perKind,family);
            groups[slot].project(frame,species,family);
        });
        return groups[slot];
    }
    // Intermediate crowns keep the joints of the same living tree.
    // Quantise only distance through a stem, in three local directions.
    // Every section is a projection of actual terminal intersections,
    // with an independent translucent area and visible tissue moment.
    struct Boughs:Sprays::Sections<45,15,4,true>{
        static Vec restore(Vec p,int axis){return turn(p,axis==0?0:3-axis);}
        // The size of an individual terminal in all three dimensions
        // follows the horizontal spread of its host. The height of its
        // supporting joint still follows the trunk. Keep both lengths.
        float aspect=1.f,stretch=1.f;
        int form=0;
        uint32_t habit=0;
        uint8_t tissue=0;
        mutable std::once_flag taller,shorter;
        mutable std::unique_ptr<Boughs> wide,narrow;
        const Boughs* above=nullptr;
        void grow(int species,uint32_t slot,uint8_t family,float dilation=1.f){
            Anatomy frame;
            form=species;habit=slot;tissue=family;
            frame.grow(form,habit,tissue,dilation);
            aspect=frame.width/frame.height;
            // Adjust the chart to include the protruding leaf tips.
            for(int i=0;i<frame.tips;i++){
                const auto& a=frame.atoms[i];
                float y=std::abs(dot3(frame.axis,diff(a.center,frame.center)));
                stretch=std::max(stretch,(y+a.gain)/(frame.height*spacing*(.5f*(extent-3))));
            }
            frame.height*=stretch;
            signal.assign(extent+2,0u);
            std::vector<Layer> density(total);
            std::vector<uint32_t> encoded(total);
            constexpr float origin=.5f*(extent-1);
            constexpr float gain=1.f/spacing;
            auto bin=[](float v){return std::clamp(int(origin+gain*v+.5f),1,extent-2);};
            for(int index=0;index<3;index++){
                auto& plan=course[index];
                std::fill(density.begin(),density.end(),Layer{});
                // Cluster terminal mass along the optical axis. Keep the
                // empty channels between the major groups of laterals.
                float histogram[Course::bins]={};
                const auto map=[&](Vec p){return turn(frame.project(diff(p,frame.center)),index);};
                Vec unit=turn(Vec{frame.width,frame.height,frame.width},index);
                Vec direction=frame.world(restore({0,0,1},index));
                for(int i=0;i<frame.tips;i++){
                    const auto& a=frame.atoms[i];
                    float z=map(a.center).z,spread=.32f*a.gain/unit.z;
                    float weight=a.radius*(a.radius+a.height);
                    histogram[Course::bin(z-spread)]+=.27f*weight;
                    histogram[Course::bin(z)]+=.46f*weight;
                    histogram[Course::bin(z+spread)]+=.27f*weight;
                }
                plan.reduce(histogram);
                // Multiple shoots can occupy the same interval. Keep
                // the mean of both orders through that interval, so
                // reflected energy cannot exceed the covered area.
                auto add=[&](int x,int y,float z,float cover,Vec pole,float dye,float sky,float wood){
                    int j=plan.slab[Course::bin(z)];
                    auto& cell=density[j*area+y*extent+x];
                    float balance=cover*(1.f-.5f*cell.mass),pass=1.f-.5f*cover;
                    cell.pole=step(scale(cell.pole,pass),pole,balance);
                    cell.sky=cell.sky*pass+sky*balance;
                    cell.age=cell.age*pass+dye*balance;
                    cell.bark=cell.bark*pass+wood*balance;
                    cell.mass+=(1.f-cell.mass)*cover;
                };
                for(int i=0;i<frame.tips;i++){
                    const auto& a=frame.atoms[i];
                    Vec p=map(a.center);
                    float dx=a.gain/unit.x,dy=a.gain/unit.y;
                    int first=bin(p.x-dx),last=bin(p.x+dx);
                    int bottom=bin(p.y-dy),top=bin(p.y+dy);
                    for(int y=bottom;y<=top;y++)for(int x=first;x<=last;x++){
                        Vec uv={(x-origin)*spacing,(y-origin)*spacing,0.f};
                        Vec from=step(frame.center,frame.world(restore(uv,index)),1.f);
                        Encounter hit;
                        if(!a.trace(a.local(diff(from,a.center)),direction,hit))continue;
                        const auto& t=hit.tissue;
                        // This pole describes a lamina plane. Orient
                        // it into a common hemisphere before reducing
                        // adjacent bins, including opposite sides.
                        Vec n={dot3(frame.east,t.n),dot3(frame.axis,t.n),dot3(frame.north,t.n)};
                        n=turn(n.y<0.f?scale(n,-1.f):n,index);
                        add(x,y,hit.t,hit.area,n,t.age-.5f,t.sky,0.f);
                    }
                }
                compact(index,density,encoded.data());
            }
            signal.shrink_to_fit();
            support=(std::sqrt(support)+.002f)*stretch;
        }
        // Build only the two scales enclosing this physical spread.
        // Entries describe a growth habit, independent of observer,
        // resolution and lighting. All occurrences reuse them.
        const Boughs* pair(float target)const{
            if(!(target>0.f&&std::isfinite(target)))target=aspect;
            auto* lower=this;
            float dilation=1.f;
            while(target<lower->aspect){
                dilation*=.5f;
                std::call_once(lower->shorter,[&]{
                    auto child=std::make_unique<Boughs>();
                    child->grow(form,habit,tissue,dilation);
                    child->above=lower;
                    lower->narrow=std::move(child);
                });
                lower=lower->narrow.get();
            }
            while(!lower->above){
                dilation*=2.f;
                std::call_once(lower->taller,[&]{
                    auto child=std::make_unique<Boughs>();
                    child->grow(form,habit,tissue,dilation);
                    lower->wide=std::move(child);
                });
                if(target<lower->wide->aspect)break;
                lower=lower->wide.get();
            }
            return lower;
        }
        const Boughs* upper()const{return above?above:wide.get();}
        void prepare()const{
            // The common octave on both sides of the measured habit.
            pair(aspect*.75f);
            pair(aspect);
        }
        Beam measure(V p,V q)const{
            if(stretch==1.f)return chord(p,q);
            float inv=1.f/stretch;
            p.y=p.y*inv;
            q.y=q.y*inv;
            F s=1.f/sqrtF(hi(1.e-12f,dot(q,q)));
            Beam v=chord(p,q*s);
            v.travel=v.travel*s;
            return v;
        }
        Beam exposed(V p,V q,float target)const{
            const Boughs* other=upper();
            const auto a=measure(p,q),b=other->measure(p,q);
            // Area first. A clear aperture contributes no bark, sky,
            // foreground displacement, or local pole to its neighbour.
            const float t=std::clamp((target-aspect)/(other->aspect-aspect),0.f,1.f);
            Beam out;
            out.mass=a.mass*(1.f-t)+b.mass*t;
            F w=(b.mass*t)/hi(1.e-7f,out.mass);
            out.pole=mix(a.pole,b.pole,w);
            out.sky=mix(a.sky,b.sky,w);
            out.age=mix(a.age,b.age,w);
            out.travel=mix(a.travel,b.travel,w);
            return out;
        }
    };
    static const Boughs* boughs(int species,uint32_t code,uint8_t family=0){
        static Boughs trees[Scaffold::models];
        static std::once_flag done[Scaffold::models];
        int slot=Scaffold::modelIndex(species,code,family);
        std::call_once(done[slot],[&](){trees[slot].grow(species,code%perKind,family);});
        return trees+slot;
    }
    struct Guide {
        const Sprays::Brick* field;
        Vec xdir,zdir,drift;
        float gain;
        Vec tint{},slope{};
        const Boughs* branches=nullptr;
        float detail=0.f;
    };
    struct Result { F opacity,offset;V normal; F open=0.f,scatter=0.f; };
    // The eye and a stellar ray integrate the same terminal field.
    template<bool stellar=false>
    static inline Result trace(const Guide& form,V p,V ray,V up,F path,F pixel,float r,float l){
        V xdir(form.xdir),zdir(form.zdir);
        auto chart=[&](V u){
            F y=dot(u,up)*l;
            u=u-V(form.drift)*y;
            return V(dot(u,xdir)*r,y,dot(u,zdir)*r);
        };
        V origin=chart(p),direction=chart(ray);
        F inv=1.f/sqrtF(hi(.00000000001f,dot(direction,direction)));
        V q=direction*inv;
        F along=dot(origin,q);
        V anchor=origin-q*along;
        Result branches{};
        if constexpr(!stellar){
            if(form.branches){
                auto shot=form.branches->exposed(anchor,q,l/r);
                V n=xdir*shot.pole.x+up*shot.pole.y+zdir*shot.pole.z;
                F first=lo(path,hi(-path,(shot.travel-along)*inv));
                branches={shot.mass,first,n,shot.sky,shot.age};
            }
        }
        auto cells=Sprays::locate(anchor);
        auto M=cells.sample(form.field->values);
        F normalTerm=M.diag(0)*sq(q.x)+M.diag(7)*sq(q.y)+M.diag(14)*sq(q.z);
        F crossTerm=M.coeff(21)*q.x*q.y+M.coeff(25)*q.y*q.z+
                    ((M.coeff(29)+4.f)*2.f)*q.x*q.z;
        F aperture=sat(.5f+(normalTerm+8.f*crossTerm)*(1.f/128.f));
        // A detector smaller than a clump can distinguish filled
        // shoots from empty gaps. Match the second moment measured
        // on actual shoots while its projected span remains resolved.
        F span=pixel*(.72f*r+.28f*l);
        F resolved=1.f/(1.f+sq(sq(6.6f*span)));
        F contact=sat(aperture+resolved*(aperture-.519f))*smooth(.001f,.088f,aperture);
        if constexpr(stellar)return {contact,0.f,V(0)};
        // Once the analytic outline has retired, a chord missing all
        // the leaves carries neither a colour nor a first-hit normal.
        // This is also true between the outline and the first boughs.
        if(form.gain==1.f&&!any((contact>0.f)|(branches.opacity>0.f)))return {};
        auto ink=cells.sample(form.field->directions);
        V pole(ink.coeff(0),ink.coeff(4),ink.coeff(8));
        F recession=(ink.coeff(12)+8.f)*(1.f/15.f);
        F position=dot(pole,q)*.125f-recession;
        F touch=lo(path,hi(-path,(position-along)*inv));
        V n=up*(ink.coeff(16)*.125f);
        if(form.branches)n=up*(absF(ink.coeff(16))*.125f);
        F open=(ink.tissue(20)*31.f+32.f)*(1.f/63.f);
        F scatter=(ink.tissue(26)*31.f+.5f)*(1.f/63.f);
        if constexpr(!stellar){
            // Mix only what is seen. Empty space admits the next
            // layer and cannot supply its own hue or foreground pole.
            if(form.branches){
                // The flat sections are exact along their own normal.
                // An oblique path is longer by sec(theta). Through the
                // two sides of an uncovered interval, let that extra
                // length interrogate the original angular volume.
                // This covers only the missing share of real tissue.
                F cosine=hi(absF(q.x),hi(absF(q.y),absF(q.z)));
                F extra=sat(2.f*(1.f/cosine-1.f));
                F missing=(1.f-branches.opacity)*extra;
                F a=contact*((1.f-form.detail)+form.detail*missing);
                F b=branches.opacity*form.detail;
                F t=b/hi(.00001f,a+b);
                return {a+b,mix(touch,branches.offset,t),mix(n,branches.normal,t),
                        mix(open,branches.open,t),mix(scatter,branches.scatter,t)};
            }
        }
        return {contact,touch,n,open,scatter};
    }
};
