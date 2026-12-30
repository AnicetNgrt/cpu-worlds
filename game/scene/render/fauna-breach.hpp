#pragma once
// Included after Lens. A swimming stroke deposits two pulses in the
// local mean surface. Their time origin is solved in the same mechanical
// coordinates as the swimmer, including when a region has missed frames.
struct Breach {
    Vec center,along,across,normal;
    float age,drive,radius,phase,front,sigma,k,life,spread,seal,haze,invSpeed,energy,seed;
    float visibility,alongSpeed,gravity,upSpeed,groupSpeed;
    Genome burst{};
    bool landing=false;
    Bounds clip,plane;
    bool solve(const Lens& lens,const Home& home,const Pose& a,int slot,int sign,double alpha){
        const double g=home.gravity;
        const double period=4.8+3.1*home.genome.draw(15);
        const double start=flight::schoolTime(home,slot,a.genome);
        const double apex=.68+.912*a.genome.draw(20);
        const double half=std::sqrt(2.*apex/g);
        const double velocity=g*half;
        const double lead=std::min(.361,.37*a.size/velocity+.078);
        const double zero=start+.5*period+sign*half;
        const double sample=std::floor((a.time-zero+lead)/period);
        const double impact=zero+period*sample;
        const double t=a.time-impact;
        if(t< -lead||t>2.42)return false;
        Pose crossing(home,slot,impact);
        D up=home.axes.v;
        Basis path=Basis::forward(crossing.axes.u-up*crossing.axes.u.dp(up),up);
        const double wavelength=.913*a.size;
        const double wave=tau/wavelength;
        const double c=std::sqrt(g/wave);
        // Flux follows the group speed while individual crests travel
        // through it. The source moves only during hull passage.
        const double dt=std::max(0.,t);
        const double progress=ease((t+lead)/(2.*lead));
        const double wakeShift=std::min(.19*crossing.move,.564*a.size);
        const double bulge=.203*a.size;
        const double scale=bulge*(sign>0?1.:.77);
        const double head=scale+.5*c*dt;
        const double width=.256*a.size+.123*c*dt;
        const double tail=scale+.25*c*dt;
        const double extent=(head+2.7*width)*1.246+.96;
        const double gain=alpha*ease((t+lead)/lead)*ease((2.42-dt)/.77);
        const D anchor=crossing.origin-lens.eye;
        clip=lens.sphere(anchor,extent+2.*wakeShift);
        if(clip.empty()||!(gain>.00001))return false;
        // The ocean evaluator returns zero outside either |Y| < 0.98 m
        // or a ball of radius extent. For grazing views project the
        // intersection against each lens axis. Use the tighter support
        // of a ball and a cylinder enclosing the vertical slice.
        auto bound=[&](D axis){
            double q=std::min(1.,std::abs(axis.dp(up)));
            double cyl=extent*std::sqrt(1.-q*q)+.98*q;
            return std::min(extent,cyl)+.004;
        };
        plane=lens.screen(anchor,bound(lens.right),bound(lens.up),bound(lens.forward));
        center=anchor.f32();
        along=path.u.f32();across=path.w.f32();normal=up.f32();
        age=float(t);
        landing=sign>0;
        alongSpeed=float(crossing.move);
        upSpeed=float(velocity);
        gravity=float(g);
        groupSpeed=float(.5*c);
        visibility=float(alpha);
        drive=float(wakeShift*(2.*progress-1.));
        radius=float(bulge);spread=float(extent);
        k=float(wave);phase=float(c*dt*wave+.58);
        front=float(head);
        sigma=float(width);
        life=float(gain);
        seal=float(tail);
        haze=float(gain*(sign>0?.946:.644)*std::exp(-dt*(sign>0?1.073:1.524)));
        invSpeed=float((sign>0?-1.:1.)/velocity);
        energy=float(.32*gain*(sign>0?1.:.828)*std::sqrt(scale/head)*std::exp(-dt*.71));
        unsigned epoch=uint32_t(int64_t(sample));
        burst=Genome{scramble(a.genome.id+epoch+uint32_t(sign)*0x4af03u)};
        seed=float(37.*burst.draw(77));
        return true;
    }
    void apply(V p,F width,F share,V& slope,F& foam,F& variance)const{
        V relative=p-V(center);
        // A cell cannot cross a land bank or appear on another surface.
        F r2=dot(relative,relative);
        auto active=(share>0.f)&(r2<spread*spread);
        if(!any(active))return;
        V f=V(along),v=V(across),n=V(normal);
        F x=dot(relative,f)-drive;
        F z=dot(relative,v);
        F height=dot(relative,n);
        F link=smooth(.98f,.38f,absF(height));
        F fade=mask(sat(share)*link,active);
        if(!any(fade>0.f))return;
        F impulse=lo(.125f,hi(-.125f,height*invSpeed))*smooth(.631f,.113f,F(age));
        x=x-alongSpeed*impulse;
        constexpr float squash=.81f;
        x=x*squash;
        F actual=sqrtF(.0001f+x*x+z*z);
        F contact=actual-front+groupSpeed*impulse;
        F smoothWidth=sqrtF(sq(F(sigma))+.33f*sq(width));
        F radial=smooth(2.42f,0.f,absF(contact)/smoothWidth);
        F nx=x/actual,nz=z/actual;
        F incidence=sel(nx>0.f,.953f+.047f*nx,.953f+.267f*nx);
        F resolved=smooth(3.77f,.391f,k*width);
        F ripple=sine(k*(actual-.263f*radius+2.f*groupSpeed*impulse)-phase);
        F amplitude=radial*incidence*energy*fade;
        V gradient=f*(nx*squash)+v*nz;
        slope=slope+gradient*(amplitude*ripple*resolved);
        variance=variance+sq(amplitude)*(.43f*sat(1.f-sq(resolved)));
        // A thin advancing band of air, a slower wake and a transient
        // broken crown surround the same splash. Texture follows the
        // deposited material, never the observer or the image grid.
        auto airborne=fade*smooth(3.21f,.815f,actual/hi(hi(.001f,seal+radius),front+sigma))>0.f;
        if(!any(airborne))return;
        F order=1.f/hi(.071f,radius);
        V chart(nx*1.35f+x*order,nz*1.35f+z*order,F(seed+.43f*age)+actual*order);
        F spread0=smooth(.76f,.159f,width*order);
        F cloud=noise(chart*V(2.15f,2.44f,2.171f));
        F finger=noise(V(nx*2.7f,nz*2.7f,F(seed+age*.143f)));
        F rim=actual+.5f*groupSpeed*impulse-(1.f+.316f*finger+.237f*cloud)*seal;
        F born=smooth(1.f,.31f,actual/hi(.001f,seal+radius));
        F crown=smooth(1.f,0.f,absF(rim)/hi(.001f,.564f*radius+.192f*age+width));
        F dust=.348f*born+.74f*crown+.149f*radial;
        F beads=noise(chart*V(8.7f,9.13f,7.44f)+V(.371f,.291f,.412f)*cloud);
        F lace=1.f+.788f*cloud*spread0+.843f*beads*smooth(.28f,.064f,width*order);
        F veil=mask(sat(haze*fade*dust*lace*sat(.927f-.488f*finger)),airborne);
        foam=foam+(1.f-foam)*veil;
    }
};
