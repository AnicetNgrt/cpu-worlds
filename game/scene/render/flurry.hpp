#pragma once
// Inside loft::Air. Fall streaks live in overlapping body-space lattices.
// Their initial coordinates, velocity, orientation and age can be queried
// at any simulation time without previous frames or local particle state.
    struct Draft {
        static constexpr double step=4096.;
        struct Node {D flow;double supply;};
        Node lattice[27];
        double gradient=0,maximum=0;
        D origin;
        // Sample an incoming column along the reverse settling path.
        // Its heavy fraction uses the C0 autoconversion threshold and
        // rate coefficient. Fine suspended condensate contributes weak
        // snow below that threshold. Dry air removes falling particles.
        static double fallout(D p,D flow,double q,double time,double clearance){
            using namespace atmosphere;
            auto& field=fields[0];
            if(!field.valid())return smoothD((q-.244)*2.281);
            float t=field.past.empty()?1.f:float(std::clamp((time-field.start)*field.inverse,0.,1.));
            double radius=length(p);
            D up=p.unit();
            double fall=std::max(.45,-flow.scalar(up));
            D drift=(flow-up*flow.scalar(up))*(1000./(radius*fall));
            constexpr int lanes=sizeof(F)/4;
            constexpr float dz=(polar.z1-polar.z0)/(polar.d-1);
            float z=float((radius-1.e6*planets[4][0])*.001);
            double settled=0,thin=0;
            for(int k=0;k<polar.d;k+=lanes){
                F height;
                for(int i=0;i<lanes;i++)height.v[i]=polar.z0+(k+i)*dz;
                F above=height-z;
                V from=norm(V(up.single())-V(drift.single())*hi(0,above));
                F c=met::sphere<true>(field,polar,t,from,height*.001f).liquid;
                F weight=sat(.5f+above*(1.f/dz));
                F cloud=c*weight,rain=hi(0,c-.44f)*weight;
                for(int i=0;i<lanes&&k+i<polar.d;i++){
                    thin+=cloud.v[i];settled+=rain.v[i];
                }
            }
            double rate=std::sqrt(satD(settled*dz*.47))*smoothD((q-.117)*2.53);
            double dust=satD(thin*dz*.092)*smoothD((q-.21)*2.37);
            double spray=0;
            // Fracture spray survives beneath a clear sky. Its mass and
            // suspension height also supply the halo and diffuse ice veil.
            if(glaciology::valid()){
                auto sheet=glaciology::sample(V(up.single()),time);
                double height=785.+750.*std::sqrt(satD(lane(sheet.discharge)*.127))+195.*lane(sheet.pressure);
                double mass=lane(sheet.crystal);
                spray=.43*mass/(mass+.005)*std::exp(-std::max(0.,clearance)/height);
            }
            return 1.-(1.-rate)*(1.-dust)*(1.-spray);
        }
        void init(D eye,double time,double clearance){
            auto low=[](double x){return (std::floor(x/step+.5)-1.)*step;};
            origin={low(eye.x),low(eye.y),low(eye.z)};
            for(int k=0;k<3;++k)for(int j=0;j<3;++j)for(int i=0;i<3;++i){
                D point=origin+D{step*i,step*j,step*k};
                D n=point.unit(),east=D{n.z,0,-n.x}.unit(),north=n.cross(east);
                double u=-14.2,v=-3.14,w=0,q=.63;
#if __has_include("airflow.hpp")
                if(airflow::valid()){
                    auto gust=airflow::sample(4,n.single(),time);
                    u=gust.u;v=gust.v;w=gust.w;q=gust.q;
                }
#endif
                D flow=east*u+north*v+n*std::clamp(w,-3.1,3.1);
                flow=flow*std::min(.561,23./(.0001+length(flow)))-n*1.126;
                int m=i+3*j+9*k;
                double supply=fallout(point,flow,q,time,clearance);
                maximum=std::max(maximum,supply);
                lattice[m]={flow,supply};
                auto limit=[&](int a){
                    gradient=std::max(gradient,length(flow-lattice[m-a].flow));
                };
                if(i)limit(1);
                if(j)limit(3);
                if(k)limit(9);
            }
        }
        double lipschitz(double age)const{
            return gradient*(1.733/step)*std::abs(age);
        }
        Node at(D p)const{
            D a=(p-origin)*(1./step);
            int i=int(a.x),j=int(a.y),k=int(a.z);
            double u=a.x-i,v=a.y-j,w=a.z-k;
            const auto* base=lattice+i+3*j+9*k;
            auto mix=[](Node x,Node y,double f){
                return Node{x.flow+(y.flow-x.flow)*f,x.supply+(y.supply-x.supply)*f};
            };
            auto line=[&](int n){return mix(base[n],base[n+1],u);};
            auto face=[&](int n){return mix(line(n),line(n+3),v);};
            return mix(face(0),face(9),w);
        }
    };
    void fall(const Draft& wind,int layer,int side,double strength){
        constexpr double range[3]={6.41,16.79,43.3};
        constexpr double spacing[3]={.711,1.973,5.477};
        constexpr double size[3]={.0127,.0194,.0323};
        double radius=range[layer],step=spacing[layer];
        // Successive cohorts overlap with complementary cubic weights.
        // Over this short residence the two atmospheric states supply
        // nearly all the variation in the horizontal carrier velocity.
        double window=3.817+.791*layer;
        double epoch=view.preciseTime()/window+.381*layer;
        double serial=std::floor(epoch),phase=epoch-serial;
        double age=(phase-side)*window;
        strength*=smoothD(side?phase:1.-phase);
        if(strength<.00014)return;
        unsigned seed=uint32_t(int64_t(serial)+side)*0x7f4a7c15u+uint32_t(layer)*0xa6cb64adu;
        // Invert the smooth carrier at the camera. This only bounds the
        // search. The actual launch velocity uses the world-space source.
        D mid=eye;
        for(int i=0;i<4;++i)mid=eye-wind.at(mid).flow*age;

        D front=point(view.forward),right=point(view.right),vertical=point(view.up);
        double h=view.tanHalf,w=h*view.w/view.h;
        double slope=wind.lipschitz(age);
        // Include motion, finite aperture, cone blur and the same two
        // guard pixels used by the exact ellipse projection.
        // Orbit and lift are bounded by .145 and .29 m. A shutter
        // half-path of .216 m adds at most .354 m along its axis.
        double margin=.846+std::abs(age)*.187+4.77*radius/lens;
        double reach=(radius+.871*step+margin)/(1.-slope);
        double pad=step*.871+margin+slope*reach;
        double halfX=pad*std::sqrt(1.+w*w),halfY=pad*std::sqrt(1.+h*h);
        int half=int(std::ceil(reach/step));
        int low[3]={int(std::floor(mid.x/step))-half,int(std::floor(mid.y/step))-half,
                    int(std::floor(mid.z/step))-half};
        D start{(low[0]+.5)*step,(low[1]+.5)*step,(low[2]+.5)*step};
        D a0=start-mid;
        double cap=reach*reach;
        for(int k=0;k<=2*half;++k){
            double dz=a0.z+step*k;
            for(int j=0;j<=2*half;++j){
                double dy=a0.y+step*j;
                double lengthX=cap-dz*dz-dy*dy;
                if(lengthX<0)continue;
                double length=std::sqrt(lengthX);
                int first=std::max(0,int((-length-a0.x)/step));
                int end=std::min(2*half,int((length-a0.x)/step));
                uint32_t base=seed+uint32_t(low[2]+k)*pitchZ+uint32_t(low[1]+j)*pitchY;
                // Clip this row of lattice cells against each side
                // of the camera frustum before generating any particles.
                auto clip=[&](D v,double span){
                    if(std::abs(v.x)<.001)return;
                    auto b=(-(dy*v.y+dz*v.z+span)/v.x-a0.x)/step;
                    if(v.x<0)end=std::min(end,int(b)+1);
                    else first=std::max(first,int(b)-1);
                };
                clip(front*w+right,halfX);clip(front*w-right,halfX);
                clip(front*h+vertical,halfY);clip(front*h-vertical,halfY);
                for(int i=first;i<=end;++i){
                    D s{a0.x+step*i,dy,dz};
                    double z=s.scalar(front);
                    if(z< -pad||std::abs(s.scalar(right))>z*w+halfX||
                        std::abs(s.scalar(vertical))>z*h+halfY)continue;
                    uint32_t code=base+uint32_t(low[0]+i)*pitchX;
                    auto rnd=[&](unsigned q){return sample01(code+q);};
                    D source=start+D{double(i),double(j),double(k)}*step+
                         D{rnd(1)-.5,rnd(2)-.5,rnd(3)-.5}*step;
                    D q=source-mid;
                    double error=margin+slope*reach;
                    double target=q.scalar(front);
                    if(q.scalar(q)>(radius+error)*(radius+error)||target< -error||
                       std::abs(q.scalar(right))>target*w+error*(1+w)||
                       std::abs(q.scalar(vertical))>target*h+error*(1+h))continue;
                    auto draft=wind.at(source);
                    double cover=draft.supply;
                    double bias=smoothD(cover/.087)*smoothD((cover-rnd(4))/.191+.497);
                    if(bias<.001)continue;
                    // Settling speed varies by habit. A bounded rotating
                    // transverse velocity gives each crystal a small roll.
                    double mass=rnd(5);
                    D up=source.unit(),east=D{up.z,0,-up.x}.unit(),north=up.cross(east);
                    D v=draft.flow-up*((mass-.5)*.374);
                    double spin=1.27+4.18*rnd(6);
                    double theta=shadeworld::tau*rnd(7)+age*spin;
                    D orbit=east*std::cos(theta)+north*std::sin(theta);
                    D tangent=up.cross(orbit);
                    double fall=3.67+5.73*rnd(12);
                    double sinT=age*fall+shadeworld::tau*rnd(13);
                    double lift=.131+.159*rnd(14);
                    D p=source-eye+v*age+orbit*(.029+.116*rnd(8))+up*(lift*std::sin(sinT));
                    double dist2=p.scalar(p);
                    if(dist2>radius*radius)continue;
                    double dist=std::sqrt(dist2);
                    double layerNear=layer?range[layer-1]*.157:.013;
                    double aperture=smoothD((dist-layerNear)/(.134*radius));
                    double rangeFade=aperture*smoothD((radius-dist)/(.327*radius));
                    if(rangeFade<=.00011)continue;
                    v=v+tangent*(spin*(.029+.116*rnd(8)))+up*(fall*lift*std::cos(sinT));
                    double wet=airborneWeather(source);
                    double fraction=strength*bias*rangeFade*(.68+1.23*wet);
                    double r=size[layer]*(.311+.951*mass*mass)*(.893+.161*rnd(9));
                    double cant=.27+1.14*rnd(10);
                    D normal=up*std::cos(cant)+orbit*std::sin(cant);
                    D right=tangent*std::cos(.671*theta)+normal.cross(tangent)*std::sin(.671*theta);
                    double defocus=.00317*std::exp(-dist*2.8);
                    double disk=std::sqrt(r*r+defocus*defocus);
                    constexpr double shutter=.00783;
                    // The camera may fly with a snow band or cross it. This
                    // projection affects exposure only, never the source.
                    D relative=v-point(view.motion());
                    double streak=.5*shutter*std::sqrt(relative.scalar(relative));
                    streak/=std::sqrt(1.+streak*streak/(.216*.216));
                    double axis=std::sqrt(disk*disk+2.67*streak*streak);
                    D toEye=p*(-1./std::max(.0001,dist));
                    double mu=std::abs(normal.scalar(toEye));
                    double opacity=fraction*(2.43+1.06*mu);
                    double projected=opacity*r*r/(disk*axis);
                    if(projected<.00011)continue;
                    double sun=std::abs(normal.scalar(shadeworld::solar));
                    D half=(toEye+shadeworld::solar).unit();
                    double facet=std::abs(half.scalar(normal));
                    double gloss=.0031+.0173*rnd(11);
                    double shine=gloss/(gloss+1.-facet);
                    double lobe=snow.direct*(.336+.672*sun+3.717*shine*shine);
                    D scatter=snow.fog*(1.213+.331*mu)+D{.711,.682,.662}*lobe;
                    auto prior=parcels.size();
                    add(p,relative,disk,axis,projected,scatter,{},snow.direct,-2,opacity,streak);
                    if(prior==parcels.size())continue;
                    auto& particle=parcels.back();
                    particle.facet={normal.single(),right.single(),float(r)};
                }
            }
        }
    }
    inline double airborneWeather(D p)const{
        double t=view.preciseTime();
        double a=std::sin((p.scalar({.218,-.381,.763})-4.8521*t)*.371);
        double b=std::sin((p.scalar({-.931,.273,.342})+8.411*t)*.097);
        return smoothD(.52+.271*a+.416*b);
    }
    void snowfall(){
        double weight=smoothD((7150.-snow.clearance)/1830.);
        if(weight<=.00011)return;
        Draft wind;
        wind.init(eye,view.preciseTime(),snow.clearance);
        if(wind.maximum<.00014)return;
        for(int k=0;k<3;++k)for(int side=0;side<2;++side)fall(wind,k,side,weight);
    }
    // A flake is three tapering branches on the actual rotating plane.
    // Integrate each quadratic ellipse over the shutter interval.
    inline F dendrite(const Particle& p,V d,F pixel,F center)const{
        V normal(p.facet.normal),u(p.facet.arm),v=cross(normal,u);
        V delta=V(p.axis)*p.elapsed;
        F denominator=dot(normal,d);
        F inverse=1/sel(denominator<0,lo(-.071f,denominator),hi(.071f,denominator));
        F plane=dot(normal,V(p.center))*inverse;
        V a=(d*plane-V(p.center))*(1/p.facet.radius);
        V b=(delta-d*(dot(normal,delta)*inverse))*(1/p.facet.radius);
        F x=dot(a,u),y=dot(a,v),dx=dot(b,u),dy=dot(b,v);
        F cone=lo(1,hi(0,pixel*center*(1/p.facet.radius)));
        F width=.263f+cone;
        F taper=1/(1+cone);
        auto branch=[&](float c,float s){
            F ax=(c*x+s*y)*taper,ay=(c*y-s*x)/width;
            F bx=(c*dx+s*dy)*taper,by=(c*dy-s*dx)/width;
            F iq=1/hi(1.e-7f,bx*bx+by*by);
            F t=-(ax*bx+ay*by)*iq;
            F height=sat(1.f-sq(ax+t*bx)-sq(ay+t*by));
            F span=sqrtF(hi(1.e-9f,height*iq));
            F b=hi(0,cumulative((1-t)/span)-cumulative((-1-t)/span));
            return sq(height)*span*b;
        };
        F branches=branch(1,0)+branch(.5f,.8660254f)+branch(.5f,-.8660254f);
        return sat(branches*(.171f*taper)/width)*p.phase;
    }
    inline void snowflakes(int x,int y,V d,F pixel,V& color,F depth,F blocker,F ice)const{
        if(ejecta.empty())return;
        const auto& group=ejecta[(y/binHeight)*width+x/binWidth];
        if(group.empty())return;
        V incoming(0);
        F extinction=0;
        F limit=depth*1.e6f;
        for(unsigned id:group){
            const auto& p=parcels[id];
            if(x>=p.right||x+int(sizeof(F)/4)<=p.left||y<p.low||y>=p.high)continue;
            if(!any(limit>p.lower))continue;
            V center(p.center),axis(p.axis);
            F along=dot(d,axis);
            F inv=1/(1+p.metric*sq(along));
            F t=(dot(d,center)+p.metric*along*p.back)*inv;
            V q=d*t-center;
            F inside=mask(sat(1-(dot(q,q)+p.metric*sq(dot(axis,q)))*p.invArea),
                (t> -p.extent)&(t<limit+p.extent));
            if(!any(inside>0))continue;
            F half=p.radius*sqrtF(hi(1.e-8f,inside*inv));
            F length=hi(0,lo(t+half,limit)-hi(t-half,0));
            F visible=sat(length/(2*half));
            if(any(ice>0)){
                F segment=hi(0,lo(t+half,blocker)-hi(t-half,0));
                visible=mix(visible,lo(visible,sat(segment/(2*half))),ice);
            }
            F mass=p.depth*inside*visible*(half*p.reciprocal);
            F cone=hi(0,t)*pixel*(1/p.facet.radius);
            if(any((inside>0)&(cone<.61f))){
                F level=smooth(.61f,.184f,cone)*smooth(.113f,.46f,absF(dot(d,V(p.facet.normal))));
                F detailed=dendrite(p,d,pixel,t)*visible*smooth(.0f,.26f,inside);
                mass=mix(mass,detailed,level);
            }
            incoming=incoming+V(p.flux)*mass;
            extinction=extinction+mass;
        }
        if(!any(extinction>0))return;
        F tr=iceflow::extinction(extinction);
        V display=iceflow::display(iceflow::linear(color)*tr+incoming*((1-tr)/hi(.00001f,extinction)));
        color=sel(extinction>0,display,color);
    }
