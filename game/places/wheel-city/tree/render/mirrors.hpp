// The wheel city's sun: a flat mirror of 1.5 km on the shaded side throws the sunlight along the axis, a cone of mirrors round the hub turns it outwards.
// Everybody in the valley therefore has the sun straight overhead. The flat mirror follows the sun. In the evening it is turned further, .06 degrees a second:
// the image of the sun walks to the rim of the cone, half a degree in four seconds, and slips over it, on one side of the wheel first. In the morning it comes back.
// Light: engine/745 civ-city.cpp guided(), which traces every leg. Strength on the ground = sun x .87 x .87 x (radius on the cone / 1750) x glass.
// Chart of the wheel: axis y, sunny side +y. Included by my-forms.hpp behind void-city.hpp.
#pragma once
struct Mirrors final:Form {
    static constexpr double away=3600,inner=300,outer=760,mid=530,half=230,share=.87;      // cone: r = mid + y for |y| < half
    struct Rod {P a,b;double r;P axis{};double length=0;};std::vector<Rod> rods;BoxTree tree;P sun,N,C{0,-away,0},K{1,0,0},beam{0,1,0};double turned=0;unsigned lost=0;
    // Where the wheel stands, as spot() in void745.py: 24,100 km out in the plane of the rings, 6.5 km off it on the sunny side; its axis lies along theirs.
    static ephemeris::SolarFrame& handed(){static ephemeris::SolarFrame f;return f;}      // the daylight the scene draws with: set in prepare, under its lock, before the forms are made
    static P sunAt(double time,int body=1){
        const P old=P{-0.43674475457084355,0.23347982610153134,-0.86875841875544}.unit(),axis=P{-.28,.94,.20}.unit(),in=(old-axis*old.dot(axis)).unit(),at=in*24.1e6-axis*6500.;
        const double r=at.size(),lat=std::asin(at.y/r),lon=std::atan2(at.x,at.z),spin=std::atan2(.336,.942)+M_PI,c=std::cos(spin),s=std::sin(spin);
        const P up{std::cos(lat)*std::sin(lon),std::sin(lat),std::cos(lat)*std::cos(lon)},east{std::cos(lon),0,-std::sin(lon)},north{-std::sin(lat)*std::sin(lon),std::cos(lat),-std::sin(lat)*std::cos(lon)};
        const auto k=ephemeris::atSolar(body,handed().date(time)).key;const P d{k.x,k.y,k.z},l{d.dot(east),d.dot(up),d.dot(north)},p{l.x*c-l.z*s,l.y,l.x*s+l.z*c};
        const double C_=std::cos(civ::WheelPhase),S_=std::sin(civ::WheelPhase);return P{p.x*C_-p.y*S_,p.z,-p.x*S_-p.y*C_}.unit();      // Edgewise::into
    }
    double level(double x,double z)const{return C.y-(x*N.x+z*N.z)/N.y;}      // height of the flat mirror over (x, z)
    P spin(P e,double a)const{const double c=std::cos(a),s=std::sin(a);return e*c+K.cross(e)*s+K*(K.dot(e)*(1-c));}
    bool onFlat(P p)const{const P e=spin(p-C,-turned);const double r=std::hypot(e.x,e.z);return r>inner&&r<outer;}
    // Where on the cone (angle q, height y) the light for p is turned, and the way it takes from there.
    P off(double q)const{const P n=P{std::sin(q),-1,std::cos(q)}*M_SQRT1_2;return beam-n*(2*beam.dot(n));}
    static P onCone(double q,double y){return {(mid+y)*std::sin(q),y,(mid+y)*std::cos(q)};}
    // A flat mirror tilted away at dusk can no longer reach part of
    // the valley. Compute a lower bound for each of eight cone bands.
    struct HeightLimit {double slope,base;};
    HeightLimit limits[8];int count=-1;
    void boundBeam(){
        count=-1;
        const double h=std::hypot(beam.x,beam.z),dn=beam.dot(N);
        if(!(h>.15&&h<.6&&dn>.1&&turned>.01))return;
        const P e{beam.x/h,0,beam.z/h};
        const auto across=[&](P v){
            return e.dot(spin(v-beam*(v.dot(N)/dn),-turned));
        };
        // Project a cone point back into the plane of the flat mirror.
        // Its component along e is A R cos(q) + B R sin(q) + G Y.
        // It must exceed -outer. Here R = mid + y and Y = away + y.
        const double a=across(e),side=std::abs(across({e.z,0,-e.x})),g=across({0,1,0});
        if(!(a>.1&&g<0&&side<.1))return;
        // The y component leaving the cone is h*cos(q). Its lower
        // bound is affine in 1/R. Keep 25 cm of slack at the rim.
        const auto rise=[&](double r){
            return h/a*((-outer-.25-g*(away-mid+r))/r-side)-1e-6;
        };
        int n=0;
        for(int i=0;i<8;++i){
            const double l=mid-half+2*half*i/8,r=mid-half+2*half*(i+1)/8;
            const double slope=std::min(rise(l),rise(r));
            if(!(slope>0))return;
            if(slope>h+1e-6)continue;
            // For a target radius rho the last leg is at least rho-R.
            // Therefore target.y >= R-mid+slope*(rho-R) minus the
            // solver's .05 m tolerance. This increases with R.
            limits[n++]={slope,l-mid-slope*l-.15};
        }
        count=n;
    }
    bool reachesHeight(double r,double y)const{
        for(int i=0;i<count;++i)if(y>=limits[i].slope*r+limits[i].base)return true;
        return false;
    }
    Mirrors(double time,unsigned lost_):lost(lost_){
        sun=sunAt(time);double t=std::fmod(time-20200,987);if(t<0)t+=987;const P N0=(sun+P{0,1,0}).unit();N=N0;
        turned=t<390?0:t<650?std::min(t-390,240.)*.06*M_PI/180:std::max(0.,std::min(240.,890-t))*.06*M_PI/180;K=P{sun.z,0,-sun.x}.unit();N=spin(N0,turned);beam=(N*(2*N.dot(sun))-sun).unit();      // beam: the way the light flies on from the flat mirror
        const P back=N*-9.;const auto on=[&](double r,double q){const double x=r*std::sin(q),z=r*std::cos(q);return C+spin(P{x,-(x*N0.x+z*N0.z)/N0.y,z},turned);};
        for(int i=0;i<24;++i){const double q=2*M_PI*i/24,p=2*M_PI*(i+1)/24;rods.push_back({on(inner,q)+back,on(outer,q)+back,1.6});for(double r:{inner,450.,610.,outer})rods.push_back({on(r,q)+back,on(r,p)+back,1.3});
            const P o{std::sin(q),0,std::cos(q)};rods.push_back({o*150.+P{0,half+4,0},o*(outer-1)+P{0,half+4,0},1.5});rods.push_back({o*150.+P{0,40,0},o*(mid+0.)+P{0,3.5,0},1.2});rods.push_back({o*150.+P{0,-half-3,0},o*(inner+1)+P{0,-half-3,0},1.2});}
        rods.push_back({{0,-430,0},{0,level(0,0)-12,0},15});for(int i=0;i<8;++i){const double q=2*M_PI*i/8;rods.push_back({P{0,level(0,0)-10,0},on(inner,q)+back,4});rods.push_back({P{140*std::sin(q),-430,140*std::cos(q)},on(inner,q)+back,1.1});}
        lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};const auto add=[&](P p,double r){lo={std::min(lo.x,p.x-r),std::min(lo.y,p.y-r),std::min(lo.z,p.z-r)};hi={std::max(hi.x,p.x+r),std::max(hi.y,p.y+r),std::max(hi.z,p.z+r)};};
        // The pose is immutable for all rays in this picture. Keep
        // the original BoxTree bounds and its order, including ties.
        for(Rod& q:rods){
            add(q.a,q.r+12);add(q.b,q.r+12);
            q.axis=(q.b-q.a).unit();q.length=(q.b-q.a).size();
        }
        std::vector<BoxTree::Box> b;for(const Rod& q:rods){const P w{q.r,q.r,q.r};b.push_back({P{std::min(q.a.x,q.b.x),std::min(q.a.y,q.b.y),std::min(q.a.z,q.b.z)}-w,P{std::max(q.a.x,q.b.x),std::max(q.a.y,q.b.y),std::max(q.a.z,q.b.z)}+w});}tree.make(b);boundBeam();
    }
    bool gone(P p)const{if(!lost)return false;double q=std::atan2(p.x,p.z)/(2*M_PI);q-=std::floor(q);return lost>>int(q*24)&1;}      // panels an old city has lost, 24 sectors
    // Sunlight by way of the mirrors.
    double guide(P p,P (&way)[3],double (&len)[2])const override{
        if(std::abs(p.y)>half+260)return 0;
        const double r=std::hypot(p.x,p.z);
        if(count>=0&&r<1e6&&!reachesHeight(r,p.y))return 0;
        const double q0=std::atan2(p.x,p.z);double q=q0,y=p.y;if(mid+y>r-3&&turned==0)return 0;
        const P o{std::sin(q0),0,std::cos(q0)},a{o.z,0,-o.x};const auto miss=[&](double q_,double y_,double& u,double& w){const P c=onCone(q_,y_),d=off(q_);const double s=(p-c).dot(o)/std::max(.05,d.dot(o));const P e=c+d*s-p;u=e.dot(a);w=e.y;return s;};
        double u,w,s=miss(q,y,u,w);for(int i=0;i<6&&std::abs(u)+std::abs(w)>.002;++i){double u1,w1,u2,w2;miss(q+1e-5,y,u1,w1);miss(q,y+.01,u2,w2);const double A=(u1-u)*1e5,B=(u2-u)*100,C_=(w1-w)*1e5,D=(w2-w)*100,det=A*D-B*C_;if(std::abs(det)<1e-9)return 0;
            q-=(D*u-B*w)/det;y-=(A*w-C_*u)/det;if(std::abs(y)>half*3)return 0;s=miss(q,y,u,w);}
        if(std::abs(u)+std::abs(w)>.05||std::abs(y)>half||s<3)return 0;const P c=onCone(q,y),d=off(q);if(gone(c))return 0;
        const double k=(c-C).dot(N)/beam.dot(N);if(k<=0||!onFlat(c-beam*k))return 0;way[0]=d*-1.;len[0]=s;way[1]=beam*-1.;len[1]=k;way[2]=sun;const double rc=mid+y;return share*share*rc/r;
    }
    static bool rod(const Rod& q,P o,P d,double from,double& t,P& n){
        const P v=q.axis,e=o-q.a;const double l=q.length,dv=d.dot(v),ev=e.dot(v);const P a=d-v*dv,b=e-v*ev;const double A=a.dot(a),B=a.dot(b),C=b.dot(b)-q.r*q.r,D=B*B-A*C;if(D<=0||A<1e-14)return false;
        const double s=(-B-std::sqrt(D))/A,y=ev+dv*s;if(s<=from||s>=t||y<0||y>l)return false;t=s;n=(b+a*s)*(1/q.r);return true;
    }
    bool cone(P o,P d,double from,double far,double& t)const{
        const double u=mid+o.y,A=d.x*d.x+d.z*d.z-d.y*d.y,B=o.x*d.x+o.z*d.z-u*d.y,C_=o.x*o.x+o.z*o.z-u*u;double s[2];int n=0;
        if(std::abs(A)<1e-12){if(std::abs(B)<1e-12)return false;s[n++]=-C_/(2*B);}else{const double D=B*B-A*C_;if(D<0)return false;const double e=std::sqrt(D);s[0]=(-B-e)/A;s[1]=(-B+e)/A;if(s[0]>s[1])std::swap(s[0],s[1]);n=2;}
        for(int i=0;i<n;++i)if(s[i]>from&&s[i]<far){const P p=o+d*s[i];if(std::abs(p.y)<half&&!gone(p)){t=s[i];return true;}}return false;
    }
    bool flat(P o,P d,double from,double far,double& t)const{
        const double s=d.dot(N);if(std::abs(s)<1e-9)return false;const double q=(C-o).dot(N)/s;if(q<=from||q>=far)return false;const P p=o+d*q;
        if(!onFlat(p)||gone(p))return false;t=q;return true;
    }
    static double line(double x,double step,double wide){const double q=std::abs(x/step-std::round(x/step))*step;return std::clamp((.22+wide*.5-q)/std::max(wide,.02),0.,1.)*std::min(1.,.44/std::max(.44,wide));}      // seam of .44 m, averaged where a pixel is wider
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        double t=far;P n{0,0,0};int what=0;double s;
        if(cone(o,d,from,t,s)){t=s;what=1;}if(flat(o,d,from,t,s)){t=s;what=2;}tree.walk(o,d,from,t,[&](int i){if(rod(rods[size_t(i)],o,d,from,t,n))what=3;return false;});
        if(!what)return false;const P p=o+d*t;const double wide=t*pixel;h.t=t;h.glow={0,0,0};h.metal=0;
        if(what==3){h.flat=h.normal=n;h.colour={.34,.35,.36};h.rough=.55;return true;}
        const double r=std::max(1e-9,std::hypot(p.x,p.z)),q=std::atan2(p.x,p.z);n=what==1?P{p.x/r,-1,p.z/r}.unit():N;const bool front=n.dot(d)<0;
        const double seam=std::max(line(p.y,what==1?14.375:1e9,wide),what==1?line(q*r,2*M_PI*r/120,wide):std::max(line(p.x,20,wide),line(p.z,20,wide)));
        const int a=int(std::floor(what==1?q/(2*M_PI)*120:p.x/20)),b=int(std::floor(what==1?p.y/14.375:p.z/20));const double age=civ::skin::rnd(a,b,what);
        if(front){const double c=(.89-.07*age)*(1-.8*seam);h.colour={c,c*1.005,c*.985};h.rough=.03+.04*age+.3*seam;h.metal=1;}else{const double c=(.20+.10*age)*(1-.5*seam);h.colour={c,c*.98,c*.94};h.rough=.6;}
        h.flat=n*(front?1.:-1.);const P u=(std::abs(n.y)<.9?P{0,1,0}:P{1,0,0}).cross(n).unit();h.normal=(h.flat+u*(.0016*(age-.5))+n.cross(u)*(.0016*(civ::skin::rnd(a,b,what+7)-.5))).unit();      // every panel a hair off: broken reflections
        if(front&&what==1){                                                  // the image of the sun in the cone, by the same two reflections
            const P e=d-n*(2*n.dot(d));double k;if(flat(p,e,1,1e5,k)&&(e-N*(2*N.dot(e))).dot(sun)>std::cos(.0055+pixel*.5))h.glow={300,292,280};}
        return true;
    }
    bool blocks(P o,P d,double from,double far,double)const override{double s;P n;if(cone(o,d,from,far,s)||flat(o,d,from,far,s))return true;bool any=false;tree.walk(o,d,from,far,[&](int i){return any=rod(rods[size_t(i)],o,d,from,far,n);});return any;}
};
