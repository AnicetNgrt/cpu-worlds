#pragma once
// The wet upper boundary of a channel, subdivided along actual terrain
// samples. Vertices carry Lagrangian travel time and lateral position.
// Both coordinates are perspective correct, irrespective of the eye.
struct Current {
    struct Point {
        double x,y,z;
        D p;
        double wet=0;
    };
    struct Section {
        Vec up,tangent;
        float age,skin,bulk,speed,width,stress,alpha,heat,light,grade;
        float scale,phase,bands,pulse;
        float offset,epoch,largeOffset,largeEpoch,thickness;
        float immersion=0;
        int group=0;
    };
    struct Face {
        Vec a,b,c;
        float eps,low;
        Vec wet,plane;
        int left,right,bottom,top;
        int index,col;
        bool invert;
    };
    struct Tile {
        unsigned begin=0,count=0;
        float low=1.e30f;
    };
    static constexpr int dx=32,dy=16;
    int pitch=0;
    float lensCover=0;
    Vec screenX{},screenY{};
    std::vector<Face> faces;
    std::vector<Section> sections;
    std::vector<Tile> table;
    std::vector<unsigned> entries;
    Point project(const Camera& c,D p){
        return {p.scalar(point(c.right)), -p.scalar(point(c.up)),p.scalar(point(c.forward)),p};
    }
    void submit(const Camera& c,double lens,const Point& a,const Point& b,const Point& r,
                int stripe,int column,bool flip){
        // A fly-through crosses both sides of the radiating surface.
        // Measure the signed distance to its actual facing plane at
        // the eye. Fade unresolved liquid near the lens continuously
        // on both sides, even if this facet lies behind the camera.
        const auto& layer=sections[stripe];
        double margin=.042+std::max(layer.thickness,sections[stripe+1].thickness);
        double distanceLimit=margin*1.79;
        if(std::min({std::abs(a.z),std::abs(b.z),std::abs(r.z)})<distanceLimit+
           std::abs(a.z-b.z)+std::abs(a.z-r.z)){
            D up=point(layer.up);
            double det=(b.p-a.p).cross(r.p-a.p).scalar(up);
            if(std::abs(det)>1.e-14){
                double u=r.p.cross(a.p).scalar(up)/det;
                double v=a.p.cross(b.p).scalar(up)/det;
                double w=1.-u-v;
                if(u>=-1.e-9&&v>=-1.e-9&&w>=-1.e-9){
                    double blend=flip?w+v:u;
                    double depth=.042+layer.thickness+blend*(sections[stripe+1].thickness-layer.thickness);
                    double t=(a.p*w+b.p*u+r.p*v).scalar(up);
                    double wet=a.wet*w+b.wet*u+r.wet*v;
                    double fade=layer.alpha*smoothD((wet+.011)/.211);
                    double angular=smoothD(1.-std::abs(t)/(depth*1.79));
                    lensCover=std::max(lensCover,float(angular*fade));
                }
            }
        }
        double lo=std::min({a.z,b.z,r.z});
        if(std::max({a.z,b.z,r.z})<=0)return;
        int x0=0,x1=c.w,y0=0,y1=c.h;
        auto interval=[&](double u,double v,double w,int n,int& left,int& right){
            if(lo>0.){
                double x=u/a.z,y=v/b.z,z=w/r.z;
                double x0=.5*n+lens*std::min({x,y,z})-1.6;
                double x1=.5*n+lens*std::max({x,y,z})+1.6;
                if(x0>n||x1<0)return false;
                left=int(std::max(0.,x0));
                right=int(std::min(double(n),x1));
                return true;
            }
            double extent=(.5*n+2.)/lens;
            return std::min({u-a.z*extent,v-b.z*extent,w-r.z*extent})<=0&&
                   std::min({-u-a.z*extent,-v-b.z*extent,-w-r.z*extent})<=0;
        };
        if(!interval(a.x,b.x,r.x,c.w,x0,x1)||!interval(a.y,b.y,r.y,c.h,y0,y1))return;
        D x=b.p.cross(r.p),y=r.p.cross(a.p),z=a.p.cross(b.p);
        const D facing=(b.p-a.p).cross(r.p-a.p);
        double det=cloudcells::on()?facing.scalar(a.p):x.scalar(a.p);
        if(std::abs(det)<1.e-16)return;
        double inv=1./det;
        double span=std::max(.0001,std::max({a.z,b.z,r.z}));
        faces.push_back({(x*inv).single(),(y*inv).single(),(z*inv).single(),
                         float(-.000013/span),float(lo),{float(a.wet),float(b.wet-a.wet),float(r.wet-a.wet)},(facing*inv).single(),x0,x1,y0,y1,stripe,column,flip});
    }
    void flow(const Camera& c,double lens,const Source& s,double cell,D origin,
              double fade,double speed,double moisture,double light,beacons::Heat& radiation){
        if(s.heat<.191)return;
        auto river=Artery::get(s,cell);
        if(!river->count)return;
        double heat=s.heat;
        double full=fade*smoothD((s.heat-.191)/.277)*smoothD(s.strength/.443);
        if(full<.00014)return;
        size_t beginSections=sections.size();
        lensCover=0;
        int count=river->strips;
        constexpr int size=Artery::substeps*(Artery::maxStations-1)+1;
        unsigned char outside[size]{};
        // If both sections lie behind one of the same frustum planes
        // all ruled triangles joining them stay outside. Still evaluate
        // the centreline at every liquid light endpoint, including off
        // screen sources that can illuminate a nearby visible receiver.
        double xAngle=(c.w*.5+3.)/lens,yAngle=(c.h*.5+3.)/lens;
        double xNorm=std::sqrt(1.+xAngle*xAngle)*1.00001;
        double yNorm=std::sqrt(1.+yAngle*yAngle)*1.00001;
        for(int i=0;i<count;i++){
            const auto& a=river->sheets[i];
            auto center=project(c,origin+a.point+river->up*a.z);
            double radius=river->profile[i].extent;
            double x=center.z*xAngle+xNorm*radius;
            double y=center.z*yAngle+yNorm*radius;
            // The liquid near-plane test includes both ends of a
            // strip whose vertices may all lie behind the camera.
            double proximity=radius+2.71*(a.depth+.05)+river->step;
            if(center.p.scalar(center.p)<proximity*proximity)continue;
            outside[i]=int(center.x>x)|(int(center.x< -x)<<1)|(int(center.y>y)<<2)|
                    (int(center.y< -y)<<3)|(int(center.z< -1.00001*radius)<<4);
        }
        if(!faces.capacity()){faces.reserve(2336);sections.reserve(339);}
        double phase=sample01(s.seed+47);
        double average=river->sheets[count-1].s/std::max(.0001,river->sheets[count-1].age);
        double rate=2.19*average/river->radius;
        double bands=std::sqrt(1.+river->radius*river->radius/(1.537*1.537));
        // A long-running world must keep the roughness field moving
        // without quantizing centimetres away. Split the exact travel
        // into a short signed offset and the high bits of its lattice
        // coordinate. All octave periods are multiples of 1/64.
        double stamp=-c.preciseTime()*rate,stampFine=stamp*bands;
        double epoch=std::floor(stamp/64.+.5),epochFine=std::floor(stampFine/64.+.5);
        double hc=11.+3.017*std::sqrt(1.+speed*speed)+6.71*moisture;
        constexpr int edges=Artery::pieces;
        Point line[2][edges+1];
        D prev{};
        int last=0;
        for(int i=0;i<count;i++){
            bool draw=i&&!(outside[i]&outside[i-1]);
            bool nextStrip=i+1<count&&!(outside[i]&outside[i+1]);
            bool visible=draw||nextStrip;
            bool emitter=i%(2*Artery::substeps)==0||i==count-1;
            if(!visible&&!emitter)continue;
            const auto& a=river->sheets[i];
            auto& current=line[i&1];
            double phi=(a.age-c.preciseTime())*(rate*.1981)+phase*9.728;
            double swing=.711*std::sin(phi*2.147+phase)+.289*std::sin(phi*5.832+2.831*phase);
            double front=smoothD(i*.661/Artery::substeps)*smoothD((count-1-i)*.49/Artery::substeps);
            double toe=a.toe;
            double thickness=a.depth*(.712+.134*swing);
            double renew=.41+.59*std::abs(std::sin(.74*phi+.81*std::sin(1.71*phi)));
            double skin=Artery::equilibrium(a.bulk,a.age*renew+.29,hc);
            double bulk=a.bulk+14.2*swing;
            D along=a.along-river->up*a.grade;
            int stripe=int(sections.size())-1;
            if(visible)sections.push_back({river->up.single(),along.unit().single(),float(a.age),float(skin),float(bulk),
                float(a.speed),float(a.width),float(a.stretch),float(full),float(heat),float(light),float(a.grade),
                float(rate*bands),float(phase*78.23),float(bands),float(swing),
                float(stampFine-64.*epochFine),float(epochFine),float(stamp-64.*epoch),float(epoch),float(a.depth),0,int(beginSections)});
            int first=visible?0:edges/2,end=visible?edges:edges/2;
            for(int j=first;j<=end;j++){
                double q=2.*j/edges-1.;
                double bedform=river->profile[i].relief[j];
                double swell=.46*std::sin(phi*3.73+q*4.74)+.33*std::sin(phi*1.961-.847*q);
                double squeeze=.797+.179*bedform+.13*swell;
                double edge=front*smoothD((squeeze-std::abs(q))/.29);
                double y=a.z+thickness*(.912-.167*q*q+.143*swell+.121*bedform);
                double limit=a.bank[j]+thickness*(1.231+.121*bedform+.141*swell);
                y=std::min(y,limit);
                double bottom=a.bank[j]-.27*thickness;
                double h=bottom+edge*(y-bottom);
                D p=origin+a.point+a.side*(q*a.width*toe)+river->up*h;
                current[j]=project(c,p);
                current[j].wet=std::clamp((h-a.bank[j])/thickness,-1.,1.);
            }
            if(!i)prev=current[edges/2].p;
            if(i&&emitter){
                D next=current[edges/2].p;
                auto& center=river->sheets[(last+i)/2];last=i;
                auto watts=[](double t,double fill){
                    double x=1423./t-1.;
                    return D{std::exp(-15.55518*x),
                         .17294836*std::exp(-18.05512*x),.013087402*std::exp(-21.51248*x)}*fill;
                };
                double fresh=.149+.17*std::exp(-.311*a.age)+.067*swing+.158*std::min(1.,std::abs(a.stretch));
                D flux=(watts(bulk,fresh)+watts(skin,1.-fresh))*(5.913*full);
                double height=center.z+center.depth*.694;
                radiation.add(c,prev,next,river->up,center.width*.763,flux,
                              center.bank[0]-height,center.bank[edges]-height);
                prev=next;
            }
            if(draw){
                auto& prior=line[(i-1)&1];
                for(int j=0;j<edges;j++){
                    submit(c,lens,prior[j],current[j],prior[j+1],stripe,j,false);
                    submit(c,lens,current[j+1],prior[j+1],current[j],stripe,j,true);
                }
            }
        }
        if(lensCover>0)
            for(size_t i=beginSections;i<sections.size();i++)sections[i].immersion=lensCover;
    }
    void partition(const Camera& c){
        if(faces.empty())return;
        screenX=c.right;screenY=c.up;
        pitch=(c.w+dx-1)/dx;
        table.resize(pitch*((c.h+dy-1)/dy));
        auto visit=[&](const Face& f,auto process){
            for(int j=f.bottom/dy;j*dy<f.top;j++)
                for(int i=std::max(0,f.left-15)/dx;i*dx<f.right;i++)
                    process(table[j*pitch+i]);
        };
        unsigned cursor=0;
        for(auto& f:faces)visit(f,[&](Tile& t){++t.count;t.low=std::min(t.low,f.low);});
        for(auto& t:table){t.begin=cursor;cursor+=t.count;t.count=0;}
        entries.resize(cursor);
        for(unsigned j=0;j<faces.size();j++)visit(faces[j],[&](Tile& t){entries[t.begin+t.count++]=j;});
    }
    static F advected(V p,I turn,int periods){
        F x=floorF(p.x),y=floorF(p.y),z=floorF(p.z);
        F u=ease(p.x-x),v=ease(p.y-y),w=ease(p.z-z);
        constexpr int dx=501125321,dy=1136930381,dz=1720413743;
        I offset=addi(toI(x),muli(turn,periods));
        I base=addi(muli(offset,dx),ivec(0x6412b95f)),s=muli(toI(y),dy),r=muli(toI(z),dz);
        auto h=[](I q){q=muli(xori(q,shr(q,15)),0x27d4eb2d);return toF(q)*4.65661287e-10f;};
        auto row=[&](I q){I a=addi(base,q);return mix(h(a),h(addi(a,ivec(dx))),u);};
        auto plane=[&](I q){I b=addi(q,s);return mix(row(b),row(addi(b,ivec(dy))),v);};
        return mix(plane(r),plane(addi(r,ivec(dz))),w);
    }
    static int lit_(){static const int on=[]{const char* v="1";return v?std::atoi(v):0;}();return on;}
    [[gnu::noinline]] void draw(const Frame& f,int x,int y,V d,F pixel,V& color,F& depth,F time,bool second=false,F ignore=-1.f)const{
        if(!pitch)return;
        const auto& tile=table[(y/dy)*pitch+x/dx];
        if(!tile.count)return;
        F dist=depth*1.e6f;
        if(!any(dist>tile.low))return;
        F age=0,skin=1200,bulk=1430,speed=1,width=1,stress=0;
        F fade=0,heat=0,light=0,scale=1,phase=0,across=0,bands=1,apron=0,pulse=0;
        F shift=0,era=0,macroShift=0,macroEra=0;
        F ageX=0,ageY=0,bankX=0,bankY=0;
        F group=-1,behind=0;
        V up(0,1,0),flow(1,0,0);
        for(unsigned l=tile.begin;l<tile.begin+tile.count;l++){
            const auto& f=faces[entries[l]];
            if(x>=f.right||x+int(sizeof(F)/4)<=f.left||y<f.bottom||y>=f.top||!any(dist>f.low))continue;
            F a=dot(d,V(f.a)),b=dot(d,V(f.b)),c=dot(d,V(f.c));
            auto inside=(a>f.eps)&(b>f.eps)&(c>f.eps);
            if(!any(inside))continue;
            F t=1.f/hi(1.e-12f,cloudcells::on()?dot(d,V(f.plane)):a+b+c);
            F wet=f.wet.x+t*(f.wet.y*b+f.wet.z*c);
            auto first=inside&(t<dist)&(wet>-.127f);
            if(second)first=first&(absF(F(float(sections[f.index].group))-ignore)>.5f);
            if(!any(first))continue;
            dist=sel(first,t,dist);
            auto& p=sections[f.index];
            group=sel(first,float(p.group),group);
            behind=sel(first,p.immersion,behind);
            auto& q=sections[f.index+1];
            F u=sat(f.invert?1-b*t:b*t);
            F v=float(f.col)+(f.invert?1-c*t:c*t);
            // Analytic derivatives of perspective-correct barycentrics.
            // Translating the unit ray by a tangent pixel step gives
            // du = t*(B - (A+B+C)*u). The radial normalization cancels.
            auto diff=[&](Vec axis,F& du,F& dv){
                auto project=[&](Vec v){return axis.x*v.x+axis.y*v.y+axis.z*v.z;};
                float bx=project(f.b),cx=project(f.c),sum=project(f.a)+bx+cx;
                F dt=t*(f.invert?-1.f:1.f);
                du=sel(first,dt*(q.age-p.age)*(bx-sum*b*t),du);
                dv=sel(first,dt*(2.f/Artery::pieces)*(cx-sum*c*t),dv);
            };
            diff(screenX,ageX,bankX);diff(screenY,ageY,bankY);
            across=sel(first,v*(2.f/Artery::pieces)-1,across);
            auto copy=[&](F& out,float a,float b){out=sel(first,mix(F(a),F(b),u),out);};
            copy(age,p.age,q.age);copy(skin,p.skin,q.skin);
            copy(bulk,p.bulk,q.bulk);copy(speed,p.speed,q.speed);
            copy(width,p.width,q.width);copy(stress,p.stress,q.stress);
            copy(pulse,p.pulse,q.pulse);
            // The navigation surface follows the solid bed. A lens
            // intersecting the liquid must not swap hemispheres in a
            // single sample. Integrate its finite near cutoff.
            F height=mix(F(p.thickness),F(q.thickness),u);
            F attenuation=smooth(0.21f,0.65f,t/(.036f+height));
            if(p.immersion>0)attenuation=attenuation*(1.f-p.immersion*
                smooth(16.0f,8.0f,t/(.036f+height)));
            F coverage=smooth(-.127f,.18f,wet)*attenuation;
            fade=sel(first,p.alpha*coverage,fade);heat=sel(first,p.heat,heat);
            apron=sel(first,smooth(.49f,-.076f,wet),apron);
            bands=sel(first,p.bands,bands);
            shift=sel(first,p.offset,shift);era=sel(first,p.epoch,era);
            macroShift=sel(first,p.largeOffset,macroShift);macroEra=sel(first,p.largeEpoch,macroEra);
            light=sel(first,p.light,light);scale=sel(first,p.scale,scale);
            phase=sel(first,p.phase,phase);up=sel(first,V(p.up),up);
            flow=sel(first,mix(V(p.tangent),V(q.tangent),u),flow);
        }
        if(!second&&any(behind>0)){
            // At a near crossing the interrupted sheet must uncover
            // another active flow behind it, not just the solid bed.
            V backdrop=color;
            F limit=depth;
            draw(f,x,y,d,pixel,backdrop,limit,time,true,group);
            F reveal=smooth(0.f,.127f,behind);
            color=sel(reveal>.9999999f,backdrop,mix(color,backdrop,reveal));
            depth=sel(reveal>.9999999f,limit,mix(depth,limit,reveal));
        }
        if(!any(fade>0))return;
        V along=norm(flow),side=norm(cross(up,flow)),n=norm(cross(along,side));
        // Material labels are transported by measured flight time. The
        // plug travels together, the margins develop a delayed return.
        F r=sel(fade>0,dist,1.f);
        F mip=r*pixel/hi(.164f,absF(dot(d,n)));
        F baseRate=scale;
        F centre=age*baseRate;
        F shear=pow4(across)*(.146f*centre/(1+.056f*centre));
        F centreTravel=centre+shift+shear;
        I epoch=toI(era),coarse=toI(macroEra);
        F natural=mip*hi(baseRate/speed,2.38f*bands/width);
        F scaleX=pixel*baseRate,scaleY=pixel*bands*2.38f;
        F dx=ageX*scaleX,dy=ageY*scaleX;
        F ex=bankX*scaleY,ey=bankY*scaleY;
        F shutter=baseRate*.0083333333f;
        F cxx=sq(dx)+sq(dy)+sq(shutter);
        F cyy=sq(ex)+sq(ey);
        F cxy=dx*ex+dy*ey;
        F gap=sqrtF(sq(cxx-cyy)+4*sq(cxy));
        F major=lo(1.91f,sqrtF(.5f*(cxx+cyy+gap)));
        F minor=lo(1.91f,sqrtF(hi(0,.5f*(cxx+cyy-gap))));
        F vx=sqrtF(sat(.5f*(1+(cxx-cyy)/hi(1.e-15f,gap))));
        F vy=sqrtF(sat(1-vx*vx))*sel(cxy<0,-1.f,1.f);
        // A 1/120 s shutter contributes to the axial covariance. A
        // uniform footprint has variance 1/12. The two outer nodes
        // with weight 1/3 at +/-sqrt(gap/8) recover that anisotropy.
        F cone=hi(lo(natural,.004f),.527f*minor+.152f*major);
        F radius=lo(.27f,sqrtF(gap)*.35355339059f);
        // The skin is the crust of the field, broken by the same cracks: at the rim whole plates are missing, and the melt shows red through the seams.
        F seam_=0,rim_=0;
        if(lit_()){
            const V at=d*dist;F grain_=0;const auto big=mineral::fracture(f,at,mip,9,0x5ea1c3d7u,grain_),plate_=mineral::fracture(f,at,mip,10,0x2c7b91e3u,grain_),bit=mineral::fracture(f,at,mip,11,0x1d3f7a5bu,grain_);
            rim_=sat(apron);const F gone=smooth(.30f,.62f,rim_+.55f*plate_.field+.30f*bit.field+.35f*big.field-.10f);
            fade=fade*(1.f-gone);
            seam_=sat((1.15f*big.aperture(.020f)+.95f*plate_.aperture(.026f)+.45f*bit.aperture(.030f))*(1.f-.55f*rim_));
        }
        F strain=smooth(.018f,.391f,absF(stress));      // 9: paints the sheet green, to see where it lies
        V beam_(0),air_(0);
        if(lit_()){const F mu=dot(up,key());beam_=spectral::Vesper::sunlight(spectral::Vesper::mixture(volcanism::Sheet{}),F(0),mu)*shadeworld::watts();
            air_=(spectral::Vesper::ambient().light(F(0),mu)*.781f+V(.035f,.023f,.019f))*shadeworld::watts();}
        F pull=smooth(-.23f,.27f,stress);
        F bank=hi(.93f*apron,smooth(.578f,.864f,absF(across)));
        // A wide flow breaks into braids of mobile crust surrounding
        // glowing upwellings. The spectrum continues through the whole
        // width, even when individual 60 cm rafts are subpixel.
        F large=smooth(1.11f,3.83f,bands);
        F braids=0,deform=0,mass=0;
        if(any(large>0)){
            F size=cone/bands;
            V a((centre+.81f*shear)/bands+macroShift,across*2.381f,phase);
            F churning=advected(a*(47.f/64),coarse,47)*smooth(1.38f,.186f,size);
            F span=advected(a*(97.f/64)+V(.34f,-.87f,.52f)*churning,coarse,97)*smooth(.69f,.146f,size);
            F sheet=advected(a*(222.f/64)+V(-.49f,.671f,.24f)*span,coarse,222)*smooth(.27f,.071f,size);
            F rift=advected(a*(468.f/64)+V(.18f,-1.13f,.073f)*((churning+.732f*span)+sheet*.67f),coarse,468);
            rift=rift*smooth(.142f,.032f,size);
            F distribution=.67f*churning+.61f*span+.42f*sheet+.229f*rift;
            F strip=absF(churning+.427f*span+.294f*sheet+.216f*rift-.116f*pulse);
            F vent=smooth(.214f,-.019f,strip)*smooth(.49f,.064f,size);
            braids=large*(.191f*vent+.206f*distribution+.096f*pulse);
            mass=large*distribution;
            deform=large*(.47f*span+.23f*sheet+.14f*rift);
        }
        F ageFactor=smooth(2.18f,.094f,age);
        F renewal=large*sat(.423f+.397f*mass+.233f*pulse);
        F compression=smooth(.073f,-.393f,stress);
        F mist=1.-1/(1.+r*.00122f);
        F plateWindow=smooth(.617f,.133f,cone);
        F reflectionFoot=.045f*sq(sat(cone));
        // Two symmetric samples and the centre along the dominant
        // motion plus pixel footprint axis. Remaining isotropic detail
        // is filtered analytically within each stratum.
        static const bool continuous=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        auto sample=[&](F ox,F oy){
            F travel=centreTravel+ox;
            F channel=across*bands+oy*(1/2.38f);
            V p(travel,channel*2.38f,phase);
            p.x=p.x+deform*2.53f;
            p.y=p.y+mass*1.34f;
            F band=0,bend=0,fold=0,grain=0;
            if(any(cone<1.05f))band=advected(p*(57.f/64),epoch,57)*smooth(1.05f,.229f,cone);
            if(any(cone<.582f))bend=advected(p*(120.f/64)+V(.37f,-.41f,17.32f),epoch,120)*smooth(.582f,.151f,cone);
            if(any(cone<.293f))fold=advected(p*(239.f/64)+V(1.43f,-1.23f,.19f)*band,epoch,239)*smooth(.293f,.079f,cone);
            V whirl=V(1.34f,-2.14f,.38f)*bend+V(.92f,.63f,.19f)*fold;
            if(any(cone<.133f))grain=advected(p*(525.f/64)+whirl,epoch,525)*smooth(.133f,.032f,cone);
            F rough=0,fine=0;
            if(any(cone<.069f)){
                rough=advected(p*(1370.f/64)+whirl*2.61f,epoch,1370)*smooth(.069f,.014f,cone);
                if(any(cone<.0217f))fine=advected(p*(3740.f/64)+whirl*7.124f,epoch,3740)*smooth(.0217f,.0057f,cone);
            }
            // Moving surface plates. The distance between the two
            // nearest squared-distance surfaces determines crack width.
            F crack=.109f,plate=0,dx=0,dy=0;
            if(any(plateWindow>0)){
                F x=p.x*(62.f/64)+.36f*bend+.177f*fold+.086f*grain+.033f*rough;
                F y=channel*2.83f+deform*1.09f+.48f*band+.27f*fold+.082f*grain+.037f*fine;
                F ix=floorF(x),iy=floorF(y);
                F u=x-ix,v=y-iy;
                I base=addi(addi(muli(addi(toI(ix),muli(epoch,62)),501125321),muli(toI(iy),1136930381)),
                            muli(toI(phase*6183.f),1720413743));
                F a=9,b=9,ox2=0,oy2=0;
                for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
                    I h=hash(addi(base,ivec(i*501125321+j*1136930381)));
                    F ex=u-(i+.071f+.858f*toF(shr(h,18))*(1.f/16384.f));
                    F ey=v-(j+.071f+.858f*toF(shr(muli(h,65536),18))*(1.f/16384.f));
                    F q=sq(ex)+sq(ey);
                    auto pick=q<a;
                    ox2=sel(pick,dx,sel(q<b,ex,ox2));
                    oy2=sel(pick,dy,sel(q<b,ey,oy2));
                    b=lo(b,hi(q,a));a=lo(a,q);
                    dx=sel(pick,ex,dx);dy=sel(pick,ey,dy);
                    plate=sel(pick,toF(shr(hash(h),8))*(1.f/16777216.f)-.5f,plate);
                }
                F gap=b-a;
                F open=.024f+.089f*strain*pull+.029f*band+.026f*grain+.039f*braids;
                // The difference between squared distances is a plane
                // over the two closest nuclei. Project the remaining cone
                // along its normal and integrate both edges of the hot slot.
                F derivative=sq(ox2-dx)+sq(oy2-dy);
                F blur=.012f+1.369f*sqrtF(.146f+derivative)*cone;
                if(continuous){
                    // The emitting slot travels between the three
                    // shutter samples. Integrate the unresolved part
                    // along its own normal, with 0.68 residual variance
                    // for the two turbulent folds of the crust.
                    F axis=(ox2-dx)*vx*(62.f/64)+(oy2-dy)*vy*(2.83f/2.38f);
                    // A third of the uniform sweep has variance
                    // 2r^2/27. The gap gradient carries a factor of 2.
                    // A cubic edge of width b has variance b^2/5.
                    F dose=radius*smooth(.163f,.055f,cone)*1.2171612f;
                    blur=sqrtF(sq(blur)+sq(dose)*(.68f*derivative+sq(axis)));
                }
                F fissure=smooth(1,-1,(gap-open)/blur)-smooth(1,-1,(gap+open)/blur);
                crack=mix(crack,fissure,plateWindow);
                plate=plate*plateWindow;
                dx=dx*plateWindow;dy=dy*plateWindow;
            }
            F wrinkle=deform*.29f+band+.53f*bend+.347f*fold+.29f*grain+.203f*rough+.089f*fine;
            F crest=sine(23.61f*wrinkle+travel*(54.f*6.28318530718f/64.f))*smooth(.091f,.016f,cone);
            F seam;
            if(continuous){
                // One tensile opening through the moving crust. Taking
                // the zero crossings of the corrugated crest instead
                // would repeat the filament each time a fold turns.
                F slit=deform*.29f+band+.53f*bend+.347f*fold+.18f*grain+.097f*rough+.041f*fine-.081f*plate;
                F stressBand=.79f+.33f*strain*pull+.42f*renewal+.28f*plate-.23f*hi(0.f,bank-.51f);
                F opening=.0375f*sat(stressBand);
                // The two edges of the slit are filtered together.
                // The integral stays equal to twice its half-width.
                F support=sqrtF(.045f*.045f+sq(13.2f*cone));
                F loss=absF(slit);
                F area=smooth(1,-1,(loss-opening)/support)-smooth(1,-1,(loss+opening)/support);
                seam=smooth(.155f,.032f,cone)*area;
            }else{
                seam=smooth(1,0,(absF(wrinkle-.15f*crest)-.008f)/(.059f+cone*.431f))*smooth(.13f,.031f,cone);
            }
            F warm=braids*.619f+ageFactor*.58f+strain*pull*.331f+.47f*plate+.269f*wrinkle;
            F exposed=sat(.033f+.371f*warm+.643f*crack+.221f*seam-.106f*bank+
                          .142f*renewal+.86f*braids+.047f*pulse);
            exposed=exposed*(1-.31f*apron);
            F shade=sat(.519f+.48f*plate-.36f*wrinkle+.22f*rough+.19f*fine+.113f*crest);
            F chill=hi(0,1-sat(.17f+warm+exposed*.834f-bank*.293f));
            F glowSkin=hi(675.f,skin-283.f*chill-147.f*shade+49.f*crest*compression);
            F glowCore=bulk-53.f*bank+27.f*rough-14.f*plate+41.f*braids;
            V wet=igneous::incandescent(glowCore);
            V plateColor=igneous::incandescent(glowSkin);
            V radiant=mix(plateColor,wet,exposed)*(1.671f+.314f*heat);
            V normal=norm(n+along*(.31f*fold+.167f*grain+.117f*dx+.102f*rough+.141f*crest*compression)
                            +side*(.21f*bend+.18f*grain+.119f*dy+.13f*fine+.12f*rough));
            F cosine=sat(dot(normal,key()));
            F vdot=sat(-dot(normal,d));
            F polished=sat(.418f+.217f*wrinkle+.31f*plate-.286f*crack-.147f*shade);
            F alpha=.38f-.277f*polished;
            F reflected=skylight::solar(key(),-d,normal,alpha,reflectionFoot,.048f);
            V reflectedRay=d-normal*(2*dot(d,normal));
            V sky=f.dome?f.dome->specular(reflectedRay,alpha):V(.229f,.074f,.041f);
            V rock=V(.123f,.109f,.114f)*(.287f+.69f*light*cosine+.71f*shade);
            F fres=.034f+.177f*pow4(1-vdot);
            V irradiance=sky*V(.64f,.439f,.321f)*fres+V(.798f,.426f,.227f)*(reflected*light);
            V lit=rock+skylight::display(skylight::positive(irradiance));
            if(lit_()){const V skin_=V(.123f,.109f,.114f)*(.45f+.71f*shade);
                lit=skylight::display(skylight::positive(skin_*skin_*(beam_*(.154f+1.3f*light*cosine)+air_+wet*wet*.20f)+sky*V(.64f,.439f,.321f)*fres+beam_*(reflected*light)));}
            V finish=lit*(1-.73f*exposed)+radiant;
            if(lit_())finish=mix(finish,V(.618f,.229f,.172f)*skylight::display(beam_*light+air_),.31f*mist);
            else finish=mix(finish,V(.618f,.229f,.172f)*(.32f+.68f*light),.31f*mist);
            if(lit_()){const V hot_=igneous::incandescent(1290.f-250.f*rim_+60.f*plate)*(1.671f+.314f*heat);finish=mix(finish,V(hi(finish.x,hot_.x),hi(finish.y,hot_.y),hi(finish.z,hot_.z)),seam_*(1.f-.6f*exposed));}
            if(lit_()==9)finish=V(0.f,.5f,0.f);
            return finish;
        };
        V finish=(sample(radius*vx,radius*vy)+sample(-radius*vx,-radius*vy)
                   +sample(0,0))*(1.f/3);
        V covered=sel(fade>.9999999f,finish,mix(color,finish,fade));
        color=sel(fade>0,covered,color);
        F sheet=sel(fade>.9999999f,dist*1.e-6f,mix(depth,dist*1.e-6f,fade));
        depth=sel(fade>0,sheet,depth);
    }
};
