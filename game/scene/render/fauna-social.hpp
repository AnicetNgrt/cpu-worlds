#pragma once
#include <cstdlib>

namespace peri::fauna::social {
inline bool enabled(){
    static const bool active=[](){
        const auto* value="1";
        return value&&*value=='1'&&!value[1];
    }();
    return active;
}

// The nearest adult's horizontal track in metres. Copy the coefficients
// once during surveying. A Home moves into the shared cache, so no peer can
// point back through an address belonging to the temporary head of a line.
struct Trail {
    D origin{},u{},w{};
    double period=0.,duration=0.,lag=0.,theirLag=0.;
    float bowU=0,bowW=0,urge=0,theirUrge=0;
    float notice[4]{};
    signed char sense=0,guide=0;
    unsigned char steps=0,adults=0,rank=0,watch=0,guideSteps=0;
    bool mobile=false;
    D shift(double gait)const{
        if(!mobile)return {};
        if(!guide)return u*(.5-.5*std::cos(.25*tau*(gait-.774)));
        double t=guide*gait*(tau/24.);
        double c=std::cos(t),s=std::sin(t);
        return u*(c+bowU*(2.*c*c-1.))+w*(s+bowW*c*s);
    }
};
template<class H> inline void pair(H& member,const H& anchor){
    // Solve the same bend direction and stop phases BEFORE probing each
    // footprint, so each animal has its own contacts and never borrows a
    // companion's height or turns a planted foot.
    if(anchor.route<=0.||anchor.sidling)return;
    auto& t=member.group.trail;
    t.steps=static_cast<unsigned char>(anchor.mealStride());
    t.sense=anchor.hand<0?-1:1;
}

template<class H> inline void arrange(H& head){
    if(!head.next)return;
    H* h[4]={};int total=0;
    for(H* v=&head;v;v=v->next.get())h[total++]=v;
    // The strongest travelling adult opens the trail. Young travel last.
    // If the terrain pins the whole family, a lookout still takes watch.
    auto weight=[](H* q){
        return (q->route>0.?4.:0.)+(q->group.young==0.?2.:0.)+.21*q->size;
    };
    for(int k=1;k<total;k++){
        H* v=h[k];int j=k;
        while(j&&weight(h[j-1])<weight(v)){h[j]=h[j-1];--j;}
        h[j]=v;
    }
    const auto cue=head.group.cue;
    const bool plated=head.legs==6;
    int adults=0;
    double longest=0.,longestLag=0.;
    for(int i=0;i<total;i++){
        H& q=*h[i];auto& r=q.group.trail;
        if(!q.group.young)r.rank=static_cast<unsigned char>(adults++);
        else r.rank=255;
        if(q.route>0.){
            double duration=(q.mealStride()+1.)/q.pace;
            if(plated)duration*=q.sidling?1.18:1.085;
            longest=std::max(longest,duration);
        }
        double spacing=(q.point-h[0]->point).length()/head.size;
        r.lag=i?(.18*i+.11*q.genome.draw(219)+.065*spacing)*(head.snow?.72:plated?1.42:1.):0.;
        longestLag=std::max(longestLag,r.lag);
    }
    double vigilance=(head.snow?15.:plated?12.:10.)+cue.draw(217)*5.;
    double period=vigilance+longest*1.16+longestLag;
    for(int i=0;i<total;i++){
        H& q=*h[i];auto& r=q.group.trail;
        r.period=period;r.adults=static_cast<unsigned char>(adults);
        r.duration=longest;
        // A calf follows an adult, a moving adult follows the one ahead.
        // The lead checks on the closest dependent instead of looking at
        // a fixed point. Each participant uses the same local neighbours.
        int watch=i?0:1;double best=1.e6;
        for(int j=0;j<total;j++)if(j!=i){
            H& n=*h[j];double distance=(n.point-q.point).length();
            if(i==0)distance*=1.-.52*n.group.young;
            else{
                if(j>=i)distance+=30.;
                if(n.group.young)distance+=15.;
                if(q.route>0.&&n.route<=0.)distance+=12.;
            }
            if(distance<best){best=distance;watch=j;}
        }
        const auto& g=*h[watch];
        r.watch=static_cast<unsigned char>(watch);
        r.guideSteps=static_cast<unsigned char>(g.mealStride());
        // A watch shift can change the origin of the signal. Measure
        // each candidate's delay by distance and individual reaction.
        // These are visual responses even on the airless moon.
        for(int j=0;j<total;j++)if(h[j]->group.young==0.){
            double distance=(h[j]->point-q.point).length();
            double reach=distance/(distance+(plated?5.4:9.2));
            double reaction=.143+.155*q.genome.draw(225)+.849*reach;
            r.notice[h[j]->group.trail.rank]=float(i==j?0.:reaction);
        }
        r.origin=g.point-q.point;
        r.theirLag=g.group.trail.lag;
        r.mobile=g.route>0.;
        if(r.mobile){
            if(g.sidling)r.u=g.strideAxis*(g.route*g.size);
            else{
                r.guide=g.hand<0?-1:1;
                r.u=g.axes.u*(g.length*g.route*g.size);
                r.w=g.axes.w*(g.width*g.route*g.size);
                r.bowU=float(g.bow/g.length);r.bowW=float(g.bow/g.width);
            }
        }
        // Keep a short separation ahead in crowded turns. This is a
        // bounded change of clock inside a surveyed arc, never a lateral
        // translation. Angle and angular speed rejoin at both endpoints.
        if(i&&q.route>0.&&!q.sidling&&r.mobile){
            double gap=r.origin.length()-q.territory()-g.territory();
            r.urge=float(.272*(2.*cap(gap/(q.size+g.size))-1.));
        }
    }
    for(int i=0;i<total;i++){
        auto& r=h[i]->group.trail;
        r.theirUrge=h[r.watch]->group.trail.urge;
    }
}

struct Motion {
    double angle=0.,speed=0.,still=1.;
};
inline Motion travel(double cycle,int count,double s,double duration,double urge){
    constexpr double halt=.774;
    double stop=cycle*count;
    if(s<=0.)return {stop+halt,0.,ease(-s*.89)};
    if(s>=duration)return {stop+count+halt,0.,ease((s-duration)*.89)};
    double u=s/duration,shift=u*(1.-u);
    double step=(u+urge*shift*shift)*(count+1.);
    auto launch=[](double t){return t*t*t*(1.-.5*t);};
    if(step<=1.)return {stop+halt+launch(step),ease(step),0.};
    if(step>=count){
        double r=count+1.-step;
        return {stop+count+halt-launch(r),ease(r),0.};
    }
    return {stop+halt+step-.5,1.,0.};
}

// Every cue is finite and smoothly opens and closes INSIDE its epoch.
// Rest poses cross its boundary with identical foot, head and body state.
// Idle chewing, breathing and antenna motion use the animal's own phase.
struct Response {
    Motion motion{};
    D companion{},disturbance{};
    double blend=0.,watch=0.,listen=0.,alarm=0.,rest=0.,graze=0.,seek=0.,glance=0.;
    template<class H> static Response evaluate(const H& q,double time){
        Response b{};
        const Trail& r=q.group.trail;
        if(r.period<=0.)return b;
        const auto cue=q.group.cue;
        double phase=time+cue.draw(220)*r.period;
        double cycle=std::floor(phase/r.period),t=phase-cycle*r.period;
        Genome event{scramble(cue.id^scramble(uint32_t(int64_t(cycle))))};
        int rank=int(event.draw(221)*r.adults);
        bool sentinel=r.rank==rank;
        bool plate=q.legs==6;
        bool frost=q.snow;
        double urgency=ease((event.draw(222)-.31)*1.8);
        double call=(plate?4.6:frost?6.8:4.2)+event.draw(223)*1.18;
        double alarmAt=call+r.notice[rank];
        double runAt=call+(frost?2.36:plate?2.48:1.66)+.24*(1.-urgency);
        double departure=runAt+r.lag;
        double duration=std::max(.01,r.duration*(1.076-(plate?.102:frost?.128:.158)*urgency));
        double local=t-departure;
        double soft=ease(t/.97)*ease((r.period-t)/1.44);
        double trigger=t-alarmAt;
        double look=plate?.712:frost?.842:.577;
        double end=std::max(0.,local-duration);
        b.blend=soft;
        b.listen=ease(trigger/look)*ease((2.2-local)/2.13);
        b.alarm=b.listen*(.36+.64*urgency)*soft;
        b.seek=ease((local+1.4)*.911)*ease((1.77-end)*.82)*soft;
        b.watch=sentinel?ease((.764-trigger)/1.13)*soft:0.;
        b.glance=ease((trigger+.38)*1.62)*ease((1.54-trigger)*1.31)*(sentinel?.071:.87);
        b.rest=soft*(1.-b.watch)*(1.-b.listen)*(1.-b.seek)*(.53+.47*event.draw(224));
        double jaw=q.genome.draw(226)*tau;
        double feed=.83+.17*std::sin(time*(frost?.84:1.27)+jaw);
        b.graze=feed*(1.-b.seek)*(1.-b.watch)*(1.-b.listen);
        D source{event.swing(227),event.swing(228),event.swing(229)};
        b.disturbance=(source-q.axes.v*source.dp(q.axes.v)).unit();
        int n=q.mealStride();
        if(q.route>0.)b.motion=travel(cycle,n,local,duration,r.urge);
        b.companion=r.origin;
        if(r.mobile){
            double line=travel(cycle,r.guideSteps,t-runAt-r.theirLag,duration,r.theirUrge).angle;
            b.companion=b.companion+r.shift(frac(line/24.)*24.);
        }
        return b;
    }
};
}
