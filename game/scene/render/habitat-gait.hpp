#pragma once
#include "parts.hpp"
#include "habitat-urban.hpp"
namespace peri::metropolis {
using civic::Action;
using civic::Actor;
inline double ease01(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double count(double phase){return phase-std::floor(phase);}
inline Pt blend(Pt a,Pt b,double u){return a+(b-a)*u;}
inline Pt hinge(Pt base,Pt tip,Pt preferred,double upper,double lower,double limit=0.){
    const Pt d=tip-base;
    double l=std::max(.0001,d.size()),project=(l*l+upper*upper-lower*lower)/(2*l);
    Pt tangent=d*(1/l),side=(preferred-tangent*tangent.dp(preferred)).unit();
    auto center=base+tangent*project;
    double r=std::sqrt(std::max(.0,upper*upper-project*project));
    Pt joint=center+side*r;
    if(limit!=0.&&(joint.x-limit)*limit>0.){
        // The elbow moves on the intersection circle of two spheres.
        // Intersect that circle with the armrest plane to tuck it in
        // beside a neighbouring rider without stretching either link.
        Pt across=(alongX-tangent*tangent.x).unit();
        if(across.x>.0001){
            double x=std::clamp((limit-center.x)/across.x,-r,r);
            Pt down=across.cp(tangent);
            joint=center+across*x+down*std::sqrt(std::max(.0,r*r-x*x));
        }
    }
    return joint;
}
// Each foot anchors first around the heel and then the toe. In the middle
// 60% stance interval its velocity cancels the shared trajectory speed.
// Vary the length of the step with speed. The cyclic phase is supplied by
// the simulator so followers can change camera and still see the same step.
struct Foot {
    Pt ankle;
    Axes shoe;
    double anchor;
};
// Anchors are supplied in the moving root's local XZ plane. They describe
// the *ground*, not the ankle, so the sole can still roll about each end.
// The common rig also serves free-moving pilots and recorded city stamps
// which have phase and speed but no forward path.
struct Footprint {
    float x=0,z=0,yaw=0;
};
struct Gesture {
    Footprint contact[2]{};
    float looking=0,speaking=0;
    bool planted=false;
    float curvature=0;
    double footwell=0.;
    Pt across{};
    double low=0.,high=0.,guide=0.,narrow=0.,pivot=0.;
    Pt lean{};
    Pt clearKnee(Pt heel,Pt hip,Pt bent,double margin)const{
        // A stool, console or resting rider can constrain the knee
        // before the toe reaches it. Rotate the hinge around the line
        // from ankle to hip. Both bone lengths stay unchanged.
        double x=bent.dp(across);
        double excess=std::clamp(x,low+margin,high-margin)-x;
        if(!excess)return bent;
        Pt d=(hip-heel).unit(),centre=heel+d*d.dp(bent-heel);
        Pt radial=across-d*d.dp(across);
        if(radial.dp(radial)<1.e-9)return bent;
        radial=radial.unit();
        double radius=(bent-centre).size();
        double a=std::clamp((x+guide*excess-centre.dp(across))/radial.dp(across),-radius,radius);
        auto b=radial.cp(d);
        double z=std::copysign(std::sqrt(std::max(0.,radius*radius-a*a)),b.dp(bent-centre));
        return centre+radial*a+b*z;
    }
    void turnTo(double hand){
        double x=across.x*hand,z=across.z*hand;
        lean=across*(-hand*narrow*.017);
        pivot=std::clamp(std::atan2(x,z),-1.42,1.42)*ease01((std::abs(x)+z+1.)/.32);
    }
};
inline Foot step(int side,double phase,double metres,double speed,double scale,bool seated){
    const double t=count(phase+(side>0?.5:0));
    const double swing=std::clamp((t-.6)/.4,0.,1.);
    const double lift=std::sin(swing*3.141592653589793);
    const double weight=ease01(speed/.41);
    double center=(.268-t+ease01(swing))*metres*weight;
    const double ahead=.184*scale,behind=-.094*scale;
    // Negative pitch lifts the toe, positive pitch raises the heel.
    double alpha=-.221*(1-ease01(t/.087))+.53*ease01((t-.413)/.187);
    if(t>.6)alpha=.53-.751*ease01((swing-.14)/.806);
    alpha*=weight;
    double y=.086*lift*lift*scale*weight;
    if(seated){center=.401*scale;alpha=0;y=0;}
    const double pivot=alpha<0?behind:ahead;
    Pt contact={side*(.092+.015*(1-weight))*scale,y,center+pivot};
    auto sole=Axes{contact}.pitch(alpha).shift({0,0,-pivot});
    return {sole.at({0,.087*scale,0}),sole,center+pivot};
}
struct FaceProfile {
    static constexpr Pt chin{0.,-.114,.034},brow{0.,.061,-.012};
    static constexpr double crown=.927,curve=.318;
    int style;
    explicit FaceProfile(unsigned id):style(seed(id,317)%23){}
    double jaw()const{return .389+.036*(style%4);}
    double depth()const{return .092+.001*(style%5);}
    Pt mouth()const{
        // Evaluate the same quadratic section as Kit::profile at the
        // lip. A common fixed depth leaves a visible gap on narrow jaws.
        constexpr double level=-.061,u=(level-chin.y)/(brow.y-chin.y),y=2*u-1;
        double foot=jaw()*jaw(),b=.5*(crown*crown-foot),c=foot+b+curve;
        double peak=std::clamp(.5*b/curve,-1.,1.);
        auto radius2=[&](double v){return c+v*(b-curve*v);};
        return {0.,level,chin.z+u*(brow.z-chin.z)+depth()*std::sqrt(radius2(y)/radius2(peak))};
    }
};
struct Rig {
    Axes root,tunic,head;
    Pt hip[2],leg[2],ankle[2],shoulder[2],elbow[2],wrist[2],palm[2];
    Foot feet[2];
    double scale,bulk,height,stepSize;
    double freeArms=0.;
    double turn,bend,shoulders;
    double attention,voice,tilt,sip=0.;
    bool seated,tool,load,reader,repair,drink;
    Axes tablet,cup;
    IN_CROWD explicit Rig(const Actor& person,double t,double seatHeight=.444,
                 const Gesture& gesture=Gesture{},bool casual=false,bool outline=false)
#ifdef PART_CROWD
    {
        int n=seed(person.id,81),trade=seed(person.variant+person.id,19);
        root=Axes::from(metres(person.p),metres(person.forward),metres(person.up));
        scale=(1.552+.370*((n%201)/200.))/1.810;
        bulk=.921+.174*((trade%71)/70.);
        const auto activity=person.action;
        seated=activity==Action::Sit;
        load=activity==Action::Carry;
        repair=activity==Action::Repair;
        reader=activity==Action::Inspect||(seated&&n%5<2);
        drink=casual&&((seated&&n%5==2)||(activity==Action::Wait&&n%3==0));
        tool=repair||activity==Action::Inspect;
        const double phase=person.gait,a=phase*tau;
        const double clock=t+double(n%1121)*.321;
        const double work=person.phase*tau+.84*clock;
        if(drink){
            double beat=count(clock/(13.8+.41*(n%13)));
            sip=ease01(std::min(beat-.03,.216-beat)/.073);
        }
        const double speed=seated?0.:std::max(0.f,person.speed);
        const double weight=ease01(speed/.41);
        stepSize=std::clamp(.57+.57*speed,.85,1.48);
        const double stride=weight*std::clamp(speed/1.26,.4,1.19);
        double rest=std::sin(clock*.58)+.49*std::sin(clock*.281);
        double shift=(stride*.031*std::sin(a)+(seated?.006:.019)*(1-weight)*rest)*(1.-.86*gesture.narrow);
        double hips=.077*stride*std::cos(a);
        // Vertical displacement scales with squared stride relative to
        // leg length. The knee flexes under load and extends naturally by
        // midstance, instead of holding a crouch between foot contacts.
        const double normalized=stepSize/scale;
        double rise=.975-weight*normalized*normalized*(.0102+.0101*std::cos(2*a-.631));
        double upper=.457*scale,lower=.433*scale;
        if(seated)rise=seatHeight/scale+.097;
        for(int k=0;k<2;k++){
            int side=2*k-1;
            feet[k]=step(side,phase,stepSize,speed,scale,seated);
            if(seated){
                // Set hip height from the actual cushion. For shorter
                // riders the heel rises, then the toes clear the floor.
                double height=std::max(.087,rise-.448);
                double angle=std::clamp(std::asin(std::min(1.,height/.20353))-.4417,0.,.66);
                double free=std::max(0.,height-.087*std::cos(angle)-.184*std::sin(angle));
                double stance=std::sin(n%827);
                double forward=gesture.footwell>0.?
                    gesture.footwell+side*(.022+.010*stance):
                    .434+side*(.041+.029*stance);
                double center=forward-.184*(1.-std::cos(angle))-.087*std::sin(angle);
                auto level=Axes{{side*.113*scale,free*scale,center*scale}}.yaw(.083*side);
                auto shoe=level.shift({0,0,.184*scale}).pitch(angle).shift({0,0,-.184*scale});
                feet[k]={shoe.at({0,.087*scale,0}),shoe,center*scale};
            }else if(gesture.planted||gesture.curvature!=0){
                auto c=gesture.contact[k];
                auto& f=feet[k];
                double pivot=f.shoe.z.y>0?-.094*scale:.184*scale;
                double x=f.shoe.base.x,z=f.anchor-pivot;
                auto q=Axes{{c.x,0,c.z}}.yaw(c.yaw);
                if(!gesture.planted){
                    // Arc length z on the centre path subtends the
                    // same angle on both feet, at different radii.
                    double angle=z*gesture.curvature,s=std::sin(.5*angle);
                    double r=1./gesture.curvature+x;
                    q=Axes{{x-2.*r*s*s,0,r*std::sin(angle)}}.yaw(-angle);
                }
                f.shoe={q.at(f.shoe.base-Pt{x,0,z}),q.dir(f.shoe.x),q.dir(f.shoe.y),q.dir(f.shoe.z)};
                f.ankle=f.shoe.at({0,.087*scale,0});
            }
            if(gesture.guide>0.){
                // Constrain the planted shoe in deck space. No change
                // to its vertical contact, pitch or swing clearance.
                auto& f=feet[k];
                auto& q=f.shoe;
                Pt axis=gesture.across;
                double center=q.at(Pt{0,.073,.043}*scale).dp(axis);
                double extent=scale*(.082*std::abs(q.x.dp(axis))+.091*std::abs(q.y.dp(axis))+
                                     .153*std::abs(q.z.dp(axis)));
                double offset=std::clamp(center,gesture.low+extent,gesture.high-extent)-center;
                q.base=q.base+axis*(gesture.guide*offset);
                f.ankle=q.at({0,.087*scale,0});
            }
            ankle[k]=feet[k].ankle;
            Pt offset{(shift+side*.107*bulk)*scale,0,-side*hips*.302*scale};
            if(gesture.narrow>0.)offset=Axes{gesture.lean}.yaw(gesture.narrow*gesture.pivot*.38).at(offset);
            hip[k]=offset;
            Pt d=offset-ankle[k];
            const double reach=upper+lower-.0016*scale;
            rise=std::min(rise,(ankle[k].y+std::sqrt(std::max(0.,reach*reach-d.x*d.x-d.z*d.z)))/scale);
        }
        for(int k=0;k<2;k++){
            hip[k].y=rise*scale;
            if(!outline||(seated&&gesture.footwell>0.)){
                leg[k]=hinge(hip[k],ankle[k],{(2*k-1)*.071,0,1},upper,lower);
                if(gesture.guide>0.)leg[k]=gesture.clearKnee(ankle[k],hip[k],leg[k],.029*scale);
            }
        }
        const double breathing=.004*std::sin(t*1.41+trade*.072);
        const bool talking=activity==Action::Talk;
        if(casual&&(talking||activity==Action::Travel))
            freeArms=1.-ease01(std::max(gesture.narrow,gesture.guide));
        voice=talking?(gesture.speaking!=0?std::max(0.f,gesture.speaking):
            ease01(.51+.77*std::sin(clock*1.37))):0.;
        double gestureBeat=voice*(.61+.28*std::sin(clock*4.11)+.11*std::sin(clock*7.23));
        double glance=ease01(1.63*std::sin(.74*clock)+.5);
        double study=reader?.74+.26*glance:0.;
        double restLean=seated?-.051+.056*rest:.014+.018*rest;
        double lean=restLean+.089*stride+.132*study+(repair?.167+.067*std::sin(work):0)+.034*gestureBeat;
        const double roll=(-.039*stride*std::sin(a)+.017*rest*(1.-weight))*(1.-.78*gesture.narrow);
        double yaw=-.111*stride*std::cos(a)+.091*gesture.looking+.036*rest*(1.-weight);
        yaw+=gesture.narrow*(gesture.pivot-.93*yaw);
        lean*=1.-.86*gesture.narrow;
        tunic=Axes{Pt{shift*scale,rise*scale,0}+gesture.lean}.yaw(yaw).roll(roll).pitch(lean);
        auto neck=tunic.shift({0,(.564+breathing)*scale,0});
        attention=gesture.looking*(.211+.453*glance);
        turn=attention+(.103+.171*(1.-weight))*(1.-study)*std::sin(clock*.717)-.58*yaw;
        bend=-.069*weight+.038*std::sin(clock*1.11)+.397*study+(repair?.42:0);
        if(talking)bend+=.071*gestureBeat*std::sin(clock*4.15);
        if(seated&&!reader&&n%5==3)bend+=.091+.18*glance;
        if(drink){
            turn*=1.-.77*sip;
            bend-=.108*sip;
        }
        head=neck.yaw(turn).pitch(bend).roll(.029*rest).shift({0,.128*scale,.016*scale});
        height=head.base.y+.15*scale;
        // A far silhouette still uses every planted contact and the
        // same head frame. It has no elbows, fingers or handheld tools.
        if(outline)return;
        shoulders=(casual?(seated?.165:.179):.204)*bulk*scale;
        tilt=.594+.091*std::sin(clock*.947);
        tablet=tunic.shift(Pt{-.012,.258+(seated?.011:.000)+.024*glance,.365}*scale)
            .pitch(tilt).roll(.056*std::sin(clock*.581));
        if(drink){
            // Pivot about the near edge of the lid as it touches the
            // lip. The wrist follows this frame, including a forward
            // arc that clears the chest and the tip of the nose.
            cup=tunic.yaw(turn*sip).pitch(bend*sip).roll(.029*rest*sip).pitch(-.634*sip);
            Pt rest=tunic.at(Pt{.107,.237+.036*glance,.341}*scale);
            Pt lip=head.at(FaceProfile(person.id).mouth()*scale);
            Pt touch=lip-cup.dir(Pt{0.,.087,-.041}*scale);
            cup.base=blend(rest,touch,sip)+tunic.z*(.223*sip*(1.-sip)*scale);
        }
        for(int k=0;k<2;k++){
            const double sign=2*k-1;
            const double wave=sign*stride*std::cos(a-.163);
            auto per=[&](Pt u){return tunic.at(u*scale);};
            shoulder[k]=tunic.at({sign*shoulders,(casual?.454:.493)*scale,-.003*scale});
            double swing=wave*(.189+.041*((trade%17)/16.));
            double relax=1-weight;
            double lateral=casual?.225:.263;
            Pt q={sign*(lateral*bulk+.019*std::abs(wave)),
                  -.107+.069*wave*wave+.024*relax*rest,.052+swing+.021*rest*relax};
            Pt aim={-.007*sign,-.076,.016+.044*wave};
            if(freeArms){
                // Wrists lag the opposite foot by an individual amount.
                // A short swing keeps the elbow a little more flexed.
                double loose=((trade>>7)&63)/63.;
                double span=((trade>>14)&63)/63.;
                double offset=sign*stride*std::sin(a-.163);
                double extra=(span-.61)*.088*wave+.038*(loose-.36)*offset;
                q.z+=freeArms*(extra+.013*(loose-.5)*weight);
                q.y+=freeArms*(.018*weight*(1.-span)+.026*std::max(0.,wave)*loose);
                q.x-=sign*.006*weight*loose*freeArms;
                shoulder[k]=shoulder[k]+tunic.dir(Pt{0.,-.006*wave,.012*wave}*(scale*freeArms));
            }
            if(activity==Action::Direct){
                q={sign*(.451+.08*std::sin(work)),.771+.17*std::cos(work),.212};
                aim={sign*.01,.128,.071};
            }else if(talking&&k==((n>>7)&1)){
                double beat=.18+.82*gestureBeat;
                q=blend(q,{sign*(.176+.061*std::cos(work)),.321+.062*std::sin(work*2.),.337},beat);
                aim=blend(aim,{-.034*sign,.051,.056},beat);
            }else if(load){
                q={sign*.231,.164,.322};aim={0.,-.021,.078};
            }else if(reader){
                auto target=tablet.at(Pt{sign*.123,-.033,-.006}*scale)-tunic.base;
                q={target.dp(tunic.x)/scale,target.dp(tunic.y)/scale,target.dp(tunic.z)/scale};
                aim={-sign*.035,.039,.037};
            }else if(drink&&k==1){
                auto local=[&](Pt d){
                    return Pt{d.dp(tunic.x),d.dp(tunic.y),d.dp(tunic.z)}*(1./scale);
                };
                Pt hand=cup.at(Pt{.043,-.004,.003}*scale);
                Pt reach=cup.at(Pt{.069,-.041,-.056}*scale);
                q=local(reach-tunic.base);
                aim=local(hand-reach);
            }else if(seated){
                q={sign*(.131+.027*std::sin(n%681)),.125+.018*rest,.281+.052*sign};
                aim={-.028*sign,-.039,.061};
            }else if(repair){
                q={sign*.133,.211+.111*k+.058*std::sin(work+k),.307+.045*std::sin(work)};
                aim={-sign*.037,.036,.057};
            }
            if(gesture.narrow>0.&&!load){
                // Pass a seated neighbour shoulder first, keeping
                // wrists close to the waist and the elbows folded.
                q=blend(q,{sign*.177,-.078,.081+.041*swing},gesture.narrow);
                aim=blend(aim,{-sign*.019,-.071,.017},gesture.narrow);
            }
            wrist[k]=per(q);
            const double l1=(casual?.319:.325)*scale,l2=(casual?.276:.284)*scale;
            auto tip=wrist[k]-shoulder[k];
            double max=l1+l2-.003*scale;
            if(tip.size()>max)wrist[k]=shoulder[k]+tip.unit()*max;
            const Pt pole=drink&&k==1?Pt{.763,-.911,.493}:
                          seated||reader?Pt{sign*.423,-.658,-.913}:Pt{sign*.236,-.173,-1.};
            elbow[k]=hinge(shoulder[k],wrist[k],tunic.dir(pole),l1,l2,
                           gesture.narrow>0.?sign*(.39-.234*gesture.narrow):
                           seated&&casual?sign*std::min(.207,.211*scale):0.);
            auto reach=tunic.dir(aim*scale);
            if(freeArms){
                // Carry the line of the forearm through the relaxed hand.
                // A speaker gradually turns the palm to show its face.
                double show=talking&&k==((n>>7)&1)?gestureBeat:0.;
                double m=.69-.15*show;
                double length=std::max(.060*scale,reach.size());
                auto bendLine=(wrist[k]-elbow[k]).unit()*length;
                reach=blend(reach,blend(reach,bendLine,m).unit()*length,freeArms);
            }
            palm[k]=wrist[k]+reach;
        }
    }
#else
    ;
#endif
};
}
