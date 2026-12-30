#pragma once
#include <cstring>
#include "polar.hpp"
#include "shore-forest.hpp"
// Planet-locked foliage columns used for specular river reflections.
// Geometry comes from the same trees as the primary ray. The volume is
// independent of horizontal and vertical packet cuts and worker order.
namespace peri::geo {
struct RiverAtlas {
    static constexpr int side=144,count=side*side;
    static constexpr float step=2.f;
    float u=0,v=0;
    int axis=0;
    float strength=0;
    // A separate higher-resolution channel carries the effect of the
    // rendered shoreline stones into the union of all camera bands.
    // Origin snapping keeps the 12.5 cm raster fixed on the planet.
    static constexpr int extent=768;
    struct Eddy {
        Vec center,heading,side,up;
        float radius,speed,grade,weight;
        uint32_t key;
    };
    float u0=0,v0=0;
    bool disturbed=false;
    std::vector<float> wakes;
    void disturb(const Eddy& e){
        auto first=[&](Vec p){return axis==0?p.y:axis==1?p.z:p.x;};
        auto second=[&](Vec p){return axis==0?p.z:axis==1?p.x:p.y;};
        float a=first(e.center)*8.f+u0,b=second(e.center)*8.f+v0;
        float r=e.radius;
        if(std::max(std::abs(a-.5f*extent),std::abs(b-.5f*extent))>.5f*extent+82.f)return;
        if(!disturbed){wakes.assign(extent*extent,0.f);disturbed=true;}
        float fx=first(e.heading)*8.f,fy=second(e.heading)*8.f;
        float gx=first(e.side)*8.f,gy=second(e.side)*8.f;
        float impulse=e.weight*std::clamp(.15f+.21f*e.speed+.51f*e.grade,.05f,1.f);
        auto lobe=[&](float down,float side,float radius,float mass){
            float x=a+fx*down+gx*side,y=b+fy*down+gy*side;
            float pixels=std::max(1.7f,8.f*radius);
            float area=1.f/(pixels*pixels);
            for(int j=std::max(0,int(y-pixels));j<std::min(extent,int(y+pixels)+1);j++)
                for(int i=std::max(0,int(x-pixels));i<std::min(extent,int(x+pixels)+1);i++){
                    float d2=((i-x)*(i-x)+(j-y)*(j-y))*area;
                    if(d2>=1.f)continue;
                    float value=impulse*mass*(1.f-d2)*(1.f-d2);
                    float& f=wakes[j*extent+i];
                    f=std::max(f,value);
                }
        };
        // Incident bow and two diverging, decaying turbulent wakes.
        lobe(-.639f*r,0.f,1.53f*r+.11f,1.428f);
        for(float sign:{-1.f,1.f}){
            lobe(-.311f*r,.873f*r*sign,.763f*r+.171f,1.21f);
            float offset=0;
            for(int j=0;j<12;j++){
                float d=offset*r;
                float width=.65f*r+.171f+.37f*d;
                float angle=.163f+.191f/(.37f+e.speed);
                lobe(d,sign*(r+.671f*angle*d),width,1.41f/(1.f+.613f*offset));
                offset+=.47f+.12f*offset;
                if(d>6.f)break;
            }
        }
    }
    inline F stirred(V p,F t,V* gradient=nullptr)const{
        if(!disturbed||!any(t<47.f))return 0;
        F x=(axis==0?p.y:axis==1?p.z:p.x)*8.f+u0;
        F y=(axis==0?p.z:axis==1?p.x:p.y)*8.f+v0;
        F i=lo(extent-2,hi(0,floorF(x))),j=lo(extent-2,hi(0,floorF(y)));
        F slot=i+j*float(extent),fx=sat(x-i),fy=sat(y-j);
        auto at=[&](F q){return Horizon::gather(wakes.data(),q);};
        F a=at(slot),b=at(slot+1.f),c=at(slot+extent),d=at(slot+(extent+1.f));
        F u=ease(fx),v=ease(fy),gain=smooth(47.f,31.f,t);
        F low=mix(a,b,u),high=mix(c,d,u),height=mix(low,high,v);
        if(gradient){
            F jac=gain*smooth(1.09f,.87f,height)*48.f;
            F dx=jac*fx*(1.f-fx)*mix(b-a,d-c,v);
            F dy=jac*fy*(1.f-fy)*(high-low);
            *gradient=axis==0?V(0,dx,dy):axis==1?V(dy,0,dx):V(dx,dy,0);
        }
        return sat(height)*gain;
    }
    // The trajectory, launch section and conservation law are shared
    // by all observers. Only the subtracted shell origin is per camera.
    using Table=hydro::plunge::Field<>;
    struct Cell {
        float critical,impact;
        Vec origin,run,lateral;
        float start,inv,slope,turn,curve,sweep,along,weight;
        std::shared_ptr<const hydro::Rim> rim;
        float crest,drop,reach;
        float dock=0,scale=0,shallow=0,estuary=1;
    };
    std::vector<Cell> pools;
    void collect(const Frame& f){
        pools.clear();
        const auto& c=f.chart;
        if(!c.active||c.empty>163.f||f.clearance>122.f)return;
        float gain=hydro::plunge::ease((122.f-f.clearance)*.032f)*
                   hydro::plunge::ease((163.f-c.empty)*.025f);
        const auto& tile=hydro::fetch({c.face,c.i,c.j});
        for(uint16_t j:tile.wide.at(c.x,c.y)){
            const auto& a=tile.arcs[j];
            if(a.flow<17||a.dz>-.79f)continue;
            Vec delta={(c.base.x-a.base.x)+(c.rest.x-a.rest.x),
                       (c.base.y-a.base.y)+(c.rest.y-a.rest.y),
                       (c.base.z-a.base.z)+(c.rest.z-a.rest.z)};
            auto projection=[&](Vec u){return u.x*delta.x+u.y*delta.y+u.z*delta.z;};
            float x=projection(a.along),y=projection(a.across);
            if(x< -99.f||x>a.length+123.f||std::abs(y)>147.f)continue;
            a.resolve();
            const auto& path=a.section->path;
            for(int i=0;i<path.count;++i){
                const auto& ledge=path.ledge[i];
                if(!ledge.rim)continue;
                const auto& lip=*ledge.rim;
                float width=16.f/lip.scale;
                float span=a.length/a.estuary;
                float reach=span/ledge.inv;
                float toe=ledge.start*span+reach;
                // Keep both the nominal echo span and all physically
                // reachable landing positions in the candidate set.
                if(x<toe+lip.before*reach-85.f-.36f*width||
                   x>toe+(lip.after-1.f)*reach+85.f+1.23f*width)continue;
                if(std::abs(y)>85.f+.7f*width+.25f*std::max(std::abs(a.k0),std::abs(a.k1))
                                           +.25f*std::abs(a.sweep)+.075f*std::abs(a.curve))continue;

                lip.resolve();
                float weight=gain*hydro::plunge::ease((ledge.drop-.72f)*.51f);
                float crest=a.level;
                for(int m=0;m<i;m++)crest-=path.ledge[m].drop;
                pools.push_back({path.critical,ledge.speed,delta,a.along,a.across,toe,1.f/width,a.k0,a.k1,a.curve,a.sweep,a.inv,weight,
                                 ledge.rim,crest,ledge.drop,reach,path.dock,path.scale,path.pool,a.estuary});
            }
        }
    }

    struct Pressure { F rise,air; V grad,stream; };
    inline Pressure currents(V p,F metres,F eligible,V course)const{
        Pressure out{0,0,V(0),course};
        if(pools.empty()||!any((metres<81.f)&(eligible>0.f)))return out;
        F near=eligible*smooth(81.f,45.f,metres);
        for(const auto& pool:pools){
            V dp=p+V(pool.origin),along(pool.run),side(pool.lateral);
            F x=dot(dp,along);
            // The solver and the optical receiver use exactly the same
            // pool origin. The crest itself remains in the source frame.
            F f=((x-pool.start)-pool.rim->landing*pool.reach)*pool.inv;
            if(!any((f>-.205f)&(f<1.083f)))continue;
            F t=sat(x*pool.along),s=t*(1.f-t);
            F b=(1.f-t)*pool.slope-t*pool.turn+4.f*s*(pool.sweep+pool.curve*(2.f*t-1.f));
            F across=(dot(dp,side)-s*b)*pool.inv;
            F front=smooth(-.205f,.028f,f),aft=smooth(1.083f,.557f,f);
            F rim=smooth(.55f,.39f,absF(across)),gain=near*pool.weight;
            F weight=gain*front*aft*rim;
            if(!any(weight>0.f))continue;
            const auto& field=*pool.rim->flood(pool.critical,pool.impact,pool.reach);
            F row=across*Table::inv+Table::originY,col=f*Table::inv+Table::originX;
            F j=lo(Table::ny-2,hi(1,floorF(row+.5f)));
            F i=lo(Table::nx-2,hi(1,floorF(col+.5f)));
            F id=j*float(Table::nx)+i;
            F a=sat(col-i+.5f),q=sat(row-j+.5f);
            F k0=.5f*sq(1.f-a),k2=.5f*sq(a),k1=1.f-k0-k2;
            auto at=[&](const float* data,F index){return Horizon::gather(data,index);};
            struct Scan{F value,dx;};
            auto strip=[&](F offset){
                F l=at(field.head,offset-1.f),m=at(field.head,offset),r=at(field.head,offset+1.f);
                return Scan{k0*l+k1*m+k2*r,mix(m-l,r-m,a)};
            };
            auto top=strip(id-Table::nx),middle=strip(id),bottom=strip(id+Table::nx);
            F j0=.5f*sq(1.f-q),j2=.5f*sq(q),j1=1.f-j0-j2;
            F h=j0*top.value+j1*middle.value+j2*bottom.value;
            F dx=j0*top.dx+j1*middle.dx+j2*bottom.dx;
            F dy=mix(middle.value-top.value,bottom.value-middle.value,q);
            F yaw=((1.f-2.f*t)*b+s*(-pool.slope-pool.turn+4.f*(pool.sweep*(1.f-2.f*t)+pool.curve*(6.f*s-1.f))))*pool.along;
            V lateral=side-along*yaw;
            F plane=pool.inv*Table::inv;
            out.rise=out.rise+h*weight;
            // The product rule matters where pressure tapers into
            // the bank. Include both edges of the receiving window.
            auto slope=[](F p,float a,float b){
                F t=sat((p-a)*(1.f/(b-a)));
                return (6.f/(b-a))*t*(1.f-t);
            };
            F fw=rim*(aft*slope(f,-.205f,.028f)+front*slope(f,1.083f,.557f));
            F sw=front*aft*slope(absF(across),.55f,.39f)*sel(across<0.f,F(-1.f),F(1.f));
            V cross=side-along*(yaw*hydro::between(t));
            out.grad=out.grad+(along*dx+cross*dy)*(plane*weight)+
                     (along*fw+cross*sw)*(pool.inv*h*gain);
            F oi=lo(Table::nx-2,hi(0,floorF(col))),oj=lo(Table::ny-2,hi(0,floorF(row)));
            F origin=oj*float(Table::nx)+oi,tx=sat(col-oi),ty=sat(row-oj);
            auto transport=[&](const float* data){
                F lo=mix(at(data,origin),at(data,origin+1.f),tx);
                F hi=mix(at(data,origin+Table::nx),at(data,origin+Table::nx+1.f),tx);
                return mix(lo,hi,ty);
            };
            V flow=(along+side*yaw)*transport(field.u)+side*transport(field.v);
            out.stream=mix(out.stream,flow,.85f*weight);
            out.air=hi(out.air,weight*transport(field.air));
        }
        return out;
    }

    // The sample is parameterised by the same along-arc station used
    // by the hydraulic sheet. It includes crest curvature, lateral
    // splay, the receiving quintic and the grade of the underlying bed.
    struct JetRay {
        F toe,leg,side,drift,grade,base;
    };
    struct JetHit {
        F pass,time,along,across,rock,ray,residual,slope,open,curvature;
    };
    static inline JetHit echoAt(const Cell& pool,const JetRay& ray,F pass){
        const auto& lip=*pool.rim;
        F x=pool.start+(pass-1.f)*pool.reach;
        F station=sat(x*pool.along),s=station*(1.f-station);
        F b=(1.f-station)*pool.slope-station*pool.turn+
            4.f*s*(pool.sweep+pool.curve*(2.f*station-1.f));
        F yaw=((1.f-2.f*station)*b+s*(-pool.slope-pool.turn+
            4.f*(pool.sweep*(1.f-2.f*station)+pool.curve*(6.f*s-1.f))))*pool.along;
        F length=ray.toe+(1.f-pass)*ray.leg;
        F across=ray.side+ray.drift*length-s*b;
        auto move=hydro::deflect<true>(lip,pass,across);
        auto profile=hydro::profileAt<true>(lip,move.from);
        F lateral=-ray.drift*ray.leg-yaw*(pool.reach*hydro::between(station));
        F dy=move.area*lateral-move.advance;
        F clock=(pass-profile.foot)/profile.flight;
        F u=sat(clock),k=sat((1.f-u)*lip.roller),contact=1.f-k;
        F half=lo(.5f,u*lip.clock);
        F down=half*half+(.75f-k*k*k*(.75f+contact*(lip.joint0+contact*lip.joint1)));
        F rise=k*k*(2.f*half*lip.clock+contact*
                    (2.f*lip.clock*(.5f+lip.clock)+contact*(5.f*lip.roller*lip.joint1)));
        F derivative=(1.f-(profile.dx+u*profile.dt)*dy)/profile.flight;
        F floor=sat((station*pool.estuary-pool.dock)*pool.scale);
        F slope=6.f*floor*(1.f-floor)*(pool.shallow*pool.scale*pool.along*pool.estuary*pool.reach);
        F grade=pool.shallow*ease(floor);
        F face=ray.base+ray.grade*length+grade+pool.drop*down;
        F rate=pool.drop*rise*derivative+(slope-ray.grade*ray.leg);
        F pulse=ease(sat(1.f+pass/(-lip.before)))*ease(sat((lip.after-pass)/(lip.after-1.f)));
        F wet=1.f-pulse*ease(sat((profile.rock+.069f)*4.42f));
        // Curvature along the free characteristic. Omitting the much
        // smaller transverse second derivatives keeps this predictor
        // stable when a ray crosses a junction between spline pieces.
        F bend=lip.roller*k*(-2.f*lip.clock+(k-2.f*contact)*(2.f*lip.clock*(.5f+lip.clock))+
               (contact*(k-contact))*(10.f*lip.roller*lip.joint1));
        bend=bend*(pool.drop*hydro::between(clock))*sq(derivative);
        return {pass,clock,move.from,across,profile.rock,length,face,rate,wet,bend};
    }
    template<int iterations> static inline JetHit traceJet(const Cell& pool,const JetRay& ray){
        const auto& lip=*pool.rim;
        F u=.48f;
        JetHit sample=echoAt(pool,ray,u);
        F floor=.05f*pool.drop;
        F lower=lip.before,upper=lip.after;
        for(int iter=0;iter<iterations;iter++){
            F f=sample.residual,s=sample.slope;
            lower=hi(lower,sel(f<0.f,u,lip.before));
            upper=lo(upper,sel((f<0.f)|((s<0.f)&(lower<lip.before+1.e-6f)),lip.after,u));
            F disc=s*s-2.f*sample.curvature*f;
            F rate=hi(floor,sel(disc>0.f,.5f*(s+sqrtF(disc)),s));
            F next=u-lo(.35f,hi(-.35f,f/rate));
            F fallback=sel((lower>lip.before)&(upper<lip.after),
                           .5f*(lower+upper),lo(upper,hi(lower,next)));
            next=sel((next<lower)|(next>upper),fallback,next);
            next=sel((s<0.f)&(f>0.f)&(lower<lip.before+1.e-6f),u-.16f,next);
            u=hi(lip.before,lo(lip.after,next));
            sample=echoAt(pool,ray,u);
        }
        return sample;
    }

    // Trace short secondary paths back to the same eroded jet as the
    // primary ray. The launch height is measured above the sea datum,
    // so distant water level and camera pitch cannot shift the echo.
    inline V fallingEcho(V sky,V dp,V mirror,V n,F elevation,F distance,F face,
                         F roughness,F wet,F direct,F visibility,F terminator,const V* incident=nullptr)const{
        if(pools.empty())return sky;
        F dz=dot(mirror,n);
        F support=wet*smooth(81.f,45.f,distance)*smooth(.871f,.44f,face)*smooth(-.02f,.049f,dz);
        if(!any(support>0.f))return sky;
        F mass=0.f;
        F opacity=0,scatter=0;
        for(const auto& pool:pools){
            V offset=dp+V(pool.origin),along(pool.run),side(pool.lateral);
            F x=dot(offset,along),toward=-dot(mirror,along);
            // The crest is on the other side of a downstream pool.
            F leg=x-pool.start;
            auto hit=(toward>.132f)&(leg>-.31f*pool.reach)&(leg<83.f*toward)&(support>0.f);
            if(!any(hit))continue;
            F inv=1.f/hi(.132f,toward);
            F toe=leg*inv,travel=pool.reach*inv;
            F origin=dot(offset,side),drift=dot(mirror,side);
            const auto& lip=*pool.rim;
            // Do not assume the ray crosses the midpoint. Bound every
            // physically reachable section and the complete lateral bend.
            float bend=.25f*(std::max(std::abs(pool.slope),std::abs(pool.turn))+
                       std::abs(pool.sweep))+.075f*std::abs(pool.curve);
            F dx=origin+drift*(toe+.52f*travel);
            F reach=bend+.78f/pool.inv+absF(drift)*travel*
                std::max(.48f-lip.before,lip.after-.48f);
            if(!any(hit&(absF(dx)<reach)))continue;
            JetRay ray{toe,travel,origin,drift,dz,elevation-pool.crest};
            auto across=traceJet<5>(pool,ray);
            F path=across.ray,u=across.time;
            F radius=.042f+roughness*.611f*hi(0,path);
            F width=lo(.22f,radius*pool.inv);
            F lateral=absF(across.across)*pool.inv;
            F cut=ease(sat((.53f+width-lateral)/(.138f+2.f*width)));
            F stream=ease(sat((.237f+width-across.rock)/(.491f+2.f*width)));
            F gate=smooth(-.29f,-.027f,leg/pool.reach);
            F attenuation=1.f/(1.f+1.47f*width);
            // Grazing secondary rays can miss the moving surface.
            // Retain a root only inside its optical footprint and
            // only on the outward-facing side of this sheet.
            F throat=ease(sat(sq(hi(0.f,across.slope))/((4.f*pool.drop)*radius)));
            F confidence=smooth(1.f,.31f,absF(across.residual)/radius);
            F arrival=ease(sat((1.f+radius/pool.drop-u)/(.14f+2.f*radius/pool.drop)));
            F release=ease(sat((u+radius/pool.drop)/(.08f+2.f*radius/pool.drop)));
            F alpha=pool.weight*cut*stream*throat*arrival*release*confidence*smooth(.074f,.81f,path)*
                         smooth(81.f,52.f,distance+path)*smooth(.132f,.33f,toward)*attenuation*gate;
            // Integrate unresolved paths by covered solid angle. A
            // newly exposed thin strip cannot hide a larger echo at
            // the instant when its first secondary ray reaches it.
            F value=mask(alpha,hit);
            opacity=opacity+(1.f-opacity)*value;
            F energy=.714f-.149f*across.rock+.179f*sat(u);
            scatter=scatter+energy*value;
            mass=mass+value;
        }
        V white=V(.705f,.857f,.948f)*(.041f+.341f*terminator);
        white=white+V(.921f,.968f,1.f)*(.625f*direct*visibility);
        if(incident)white=V(.876f,.927f,.957f)*(*incident);
    return mix(sky,white*(scatter/hi(.00001f,mass)),support*opacity);
    }

    struct Grid {
        float w[count],height[count],variance[count],green[count];
        void add(int i,float amt,float z,float r,float light){
            w[i]+=amt;height[i]+=amt*z;
            variance[i]+=amt*(z*z+r*r);
            green[i]+=amt*light;
        }
    } grid;
    void clear(const Camera& c,const Frame& f){
        collect(f);
        std::memset(&grid,0,sizeof(grid));
        axis=f.chart.face/2;
        auto at=[&](int a){
            double x=c.nearEye[a]*1.e6/step;
            return float(x-std::floor(x))+.5f*(side-1);
        };
        u=at((axis+1)%3);v=at((axis+2)%3);
        auto origin=[&](int a){
            double x=c.nearEye[a]*8.e6;
            return float(x-std::floor(x))+.5f*(extent-1);
        };
        u0=origin((axis+1)%3);v0=origin((axis+2)%3);disturbed=false;
        strength=.87f*std::clamp((131.f-f.clearance)*.035f,0.f,1.f);
    }
    void crown(Vec center,float radius,float height,float light,float density){
        const float q[]={center.x,center.y,center.z};
        float a=q[(axis+1)%3]/step+u,b=q[(axis+2)%3]/step+v,z=q[axis];
        float halo=radius*1.17f+1.42f;
        float diameter=halo/step;
        if(std::abs(z)>182.f||a+diameter<0||b+diameter<0||a-diameter>=side||b-diameter>=side)return;
        float scale=1.f/(diameter*diameter);
        float mass=density*(radius/halo);
        for(int j=std::max(0,int(b-diameter));j<=std::min(side-1,int(b+diameter));j++)
            for(int i=std::max(0,int(a-diameter));i<=std::min(side-1,int(a+diameter));i++){
                float r2=((i-a)*(i-a)+(j-b)*(j-b))*scale;
                if(r2>=1.f)continue;
                grid.add(j*side+i,mass*(1.f-r2),z,height*(1.17f-.431f*r2),light);
            }
    }
    inline V echo(V source,V origin,V reflected,F t,F face,F wet,F direct,const V* incident=nullptr)const{
        F influence=smooth(.85f,.36f,face)*smooth(100.f,49.f,t)*wet*strength;
        if(!any(influence>0.f))return source;
        auto orient=[&](V p){return axis==0?V(p.y,p.z,p.x):axis==1?V(p.z,p.x,p.y):p;};
        V p=orient(origin),r=orient(reflected);
        F shade=0,light=0;
        #pragma GCC unroll 1
        for(float travel:{4.f,9.f,14.f,20.f,27.f,36.f,48.f,65.f,83.f}){
            V q=p+r*travel;
            F x=q.x*(1.f/step)+u,y=q.y*(1.f/step)+v;
            F cut=smooth(float(side)/2-2.f,float(side)/2-13.f,hi(absF(x-side*.5f),absF(y-side*.5f)));
            F ix=lo(side-2.f,hi(0,floorF(x))),iy=lo(side-2.f,hi(0,floorF(y)));
            F slot=ix+iy*float(side),fx=sat(x-ix),fy=sat(y-iy);
            auto field=[&](const float* plane){
                F a=Horizon::gather(plane,slot),b=Horizon::gather(plane,slot+1.f);
                F c=Horizon::gather(plane,slot+float(side)),d=Horizon::gather(plane,slot+float(side+1));
                return mix(mix(a,b,fx),mix(c,d,fx),fy);
            };
            F energy=field(grid.w);
            if(!any(energy>0.f))continue;
            F inv=1.f/hi(.00001f,energy);
            F mid=field(grid.height)*inv;
            F spread=hi(.8f,field(grid.variance)*inv-sq(mid));
            F profile=sat(1.f-sq(q.z-mid)/(spread+sq(.044f*travel)));
            F weight=sat(energy*profile*(1.58f-.007f*travel))*cut*(1.f-shade);
            shade=shade+weight;
            light=light+weight*(field(grid.green)*inv);
        }
        V radiance=V(.147f,.261f,.115f)*light*(.28f+.879f*direct)+V(.023f,.047f,.066f)*shade;
        if(incident)radiance=(V(.147f,.261f,.115f)*light+V(.023f,.047f,.066f)*shade)*(*incident);
    return source+(radiance-source*shade)*influence;
    }
};
}
