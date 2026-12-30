#pragma once
#include <cstdlib>
#include "fauna-reserve.hpp"

// Continuous group paths in the same local metres and mechanical seconds
// as Home. A follower samples its predecessor's path one reaction interval
// later. Evaluate the delay analytically so cuts, clock seeks, skips and
// independent workers see exactly the same formation at any date.
namespace peri::fauna::flight {
inline bool bit(const char* name){
    const char* p=std::getenv(name);
    return p&&p[0]=='1'&&!p[1];
}
inline bool birds(){
    static const bool take=1;
    return take;
}
inline bool pods(){
    static const bool take=1;
    return take;
}
inline bool enabled(Species kind){return kind==Species::tidal?pods():birds();}

// Recruit only on productive feeding grounds already admitted by the
// survey. Extend behind the leader along the surveyed orbit. Never widen
// the swept corridor, move a nest, or seed from the viewer.
inline int count(const Home& h){
    int n=h.flock;
    if(h.legs||n<3||h.size>3.512||h.kind==Species::tidal||h.kind==Species::cloudwhale||!birds())return n;
    double supply=.84*h.habitat.food+.16*h.habitat.moisture;
    double gather=ease((supply-.28)/.62)*ease((h.genome.draw(648)-.51)/.49);
    int wings=h.kind==Species::crest?7:h.kind==Species::scythe?11:h.kind==Species::shoalwing?13:1;
    // The flight fits on less than two thirds of the circle. Preserve the
    // seated group even at a tight turn with no further trailing room.
    int rows=int(1.44*h.route/h.size);
    return std::max(n,std::min(1+2*rows,n+2*int((wings+1)*gather)));
}

// Position and its first two derivatives on the mechanical clock.
struct Motion {
    double x,v,a;
    constexpr Motion(double f=0.,double d=0.,double q=0.):x(f),v(d),a(q){}
    friend Motion operator+(Motion p,Motion q){return {p.x+q.x,p.v+q.v,p.a+q.a};}
    friend Motion operator-(Motion p,Motion q){return {p.x-q.x,p.v-q.v,p.a-q.a};}
    friend Motion operator*(Motion p,Motion q){return {p.x*q.x,p.x*q.v+p.v*q.x,p.a*q.x+2.*p.v*q.v+p.x*q.a};}
};
inline Motion wave(Motion x){
    const double s=std::sin(x.x),c=std::cos(x.x);
    return {s,c*x.v,c*x.a-s*x.v*x.v};
}
inline Motion gate(Motion x){
    if(x.x<=0.)return 0.;
    if(x.x>=1.)return 1.;
    return x*x*x*(10.+x*(6.*x-15.));
}
inline double schoolTime(const Home& h,int i,const Genome& g){
    if(!pods())return g.draw(10)*5.7+h.genome.draw(32)*2.1;
    // The next swimmer reacts before reaching its predecessor's splash.
    // The same instant also drives the inverse solve in Breach.
    const double delay=2.39*h.size/(h.route*h.pace);
    return h.genome.draw(32)*2.1+(.54+.24*h.genome.draw(651))*i*delay+.043*g.swing(650);
}

template<class State> inline void travel(State& p,const Home& h,int i){
    const auto kind=h.kind;
    const bool water=kind==Species::tidal,mantle=kind==Species::cloudwhale;
    const bool sea=kind==Species::scythe,forest=kind==Species::crest,ice=kind==Species::shoalwing;
    const bool vent=kind==Species::kilnwing;
    const auto& g=h.genome;const auto& member=p.genome;
    const double r=h.route,S=h.size,s=p.size,gravity=h.gravity,hand=g.draw(28)>.5?-1.:1.;
    const double stride=water?2.39:mantle?2.56:forest?2.31:ice?2.58:2.47;
    const int rank=(water||mantle)?i:(i+1)/2;
    const double flank=i==0?0.:(i&1?1.:-1.);
    const double offset=rank*stride+.064*member.swing(654)+.04*flank;
    const Motion clock(p.time,1.),age(p.age,std::sqrt(gravity/s));
    // Propagate the turn, lift and change of spacing along the flight.
    const Motion q=h.pace*clock-offset*(S/r);
    const Motion path=q+.093*wave(.63*q+tau*g.draw(7))+.022*wave(1.65*q+tau*g.draw(33));
    const Motion theta=hand*path+tau*g.draw(31);
    const Motion gust=wave((forest?2.2:mantle?.79:1.39)*q+tau*g.draw(656));
    const Motion open=gate(.52+.56*gust+.16*wave(3.04*q+tau*g.draw(661)));
    const Motion drift=.061*wave(2.*theta)+.033*wave(q*.83+tau*g.draw(7));
    Motion lateral=0.;
    if(i){
        if(water)lateral=flank*(.41+.30*open);
        else if(mantle)lateral=flank*(.67+.47*open);
        else{
            const int reserved=std::max(1,h.flock/2);
            const double width=std::min(1.197*reserved,std::max(.905,.204*r/S));
            const double fan=std::min(1.,double(rank)/reserved);
            // Outer ranks tuck in on a turn, then open into a staggered
            // echelon. A small wing-specific bias breaks mirror symmetry.
            const Motion widthChange=ice?.64+.34*open:forest?.08+.89*open:.25+.72*open;
            lateral=flank*(.884+(width-.905)*fan*widthChange+.018*member.swing(659));
        }
    }
    const Motion radius=r*(1.+drift)+lateral*S;
    const D radial=h.axes.rotate(fold(theta.x));
    const D ahead=radial.cross(h.axes.v);
    const double u=radius.x*theta.v;
    const double v2=u*u+radius.v*radius.v;
    const D horizontal=ahead*u+radial*radius.v;
    Motion z=0.,slow=0.;
    double roll=0.;
    if(mantle){
        // A pressure-following dive and a grazing pass travel through the
        // pod. The low stroke stays independent of the shared buoyancy.
        Motion inhale=.68*q+tau*g.draw(12);
        z=S*(.49*wave(inhale)+.312*flank+.215*wave(.086*age)+.144*gust);
        p.beat=.213*p.age+1.81*std::sin(inhale.x)+tau*member.draw(11);
        p.activity=.58+.34*std::sin(inhale.x);
        p.turn=.29*std::sin(.54*q.x)+.052*member.swing(23);
        roll=.12*std::sin(.887*p.beat)+.036*flank;
    }else if(water){
        const double period=4.8+3.1*g.draw(15);
        const double start=schoolTime(h,i,member);
        const double t=period*(frac((p.time-start)/period)-.5);
        const double apex=.68+.912*member.draw(20);
        const Motion quiet=-1.876+.152*wave(.947*age)+.055*gust;
        const Motion free(apex-.5*gravity*t*t,-gravity*t,-gravity);
        const Motion blend=(free-quiet+.521)*(1./1.042);
        if(blend.x<=0.)z=quiet;
        else if(blend.x>=1.)z=free;
        else z=quiet+.521*blend*blend;
        p.beat=tau*.278*r*path.x/(.508*s)+tau*member.draw(28);
        p.activity=.68-.375*cap(blend.x);
        p.turn=.095*std::sin(p.beat);
        roll=.116*std::cos(p.beat);
    }else{
        // Swooping coastal terns, canopy bursts, long cold-water flights
        // and broad-winged thermal flights use different stroke envelopes.
        const Motion column=.831*q+tau*g.draw(36);
        const Motion updraft=wave(column+tau*.25);
        const Motion hunt=gate(.43+.58*wave(1.13*q+tau*g.draw(32)));
        const Motion burst=wave(2.36*q+tau*g.draw(677));
        const Motion wind=wave(.192*age);
        Motion active=gate(.52+.34*gust+.14*wind);
        Motion climb=.091*wave(column);
        if(sea){
            active=gate(.23+.71*hunt+.18*wind-.25*updraft);
            climb=.046*wave(column)+.063*(1.-2.*hunt);
        }else if(forest){
            active=gate(.61+.41*burst+.18*gust+.14*wind);
            climb=.046*wave(column)+.041*wave(2.68*q+tau*g.draw(21));
        }else if(ice){
            active=gate(.62+.52*gust+.083*wind);
            climb=.081*wave(column)+.015*burst;
        }else{
            const double lift=vent?.32+.66*h.thermalLift:.66;
            active=gate(.645-.79*lift*(.5+.5*updraft)+.17*wind+.125*gust);
            climb=.114*wave(column);
        }
        // Strouhal scaling uses the travelled arc. No wrap in the phase
        // sent to secondary feathers, which move at subharmonic rates.
        const Motion stroke=tau*.269*r/(.586*s)*path+tau*member.draw(14);
        p.beat=stroke.x;
        p.activity=active.x;
        p.turn=.233*hand*std::cos(.72*q.x)+.089*flank*gust.x+.11*std::sin(.5*age.x);
        const double level=.217*std::min(rank,h.flock/2);
        slow=h.anchor+r*climb+S*(level+.102*flank*burst)+s*(.154*wave(.526*age));
        z=slow+.029*s*active*wave(stroke);
    }
    // Turn the spine along the velocity. The lift vector uses the path's
    // normal acceleration and weight. Rapid heave follows the wings and
    // is excluded from roll to avoid tipping the body each half stroke.
    D above;
    if(water||mantle)above=h.axes.v*std::cos(roll)-radial*std::sin(roll);
    else{
        const D acceleration=radial*(radius.a-u*theta.v)+ahead*(radius.x*theta.a+2.*radius.v*theta.v);
        above=h.axes.v*std::max(.48*gravity,gravity+slow.a)+acceleration;
    }
    p.origin=h.point+radial*radius.x+h.axes.v*z.x;
    p.axes=Basis::forward(horizontal+h.axes.v*z.v,above);
    p.move=std::sqrt(v2);
}
}

