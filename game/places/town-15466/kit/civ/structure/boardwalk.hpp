#pragma once
#include "sure.hpp"      // sine, cosine and the like, the same bits on every processor and compiler (house kit, from ready-6a on)
// Timber over shallow water: walks of planks on driven posts, jetties, slipways. No stored parts: every plank is cut for its place.
// Coordinates as in the place file: x east, y up, z north. A point of a line: x, height of the deck, z, height of the bed under it.
#include "house_at.hpp"
#include <array>
#include <cstdlib>
namespace civ {
struct BoardKit {
    enum Flag {RailLeft=1,RailRight=2,Mooring=4,EndFree=8,StartFree=16};
    typedef std::array<double,4> Q;
    static P at(const Q& q){return {q[0],q[1],q[2]};}
    // Body with four corners in plan and one thickness: a plank from the left edge (a, e) to the right edge (c, g); top at the height of the corners
    static void plank(Build& b,P a,P e,P c,P g,double thick,int m){
        const P l=(a+e)*.5,r=(c+g)*.5;const P v=(r-l).unit();P u=(e-a)*.5+(g-c)*.5;u=u-v*u.dot(v);u=u.unit();const P w=u.cross(v);const double half=(r-l).size()/2,ha=std::max(.01,(e-a).dot(u)/2),hc=std::max(.01,(g-c).dot(u)/2),M=std::max({ha,hc,thick/2})+.001;
        const P up=w.y>0?w:w*-1.;Solid& q=b.put(Loft,(l+r)*.5-up*(thick/2),{M,half,M},m);q.v=b.turn(v);q.u=b.turn(u);q.w=q.u.cross(q.v);
        const double s[8]={(ha+hc)/2/M,thick/2/M,(hc-ha)/2/M,0,0,0,0,0};std::copy(s,s+8,q.s);
    }
    struct Line {                                                                                       // the polyline with rounded corners: mean over a window, so that the direction never jumps
        std::vector<Q> p;std::vector<double> s;double win;
        Line(const std::vector<Q>& in,double w):p(in),win(w){s.push_back(0);for(size_t i=1;i<p.size();++i)s.push_back(s.back()+sure::hypot(p[i][0]-p[i-1][0],p[i][2]-p[i-1][2]));}
        double size()const{return s.back();}
        Q raw(double t)const{t=std::min(std::max(t,0.),size());size_t i=1;while(i+1<s.size()&&s[i]<t)++i;const double k=(t-s[i-1])/std::max(1e-9,s[i]-s[i-1]);Q r;for(int c=0;c<4;++c)r[c]=p[i-1][c]+(p[i][c]-p[i-1][c])*k;return r;}
        double reach(double t)const{return std::min({win/2,t,size()-t});}                               // the window shrinks to nothing at both ends: they stay where they are
        P mid(double t)const{const double w=reach(t);if(w<.02)return at(raw(t));P r;const int n=8;for(int i=0;i<n;++i)r=r+at(raw(t-w+2*w*(i+.5)/n))*(1./n);return r;}
        P ahead(double t)const{const double w=std::max(.05,reach(t));P r=at(raw(t+w))-at(raw(t-w));r.y=0;return r.unit();}
    };
    static P left(P u){return {-u.z,0,u.x};}
    // PERI_CIV_QUAYS=1: the cross beam runs from post to post and ends inside them. Off: it stands out beyond both, which looks like sawn stumps
    static bool through(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_QUAYS");return e&&*e=='1';}();return v;}
    // width of the deck; water: height of its surface (posts are dark up to it); flags; seed
    void walk(Build& b,const std::vector<Q>& in,double wide,double water,int flags,unsigned seed)const{
        if(in.size()<2)return;const Line L(in,std::max(1.2,wide*1.1));const double S=L.size();if(S<.3)return;Dice d(seed*2654435761ull+29);const double h=wide/2;
        // Planks across, each a little longer or shorter; in bends they are wedges
        double t=0;P m=L.mid(0),n=left(L.ahead(0));
        while(t<S-.01){double w=d.of(.15,.24);if(S-t-w<.1)w=S-t;const P m1=L.mid(t+w),n1=left(L.ahead(t+w));const double a=h+d.of(-.05,.05),c=h+d.of(-.05,.05);const P up{0,d.of(-.005,.004),0},gap=(m1-m).unit()*.0006;                   // wider gaps break into dashes a few metres away
            if(!d.odds(.012)||t<1||t>S-1)plank(b,m+n*a+up+gap,m1+n1*a+up-gap,m-n*c+up+gap,m1-n1*c+up-gap,.045,Timber);
            t+=w;m=m1;n=n1;}
        // Bents every 2.4 m or so: two posts, a cross beam, braces where they stand high. Three bearers run from bent to bent.
        const int N=std::max(1,int(std::lround(S/2.4)));std::vector<P> M(N+1),W(N+1);std::vector<double> bed(N+1);
        for(int i=0;i<=N;++i){const double k=std::min(std::max(S*i/N,.12),S-.12);M[i]=L.mid(k);W[i]=left(L.ahead(k));bed[i]=L.raw(k)[3];}
        for(int i=0;i<=N;++i){
            const double top=M[i].y-.045,high=top-bed[i];const bool moor=flags&Mooring&&(i==N||(i%3==1));
            if(high<.42){const P e=W[i]*(h-.05);b.rod(M[i]+e-P{0,.13,0},M[i]-e-P{0,.13,0},.085,Timber);continue;}         // near the ground a sleeper does
            const P f=W[i]*(through()?h-.16+(moor?.30:0.):h+.10);b.rod(M[i]+f-P{0,.045+.16+.08,0},M[i]-f-P{0,.045+.16+.08,0},.085,Timber);
            for(int s:{-1,1}){
                const bool rail=flags&(s>0?RailLeft:RailRight);const P head=M[i]+W[i]*(s*(h-.16)),lean{d.of(-.05,.05),0,d.of(-.05,.05)};const double r=d.of(.085,.12),up=moor?d.of(.75,.95):-.10;const P out=W[i]*(s*(moor?.30:0.));
                const P hi=head+out+P{0,up,0},lo=P{head.x,bed[i]-1.3,head.z}+out+lean*high+W[i]*(s*.04*high);b.rod(lo,hi,r,Timber);
                if(water>bed[i]+.05){const double y1=std::min(water+d.of(.12,.22),hi.y-.05),k0=(bed[i]-lo.y)/(hi.y-lo.y),k1=(y1-lo.y)/(hi.y-lo.y);if(k1>k0)b.rod(lo+(hi-lo)*k0,lo+(hi-lo)*k1,r+.004,Dark);}      // wet and grown over up to the highest waves of a day
                if(moor)for(int k=0;k<3;++k)b.ring(hi.x,hi.z,hi.y-.34+.04*k,hi.y-.30+.04*k,r+.034,r+.034,.03,Wool);
                if(rail){const P foot=M[i]+W[i]*(s*(h-.06));b.rod(foot-P{0,.25,0},foot+P{0,1.02,0},.045,Timber);}
            }
            if(high>1.5){const double a=top-.35,c=std::max(bed[i]+.3,top-2.4);const P p=W[i]*(h-.16);const int s=i%2?1:-1;b.rod(P{M[i].x,a,M[i].z}+p*double(s),P{M[i].x,c,M[i].z}-p*double(s),.05,Timber);}
        }
        for(int i=0;i<N;++i){
            for(double o:{-.36,0.,.36}){const P p=M[i]+W[i]*(o*wide)-P{0,.045+.085,0},q=M[i+1]+W[i+1]*(o*wide)-P{0,.045+.085,0};b.rod(p-(q-p).unit()*.1,q+(q-p).unit()*.1,.078,Timber);}
            for(int s:{-1,1})if(flags&(s>0?RailLeft:RailRight)&&M[i].y-bed[i]>.42&&M[i+1].y-bed[i+1]>.42){const P p=M[i]+W[i]*(s*(h-.06)),q=M[i+1]+W[i+1]*(s*(h-.06));b.rod(p+P{0,1.0,0},q+P{0,1.0,0},.038,Timber);b.tube(p+P{0,.55,0},(p+q)*.5+P{0,.55-d.of(.05,.16),0},q+P{0,.55,0},.014,Wool);}
        }
        if(flags&Mooring){                                                                              // ladder at the head of the jetty, and ropes hung as fenders
            const P u=L.ahead(S),w=left(u),e=L.mid(S)+u*.09;const double low=std::max(bed[N]+.1,water-.9);for(int s:{-1,1})b.rod(P{e.x,low,e.z}+w*(.21*s),e+w*(.21*s)+P{0,.75,0},.03,Timber);for(double y=low+.15;y<e.y-.1;y+=.29)b.rod(P{e.x,y,e.z}-w*.23,P{e.x,y,e.z}+w*.23,.02,Timber);
            for(int i=1;i<N;i+=2)for(int s:{-1,1})if(d.odds(.6)){const P p=(M[i]+M[i-1])*.5+W[i]*(s*(h+.08));b.rod(p-P{0,.02,0},p-P{0,.62,0},.012,Wool);b.put(Oval,p-P{0,.78,0},{.11,.2,.11},Dark);}
        }
    }
    // Slipway from a (under or at the water) to c (on land): two heavy sleepers down the slope, round cross timbers worn hollow by keels, stones between, a hand winch at the top
    void slip(Build& b,Q a,Q c,double wide,double water,unsigned seed)const{
        Dice d(seed*2654435761ull+31);const P A=at(a),C=at(c),u0=C-A;const double S=u0.size();if(S<1)return;const P u=u0.unit(),w=left(P{u.x,0,u.z}.unit());const double h=wide/2;
        for(double o:{-.62,-.2,.2,.62})b.rod(A+w*(o*h)-P{0,.20,0},C+w*(o*h)-P{0,.20,0},.13,Timber);
        for(double t=.2;t<S-.1;t+=d.of(.72,.95)){const P m=A+u*t;const bool wet=m.y<water+.25;const double l=h*d.of(.80,.96);b.rod(m+w*l,m-w*l,.085,wet?Dark:Timber);if(!wet)b.rod(m+w*.35,m-w*.35,.09,Bark);}      // the middle is greased
        for(int i=0;i<int(S*wide*2.2);++i){const double t=d.of(.1,S-.1),o=d.of(-h,h),r=d.of(.08,.2);const P m=A+u*t+w*o-P{0,.17,0};[&]{const P o2_{r*d.of(1,1.5),r*.6,r};const auto o3_=d.odds(.5)?Granite:Quarry;const auto o4_=d.of(0,3);b.put(Oval,m,o2_,o3_,o4_);}();}
        const P top=C+u*1.3;for(int s:{-1,1}){const P p=top+w*(.55*s);b.rod(p-P{0,.7,0},p+P{0,.95,0},.09,Timber);b.rod(p+P{0,.6,0},p+u*.8-P{0,.1,0},.06,Timber);}
        b.rod(top+w*.75+P{0,.68,0},top-w*.75+P{0,.68,0},.095,Timber);for(int k=0;k<7;++k){const P m=top+w*(-.27+.045*k)+P{0,.68,0};b.rod(m,m+w*.04,.125,Wool);}for(int s:{-1,1}){const P e=top+w*(.78*s)+P{0,.68,0};b.rod(e-u*.34-P{0,.15,0},e+u*.34+P{0,.15,0},.024,Timber);b.rod(e+P{0,.34,0}-u*.12,e-P{0,.34,0}+u*.12,.024,Timber);}
        b.tube(top+P{0,.58,0},(top+A)*.5+P{0,.15,0},A+u*(S*.45)+P{0,.12,0},.014,Wool);
    }
};
}
