#pragma once
#include "fauna-reserve.hpp"
#include "fauna-flight.hpp"

namespace peri::fauna {
// Kinematics in the body-fixed frame. A unit here is a metre. Periodic
// motion is evaluated on the precise mechanical clock, independent of the
// optical shutter, solar rate, regional dispatch order and worker lifetime.
struct Pose {
    D origin;
    Basis axes;
    double size=0,age=0,move=0,activity=0,beat=0,span=0,feed=0,turn=0;
    D foot[Home::maxlegs];
    Basis sole[Home::maxlegs];
    Genome genome{};
    Species kind;
    double young=0.,alert=0.,understory=0.,sample=0.,lift=0.;
    double time;
    static double behaviour(const Genome& g,double t,unsigned channel,double low,double high){
        double dur=low+(high-low)*g.draw(channel);
        double v=frac(t/dur+g.draw(channel+1));
        return ease(1.-std::abs(v*2.-1.));
    }
    // Each feeding bout contains integral steps and exactly one transfer.
    // The clock is directly seekable, including negative replay time. Its
    // acceleration is continuous at the beginning and end of every leg.
    struct Bout {double gait,speed,still;};
    Bout walk(const Home& home,const social::Response* cue=nullptr)const{
        if(home.route<=0.)return {0.,0.,1.};
        if(home.group.trail.period>0.){
            auto m=cue?cue->motion:social::Response::evaluate(home,time).motion;
            return {m.angle,m.speed,m.still};
        }
        const auto g=home.genome;
        const int steps=home.mealStride();
        const double idle=(9.+13.*g.draw(62))*(.73+.61*home.habitat.food);
        const double period=steps+1.+idle;
        double phase=time*home.pace+period*g.draw(63);
        double epoch=std::floor(phase/period);
        Genome rng{scramble(g.id^uint32_t(int64_t(epoch)))};
        double launch=idle*(.18+.64*rng.draw(11));
        // A rigid shell needs longer to lift its tripod, especially
        // on the lateral stroke. Reuse part of the feeding pause on
        // either side. Every bout still ends at its original epoch.
        bool plated=home.legs==6&&stride::enabled();
        double duration=plated?(home.sidling?1.18:1.085):1.;
        double extension=(steps+1.)*(duration-1.);
        if(plated)launch=std::clamp(launch-.5*extension,1.2,idle-extension-1.2);
        double tick=phase-period*epoch-launch;
        constexpr double rest=Home::haltPhase;
        const double base=epoch*steps+rest;
        if(tick<=0.)return {base,0.,ease(-tick*.86)};
        if(tick>=steps+1.+extension)return {base+steps,0.,ease((tick-steps-1.-extension)*.86)};
        if(plated)tick/=duration;
        auto easeIn=[](double t){return t*t*t*(1.-.5*t);};
        if(tick<=1.)return {base+easeIn(tick),ease(tick),0.};
        if(tick>=steps){
            double left=steps+1.-tick;
            return {base+steps-easeIn(left),ease(left),0.};
        }
        return {base+tick-.5,1.,0.};
    }
    struct Shift { double foot=0.,weight=0.;D seat; };
    static Shift settle(const Home& home,double age){
        const auto& support=home.alternate;
        if(support.leg<0||home.route>0.)return {};
        // Time is in units of sqrt(body length / local gravity). On both
        // strokes the mass transfers onto the planted polygon first.
        // Nothing slides during the variable pause on either print.
        const auto& id=home.genome;
        double period=33.+37.*id.draw(452);
        double gap=11.+.355*(period-23.);
        double t=frac(age/period+id.draw(453))*period;
        auto transfer=[](double t){
            return ease(t/2.1)*ease((7.-t)/3.);
        };
        double s=ease((t-2.1)/1.9)-ease((t-gap-2.1)/1.9);
        double w=transfer(t)+transfer(t-gap);
        D seat{};
        if(w>0.){
            const auto& bed=home.rests[0];
            for(int i=0;i<home.legs;i++)if(i!=support.leg)seat=seat+bed.foot[i];
            seat=seat-home.axes.v*seat.dp(home.axes.v);
            seat=seat*(.66/(home.legs-1.));
            seat=seat+home.axes.w*((support.leg?-.018:.018)*home.size);
        }
        return {s,w,seat*w};
    }
    void land(const Home& home){
        auto smoothTerrain=[&](int k){
            int i=(k+Home::steps)%Home::steps;return home.rests[i].height;
        };
        auto cue=social::Response::evaluate(home,time);
        auto bout=walk(home,&cue);
        double gait=bout.gait;
        double t=frac(gait/Home::steps)*Home::steps;
        move=bout.speed;
        auto rest=home.track(t);
        axes=home.trackFrame(t);
        double pulse=std::cos(gait*2.*tau);
        double sway=std::sin(gait*tau);
        // Keep the planted interval absolutely fixed; only interpolate a
        // foot during swing, with zero speed at touch-down and lift-off.
        D aft{},fore{},left{},right{};
        Shift shuffle=settle(home,age);
        for(int i=0;i<home.legs;i++){
            double cycle=t-Home::delay(i,home.legs);
            int k=int(std::floor(cycle))+Home::steps;
            D a=home.rests[k%Home::steps].foot[i],b=home.rests[(k+1)%Home::steps].foot[i];
            double duty=home.stance(k,i);
            double s=home.route>0.?ease((frac(cycle)-duty)/(1.-duty)):0.;
            bool step=home.route<=0.&&i==home.alternate.leg;
            if(step){b=home.alternate.point;s=shuffle.foot;}
            D supporting=lerp(a,b,s);
            double lift=.086*size+.61*std::abs((b-a).dp(home.axes.v));
            foot[i]=supporting+home.axes.v*(lift*(4.*s*(1.-s)));
            // A planted hoof owns a complete transform. Its origin stays
            // fixed, and the toe cannot sweep sideways as the body turns.
            auto planted=[&](int index){
                auto contact=home.trackFrame(index+Home::delay(i,home.legs)+.5*home.stance(index,i));
                const D* rests=home.rests[index%Home::steps].foot;
                D right=rests[i|1]-rests[i&~1];
                D forward=rests[i%2]-rests[home.legs-2+i%2];
                D normal=right.cross(forward).unit();
                if(normal.dp(contact.v)<.79)normal=contact.v;
                const auto& slope=home.rests[index%Home::steps].grade[i];
                if(slope.known())normal=slope.up(home.axes);
                return Basis::forward(contact.u-normal*normal.dp(contact.u),normal);
            };
            auto source=planted(k%Home::steps);
            if(s==0.)sole[i]=source;
            else{
                auto target=planted((k+1)%Home::steps);
                if(step){
                    const D normal=home.alternate.grade.up(home.axes);
                    target=Basis::forward(home.axes.u-normal*normal.dp(home.axes.u),normal);
                }
                sole[i]=Basis::forward(lerp(source.u,target.u,s),lerp(source.v,target.v,s));
            }
            if(i<2)fore=fore+supporting;
            if(i>=home.legs-2)aft=aft+supporting;
            if(i&1)right=right+supporting;else left=left+supporting;
        }
        // Slow the trunk response, keeping the shank well separated from
        // the animals' own sternum. Suppress stance bob from a toe in air.
        double supportT=home.sidling?t-Home::haltPhase:t;
        int k=int(std::floor(supportT));double f=frac(supportT),u=1.-f;
        double h=(smoothTerrain(k-1)*u*u*u+smoothTerrain(k)*(4.-3.*f*f*(2.-f))
                 +smoothTerrain(k+1)*(4.-3.*u*u*(2.-u))+smoothTerrain(k+2)*f*f*f)/6.;
        auto up=axes.v;
        double slope=std::clamp((fore-aft).dp(up)*.56/size,-.31,.31);
        double cant=std::clamp((right-left).dp(up)*.37/size,-.17,.17);
        double stance=home.legs==6?.427:kind==Species::snowhoof?.618:.736;
        double breath=.0087*std::sin(age*.57)+.004*std::cos(age*1.126);
        double chest=(stance+breath+.019*pulse*move)*size;
        D shift{};
        if(home.legs==6){
            // A jointed ground creature braces all six pads before
            // lifting the shell to expose the collector vanes. Each
            // sampling sweep follows the head, not the observer.
            const bool ash=kind==Species::basaltback;
            const double slow=behaviour(genome,time,491,4.7,9.3);
            const double quick=behaviour(genome,time,493,1.53,2.38);
            const double drive=ash?.184+.66*home.habitat.food:.361+.49*home.habitat.moisture;
            const double steady=(1.-shuffle.weight)*bout.still;
            sample=(.71*quick+.29*slow)*(.32+.68*steady);
            lift=steady*ease(.62*slow+.38*sample)*(.481+.519*drive);
            if(cue.blend>0.){
                // Stop probing and fold the feeding vanes before a move.
                // Cinder collectors salute a visual cue. Basaltbacks
                // brace low until a thermal disturbance has passed.
                double open=cap(cue.graze+.67*cue.watch);
                double listen=cap(cue.alarm+cue.seek);
                double vent=ash?.74*open*(1.-listen):.74*open+.45*cue.alarm;
                lift+=(vent*steady-lift)*cue.blend;
                sample+=(cap(.14+.68*open+.23*cue.glance)-sample)*cue.blend;
                chest-=size*(ash?.032:.019)*cue.alarm;
            }
            double lean=.051*std::sin(age*.97+genome.draw(497)*tau);
            shift=axes.u*((sample-.19)*.092*steady*size)+axes.w*(lean*lift*size);
            chest+=size*(.117*lift+.031*sample);
        }
        if(cue.rest>0.)chest-=size*cue.rest*(home.snow?.034:home.legs==6?.014:.016);
        origin=home.point+rest+up*(h+chest)+axes.w*(.034*size*move*sway);
        origin=origin+shuffle.seat+shift;
        axes=Basis::forward(axes.u+up*(.562*slope+.019*sway*move),
                            up-axes.w*(.475*cant+.045*move*sway));
        if(home.legs==4&&stride::enabled()){
            // A small standing preload keeps all four shoulders inside
            // the coat. Knees and shoulder blades absorb short motions,
            // so a hoof rising over a stone cannot launch the whole body.
            double load=.011+.029*ease((home.highest/size-.006)/.132);
            origin=origin-up*(size*load);
        }
        for(int i=0;i<home.legs;i++)foot[i]=(home.point+foot[i])-origin;
        beat=gait*tau;
        activity=.63*std::sin(age*.921)+.37*std::cos(age*.577);
        feed=home.feedLimit*ease((behaviour(genome,time,18,8.,17.)-.24)*2.1)*(.113+.887*bout.still);
        turn=.62*std::sin(age*.15)+.37*std::sin(age*.551)+.18*std::sin(age*1.13);
        auto& herd=home.group;
        if(herd.trail.period>0.){
            D toward=(cue.companion+home.point-origin).unit();
            double eye=axes.w.dp(toward);
            double distance=axes.u.dp(toward);
            double lead=std::clamp(1.69*eye*(1.12-.32*distance),-1.6,1.6);
            double together=(.48+.38*young)*cue.seek;
            double glance=std::max(cue.glance,together);
            double follow=turn*(1.-glance)+lead*glance;
            double warning=1.83*axes.w.dp(cue.disturbance);
            double attention=cap(cue.listen+.84*cue.watch);
            turn+=(follow*(1.-attention)+warning*attention-turn)*cue.blend;
            alert=cap(cue.alarm+.68*cue.watch);
            // The head only descends to an already surveyed meal reach.
            double eat=home.feedLimit*cue.graze*(.113+.887*bout.still);
            feed+=(eat-feed)*cue.blend;
        }else if(herd.member){
            double heard=time-herd.response;
            double glance=behaviour(herd.cue,heard,174,11.,24.);
            double attention=ease((glance-.62)*2.87);
            double collective=ease((behaviour(herd.cue,heard,178,11.,18.)-.25)*2.);
            alert=ease((behaviour(herd.cue,heard,181,31.,53.)-.938)*16.2);
            double together=(.482+.205*young)*collective;
            double browse=(.113+.887*bout.still)*home.feedLimit;
            feed=((1.-together)*feed+together*browse)*(1.-alert)*(1.-.451*attention);
            double glanceTarget=1.482*axes.w.dp(herd.bearing);
            double sound=herd.cue.swing(197)*1.23;
            turn=turn*(1.-attention)+glanceTarget*attention;
            turn=turn*(1.-alert)+sound*alert;
        }
        feed*=1.-.52*shuffle.weight;
        turn+=shuffle.weight*(home.alternate.leg==0?.147:-.147);
        if(home.legs==6){
            turn+=.388*std::sin(.85*age)*sample;
            feed*=1.-.52*lift;
        }
    }
    void cruise(const Home& home,int i){
        if(flight::enabled(kind)){flight::travel(*this,home,i);return;}
        const auto h=home.genome;
        const bool aquatic=kind==Species::tidal;
        const bool mantle=kind==Species::cloudwhale;
        const double g=home.gravity;
        const double r=home.route;
        const double body=size;
        const double hand=h.draw(28)>.5?-1.:1.;
        const double s=time*home.pace;
        const double latitude=hand*.146*std::sin(.47*s+h.draw(7)*tau);
        const double angle=fold(hand*s+tau*h.draw(31)+latitude);
        const double line=i==0?0.:(i&1?1.:-1.);
        const double row=(i+1)/2;
        const double order=mantle?1.18:aquatic?2.36:1.55;
        const double shift=order*home.size/r;
        // Echelon positions are separated in both radius and longitude.
        // Following animals travel through a different part of each turn.
        const double a=angle-hand*(row*shift+.093*shift*std::cos(age*.53));
        const double spread=line*row*home.size*(mantle?1.19:aquatic?.73:1.207);
        const double drift=.064*std::sin(2.*a)+.071*std::sin(a+.23*s);
        const double rs=(1.+drift)*r+spread;
        const double dtheta=hand*(home.pace*(1.+.06862*std::cos(.47*s+h.draw(7)*tau))
            +.093*shift*.53*std::sqrt(g/body)*std::sin(age*.53));
        const double dr=r*(.128*std::cos(2.*a)*dtheta+.071*std::cos(a+.23*s)*(dtheta+.23*home.pace));
        D left=home.axes.rotate(a),ahead=home.axes.rotate(a+.25*tau);
        double altitude=home.anchor,dz=0.,bank=0.;
        double speed=std::sqrt(rs*rs*dtheta*dtheta+dr*dr);
        if(mantle){
            altitude=home.size*(.604*std::sin(.712*s+tau*h.draw(12))+.417*line+
                                 .22*std::sin(.077*age));
            dz=home.size*(.604*.712*home.pace*std::cos(.712*s+tau*h.draw(12))+
                            .22*.077*std::cos(.077*age)*std::sqrt(g/body));
            beat=age*.231+12.*genome.draw(11);
            activity=.656+.31*std::sin(.113*age);turn=.33*std::sin(.29*s);
            bank=.16*std::sin(.887*beat)+line*.072;
        }else if(aquatic){
            // A launch is a ballistic arc about a local water level. Its
            // submerged ends relax continuously into the swimming stroke.
            double start=genome.draw(10)*5.7+home.genome.draw(32)*2.1;
            double period=4.8+3.1*h.draw(15);
            double ageLeap=period*(frac((time-start)/period)-.5);
            double apex=.68+.912*genome.draw(20);
            double quiet=-1.876+.21*std::sin(.947*age);
            double free=apex-.5*g*ageLeap*ageLeap;
            double join=cap((free-quiet+.521)/1.042);
            altitude=quiet+.521*join*join+std::max(0.,free-quiet-.521);
            dz=.21*.947*std::sqrt(g/body)*std::cos(.947*age)*(1.-join)-g*ageLeap*join;
            // Width and tail frequency track the cruise Strouhal number.
            beat=tau*time*(.278*r*home.pace/(.508*body))+genome.draw(28)*tau;
            activity=.68-.375*join;turn=.08*std::sin(beat);bank=.116*std::cos(beat);
        }else{
            // The stroke rate scales with forward speed and stroke sweep.
            double flutter=tau*time*(.269*r*home.pace/(.586*body))+genome.draw(14)*tau;
            // Secondary feathers move at subharmonics of the main stroke.
            // Their phase must be continuous over the main stroke's seam.
            beat=flutter;
            double drive=cap((.68+.54*std::sin(.352*s+h.draw(11)*tau)+.32*std::sin(.173*age))*1.6);
            double delta=6.*drive*(1.-drive)*1.6*(.54*.352*home.pace*std::cos(.352*s+h.draw(11)*tau)
                       +.32*.173*std::sqrt(g/body)*std::cos(.173*age));
            activity=ease(drive);
            if(kind==Species::kilnwing){
                // Glide through the lifting side of the turn, then
                // resume short strokes as the updraft falls away.
                const double phi=.831*s+h.draw(36)*tau;
                const double weight=home.thermalLift*(.64+.31*std::cos(phi));
                const double slope=.831*home.pace*home.thermalLift*.31*std::sin(phi);
                delta=delta*(1.-weight)+activity*slope;
                activity*=1.-weight;
            }
            const double arc=.122*r,heave=.047*body*activity;
            altitude+=arc*std::sin(.831*s+h.draw(36)*tau)+.34*home.size*row+
                      .315*body*std::sin(.57*age)+heave*std::sin(beat);
            dz=arc*.831*home.pace*std::cos(.831*s+h.draw(36)*tau)
                 +.315*.57*std::sqrt(g*body)*std::cos(.57*age)+
                   heave*std::cos(beat)*tau*(.269*r*home.pace/(.586*body))+.047*body*delta*std::sin(beat);
            // Airspeed and turn radius set the lateral lift requirement.
            bank=std::atan2(rs*dtheta*dtheta,g);
            turn=hand*.114*std::cos(.4*s)+.17*std::sin(.5*age);
        }
        origin=home.point+left*rs+home.axes.v*altitude;
        D velocity=ahead*(rs*dtheta)+left*dr+home.axes.v*dz;
        D up=home.axes.v*std::cos(bank)-left*std::sin(bank);
        axes=Basis::forward(velocity,up);
        move=speed;
    }
    Pose(const Home& h,int i,double seconds):kind(h.kind),time(seconds){
        genome={scramble(h.genome.id+0x9c5aff79u*unsigned(i))};
        size=h.size*(i==0?1.:.724+.237*genome.draw(32));
        young=h.group.young;
        if(kind==Species::reedrunner)understory=ease((h.habitat.trees-.233)/.43);
        age=time*std::sqrt(h.gravity/size)+tau*genome.draw(21);
        if(h.legs)land(h);
        else cruise(h,i);
    }
};
}
