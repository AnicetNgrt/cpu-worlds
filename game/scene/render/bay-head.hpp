#pragma once
// A gauge stores a transported concentration, not a dye mask. Estimate
// its contribution in the upper receiving layer from the delivered mass,
// lateral entrainment and settling. Included inside geo::littoral.
namespace stillWater {
namespace tr=hydro::trunks;
struct Delivery {
    unsigned record;
    Vec base,rest,axis,side;
    float level,length,approach,supply,depth,radius,rate;
    float spread,front,extent,minor,coarse,partition;
    static double descent(double d){
        // Ferguson and Church for water and irregular mineral grains.
        constexpr double g=1.65*9.80665;
        return g*d*d/(18.e-6+std::sqrt(.75*g*d*d*d));
    }
    void assign(unsigned k,tr::Gauge p,tr::Gauge q){
        record=(k-tr::regions-1)/tr::words;
        level=float(q.h);
        auto u=p.p,v=q.p;
        double delta[3]={v[0]-u[0],v[1]-u[1],v[2]-u[2]};
        double chord=std::sqrt(delta[0]*delta[0]+delta[1]*delta[1]+delta[2]*delta[2]);
        auto normalize=[](double* x){
            double mag=1./std::sqrt(x[0]*x[0]+x[1]*x[1]+x[2]*x[2]);
            for(int j=0;j<3;j++)x[j]*=mag;
        };
        auto normal=[](double* a,double* b,double* c){
            for(int j=0;j<3;j++)c[j]=a[(j+1)%3]*b[(j+2)%3]-a[(j+2)%3]*b[(j+1)%3];
        };
        uint32_t bits=tr::atlas.control(k);
        const auto bend=tr::curve(bits,chord);
        // A corrected, already submerged gauge has no exposed interval.
        // Its first stationary point is the head of the measured chord.
        double t=p.h<=q.h+1./1024.?0.:tr::receiving(p,q,chord,bits?&bend:nullptr,k);
        double up[3],heading[3],across[3];
        normal(u,delta,across);normalize(across);
        for(int i=0;i<3;i++){
            up[i]=u[i]+delta[i]*t+across[i]*bend.transverse(t);
            heading[i]=delta[i]+across[i]*bend.derivative(t);
        }
        normalize(up);normal(up,heading,across);normalize(across);normal(across,up,heading);
        for(int j=0;j<3;j++)up[j]*=hydro::R;
        base={hydro::whole(up[0]),hydro::whole(up[1]),hydro::whole(up[2])};
        rest={float(up[0]-base.x),float(up[1]-base.y),float(up[2]-base.z)};
        axis={float(heading[0]),float(heading[1]),float(heading[2])};
        side={float(across[0]),float(across[1]),float(across[2])};
        // The arriving jet cannot retain supercritical speed in a
        // standing pool. Use the inflow's critical-depth scale to
        // obtain a subcritical receiving layer, keeping its discharge.
        double half=p.r+(q.r-p.r)*t;
        double flow=p.flux/(2.*half);
        double speed=std::max(.01,std::min(p.speed,.55*std::cbrt(flow*9.80665)));
        double thickness=flow/speed;
        rate=float(speed);depth=float(thickness);
        supply=float(160.*(p.sediment+(q.sediment-p.sediment)*t));
        double relative=.00000165*supply/2.65;
        double fr2=speed*speed/(.00001+9.80665*relative*thickness);
        // Integral of (1-y²)³ over [-1,1] is 32/35. Choose the
        // source width so a uniform velocity carries exactly Q times
        // the delivered concentration at the receiving section.
        radius=float(half*2.1875);
        spread=float(.315+.29*fr2/(fr2+2.25));
        approach=float(std::min(1900.,std::max(3.*thickness,1.42*half)));
        // Farther out the interflow settles below the surface mixed
        // layer. Terminate it earlier at a change of actual basin.
        double run=std::min(3400.,std::max(18.,31.*half));
        double at=run/18.;
        int last=0;
        for(int b=1;b<=18;b++){
            double x=b*at;
            double norm=1./std::sqrt(1.+x*x/(hydro::R*hydro::R));
            double a=(up[0]+x*heading[0])*norm,c=(up[1]+x*heading[1])*norm,d=(up[2]+x*heading[2])*norm;
            auto pool=basin::get(a,c,d,lithosphere::steer(a,c,d));
            if(std::abs(pool.head-q.h)<.0011){last=b;continue;}
            if(b>last+1)break;
        }
        length=float(std::max(.5*half,(last+.5)*at));
        front=float(std::min(.68*length,8.*half));
        double width=radius+spread*length;
        extent=float(std::min(6600.,std::hypot(std::max(double(approach),double(length)),width+300.)+4.));
        minor=float(descent(9.e-6));coarse=float(descent(58.e-6));
        double loss=std::clamp(1.-q.sediment/std::max(.0001,p.sediment),0.,1.);
        partition=float(.18+.64*loss);
    }
    // Each lateral filament has compact support and moment W²/9.
    // Convolution with a square detector adds pitch²/12 while the
    // integrated load is unchanged. The projected layer is thin at
    // the bank. Exchanging a filament with the centre conserves Q C.
    F ribbon(F y,F width,F footprint)const{
        F blend=sqrtF(sq(width)+.75f*sq(footprint));
        return (radius/blend)*cube(sat(1.f-sq(y/blend)));
    }
    // A temporal harmonic convects with the same downstream transit
    // as the grains. Use the complete exposure epoch in double and
    // filter waves shorter than a detector or a local layer depth.
    F roll(F elapsed,F blur,double epoch,float scale,uint32_t salt)const{
        double hz=double(scale)*rate/radius;
        uint32_t bits=(record+salt)*0x85ebca6bu;
        bits=(bits^(bits>>16))*0x7feb352du;
        double phase=(bits>>8)*(1./16777216.)-epoch*hz;
        F t=elapsed*float(hz)+float(phase-std::floor(phase));
        F u=4.f*absF(t-floorF(t)-.5f)-1.f;
        F smooth=u*(1.5f-.5f*sq(u));
        return smooth/(1.f+1.66f*sq(blur*float(hz)));
    }
    // Two derivatives of the interpolated field vanish at the
    // lattice seams. Coordinates follow the same transit time as the
    // suspended grains. Evaluate their derivative across the section.
    struct Fold { F value=0,gradient=0; };
    void fold(Fold& sum,F q,F travel,F width,F blur,double epoch,
              float scale,float along,float skew,uint32_t salt,F weight)const{
        // Shift the integer origin when the clock advances. Split it
        // before conversion to float to retain the lap at a cell edge.
        double t=epoch*rate*along/radius;
        int base=int(uint32_t(int64_t(std::floor(t))));
        F x=travel*(along*rate/radius)-float(t-std::floor(t));
        F a=q*scale;
        F y=a+x*skew;
        F u=x-a*skew;
        // The global shift of y must include the same integer epoch.
        double offset=std::floor(t)*skew;
        int row=int(uint32_t(int64_t(std::floor(offset))));
        y=y-float(offset-std::floor(offset));
        F ax=floorF(u),ay=floorF(y);
        F fx=u-ax,fy=y-ay;
        I ix=addi(toI(ax),ivec(int(uint32_t(0)-uint32_t(base))));
        I iy=addi(toI(ay),ivec(int(uint32_t(0)-uint32_t(row))));
        I id=addi(addi(muli(ix,0x45d9f3b),muli(iy,0x119de1f3)),ivec(int(record^salt)));
        I up=addi(id,ivec(0x119de1f3));
        auto curve=[](F t){return t*t*t*(10.f+t*(6.f*t-15.f));};
        auto derivative=[](F t){return 30.f*sq(t*(1.f-t));};
        F A=rand(id),B=rand(addi(id,ivec(0x45d9f3b)));
        F C=rand(up),D=rand(addi(up,ivec(0x45d9f3b)));
        F sx=curve(fx),sy=curve(fy),lo=mix(A,B,sx),hi=mix(C,D,sx);
        F du=(hi-lo)*derivative(fy)-skew*mix(B-A,D-C,sy)*derivative(fx);
        F fade=1.f/sq(1.f+sq(blur*scale/width));
        F amplitude=weight*fade*(.533333f/(1.f+std::abs(skew)));
        sum.value=sum.value+(amplitude/scale)*(mix(lo,hi,sy)-.5f);
        sum.gradient=sum.gradient+amplitude*du;
    }
    struct Column { F area,speed,load,gas; };
    Column column(F x,F y,F footprint,F bed=F(0),double epoch=0.)const{
        F s=hi(0.f,x);
        F growth=spread*s;
        // A three-dimensional intrusion entrains water along both
        // margins and at its lower interface. A self-similar solution
        // H/H0 = W/W0 = U0/U has constant streamwise momentum and
        // constant discharge per unit width. Thus dt/H = dx/(H0 U0).
        F dilution=1.f+growth/radius;
        F dose=s*(1.f/(rate*depth));
        F elapsed=(.5f/rate)*s*(1.f+dilution);
        auto settle=[](F t){
            F a=lo(80.f,t)*.125f;
            F b=1.f/(1.f+a*(1.f+a*(.5f+.166666667f*a)));
            return sq(sq(sq(b)));
        };
        F retention=mix(settle(minor*dose),settle(coarse*dose),F(partition));
        // Shear rolls up between the core and the resting lake.
        // Transfer dissipates the coherent source. Paired, longer
        // eddies persist after shorter ones have lost coherence.
        F blur=(footprint+depth*dilution)*dilution/rate;
        F a=roll(elapsed,blur,epoch,.312f,0x88daa199u);
        F b=roll(elapsed,blur,epoch,.147f,0x2d0b32e1u);
        F c=roll(elapsed,blur,epoch,.066f,0x370c9eb9u);
        F exchange=.84f*(1.f-1.f/dilution);
        F core=.23f*b+.073f*c;
        F side=.42f+.18f*c;
        F bend=.46f*core+.094f*a;
        // The inflow's outer shear layer rolls up as it entrains the
        // pool. Advect the concentration support and the section flux
        // by the same transverse characteristic. The derivative is
        // positive at every scale. Both edges stay fixed at +/- 1.
        F jacobian=1.f;
        if(any((s>0.f)&(footprint<radius*.92f))){
            F width=sqrtF(sq(radius+growth)+.75f*sq(footprint));
            F q=y/width;
            F active=smooth(.92f,.23f,footprint/radius);
            F strength=active*(s/(s+1.53f*depth))*sqrtF(.49f+.51f/dilution);
            F blur=(footprint+.055f*depth)*sqrtF(dilution);
            auto turn=[&](float scale,float along,float skew,uint32_t salt,F amount){
                Fold eddy;
                fold(eddy,q,elapsed,width,blur,epoch,scale,along,skew,salt,amount*strength);
                F side=sat(1.f-sq(q));
                F derivative=1.f+side*eddy.gradient-2.f*q*eddy.value;
                jacobian=jacobian*sel(side>0.f,derivative,F(1));
                q=q+side*eddy.value;
            };
            turn(1.71f,1.04f,.47f,0x793f5b0du,.93f);
            turn(4.29f,2.81f,-.41f,0xafa5241bu,.91f);
            turn(14.1f,8.35f,.174f,0x8eaa14b9u,.88f);
            turn(44.6f,27.7f,-.38f,0x54844289u,.85f);
            y=sel((s>0.f)&(active>0.f),q*width,y);
        }
        F axisBand=ribbon(y-core*growth,radius+growth*(.54f+.084f*a),footprint);
        F high=ribbon(y-(bend+side)*growth,radius+growth*(.126f+.034f*b),footprint);
        F low=ribbon(y-(bend-side)*growth,radius+growth*(.126f-.034f*b),footprint);
        F section=mix(axisBand,mix(low,high,.5f+.33f*a),exchange);
        F mixing=smooth(-approach,0.f,x)*smooth(length,front,s);
        // Densimetric Froude F=q/sqrt(g' h³). Across the observed
        // spread of plunge points, lower values put the intrusion
        // below the ambient surface layer. The reduced gravity
        // tracks actual delivered suspended mineral mass.
        F relative=supply*(9.80665f*1.65f/2.65f*1.e-6f)*retention;
        F critical=(.78f*.78f)*relative*cube(bed)/dilution;
        F ratio=critical/(critical+sq(rate*depth));
        F plunge=sq(ratio)/(sq(ratio)+sq(1.f-ratio));
        // Integrate the buoyant acceleration along the stretching
        // stream tube. Drag limits the descent to the reduced gravity
        // velocity scale. Only the transmitted share can return to
        // the eye through the upper layer. The settling budget still
        // contains the buried load.
        F head=(.5f/(rate*rate))*relative*sq(s)*(.33333333f+.66666667f*dilution);
        F limit=sqrtF(relative*depth)*elapsed;
        F descent=head*limit/sqrtF(.000001f+sq(head)+sq(limit));
        // Incoming skylight and the returning ray each traverse
        // the clear layer above a diving density current. Truncate
        // the layer at the actual bed. Approximate exp(-x) by the
        // reciprocal below, with the old water return underneath.
        F clear=lo(descent,hi(0.f,bed-depth*dilution));
        F tau=.46f*clear;
        F cover=mix(F(1),1.f/(1.f+tau*(1.f+tau*(.5f+.166666667f*tau))),plunge);
        mixing=mixing*cover;
        // The inverse map carries J times the incoming flux per unit
        // width. Keep its concentration until the complete water column
        // is occupied. Excess transport then increases the local rate.
        F transported=mixing*section*jacobian;
        F occupancy=lo(1.f,transported);
        F rateFactor=hi(1.f,transported);
        // Use the existing inland bubble diameter, surface energy and
        // rise law. An assumed small share of the kinetic head pays
        // the submerged work. Delayed exposure follows two successive
        // equal time constants for a uniform mixed depth.
        constexpr float gravity=9.80665f,tension=.000072f,diameter=.0027f;
        const float rise=std::sqrt(.5f*gravity*diameter+2.f*tension/diameter);
        constexpr float skin=12.f*tension/(gravity*diameter);
        const float specific=rate*rate/(2.f*gravity);
        const float air=.0008f*specific*depth/(.5f*depth+skin);
        F age=elapsed*(rise/depth);
        F released=age*settle(age);
        F compressed=jacobian/(.88f+jacobian);
        F tauBubble=(1.5f*air/diameter)*released*(.12f+3.11f*sq(compressed));
        return {occupancy,(rate*depth)*rateFactor,supply*retention,tauBubble};
    }
    F section(F x,F y,F footprint)const{
        auto q=column(x,y,footprint);
        return q.area*q.load;
    }
};
struct Bay {
    // Detector pages are cubic in physical space. Dilating each
    // projection by the complete plume support handles both sides of
    // every face edge, without ordering ties or duplicate entries.
    static constexpr int pitch=16384,drift=2048;
    static constexpr double guard=.5*pitch+drift+6600.+880.;
    struct Address {
        int x,y,z;
        bool operator==(const Address& b)const{return b.x==x&&b.y==y&&b.z==z;}
    };
    Address cell={0,0,0};
    std::vector<Delivery> sources;
    void read(Address a){
        cell=a;sources.clear();
        const uint32_t* index=tr::atlas.data;
        if(!index)return;
        double c[3]={(a.x+.5)*pitch,(a.y+.5)*pitch,(a.z+.5)*pitch};
        for(int d=0;d<3;d++){
            int u=(d+1)%3,v=(d+2)%3;
            double h=std::abs(c[d]);
            if(h<guard||h+guard<std::max(std::abs(c[u]),std::abs(c[v]))-guard)continue;
            int face=2*d+(c[d]<0.);
            auto limit=[&](int dim,int s){
                double x=c[dim]+s*guard;
                double denom=x*s>=0.?h-guard:h+guard;
                double q=hydro::project(x,denom)/hydro::span+3.*s;
                return std::clamp(int(std::floor(q)),-hydro::cells,hydro::cells-1);
            };
            int left=limit(u,-1),right=limit(u,1),bottom=limit(v,-1),top=limit(v,1);
            for(int by=(bottom+hydro::cells)>>8;by<=(top+hydro::cells)>>8;by++)
            for(int bx=(left+hydro::cells)>>8;bx<=(right+hydro::cells)>>8;bx++){
                int b=(face*tr::pitch+by)*tr::pitch+bx;
                for(unsigned k=index[b];k<index[b+1];k+=tr::words){
                    int heading=(index[k]>>16)&15;
                    if(heading>=8||(index[k]&(1u<<20)))continue;
                    int i=bx*256+int(index[k]&255)-hydro::cells;
                    int j=by*256+int((index[k]>>8)&255)-hydro::cells;
                    if(i<left||i>right||j<bottom||j>top)continue;
                    int ff=face,x=i+tr::dx[heading],y=j+tr::dy[heading];
                    hydro::fold(ff,x,y);
                    unsigned tail=tr::atlas.find(ff,x,y);
                    if(!tail||!(index[tail]&(1u<<20))||((index[tail]>>16)&15)==8)continue;
                    tr::Gauge p(face,i,j,k),q(ff,x,y,tail);
                    tr::Seat::apply(p,face,i,j,k);tr::Seat::apply(q,ff,x,y,tail);
                    if(p.flux<=0.||p.speed<=0.||q.h<=0.||q.speed>0.)continue;
                    Delivery r;
                    r.assign(k,p,q);
                    double reach=.5*pitch+drift+r.extent;
                    if(std::abs((r.base.x-c[0])+r.rest.x)<=reach&&
                       std::abs((r.base.y-c[1])+r.rest.y)<=reach&&
                       std::abs((r.base.z-c[2])+r.rest.z)<=reach)sources.push_back(r);
                }
            }
        }
    }
    static const Bay& at(Address a){
        static thread_local Bay tile[8];
        static thread_local int recent=0;
        if(tile[recent].cell==a)return tile[recent];
        for(int i=0;i<8;i++)if(tile[i].cell==a){recent=i;return tile[i];}
        recent=(recent+1)&7;
        tile[recent].read(a);
        return tile[recent];
    }
    F supply(const hydro::Chart& c,V p,F level,F footprint,F bed,double epoch,F& air,V facet,F variance)const{
        F portion=0,volume=0,mass=0;
        air=F(0);
        for(const auto& r:sources){
            auto matched=absF(level-r.level)<.0011f;
            if(!any(matched))continue;
            V d=(V(c.base)-V(r.base))+p+(V(c.rest)-V(r.rest));
            auto on=matched&(dot(d,d)<r.extent*r.extent);
            if(!any(on))continue;
            F x=dot(d,V(r.axis)),y=dot(d,V(r.side));
            auto live=on&(x> -r.approach)&(x<r.length)&(absF(y)<r.radius+r.spread*hi(0.f,x)+220.f);
            if(!any(live))continue;
            // The fluxes from distinct terminal arms add. Mix their
            // suspended mass over the union of occupied columns, so
            // overlapping arms share the same clear ambient water.
            auto q=r.column(x,y,footprint,hi(0.f,bed),epoch);
            F fraction=mask(q.area,live);
            F flux=fraction*q.speed;
            volume=volume+flux;
            mass=mass+flux*q.load;
            // Rising packets spend longer at the upstream face of
            // a crest. Integrate the nonlinear response over the
            // unresolved projected slope. Its variance is half the
            // trace of the unresolved wave covariance.
            F tilt=0.f-dot(facet,V(r.axis));
            auto fn=[](F x){return .124f+4.03f*sq(smooth(-.052f,.213f,x));};
            F wing=sqrtF(hi(0.f,variance)*1.5f);
            F face=((fn(tilt-wing)+fn(tilt+wing))+4.f*fn(tilt))*(1.f/6.f);
            // Reserve a quarter of the column for the diffuse
            // suspension. The rest collects at the advancing face.
            face=.25f+.75f*face;
            air=air+fraction*q.gas*face;
            portion=portion+(1.f-portion)*fraction;
        }
        return mass*(portion/hi(1.e-16f,volume));
    }
    static F mixIn(const hydro::Chart& c,V p,F level,F footprint,F wet,F bed=F(0),double epoch=0.,F* veil=nullptr,V facet=V(0),F variance=F(0)){
        auto allowed=(level>0.f)&(footprint<210.f)&(wet>0.f);
        if(!tr::atlas.data||!any(allowed))return F(0);
        auto atLane=[](F a,int l){return a.v[l];};
        auto page=[&](int i){
            auto cell=[](float a,float b,float q){
                double x=(double(a)+b)+q;
                return x<2.e7&&x> -2.e7?int(std::floor(x/pitch)):0;
            };
            return Address{cell(c.base.x,c.rest.x,atLane(p.x,i)),cell(c.base.y,c.rest.y,atLane(p.y,i)),
                           cell(c.base.z,c.rest.z,atLane(p.z,i))};
        };
        // Most packets fit in one halo, including adjacent detector
        // cuts and telephoto views. Extremely oblique rays can split
        // many pages. Re-evaluate only those lanes beyond the halo.
        Address id=page(0);
        V site((id.x+.5f)*pitch,(id.y+.5f)*pitch,(id.z+.5f)*pitch);
        V delta=(V(c.base)-site)+p+V(c.rest);
        auto edge=allowed&(hi(absF(delta.x),hi(absF(delta.y),absF(delta.z)))>(pitch*.5f+drift-8.f));
        F foam;
        F load=at(id).supply(c,p,level,footprint,bed,epoch,foam,facet,variance);
        if(any(edge)){
            F keep=mask(F(1),edge);
            for(int j=0;j<int(sizeof(F)/4);j++)if(keep.v[j]>0.f){
                F local;
                F q=at(page(j)).supply(c,p,level,footprint,bed,epoch,local,facet,variance);
                foam.v[j]=local.v[j];
                load.v[j]=q.v[j];
            }
        }
        F resolved=mask(smooth(210.f,72.f,footprint),allowed);
        if(veil)*veil=mask(foam*resolved,allowed);
        return mask(load*resolved,allowed);
    }
};
} // namespace stillWater
