#pragma once
// Forms of the bell city's own object: its cords and its cloth (civ/structure/glacia-lines.hpp).
#include "civ-form.hpp"
#include "civ/rock/ground.hpp"
#include "civ/structure/glacia-lines.hpp"
#include "civ/structure/glacia-skin.hpp"
#include <algorithm>
namespace civcity::my {
using civ::glacia::Line;using civ::glacia::Cloth;
struct CordForm final:Form {
    std::shared_ptr<civ::glacia::Lines> all;
    explicit CordForm(unsigned seed):all(civ::glacia::linesOf(civ::rock::siteKey(seed))){const auto g=civ::rock::Record::open();const double x=(g.nx-1)*.5*g.step,z=(g.nz-1)*.5*g.step;lo={-x,-200,-z};hi={x,2600,z};}
    static bool meets(const Line& c,P o,P d,double from,double far,double& t,double& s){
        const P u=c.b-c.a,w=o-c.a;const double uu=u.dot(u),ud=u.dot(d),uw=u.dot(w),A=1-ud*ud/uu,B=w.dot(d)-uw*ud/uu,C=w.dot(w)-uw*uw/uu-c.r*c.r,D=B*B-A*C;if(A<1e-9||D<0)return false;t=(-B-std::sqrt(D))/A;s=(uw+t*ud)/uu;return t>from&&t<far&&s>=0&&s<=1;
    }
    // From four pixels of width on a rope is a body, twisted and with rime to windward; below that veils() gives its share. Ropes over 15 cm radius shade what lies behind them.
    static constexpr double Body=.03,Pixels=2,Least=.03;
    static P tint(P n,double fine,double ice=0){if(ice>=2.05)return P{.70,.79,.86}*(.82+.24*std::clamp(.5+.5*n.y,0.,1.))*(.9+.2*fine);      // water poured round a rope: white ice, full of air
        if(ice>=1.2)return P{.50,.61,.70}*(.80+.30*std::clamp(.5+.5*n.y,0.,1.));      // an icicle is ice through and through
        const double f=std::clamp(std::clamp((-n.dot(civ::glacia::wind())-.05)*1.1+.25*n.y-.12,0.,1.)*fine+ice*std::clamp(.55+.9*n.y,.15,1.),0.,.95);return P{.115,.098,.076}*(1-f)+P{.74,.79,.84}*f;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        double best=far,at=0;const Line* on=nullptr;if(all->ready)all->body.walk<true>(o,d,from,best,0,pixel,Pixels,[&](int i){const Line& c=all->line[size_t(all->piece[size_t(i)].line)];double t,s;if(meets(c,o,d,from,best,t,s)&&c.r>=Pixels*pixel*t)best=t,at=s,on=&c;return false;});if(!on)return false;
        const P u=on->b-on->a,p=o+d*best,axis=u.unit(),n=(p-(on->a+u*at)).unit(),side=axis.cross(std::abs(axis.y)<.9?P{0,1,0}:P{1,0,0}).unit(),up=side.cross(axis);const double a=std::atan2(n.dot(up),n.dot(side))/(2*M_PI),strand=a*4+at*u.size()/(on->r*3.5),f=strand-std::floor(strand),k=on->ice>=1.2?0.:civ::skin::keep(on->r*.8,pixel*best);
        h=FormHit{};h.t=best;h.flat=n;h.normal=(n+axis.cross(n)*(1.25*k*(f-.5))).unit();h.colour=tint(n,.62+.5*(civ::cloud3(p.x/.05,p.y/.05,p.z/.05,5)-.5)*civ::skin::keep(.05,pixel*best),on->ice>=1.2?on->ice:on->ice*std::clamp(2.2*civ::cloud3(p.x/3.1,p.y/3.1,p.z/3.1,6)-.35,0.,1.))*(1-.62*k*std::pow(std::abs(2*f-1),4.));h.rough=.8;return true;
    }
    bool blocks(P o,P d,double from,double far,double)const override{bool hit=false;if(all->ready)all->shade.walk(o,d,from,far,0,0,0,[&](int i){double t,s;return hit=meets(all->line[size_t(all->piece[size_t(i)].line)],o,d,from,far,t,s);});return hit;}
    static double tent(double s){s=std::clamp(s,-1.,1.);return s<0?.5*(1+s)*(1+s):1-.5*(1-s)*(1-s);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{
        if(!all->ready||most<1)return 0;constexpr int Hold=48;FormVeil found[Hold];int who[Hold],n=0;      // who: the piece. Ropes tied in one knot lie equally far; the piece decides then, never the order in which the search came by
        
        all->fine.walk(o,d,from,far,1.,pixel,Least,[&](int i){
            const civ::glacia::Piece& part=all->piece[size_t(i)];const Line& c=all->line[size_t(part.line)];const P u=c.b-c.a,w=c.a-o;const double uu=u.dot(u),ud=u.dot(d),uw=u.dot(w),dw=d.dot(w),below=uu-ud*ud;double s=below>1e-9*uu?(dw*ud-uw)/below:0;s=std::clamp(s,0.,1.);if(s<part.from||(s>=part.to&&part.to<1))return false;
            const P e=w+u*s;const double t=e.dot(d);if(t<=from||t>=far)return false;const double foot=std::max(1e-6,pixel*t),off=(e-d*t).size()/foot,half=c.r/foot;if(half<Least||(c.r>=Body&&half>=Pixels))return false;
            const double share=(tent(half-off)-tent(-half-off))*std::clamp((half-Least)/Least,0.,1.);if(share<.004)return false;      // finer than a sixtieth of a pixel: faded out
            const P along=u*(1/std::sqrt(uu));P face=d*-1.+along*d.dot(along);if(face.dot(face)<1e-9)face=P{0,1,0};FormVeil z;z.t=t;z.share=std::min(1.,share);z.flat=face.unit();z.colour=tint(z.flat,.62,c.ice*.7);z.rough=.8;
            const auto less=[&](double a,int p,double b,int q){return a<b||(a==b&&p>q);};if(n<Hold){who[n]=i;found[n++]=z;}else{int thin=0;for(int j=1;j<Hold;++j)if(less(found[j].share,who[j],found[thin].share,who[thin]))thin=j;if(less(found[thin].share,who[thin],z.share,i))found[thin]=z,who[thin]=i;}return false;});
        for(int i=1;i<n;++i){const FormVeil z=found[i];const int w=who[i];int j=i;for(;j>0&&(found[j-1].t>z.t||(found[j-1].t==z.t&&who[j-1]>w));--j)found[j]=found[j-1],who[j]=who[j-1];found[j]=z;who[j]=w;}const int keep=std::min(most,4);
        while(n>keep){int at=0;double best=1e300;for(int i=0;i+1<n;++i){const double gap=(found[i+1].t-found[i].t)/found[i].t;if(gap<best)best=gap,at=i;}      // the two layers that lie closest become one: together they hide what both hide
            FormVeil& a=found[at];const FormVeil& b=found[at+1];const double sum=a.share+b.share;a.flat=(a.flat*(a.share/sum)+b.flat*(b.share/sum)).unit();a.t=(a.t*a.share+b.t*b.share)/sum;a.share=1-(1-a.share)*(1-b.share);for(int i=at+1;i+1<n;++i)found[i]=found[i+1];--n;}
        std::copy(found,found+n,out);return n;
    }
    static std::shared_ptr<const Form> make(unsigned seed,double){return std::make_shared<CordForm>(seed);}
};
// The tent walls. The hull behind them throws their shadow, so blocks() stays silent.
struct ClothForm final:Form {
    std::shared_ptr<civ::glacia::Lines> all;
    explicit ClothForm(unsigned seed):all(civ::glacia::linesOf(civ::rock::siteKey(seed))){const auto g=civ::rock::Record::open();const double x=(g.nx-1)*.5*g.step,z=(g.nz-1)*.5*g.step;lo={-x,-200,-z};hi={x,2600,z};}
    static bool meets(const Cloth& c,P o,P d,double from,double far,double pixel,double& hit){
        const double R=std::max(c.a,c.b)+.02,ox=o.x-c.x,oz=(o.z-c.z)/c.e,dx=d.x,dz=d.z/c.e,A=dx*dx+dz*dz,B=ox*dx+oz*dz,C=ox*ox+oz*oz-R*R;double t0=from,t1=far;
        if(A<1e-12){if(C>0)return false;}else{const double D=B*B-A*C;if(D<0)return false;const double q=std::sqrt(D);t0=std::max(t0,(-B-q)/A);t1=std::min(t1,(-B+q)/A);}
        if(std::abs(d.y)<1e-12){if(o.y<c.y0||o.y>c.y1)return false;}else{double a=(c.y0-o.y)/d.y,b=(c.y1-o.y)/d.y;if(a>b)std::swap(a,b);t0=std::max(t0,a);t1=std::min(t1,b);}
        if(t0>=t1)return false;const double lean=(c.b-c.a)/(c.y1-c.y0),slow=.82*std::min(1.,c.e)/std::sqrt(1+lean*lean+.45);double t=t0+1e-6,f=c.level(o+d*t),was=t;const int most=60+int(70*std::abs(lean));      // a flat crown is met at a grazing angle in short steps
        for(int i=0;i<most&&t<t1;++i){
            const double eps=.0015+.25*pixel*t;if(std::abs(f)<eps||(i&&false)){const P p=o+d*t;const double X=p.x-c.x,Z=(p.z-c.z)/c.e,s=std::sin(M_PI*c.gore(std::atan2(Z,X)));if(p.y>=c.y0+c.hem*s){hit=t;return true;}t+=.12+eps*2;f=t<t1?c.level(o+d*t):0;continue;}      // under the arc of the hem one looks through
            was=t;const double g=f;t+=std::max(eps*.8,std::abs(f)*slow);if(t>=t1)return false;f=c.level(o+d*t);if((f>0)!=(g>0)){double l=was,h=t;for(int k=0;k<18;++k){const double m=.5*(l+h),v=c.level(o+d*m);if((v>0)==(g>0))l=m;else h=m;}t=.5*(l+h);f=0;}
        }
        return false;
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        double best=far;const Cloth* on=nullptr;if(all->ready)all->cloths.walk<true>(o,d,from,best,0,0,0,[&](int i){double t;const Cloth& c=all->cloth[size_t(i)];if(meets(c,o,d,from,best,pixel,t)&&t<best)best=t,on=&c;return false;});if(!on)return false;
        const Cloth& c=*on;const P p=o+d*best;const double px=std::max(.0004,pixel*best),q=std::max(.012,.7*px),f0=c.level(p);P n=P{c.level(p+P{q,0,0})-f0,c.level(p+P{0,q,0})-f0,c.level(p+P{0,0,q})-f0}.unit();if(n.dot(d)>0)n=n*-1.;
        h=FormHit{};h.t=best;h.flat=h.normal=n;civ::glacia::woven(c,p,px,h.flat,h.normal,h.colour,h.rough,h.soft);h.soft+=10;return true;
    }
    bool blocks(P,P,double,double,double)const override{return false;}
    static std::shared_ptr<const Form> make(unsigned seed,double){return std::make_shared<ClothForm>(seed);}
};
// Smoke of the stacks: soft puffs that rise, grow, thin out and lean with the wind of the cleft. After the clouds' Steam (clouds/my-forms.hpp); the plumes stand in a tree.
struct SmokeForm final:Form {
    struct Puff {P c;double r,thick;int seed;double dark;};std::vector<Puff> all;std::vector<std::pair<P,double>> plume;civ::glacia::Tree3 tree;static constexpr int each=9;
    explicit SmokeForm(unsigned seed){
        const auto lines=civ::glacia::linesOf(civ::rock::siteKey(seed));civ::Dice d(seed*977ull+5);const P w=civ::glacia::wind();std::vector<civ::glacia::Boxed> box;lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};
        for(size_t i=0;i<lines->smoke.size();++i){const P at=lines->smoke[i];const double k=std::max(.62,lines->smokes[i]),fuel=civ::skin::rnd(int(i),int(seed),301),stoked=(lines->smokes[i]>.95?.75:1.1+1.7*civ::skin::rnd(int(i),int(seed),302));P mid{0,0,0};      // tallow and tarred rope burn black, dry wood nearly white; some fires have just been fed
            for(int j=0;j<each;++j){const double g=j+d.of(0,.6),R=k*(1.6+g*3.4);const P c=at+w*(k*(1.6*g+1.5*g*g))+P{d.of(-1,1),0,d.of(-1,1)}*(R*.25)+P{0,k*(1.2+6*g-.22*g*g),0};all.push_back({c,R,.95*stoked*std::exp(-g*.33),int(d.of(0,9999)),(.30+.70*fuel)*std::exp(-g*.20)});mid=mid+c*(1./each);}
            double far=0;for(size_t j=all.size()-each;j<all.size();++j)far=std::max(far,(all[j].c-mid).size()+all[j].r);plume.push_back({mid,far});const P m{far,far,far};box.push_back({mid-m,mid+m,far,int(i)});lo={std::min(lo.x,mid.x-far),std::min(lo.y,mid.y-far),std::min(lo.z,mid.z-far)};hi={std::max(hi.x,mid.x+far),std::max(hi.y,mid.y+far),std::max(hi.z,mid.z+far)};}
        if(plume.empty())lo=hi=P{0,0,0};tree.build(box);
    }
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}
    bool blocks(P,P,double,double,double)const override{return false;}
    int veils(P o,P d,double from,double far,double,FormVeil* out,int most)const override{
        FormVeil best[32];int n=0;if(most<1)return 0;
        tree.walk(o,d,from,far,0,0,0,[&](int g){const P e=plume[size_t(g)].first-o;const double m=e.dot(d),rr=plume[size_t(g)].second;if(e.dot(e)-m*m>rr*rr||m+rr<from||m-rr>far)return false;
            for(size_t j=size_t(g)*each;j<size_t(g+1)*each&&n<32;++j){const Puff& q=all[j];const P f=q.c-o;const double b=f.dot(d),h=q.r*q.r-(f.dot(f)-b*b);if(h<=0)continue;const double w=std::sqrt(h),t0=std::max(from,b-w),t1=std::min(far,b+w);if(t1<=t0)continue;const double body_=q.thick*(t1-t0)/(2*q.r)*(h/(q.r*q.r));if(body_*1.8<.004)continue;      // even at its thickest nobody would see it: no noise asked
                const P m_=o+d*((t0+t1)/2)-q.c;const double x=m_.x/q.r,y=m_.y/q.r,z=m_.z/q.r,cloud=.55*civ::skin::noise(x*2.1+y*1.3,z*2.1-y*1.7,q.seed)+.3*civ::skin::noise(x*4.7-y*3.1,z*4.3+y*2.9,q.seed+1)+.15*civ::skin::noise(x*9.1+y*7.3,z*9.7-y*6.1,q.seed+2);
                const double share=1-std::exp(-body_*std::clamp(3.2*(cloud-.30),0.,1.8));if(share<.004)continue;FormVeil v;v.t=std::max((t0+t1)/2,from+1e-3);v.share=share;v.flat=(m_*(1/q.r)-d*.7+P{0,.35,0}).unit();v.colour=P{.64,.645,.66}*(1-q.dark)+P{.16,.145,.135}*q.dark;v.rough=1;v.metal=0;best[n++]=v;}return n>=32;});
        std::sort(best,best+n,[](const FormVeil& a,const FormVeil& b){return a.t<b.t;});const int keep=std::min(most,4);
        while(n>keep){int k=0;double least=1e9;for(int i=0;i+1<n;++i){const double c=best[i].share+best[i+1].share;if(c<least)least=c,k=i;}best[k].share=1-(1-best[k].share)*(1-best[k+1].share);for(int i=k+1;i+1<n;++i)best[i]=best[i+1];--n;}
        std::copy(best,best+n,out);return n;
    }
    static std::shared_ptr<const Form> make(unsigned seed,double){return std::make_shared<SmokeForm>(seed);}
};
inline Make maker(const std::string& name){if(name=="smoke")return &SmokeForm::make;return name=="cords"?&CordForm::make:name=="cloth"?&ClothForm::make:nullptr;}
}
