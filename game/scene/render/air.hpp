#pragma once
#include "aperture-cone.hpp"
#include "optical-pyramid.hpp"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
// The air of a picture: what the shared rays of airbank.hpp gather, and how a
// pixel reads them. The end of weather.hpp, in the part of the air.
namespace peri {
namespace nearsky {
inline void condensed(I uv,double seconds,F& low,F& high){
    nimbus::Stack sky(seconds);
    if(!sky.fresh){low=high=F(1.f);return;}
    const F u=toF(_mm512_and_si512(uv,ivec(65535)))*(1.f/65535.f);
    const F v=toF(_mm512_srli_epi32(uv,16))*(1.f/65535.f);
    const nimbus::Chart column({u,v});
    // Optical depth above 5,190 m is the upper deck. The difference is the lower deck.
    // These are cumulative sums of the same atmospheric cells, including time interpolation.
    const F all=sky.base(column),ice=sky.base(column,4);
    low=1.f-daylight::transmission(hi(all-ice,0.f));high=1.f-daylight::transmission(ice);
}
}
#include "near-sky-read.hpp"
#include "near-sky-transfer.hpp"
namespace airbank {
// Radiance and optical depth along a single ray. Concentrate sample
// positions on either side of the nearest approach to the surface.
struct Direct {
    static constexpr int before_=12,after=8,last=before_+after;
    F rows[(last+1)*6],in,out,low;
    Direct(F a,F b,F t):in(a),out(b),low(hi(a,lo(t,b))){}
    F at(int i)const{
        return i<=before_?low-(low-in)*sq(F(1.f-float(i)/before_)):low+(out-low)*sq(F(float(i-before_)/after));
    }
    void read(F s,V& through,V& glow)const{
        const F u=sel(s<low,float(before_)*(1.f-sqrtF(sat((low-s)/hi(1.e-9f,low-in)))),float(before_)+float(after)*sqrtF(sat((s-low)/hi(1.e-9f,out-low))));
        const F i=lo(float(before_+after-1),floorF(u)),w=u-i;const I lane=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);F q[6];
        for(int f=0;f<6;f++){const I k=addi(muli(toI(i),6*airbank::lanes),addi(lane,ivec(f*airbank::lanes)));const float* all=reinterpret_cast<const float*>(rows);q[f]=mix(F(_mm512_i32gather_ps(k,all,4)),F(_mm512_i32gather_ps(addi(k,ivec(6*airbank::lanes)),all,4)),w);}
        through=daylight::transmission(V(q[0],q[1],q[2]));
        glow=V(q[3],q[4],q[5]);
    }
};
struct Bank {
    Camera camera{},clouds{};bool used=false;
    // Tilt the angular grid halfway between screen axes and diagonals,
    // avoiding a sample through the centre of every other screen column.
    // 1 / 1.75^2 is just under the combined budget 1/8^2 + 1/4^2 + 1/2^2.
    static constexpr float scale=2.f/1.75f;
    float area=0;
    float pixel=scale;  // account for the spacing of the shared angular grid
    Sheet<2,5,8> bottom;
    Fine column;
    Gas gas;CloseGas closeGas;Coarse coarse;Close close;Fine fine;
    float height=0;                                            // of the eye over the ground, in 1000 km
    void open(const Camera& c){camera=c;used=true;gas.open(c);closeGas.open(c);coarse.open(c);close.open(c);fine.open(c);
        constexpr float a=.92387953251f,b=.38268343236f;
        const auto r=c.right,u=c.up;
        clouds=c;
        clouds.w=int(std::ceil((c.w*a+c.h*b)*scale))+1;
        clouds.h=int(std::ceil((c.h*a+c.w*b)*scale))+1;
        // Open the direction grid once for the camera. Its angular spacing
        // changes smoothly with the near edge of a Pelagos cloud pixel.
        const auto eye=camera_space::relative(c,0);
        const float altitude=float(std::sqrt(eye.x*eye.x+eye.y*eye.y+eye.z*eye.z)-world[0].radius);
        using Beam=nearsky::Projection;
        const float cone=(2.f*c.tanHalf/c.h)*std::max(0.f,altitude-Beam::layerTop);
        constexpr float pitch=nearsky::cell*1.e-6f/Beam::width;
        constexpr float from=0.25f,to=1.5f,extra=0.2f;
        const float opening=std::clamp(std::log(std::max(1.f,cone/(pitch*from)))/std::log(to/from),0.f,1.f);
        const float stretch=1.f+extra*(opening*opening*(3.f-2.f*opening));
        // Gradually move from the original ray footprint to area support.
        // Narrower beams retain the original reconstruction.
        const float handoff=std::clamp(2.f*cone/Beam::begin-1.f,0.f,1.f);
        area=handoff*handoff*(3.f-2.f*handoff);
        clouds.tanHalf=(c.tanHalf/c.h)*(clouds.h/scale)*stretch;
        // A wide shared ray spans the full angular cell it represents.
        // Keep the original narrow width at the near end of the fade.
        const float support=2.f*stretch/scale;
        pixel=scale/stretch*(1.f+(support-1.f)*area);
        clouds.right={r.x*a-u.x*b,r.y*a-u.y*b,r.z*a-u.z*b};
        clouds.up={r.x*b+u.x*a,r.y*b+u.y*a,r.z*b+u.z*a};
        column.open(clouds);bottom.open(clouds);
        height=1;
        if(c.nearBody==0){geo::Frame ground;ground.camera(0,c);height=ground.clearance*1.e-6f;}
    }
};
// The pictures of one order. An order opens with begin(); nothing outlives it but the memory.
static std::mutex guard;
static std::vector<std::unique_ptr<Bank>> all;
void begin(){std::lock_guard<std::mutex> hold(guard);for(auto& b:all)b->used=false;}
Bank* find(const Camera& c){
    std::lock_guard<std::mutex> hold(guard);
    for(auto& b:all)if(b->used&&!std::memcmp(&b->camera,&c,sizeof c))return b.get();
    for(auto& b:all)if(!b->used){b->open(c);return b.get();}
    all.push_back(std::make_unique<Bank>());all.back()->open(c);
    return all.back().get();
}
}
// What lies above a height in a layer that thins evenly, `scale` thick. Below the ground it is as dense as on it.
static inline F layer(F h,float scale){return scale*daylight::transmission(hi(0.f,h)*(1/scale))+hi(0.f,-h);}
// Clear air along the rays of one block, row after row.
void Weather::gasRows(const airbank::Rays& ray,F* rows,int from,int to)const{
    const F t=-dot(p,ray.d);const V foot=p+ray.d*t;const F r2=dot(foot,foot);
    const auto& reach=airbank::gasReach();const auto fall=gasFall();const pelagic::Radial shell(R,altitude,t);
    gasAlong(ray.d,t,r2,[&](int i){return stand(reach,fall,shell,r2,i);},rows,from,to,3);
}
// Gathers between stops: at(i) is the distance of row i. t, r2: where the ray passes the middle of the planet, and how far, squared.
template<class At> void Weather::gasAlong(V d,F t,F r2,const At& at,F* rows,int from,int to,int parts)const{
    constexpr auto mix_=radiometry::GasPath::mixture(0);
    constexpr float sea=.00779f,H=float(mix_.hm);
    const auto& table=radiometry::solar<0>();
    const radiometry::Coefficients energy(0);
    const auto* visit=radiometry::AtmosphereTransit::get(ephemeris::time());
    const V companion=sunlight(),primary=radiometry::primary(),amber=radiometry::amber();
    const F k=dot(p,light),c=lo(1,hi(-1,dot(d,light))),k2=dot(p,companion),c2=lo(1,hi(-1,dot(d,companion)));
    auto rayleigh=[](F mu){return .75f*(1+sq(mu));};
    auto forward=[](F mu){F x=1.5476f-1.48f*mu;return .4524f/(x*sqrtF(x));};
    const F ray1=rayleigh(c),mie1=forward(c),ray2=rayleigh(c2),mie2=forward(c2);
    const V beta(float(mix_.ray[0]),float(mix_.ray[1]),float(mix_.ray[2]));
    const V ozone(float(mix_.ozone[0]),float(mix_.ozone[1]),float(mix_.ozone[2]));
    const V haze(float(mix_.aerosol[0]),float(mix_.aerosol[1]),float(mix_.aerosol[2]));
    const V single(3.42f);
    // Light lost and light sent on to the eye over `ds` around s.
    auto parcel=[&](F s,F ds,V& ext,V& sent){
        const V at=p+d*s;
        auto stands=[&](F s){return sqrtF(r2+sq(t-s))-(R+sea);};
        const F h=hi(0,stands(s)),down=1.f/(R+sea+h);
        // Haze is thinner than a long step: take the mean of the whole step, not of its middle.
        const F ha=stands(s-.5f*ds),hb=stands(s+.5f*ds),fallen=hb-ha,even=smooth(.0003f,.0001f,absF(fallen));
        auto mean=[&](F middle,float scale){return mix((layer(ha,scale)-layer(hb,scale))*fallen/hi(1.e-12f,sq(fallen)),middle,even);};
        const F mu=(k+s*c)*down,rim=(k2+s*c2)*down;
        const F density=daylight::transmission(h*(1/H));
        const F gas=mean(density,H)*ds;
        const F dust=mean(sq(cube(density)),H/6)*(1.f+particles(at))*ds;
        ext=beta*gas+haze*dust+ozone*(hi(0,1-absF(h-.025f)*(1/.015f))*ds);
        const auto lit=(mu>-.28f)|(rim>-.28f);
        sent=V(0);
        if(!any(lit&(density>1.e-7f)))return;
        const auto floorLight=radiometry::Floor90<0>::run(table,energy,mu,rim);
        const auto disks=table.both(h,mu,rim);
        V main=primary,second=amber;
        if(visit){const auto through=visit->at(at);main=main*through.key;second=second*through.rim;}
        const V ground=floorLight.key*main+floorLight.rim*second;
        radiometry::Coefficients::Position a(energy,h,mu),b(energy,h,rim);
        const V diffuse=(a.template read<0>(energy.a)*main+b.template read<0>(energy.a)*second
                         +a.template reflected<0>(energy.b)*ground)*4.f;
        const V molecules=beta*gas,spray=single*dust;
        sent=mask(((molecules*ray1+spray*mie1)*(disks.key*main)+(molecules*ray2+spray*mie2)*(disks.rim*second)
                  +(molecules+spray)*diffuse)*.25f,lit);
    };
    auto put=[&](int row,V tau,V light){F* q=rows+row*6;q[0]=tau.x;q[1]=tau.y;q[2]=tau.z;q[3]=light.x;q[4]=light.y;q[5]=light.z;};
    if(from==0)put(0,V(0),V(0));
    const F* q=rows+from*6;
    V tau(q[0],q[1],q[2]);
    V light(q[3],q[4],q[5]);                                    // as it was left: more rows later are the same rows
    for(int i=from;i<to;i++){
        const F a=at(i),b=hi(a,at(i+1));
        for(int j=0;j<parts;j++){
            const F ds=(b-a)*(1.f/float(parts));V ext,sent;
            parcel(a+(j+.5f)*ds,ds,ext,sent);
            // Light sent on evenly along the part, dimmed on its way out of it.
            light=light+daylight::transmission(tau)*sent*daylight::takenShare(ext);
            tau=tau+ext;
        }
        put(i+1,tau,light);
    }
}
// Light of the sky on a cloud, as a share of that by day: a third with the star 6 degrees up, a twenty-fifth as it sets, a few thousandths 3 degrees below.
static inline F skyLight(F rise){return sq(smooth(-.10f,.25f,rise));}
// What falls on a cloud at night, as light an even white sky would give: from other worlds and their rings, and a trace from the stars.
// Measured on pictures: with these shares a white cloud is about five times as bright as the land beside it, as by day, and a dark eye sees little of the colour.
static inline V nightLight(const pelagic::Medium& air,V n,V d,F height,F rise){
    const F night=smooth(.11f,-.10f,rise);if(!any(night>0.f)||!ephemeris::travelling())return V(0);
    V thin(0),down(0);pelagic::Medium::Return::get(air.seconds).apply(n*(air.R+height),d,n,hi(0.f,height-.00779f),F(0),thin,down);
    return (down*V(.11f,.13f,.155f)+V(.00023f,.00038f,.00072f))*night;
}
template<class Read> void Weather::volume(const pelagic::Medium& air,V d,F width,const F* at,F* rows,int to,F begin,const V* right,const V* up,const Read& read)const{
    F seen[(airbank::cloudRows+1)*nearsky::fields];
    nearsky::sensor(air.p,F(air.eyeHeight),d,air.light,width,air.seconds,at,seen,to,begin,right,up);
    // A row depends only on the material up to that row. A longer request may arrive
    // after the first one or before it, including when two cameras share this process.
    const auto incident=air.incident(d);auto* path=radiometry::AtmosphereTransit::get(air.seconds);
    const auto illuminate=[&](F distance,const F* v){
        const V place=air.p+d*distance,n=norm(place);const F height=len(place)-air.R;auto lamp=incident;
        if(path){
            const auto pass=path->at(place);
            lamp.whitePower=lamp.whitePower*radiometry::AtmosphereTransit::white(pass.key);lamp.orangePower=lamp.orangePower*radiometry::AtmosphereTransit::red(pass.rim);
        }
        const F solar=dot(n,air.light),amber=dot(n,lamp.companion),mu=dot(d,air.light),nu=dot(d,lamp.companion);const auto disks=radiometry::solar<0>().both(height-.00779f,solar,amber);
        auto turn=[](F mu,float g){const F q=1.f+g*g-2.f*g*mu;return (1.f-g*g)/(q*sqrtF(q));};
        // Straight light turns once, forward; young light has a trace of its way left, old light almost none.
        const V white=disks.key*V(1,.944f,.843f)*lamp.whitePower,red=disks.rim*V(1.33f,.863f,.527f)*(.112f*lamp.orangePower);
        const F first=.25f*(.96f*turn(mu,.86f)+.04f),second=.25f*turn(mu,.55f),third=.42f*turn(mu,.12f),other=.36f*turn(nu,.25f);
        const V heaven=V(.20f,.36f,.62f)*(.44f*daylight::transmission(height*(1/.012f))*(skyLight(solar)*lamp.whitePower+.112f*skyLight(amber)*lamp.orangePower))+nightLight(air,n,d,height,solar);
        return white*(v[0]*first+v[1]*second+v[2]*third)+red*((v[1]+v[2])*other)+heaven*v[3];
    };
    nearsky::intervals(at,seen,rows,to,illuminate,read);
}
// The same from the simulated skies of near-sky.hpp, with the light where the ray's cloud lies: both stars through the
// air above it, and the sky.
void Weather::nearRows(airbank::Bank& bank,const pelagic::Medium& air,const Camera& lens,V d,F width,const F* at,F* rows,int to)const{
    // Clip each shared ray at its own exit. The requested range can
    // grow as further rows are published, so the exit must be found
    // independently of the current stopping distance.
    F begin=0;
    if(indoors.any()){
        if(air.eyeHeight>outer){
            const pelagic::Radial shell(air.R,air.eyeHeight,-dot(air.p,d));
            const V foot=air.p+d*shell.pivot;
            begin=hi(F(0),shell.enter(outer,shell.root(outer,dot(foot,foot))));
        }
        const F entry=begin;F far=1.e3f;
        indoors.clip(d,begin,far);
        begin=mask(begin,begin>entry);
    }
    const footprint::Cone cone(lens,d,width);
    // Each interval sees the stars through the air above its own
    // optical centre, and the eye through the atmosphere in front of it.
    // In particular a distant veil behind a nearby cloud cannot make
    // the foreground travel through a longer column of haze.
    const F t=-dot(p,d);const V foot=p+d*t;
    const F r2=dot(foot,foot);
    const F reach=sqrtF(hi(F(0),sq(R+this->air)-r2));
    const F enter=hi(0.f,t-reach),exit=hi(enter,t+reach);
    const F own=above()?1.f-steep(r2,t,.06f,.12f):F(0);
    const airbank::Spot spot(bank.camera,d);
    gasProfile(bank,bank.camera,spot,d,t,r2,enter,exit,own,[&](const auto& read){
        volume(air,d,width,at,rows,to,begin,&cone.right,&cone.up,read);
    });
}
// Clouds and rain along the rays of one block, front to back.
void Weather::cloudRows(airbank::Bank& bank,const pelagic::Medium& air,const Camera& lens,V d,F width,const F* at,F* rows,int to)const{
    using Medium=pelagic::Medium;
    if(nearsky::there()){nearRows(bank,air,lens,d,width,at,rows,to);return;}
    const pelagic::Radial shell(air.R,air.eyeHeight,-dot(air.p,d));
    const auto lamp=air.incident(d);const auto flow=air.motion(norm(air.p));
    const V foot=p+d*shell.pivot;const F impact=dot(foot,foot);
    F sum[5]={F(0),F(0),F(0),F(1),F(0)};                       // light, what is let through, distance weighted by light taken
    const I lane=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
    I next=ivec(0);F nextAt=at[0];
    // Steps end at whole numbers of a ladder that counts heights and distances
    // together. Neighbouring rays then step at the same places of the world,
    // so no ripples show where a cloud's floor is thinner than a step. Seen
    // from space a cloud is flat, and wider rungs hold it.
    constexpr float octave=6.f,first=.005f;
    // A ray that falls slowly draws every rung as a line along the clouds, and gets closer ones.
    // One that hardly falls at all has few heights to count, and gets more distances instead.
    const F level=sqrtF(impact)*(1/(air.R+.016f)),flat=smooth(.9975f,.9995f,level);
    const F rung=(1.f+1.5f*(smooth(.988f,.996f,level)-flat))*(1/(.0004f+.0006f*std::min(1.f,std::max(0.f,(air.eyeHeight-.02f)*10.f))));
    const F reach=1.4426950409f*(octave+8.f*flat);
    // What is asked for never moves a step: a longer march writes the same first rows.
    const F end=at[to],turn=hi(F(0),shell.pivot);
    constexpr float top=Medium::shell[Medium::cells],bottom=Medium::shell[0];
    Medium::Guide behind{},ahead{};
    for(int leg=0;leg<2;leg++){                                // down to the lowest point, then up
        const float way=leg?1.f:-1.f;
        const F from=leg?turn:F(0),until=leg?F(1.e3f):turn;
        if(!any((until>from)&(from<end)))continue;
        auto count=[&](F s){return reach*airbank::ln(1.f+s*(1/first))+way*rung*shell.height(air.p+d*s,s);};
        // Only the part inside the heights of clouds.
        const F upper=shell.root(top,impact),lower=shell.root(bottom,impact);
        F s=leg?hi(from,shell.exit(bottom,lower)):hi(from,shell.enter(top,upper));
        const F stop=leg?lo(until,shell.exit(top,upper)):lo(until,sel(impact<sq(air.R+bottom),shell.enter(bottom,lower),until));
        s=lo(s,hi(stop,from));
        F u=count(s);int phase=0;bool guided=false;F guideFrom=0,guideTo=0;
        auto ladder=[&](F s,F u){                              // where the count reaches u, a little beyond s
            F t=s;
            for(int k=0;k<3;k++){
                const V q=air.p+d*t;const F h=shell.height(q,t),slope=reach/(t+first)+absF(t-shell.pivot)*rung/(air.R+h);
                t=hi(s,t+(u-(reach*airbank::ln(1.f+t*(1/first))+way*rung*h))/slope);
            }
            return t;
        };
        for(int n=0;n<900;n++){
            const Mask live=(s<stop)&(sum[3]>.0004f);
            if(!any(live&(s<end)))break;
            const F goal=floorF(u+1.0001f),b=sel(live,lo(stop,hi(s+1.e-6f,ladder(s,goal))),s),ds=b-s,mid=s+.5f*ds;
            const V pos=air.p+d*mid;const F height=shell.height(pos,mid);
            const F roof=air.volume.fresh?lo(F(top),nimbus::Horizon::maximum(pos,ds)):F(top);
            const Mask inside=live&(height<roof)&(height>bottom);
            const F was[5]={sum[0],sum[1],sum[2],sum[3],sum[4]};
            if(any(inside)){
                // The slow front and the wind are taken every third step, and blended between, while three steps stay short.
                if(!phase){
                    const F far=lo(stop,s+3.f*ds);guided=flow.sea&&air.volume.fresh&&_mm512_mask_reduce_max_ps(live,(far-s).v)<.0063f;
                    if(guided){
                        auto guideAt=[&](F s){const V q=air.p+d*s;return air.guide(q,shell.height(q,s),width*s,flow);};
                        behind=guideAt(s);ahead=guideAt(far);guideFrom=s;guideTo=far;phase=3;
                    }
                }
                Medium::Parcel v;
                if(guided&&phase){
                    const F t=sat((mid-guideFrom)/hi(1.e-7f,guideTo-guideFrom));auto value=behind.blend(ahead,t);
                    const F gap=ahead.phase-behind.phase,z=mix(t,sat((Medium::shearPhase(height)-behind.phase)*gap/hi(.0000001f,sq(gap))),smooth(.001f,.007f,absF(gap)));
                    value.a=mix(behind.a,ahead.a,z);value.b=mix(behind.b,ahead.b,z);
                    v=air.parcel<true>(pos,height,width*mid,mask(ds,inside),flow,&value);phase--;
                }else v=air.parcel(pos,height,width*mid,mask(ds,inside),flow);
                const F optical=mask(ds*v.sigma,inside);
                if(any(optical>0.f)){
                    const F scatter=sum[3]*daylight::taken(optical);
                    const V glow=air.sourceAt(lamp,d,pos*(1.f/(air.R+height)),height,v)*scatter;
                    sum[0]=sum[0]+glow.x;sum[1]=sum[1]+glow.y;sum[2]=sum[2]+glow.z;sum[3]=sum[3]-scatter;
                    const F x=sq(optical);
                    sum[4]=sum[4]+(mid-ds*lo(.497f,optical/(12+x/(5+x/(28+x/(9+x/44))))))*scatter;
                }
            }else phase=0;
            for(Mask due;any(due=live&~(b<nextAt)&_mm512_cmple_epi32_mask(next,ivec(to)));){
                const F x=sat((nextAt-s)/hi(ds,1.e-9f));const I base=addi(muli(next,80),lane);
                for(int k=0;k<5;k++)_mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*k)),mix(was[k],sum[k],x).v,4);
                next=_mm512_mask_add_epi32(next,due,next,ivec(1));
                nextAt=sel(due,F(_mm512_i32gather_ps(addi(_mm512_slli_epi32(_mm512_min_epi32(next,ivec(to)),4),lane),reinterpret_cast<const float*>(at),4)),nextAt);
            }
            s=b;u=sel(live,hi(goal,u),u);
        }
        // Rows between the end of this leg's clouds and the next leg hold what there is now.
        for(Mask due;any(due=~((leg?end:until)<nextAt)&_mm512_cmple_epi32_mask(next,ivec(to)));){
            const I base=addi(muli(next,80),lane);
            for(int k=0;k<5;k++)_mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*k)),sum[k].v,4);
            next=_mm512_mask_add_epi32(next,due,next,ivec(1));
            nextAt=sel(due,F(_mm512_i32gather_ps(addi(_mm512_slli_epi32(_mm512_min_epi32(next,ivec(to)),4),lane),reinterpret_cast<const float*>(at),4)),nextAt);
        }
    }
    for(int i=0;i<=to;i++){const Mask m=_mm512_cmple_epi32_mask(next,ivec(i));if(any(m))for(int k=0;k<5;k++)rows[i*5+k]=sel(m,sum[k],rows[i*5+k]);}
}
// The four rays around each pixel at its own depth. `clear` is the field that says how much light passes.
// past: how far behind the lower row the pixel's depth lies. What the rays met between two rows is no even fog but a cloud
// around its middle, which the field after `clear` tells: a pixel behind it has all of it in front.
template<int clear,bool bent=false,class Sheet> static inline void gather(const Sheet& sheet,const typename Sheet::Corners& at,F row,F share,F* out,F* change=nullptr,const F* past=nullptr,const F* from=nullptr,Mask lanesReady=0xffff){
    constexpr int n=Sheet::fields;
    const I one=toI(row),two=addi(one,ivec(1));
    F low[n],high[n],near_[2],far[2];
    for(int f=0;f<n;f++){
        F a[4],b[4];
        for(int k=0;k<4;k++){a[k]=sheet.read(at.at[k],one,f,lanesReady);b[k]=sheet.read(at.at[k],two,f,lanesReady);}
        low[f]=mix(mix(a[0],a[1],at.u),mix(a[2],a[3],at.u),at.v);
        high[f]=mix(mix(b[0],b[1],at.u),mix(b[2],b[3],at.u),at.v);
        if(change&&(f==1||f==clear)){
            // Between rays that rise evenly a pixel reads the truth. `bent` asks where they do not.
            auto spread=[](const F* q){
                const F all=hi(hi(q[0],q[1]),hi(q[2],q[3]))-lo(lo(q[0],q[1]),lo(q[2],q[3]));
                return bent?absF(q[0]-q[1]-q[2]+q[3])+.2f*all:all;
            };
            near_[f!=1]=spread(a);far[f!=1]=spread(b);
        }
    }
    if(past){
        const F took=low[clear]-high[clear],middle=(high[clear+1]-low[clear+1])/hi(1.e-6f,took)-*from;
        share=sel(took>1.e-5f,hi(share,sat(*past/hi(1.e-7f,2.f*middle))),share);
    }
    if(change)*change=hi(mix(near_[0],far[0],share),mix(near_[1],far[1],share));
    // Inside a row the air is taken as even: light gathers as it dims.
    const F lost=sat(1.f-high[clear]/hi(1.e-6f,low[clear]));
    const F w=sel(lost>.01f,daylight::taken(-share*airbank::ln(hi(1.e-6f,1.f-lost)))/hi(1.e-6f,lost),share);
    for(int f=0;f<n;f++)out[f]=mix(low[f],high[f],w);
}
template<bool lookAhead=false,class Sheet,class March> static inline void ready(Sheet& sheet,const Camera& c,const typename Sheet::Corners& at,int need,Mask who,const March& march){
    for(int y=at.y0;y<=at.y1;y++)for(int x=at.x0;x<=at.x1;x++){
        if(who!=0xffff){
            const int start=(y*sheet.nx+x)*Sheet::stride;Mask hit=0;
            for(int k=0;k<4;k++)hit|=_mm512_cmplt_epu32_mask(addi(at.at[k],ivec(-start)),ivec(Sheet::stride));
            if(!(hit&who))continue;
        }
        sheet.template want<lookAhead>(c,x,y,need,[&](const airbank::Rays& r,F* rows,int a,int b){march(r,Sheet::step*.6f,rows,a,b);});
    }
}
// Wide rays everywhere, close ones where neighbours differ, the closest where those still do. Joined without a step.
// Returns how much the four rays of the last step still differ.
template<int clear,class Wide,class Close,class Fine,class March> static inline F look(Wide& wide,Close& close,Fine& fine,const Camera& c,const airbank::Spot& spot,F row,F share,F* out,const March& march,const F* past,const F* from){
    F change=0;
    auto closer=[&](auto& sheet,F sharp,F* next){
        const Mask who=sharp>0.f;
        if(!any(who))return false;
        const auto at=sheet.around(spot);
        ready(sheet,c,at,int(_mm512_mask_reduce_max_ps(who,row.v))+1,who,march);
        // A lane without a request owns no rows in this sheet.
        F q[Wide::fields];
        gather<clear,true>(sheet,at,row,share,q,next,past,from,who);
        for(int f=0;f<Wide::fields;f++)out[f]=sel(who,mix(out[f],q[f],sharp),out[f]);
        return true;
    };
    const auto at=wide.around(spot);
    ready(wide,c,at,int(_mm512_reduce_max_ps(row.v))+1,0xffff,march);
    gather<clear>(wide,at,row,share,out,&change,past,from);
    F again=0,last=0;const F sharp=smooth(.002f,.012f,change);
    if(!closer(close,sharp,&again))return F(0);
    const F most=smooth(.008f,.035f,again)*sharp;
    return closer(fine,most,&last)?mask(last,most>0.f):F(0);
}
// Reconstruct the angular integral over a 3 by 3 set of actual cloud rays.
// The distance between those rays can be greater than a pixel. A bilinear
// kernel changes its contrast with grid phase. A three-point kernel has
// unit sum and the correct first moment at every fractional position.
template<class Sheet,class March>
static inline void cloudArea(Sheet& sheet,const Camera& c,const airbank::Spot& spot,F row,F share,F* out,float portion,int need,const March& march){
    static_assert(airbank::side==4 && Sheet::fields==5);
    struct Axis { I node[3]; F left,right; };
    auto axis=[&](F position,int blocks){
        const F x=position*(1.f/Sheet::step),center=floorF(x+.5f),u=x-center;
        // Let the two outer weights sum to side. Their difference must
        // equal u. Requiring all three squared weights to sum to 1/2
        // gives the smaller root below, nonnegative on [-1/2,1/2].
        const F side=(2.f-sqrtF(1.f-3.f*u*u))*(1.f/3.f);
        const F mass=mix(absF(u),side,F(portion));
        Axis result;
        for(int i=0;i<3;i++)result.node[i]=airbank::inside(addi(toI(center),ivec(i-1)),blocks*airbank::side-1);
        result.left=(mass-u)*.5f;result.right=(mass+u)*.5f;
        return result;
    };
    const auto x=axis(spot.x,sheet.nx),y=axis(spot.y,sheet.ny);
    const auto &xs=x.node,&ys=y.node;
    const int firstX=_mm512_reduce_min_epi32(xs[0])>>2,lastX=_mm512_reduce_max_epi32(xs[2])>>2;
    const int firstY=_mm512_reduce_min_epi32(ys[0])>>2,lastY=_mm512_reduce_max_epi32(ys[2])>>2;
    for(int by=firstY;by<=lastY;by++)for(int bx=firstX;bx<=lastX;bx++)
        sheet.want(c,bx,by,need,[&](const airbank::Rays& r,F* rows,int a,int b){march(r,Sheet::step*.6f,rows,a,b);});
    I index[9];
    for(int j=0;j<3;j++)for(int i=0;i<3;i++){
        const I block=addi(muli(_mm512_srli_epi32(ys[j],2),sheet.nx),_mm512_srli_epi32(xs[i],2));
        const I lane=addi(_mm512_slli_epi32(_mm512_and_si512(ys[j],ivec(3)),2),_mm512_and_si512(xs[i],ivec(3)));
        index[j*3+i]=addi(muli(block,Sheet::stride),lane);
    }
    const auto blend=[](const Axis& a,F l,F middle,F r){
        return middle+(l-middle)*a.left+(r-middle)*a.right;
    };
    const auto reduce=[&](I level,F* values){
        for(int f=0;f<Sheet::fields;f++){
            F lines[3];
            for(int j=0;j<3;j++){
                const auto read=[&](int i){return sheet.read(index[j*3+i],level,f);};
                lines[j]=blend(x,read(0),read(1),read(2));
            }
            values[f]=blend(y,lines[0],lines[1],lines[2]);
        }
    };
    const I one=toI(row),two=addi(one,ivec(1));
    if(!any(share<1.f)){reduce(two,out);return;}
    if(!any(share>0.f)){reduce(one,out);return;}
    F low[Sheet::fields],high[Sheet::fields];reduce(one,low);reduce(two,high);
    const F lost=sat(1.f-high[3]/hi(1.e-6f,low[3]));
    const F w=sel(lost>.01f,daylight::taken(-share*airbank::ln(hi(1.e-6f,1.f-lost)))/hi(1.e-6f,lost),share);
    for(int f=0;f<Sheet::fields;f++)out[f]=mix(low[f],high[f],w);
}
// All cloud between the eye and a depth, for 16 pixels. alone: how much of it comes from the pixel's own ray in any case.
pelagic::Flux Weather::cloudAt(airbank::Bank& bank,const pelagic::Medium& air,const Camera& c,const airbank::Spot& spot,V d,F s,F alone,F begin)const{
    F row,share,q[5]={F(0),F(0),F(0),F(1),F(0)},rest,from=0,past=0;const F* behind_=nullptr;
    // Above the top of the cloud shell, move the knots of each shared ray
    // from logarithmic distance to height. Every ray is still traced once.
    const bool bend=nearsky::there() && altitude>outer && !above();
    const float x=bend?(altitude-outer)/(airbank::overview-outer):0.f;
    const float swing=x*x*(3.f-2.f*x);
    if(bend){
        const pelagic::Radial ray(R,altitude,-dot(p,d));const V foot=p+d*ray.pivot;
        airbank::CloudArc(ray,dot(foot,foot),outer,inner,swing).find(s,row,share,from,past);
        behind_=&past;
    }else if(above())cloudFall().find(len(p+d*s)-R,row,share);
    else{
        const auto& reach=airbank::cloudReach();reach.find(s,row,share);
        // Only the part of a row inside the heights of clouds has any.
        constexpr float top=pelagic::Medium::shell[pelagic::Medium::cells],bottom=pelagic::Medium::shell[0];
        const pelagic::Radial shell(R,altitude,-dot(p,d));const V foot=p+d*shell.pivot;const F impact=dot(foot,foot);
        const F high=shell.root(top,impact),deep=shell.root(bottom,impact);
        // Interpolate over the part outside a hull. A receiver one
        // centimetre beyond its wall has only a centimetre of cloud
        // in front of it, even when the previous row is far inside.
        const F a=hi(begin,hi(reach.read(row),altitude>top?shell.enter(top,high):F(0)));
        const F b=lo(lo(reach.read(row+1.f),shell.exit(top,high)),sel((impact<sq(R+bottom))&(shell.pivot>0.f),shell.enter(bottom,deep),F(1.e3f)));
        share=sel(b>a+1.e-7f,sat((s-a)/hi(1.e-7f,b-a)),sel(s>a,F(1),F(0)));from=a;past=hi(s-a,0.f);behind_=&past;
    }
    const auto march=[&](const airbank::Rays& r,float spacing,F* rows,int a,int b,int first=0){
        const auto& reach=airbank::cloudReach();const auto levels=cloudFall();
        const pelagic::Radial shell(R,altitude,-dot(p,r.d));const V foot=p+r.d*shell.pivot;const F impact=dot(foot,foot);
        F at[airbank::cloudRows+1];
        if(bend){
            const airbank::CloudArc arc(shell,impact,outer,inner,swing);
            for(int i=0;i<=b+first;i++){
                at[i]=arc.point(F(float(i)),F(reach.at[i]));
                if(i)at[i]=hi(at[i],at[i-1]);
            }
        }else for(int i=0;i<=b+first;i++){at[i]=stand(reach,levels,shell,impact,i);if(i)at[i]=hi(at[i],at[i-1]);}
        // For simulated clouds use the common beam width at every depth.
        const F width=nearsky::there()?r.pixel:r.pixel*spacing;
        if(!a&&!first){cloudRows(bank,air,bank.clouds,r.d,width,at,rows,b);return;}
        // Preserve the optical path to the eye even if only the last
        // eight stops are being stored. A second request may extend a
        // shared block while other readers use its published prefix.
        F more[5*(airbank::cloudRows+1)];
        cloudRows(bank,air,bank.clouds,r.d,width,at,more,b+first);
        for(int i=a?5*(a+1):0;i<5*(b+1);i++)rows[i]=more[5*first+i];
    };
    if(!any(alone<1.f))rest=0;
    else if(nearsky::there()){
        const auto sample=airbank::Spot(bank.clouds,d);
        const auto read=[&](auto& sheet,int first){
            // The very same angular footprint feeds cloud optical depth,
            // solar radiance and their shared support across all the rows.
            const auto fill=[&](airbank::Rays r,float spacing,F* rows,int a,int b){
                r.pixel=r.pixel*bank.pixel;
                march(r,spacing,rows,a,b,first);
            };
            const F low=row-float(first);
            // Above the cloud shell the rows run from its roof to the
            // ground. Adjacent mountain and valley pixels often request
            // different final heights in the same block. Fill that block
            // through its last row once. An extension would otherwise
            // retrace every ray from the top of the atmosphere.
            const int need=above()?sheet.count:int(_mm512_reduce_max_ps(low.v))+1;
            if(bank.area>0.f && !behind_){
                cloudArea(sheet,bank.clouds,sample,low,share,q,bank.area,need,fill);
                return;
            }
            const auto at=sheet.around(sample);
            ready<true>(sheet,bank.clouds,at,need,0xffff,fill);
            gather<3>(sheet,at,low,share,q,nullptr,behind_,&from);
        };
        // In orbit most requests end near the ground. Keep only the last
        // eight depth intervals there, still integrating from the top of
        // the atmosphere. The corresponding rows are bit-identical.
        constexpr int first=airbank::cloudRows-decltype(bank.bottom)::count;
        const int offset=bend&&swing<.045f?airbank::cloudRows/2:first;
        if((bend||above())&&!any((row < float(offset))|(row > float(offset+decltype(bank.bottom)::count-1))))read(bank.bottom,offset);
        else read(bank.column,0);
        rest=F(0);
    }else rest=look<3>(bank.coarse,bank.close,bank.fine,c,spot,row,share,q,march,behind_,&from);
    // Grains of cloud as small as a pixel: the pixel's own rays.
    const F own=nearsky::there()?alone:hi(alone,smooth(.10f,.30f,rest));const Mask who=own>0.f;
    if(any(who)){
        // It counts two parts of three beside the light of the four shared rays round it, so that an edge has the share that it covers.
        F mine[(airbank::cloudRows+1)*5],at[airbank::cloudRows+1];
        const F end=sel(who,s,F(0));
        const int steps=nearsky::there()?airbank::cloudRows:1;
        at[0]=F(0);at[steps]=end;
        if(steps>1){
            // A grazing ray may cross both sides of the cloud shell.
            // Integrate in distance from the entrance of the weather.
            const pelagic::Radial shell(R,altitude,-dot(p,d));
            const V foot=p+d*shell.pivot;
            const F entry=hi(0.f,shell.enter(outer,shell.root(outer,dot(foot,foot))));
            const auto& reach=airbank::cloudReach();
            for(int i=1;i<steps;i++)at[i]=lo(end,entry+reach.at[i]);
        }
        cloudRows(bank,air,c,d,(2.f*c.tanHalf/c.h)*dot(d,V(c.forward)),at,mine,steps);
        const F part=sel(alone>0.f,own,own*.667f);for(int f=0;f<5;f++)q[f]=sel(who,mix(q[f],mine[steps*5+f],part),q[f]);
    }
    return {V(q[0],q[1],q[2]),q[3],q[4]};
}
void Weather::fromBank(airbank::Bank& bank,const Camera& c,V d,F depth,F t,F in,F out,F start,F finish,F cut,V& color,const daylight::LandSample* land,F r2,V* surfacePass)const{
    const airbank::Spot spot(c,d);
    // Seen from above the air the shared rays hold their light by height. A ray along the edge of the planet passes each height twice: it goes alone.
    const bool edge=eclipse.nearest&&above();const F alone=edge?1.f-mask(steep(r2,t,.02f,.045f),depth<t):F(0);
    pelagic::Flux cloud{V(0),F(1),F(0)};
    const pelagic::Medium air{R,tau,seconds,p,light,&eclipse,nimbus::Stack(seconds),pressure,altitude};
    if(any(finish>start)){
        const bool clipped=any(cut>0.f);
        const F begin=clipped&&nearsky::there()?mask(start,cut>0.f):F(0);
        cloud=cloudAt(bank,air,c,spot,d,sel(finish>start,finish,F(0)),alone,begin);
        // The simulated volume already starts at the hall exit. A
        // quotient of two opaque prefixes cannot recover the outside.
        if(clipped&&!nearsky::there()){
            const auto before=cloudAt(bank,air,c,spot,d,sel(cut>0.f,start,F(0)),alone);
            const F rest=1.f/hi(1.e-4f,before.clear);
            auto off=[&](F a,F b){return sel(cut>0.f,hi(0.f,a-b)*rest,a);};
            cloud={V(off(cloud.source.x,before.source.x),off(cloud.source.y,before.source.y),off(cloud.source.z,before.source.z)),
                   sel(cut>0.f,sat(cloud.clear*rest),cloud.clear),off(cloud.moment,before.moment)};
        }
    }
    behind(bank,c,spot,d,depth,t,in,out,cloud,edge?1.f-steep(r2,t,.06f,.12f):F(0),color,land,r2,surfacePass);
}
template<class Use> void Weather::gasProfile(airbank::Bank& bank,const Camera& c,const airbank::Spot& spot,V d,F t,F r2,F in,F out,F own,const Use& use)const{
    // Toward the edge of the planet the air thickens within a few pixels. Closer rays of gas,
    // wherever wide ones pass it more than some kilometres apart.
    const F edge=sqrtF(r2)-R,apart=(airbank::Gas::step*2.f*c.tanHalf/c.h)*t;
    const F close=above()?1.f-steep(r2,t,.25f,.35f):mask(smooth(.0010f,.0025f,apart)*smooth(.09f,.06f,edge)*(1.f-steep(r2,t,.12f,.22f)),t>0.f);
    const Mask alone=own>0.f,shared=own<1.f,far=shared&(close<1.f),near=shared&(close>0.f);
    F row,share;
    V part(0);
    // Between two distances the air is shared out by what the ray meets on its
    // way: haze lies low, and an even share would draw rings on the sea.
    auto find=[&](F s){
        if(above()){gasFall().find(len(p+d*s)-R,row,share);part=V(share,share,share);return;}
        const auto& reach=airbank::gasReach();reach.find(s,row,share);
        constexpr auto mix_=radiometry::GasPath::mixture(0);
        constexpr float thick=float(mix_.hm),low=float(mix_.hm/6);
        const F a=reach.read(row),b=reach.read(row+1.f);
        auto height=[&](F s){return sqrtF(r2+sq(t-s))-(R+.00779f);};
        const F ha=height(a),hb=height(b),hs=height(s);
        const F gas=layer(hs,thick)-layer(ha,thick),dust=layer(hs,low)-layer(ha,low);
        const F allGas=layer(hb,thick)-layer(ha,thick),allDust=layer(hb,low)-layer(ha,low);
        // A row that passes the lowest point, or hardly falls, is even already.
        const F u=absF(t-a),v=absF(t-b),known=mask(smooth(.05f,.4f,lo(u,v)/hi(1.e-9f,hi(u,v))),(t-a)*(t-b)>0.f)*smooth(.02f,.1f,absF(hb-ha)*(1/low));
        auto one=[&](double ray,double haze){
            const F met=float(ray)*gas+float(haze)*dust,all=float(ray)*allGas+float(haze)*allDust;
            return mix(share,sat(met*all/hi(1.e-24f,sq(all))),known);
        };
        part=V(one(mix_.ray[0],mix_.aerosol[0]),one(mix_.ray[1],mix_.aerosol[1]),one(mix_.ray[2],mix_.aerosol[2]));
    };
    const auto wide=bank.gas.around(spot);const auto fine=bank.closeGas.around(spot);
    auto march=[&](const airbank::Rays& r,float,F* rows,int a,int b){gasRows(r,rows,a,b);};
    auto at=[&](F row,V part,V& through,V& glow){
        const I one=toI(row),two=addi(one,ivec(1));F q[2][6];
        auto read=[&](const auto& sheet,const auto& at,F weight,bool first,Mask valid){
            for(int k=0;k<2;k++)for(int f=0;f<6;f++){
                F a[4];for(int j=0;j<4;j++)a[j]=sheet.read(at.at[j],k?two:one,f,valid);
                const F v=mix(mix(a[0],a[1],at.u),mix(a[2],a[3],at.u),at.v);
                q[k][f]=first?v:sel(weight<1.f,sel(weight>0.f,mix(q[k][f],v,weight),q[k][f]),v);
            }
        };
        if(any(far))read(bank.gas,wide,F(1),true,far);
        if(any(near))read(bank.closeGas,fine,close,!any(far),near);
        // Between two rows the light gathers as the air between them dims it.
        const V a(q[0][0],q[0][1],q[0][2]),b(q[1][0],q[1][1],q[1][2]),whole=b-a;
        const V early(q[0][3],q[0][4],q[0][5]),late(q[1][3],q[1][4],q[1][5]);
        const V some(whole.x*part.x,whole.y*part.y,whole.z*part.z),lost=daylight::taken(some),all=daylight::taken(whole);
        auto share=[](F few,F many,F even){return sel(many>1.e-12f,few/hi(1.e-12f,many),even);};
        through=daylight::transmission(a+some);
        glow=early+(late-early)*V(share(lost.x,all.x,part.x),share(lost.y,all.y,part.y),share(lost.z,all.z,part.z));
    };
    airbank::Direct gas(in,out,t);
    if(any(alone))gasAlong(d,t,r2,[&](int i){return gas.at(i);},gas.rows,0,gas.last,1);
    auto mine=[&](F s,V& through,V& glow){
        V source(0),pass(1);
        gas.read(s,pass,source);
        through=any(shared)?mix(through,pass,own):pass;
        glow=any(shared)?mix(glow,source,own):source;
    };
    int have=0;
    auto read=[&](F s,V& through,V& glow){
        if(!any(shared)){mine(s,through,glow);return;}
        find(s);
        const int need=int(_mm512_reduce_max_ps(row.v))+1;
        if(need>have){
            if(any(far))ready(bank.gas,c,wide,need,far,march);
            if(any(near))ready(bank.closeGas,c,fine,need,near,march);
            have=need;
        }
        at(row,part,through,glow);
        if(any(alone))mine(s,through,glow);
    };
    use(read);
}
template<class Read> void Weather::compose(V d,F depth,F t,F in,F out,const pelagic::Flux& cloud,V& color,const daylight::LandSample* land,F r2,V* surfacePass,const Read& read)const{
    V through(1),glow(0);
    read(out,through,glow);
    V vapour(0),veil=glow;
    if(nearsky::there()){
        vapour=cloud.source;veil=glow*cloud.clear;
    }else if(any(cloud.clear<1.f)){
        const F cover=1.f-cloud.clear;
        const F range=lo(out,cloud.moment/hi(.00001f,cover));
        V front,before;
        front=V(1);before=V(0);
        read(range,front,before);
        vapour=cloud.source*front;
        veil=glow*cloud.clear+before*cover;
    }
    if(surfacePass)*surfacePass=sel(out>in,through*cloud.clear,V(1.f));
    const V surface=color*color*through*cloud.clear;
    V radiance=surface+vapour+veil;
    if(land){
        const F height=(R+altitude)-sqrtF(r2+sq(t-out));
        const F zenith=dot(p+d*hi(0.f,lo(out,t)),light)*(1/R);
        // The ground correction needs a haze estimate separately
        // from the radiance. Scattered light has already been included.
        if(nearsky::there()&&any((cloud.clear>0.f)&(cloud.clear<1.f)&(land->area>0.f))){
            const F taken=1.f-cloud.clear;
            V front(1),before(0);
            read(lo(out,cloud.moment/hi(1.e-5f,taken)),front,before);
            veil=veil+before*taken;
        }
        radiance=land->develop(radiance,surface,veil,through,cloud.clear,height,zenith,out,mask(F(1),depth>out));
    }
    color=daylight::root(radiance);
}
void Weather::behind(airbank::Bank& bank,const Camera& c,const airbank::Spot& spot,V d,F depth,F t,F in,F out,const pelagic::Flux& cloud,F own,V& color,const daylight::LandSample* land,F r2,V* surfacePass)const{
    gasProfile(bank,c,spot,d,t,r2,in,out,own,[&](const auto& read){
        compose(d,depth,t,in,out,cloud,color,land,r2,surfacePass,read);
    });
}
void Weather::fromReceiver(V d,F width,F depth,F t,F r2,F in,F out,F start,F finish,F cut,V& color,const daylight::LandSample* land,V* surfacePass)const{
    // A hemisphere projection is a set of world-space directions. It has
    // no screen coordinates to share, but it looks through the exact
    // medium seen by the primary detector, with its own beam width.
    // Keep every gas sample on the visible segment, just as on a primary
    // ray. A chord through a solid planet can be thousands of times longer.
    // Its first interval would include underground air at surface density.
    airbank::Direct gas(in,hi(in,out),t);
    gasAlong(d,t,r2,[&](int i){return gas.at(i);},gas.rows,0,gas.last,3);
    auto read=[&](F where,V& pass,V& sent){gas.read(where,pass,sent);};
    pelagic::Flux cloud{V(0),F(1),F(0)};
    if(any(finish>start)){
        const pelagic::Medium field{R,tau,seconds,p,light,&eclipse,nimbus::Stack(seconds),pressure,altitude};
        const F end=sel(finish>start,finish,F(0));
        const F begin=mask(start,cut>0.f);
        const pelagic::Radial shell(R,altitude,t);
        const F entry=hi(0.f,shell.enter(outer,shell.root(outer,r2)));
        constexpr int count=airbank::cloudRows;
        F stops[count+1],values[(count+1)*5];
        stops[0]=0.f;
        const auto& distance=airbank::cloudReach();
        for(int i=1;i<count;i++)stops[i]=lo(end,entry+distance.at[i]);
        stops[count]=end;
        volume(field,d,width,stops,values,count,begin,nullptr,nullptr,read);
        auto* q=values+count*5;
        cloud={V(q[0],q[1],q[2]),q[3],q[4]};
    }
    compose(d,depth,t,in,out,cloud,color,land,r2,surfacePass,read);
}
// The shadow that clouds cast, a small square of columns at a time.
void pelagic::Eclipse::Atlas::build(V beam,float radius,int requested,int previous){
    const float pitch=support[key.level];
    const int countZ=taps(key.level);
    Medium air{radius,key.phase,key.time,V(0),beam};
    constexpr int width=sizeof(F)/sizeof(float);
    for(int q=0;q<count;q+=width){
        F x,y;
        for(int j=0;j<width;j++){
            x.v[j]=float(key.x+(q+j)%side);
            y.v[j]=float(key.y+(q+j)/side);
        }
        V anchor=normal(x*(pitch/chartRadius),y*(pitch/chartRadius))*(radius+reference);
        V base=anchor-beam*dot(anchor,beam);
        F r2=dot(base,base);
        F incoming=1;
        auto put=[&](int level,F value){
            std::memcpy(trans+level*count+q,&value,sizeof(F));
        };
        constexpr int layers=Medium::cells;
        int top=std::min(layers*countZ,previous);
        if(top==layers*countZ)put(top,incoming);
        else std::memcpy(&incoming,trans+top*count+q,sizeof(F));
        auto rise=[&](float h){return sqrtF(sq(radius+h)-r2);};
        auto motion=air.motion(norm(base+beam*rise(.016f)));
        F last=rise(Medium::shell[Medium::cells]);
        F contact=rise(Medium::shell[0]);
        F maximum=air.volume.fresh?bracket(base+beam*(.5f*(last+contact)),last-contact):F(100.f);
        // The requested interpolation interval consumes only two rows.
        // Transmission arriving at its lower endpoint is independent
        // of every sample between that endpoint and the ground.
        int start=(top-1)/countZ;
        if(start+1<layers)last=rise(Medium::shell[start+1]);
        // The slow front and the wind are taken once at each boundary of a thick layer, and blended inside it.
        const bool guided=countZ>1&&motion.sea&&air.volume.fresh;
        pelagic::Medium::Guide above{},under{};bool known=false;
        for(int j=start;j>=0&&j>=requested/countZ;j--){
            F next=rise(pelagic::Medium::shell[j]);
            F ds=(last-next)*(1.f/countZ);
            if(!any(incoming>1.e-5f)||all(F(pelagic::Medium::shell[j])>maximum)){       // nothing left to dim, or no cloud reaches here
                for(int s=std::max(0,(j+1)*countZ-top);s<std::min(countZ,(j+1)*countZ-requested);s++)put((j+1)*countZ-1-s,incoming);
                last=next;known=false;continue;
            }
            if(guided){
                auto at=[&](F t){const V q=base+beam*t;return air.guide(q,len(q)-radius,F(pitch*.586f),motion);};
                above=known?under:at(last);under=at(next);known=true;
            }
            int endIndex=std::min(countZ,(j+1)*countZ-requested);
            for(int s=std::max(0,(j+1)*countZ-top);s<endIndex;s++){
                V pos=base+beam*(last-(s+.5f)*ds);
                F altitude=len(pos)-radius;
                if(!all(altitude>maximum)){
                    F sigma;
                    if(guided){const auto value=above.blend(under,F((s+.5f)/countZ));sigma=air.parcel<true,true>(pos,altitude,pitch*.586f,ds,motion,&value).sigma;}
                    else sigma=air.parcel<false,true>(pos,altitude,pitch*.586f,ds,motion).sigma;
                    incoming=incoming*sq(sq(transmit(.25f*ds*sigma)));
                }
                put((j+1)*countZ-1-s,incoming);
            }
            last=next;
        }
    }
}
void Weather::apply(V d,F depth,F pixel,V& color,F celestial,pelagic::Beam* beams,const Camera* camera,int screenX,int screenY,F illuminated,F obscured,const daylight::LandSample* land,V* surfacePass)const{
    const F t=-dot(p,d);
    const V q=p+d*t;
    const F r2=dot(q,q);
    const F airChord=sqrtF((R+air)*(R+air)-r2);
    F in=hi(0,t-airChord),out=lo(depth,t+airChord);
    if(surfacePass)*surfacePass=sel(out>in,V(-1.f),V(1.f));
    if(!any(out>in))return;
    if(id==3&&volcanism::valid()){
        F distant=mask(F(1),depth>t+airChord);
        F chart=0;
        strata::Sample result;
        if(camera&&beams&&beams->strataBody==id&&camera->w<=4096&&screenY>=0&&screenY<camera->h&&screenX<camera->w){
            chart=interpolate(*beams,*camera,screenX,screenY,d,pixel,t,r2,depth,t+airChord,color,out-in,result);
        }
        const F disk=ephemeris::enabled()?distant*smooth(2.f,6.f,maxComp(color)):F(0);
        auto coarse=(chart<1.f)&(disk<1.f);
        if(any(coarse&(out>in))){
            F clip=sel(coarse,out,in);
            volcanism::Veil::Corridor path(volcanic,p,d,light,pixel,tau,in,clip,hi(in,lo(t,clip)));
            path.trace(t,distant,color,altitude,true);
            auto join=[&](V a,V b){return sel(chart>0.f,sel(chart<1.f,mix(a,b,chart),b),a);};
            result={join(path.radiance,result.source),join(path.through,result.through),0};
        }
        if(any(disk>0.f)){
            auto path=beamToStars(beams,camera,screenX,screenY,d,pixel,t,r2,disk);
            auto join=[&](V a,V b){return sel(disk>0.f,sel(disk<1.f,mix(a,b,disk),b),a);};
            result={join(result.source,path.source),join(result.through,path.through),0};
        }
        if(surfacePass)*surfacePass=sel(out>in,result.through,V(1.f));
        color=volcanism::Veil::Corridor::combine(distant,celestial,color,altitude,result.source,result.through,in,out);
        return;
    }
    const bool iceGrid=id==4&&dynamic&&strata::enabled(id);
    const pelagic::Radial columns(R,(id==0&&dynamic)||iceGrid?altitude:1.f,t);
    const F cloudChord=columns.root(outer,r2);
    const F coreChord=columns.root(inner,r2);
    F start=hi(in,columns.enter(outer,cloudChord));
    F finish=lo(out,columns.exit(outer,cloudChord));
    const F openStart=start,openFinish=finish;
    const F cut=indoors.any()&&any(finish>start)?indoors.clip(d,start,finish):F(0);
    // A mountain (or a ship) can sit above the base of the
    // cloud layer. A clamped negative inner discriminant has no
    // intersection, so the closest approach must never act as a
    // shadow boundary. Test the true receiver inside the air shell.
    // The object material can already contain the stellar pressure
    // shadow. It still receives the complete path radiance and extinction.
    const auto receiver=(depth>in)&(depth<t+airChord)&(illuminated<1);
    // A published precipitation volume supplies its own shadow,
    // attenuation and angular scattering, even for an orbital ray.
    const bool fallback=weather.active&&!nimbus::water();
    const auto incident=fallback?weather.illuminate(d,depth,pixel):sunshower::Beam{};
    if(any(receiver)){
        // Shade opaque ground using the same advected field at the
        // crossing with the sun ray. The short offset follows curvature.
        const V g=p+d*lo(depth,out);
        const F u=dot(g,light);
        const F receiverHeight=columns.height(g,lo(depth,out));
        if(any((u>-.06f*R)&(receiverHeight<outer))){
        const F h=R+(.55f*outer+.45f*hi(inner,lo(receiverHeight,outer)));
        const F range=hi(0,sqrtF(sq(u)+h*h-dot(g,g))-u);
        F cover;
        if(dynamic){
            const V at=g+light*range;
            if(id==0&&nimbus::water()){
                // If the chart covers every sunlit receiver and
                // its daylight factor is one, the coarse baseline
                // has zero weight. Keep it through both transitions.
                F shadow=0;
                F cone=depth*pixel;
                const F height=sel(receiver,receiverHeight,F(.04f));
                const auto shape=eclipse.surface(g,height,cone);
                if(!eclipse.nearest&&any(receiver&((shape.direct>0.f)|(u<.09f*R)))){
                    nimbus::Stack column(seconds);
                    auto address=nimbus::uv(at);
                    auto wt=column.query(address,receiverHeight);
                    auto rain=column.query<true>(address,receiverHeight);
                    F path=wt.overhead*smooth(.02562f,.02283f,receiverHeight);
                    path=path+0.051300f*rain.overhead*smooth(.02499f,.02259f,receiverHeight);
                    shadow=1-nimbus::Stack::direct(path,u/R);
                }
                cover=1-eclipse.ground(g,height,1-shadow,cone,shape);
            }else if(id==0){
                const F height=sel(receiver,receiverHeight,F(.04f));
                const F cone=depth*pixel;
                F shadow=0;
                if(!eclipse.covered(g,height,cone)){
                    const F beam=met::transmission(atmosphere::fields[0],atmosphere::sea,tau,norm(g),receiverHeight);
                    shadow=mix(1-beam,.49f,.931f*smooth(.952f,.9996f,absF(norm(g).y)));
                }
                cover=1-eclipse.ground(g,height,1-shadow,cone);
            }else{
                const F beam=met::transmission(atmosphere::fields[0],
                    id==3?atmosphere::basalt:atmosphere::polar,tau,norm(g),receiverHeight);
                if(id==4&&nimbus::synopticWind()){
                    auto chart=nimbus::front(id,at,sat((receiverHeight-inner)/(outer-inner)),seconds,pressure);
                    cover=(1-beam)*sat(.82f+.36f*chart.path.advect(at,11.3f));
                    F depth=nimbus::Stack::direct(chart.through,u/R);
                    cover=1-depth*(1-.46f*cover);
                }else cover=(1-beam)*sat(.82f+.36f*noise((at+offset)*11.3f));
            }
        }else cover=smooth(-.163f,.518f,humidity(g+light*range+offset,pixel*lo(depth,out)));
        const F shadow=cover*smooth(-.06f,.21f,u/R)*smooth(outer,outer-.003f,receiverHeight);
        F shade=mask(.41f*shadow*(1-illuminated),receiver);
        V coarse=color*(1-shade);
        if(id==0&&nimbus::water())
            coarse=coarse+color*(V(-.103f,-.019f,.163f)*shade);
        if(fallback){
            V fine=weather.lightGround(color,shadow,incident);
            F blend=mask(weather.launch*smooth(0.f,.097f,weather.intensity+weather.shower)*smooth(.047f,.021f,depth),receiver);
            coarse=mix(coarse,fine,blend*(1-illuminated));
        }
        color=coarse;
        }
    }
    if((!beams||!camera)&&id==0&&dynamic&&eclipse.nearest&&!fallback&&nimbus::water()){
        fromReceiver(d,pixel,depth,t,r2,in,out,start,finish,cut,color,land,surfacePass);
        return;
    }
    if(beams&&camera&&id==0&&dynamic&&meter::linear()&&ephemeris::travelling()&&!fallback&&nimbus::water()){
        // Low over the ground a ray leaves the air soon, and rays shared by many pixels save nothing: there every
        // pixel has its own. As the eye climbs from 500 m to 2 km the shared ones take over from below upwards.
        airbank::Bank& bank=beams->bank(*camera);
        if(eclipse.nearest){fromBank(bank,*camera,d,depth,t,in,out,start,finish,cut,color,land,r2,surfacePass);return;}
        const float climb=std::min(1.f,std::max(0.f,std::log2(std::max(1.e-9f,bank.height)*(1/.0005f))*.5f));
        F own=climb<1?smooth(-.15f,.15f,dot(d,norm(p))-(2.3f*climb-1.15f)):F(0);
        // The thin edge of the planet needs the ray of the pixel itself too.
        if(above())own=hi(own,1.f-mask(steep(r2,t,.02f,.045f),depth<t));
        if(any(own<1.f)){
            // The disc of a star is left out of the shared rays. Its own ray counts where it comes out brighter than
            // the clouds before it: behind an opaque cloud a disc of other rays would show.
            const auto star=(maxComp(color)>2.f)&(depth>t+airChord)&(finish>start);
            V shared=sel(star,V(0),color);
            fromBank(bank,*camera,d,depth,t,in,out,start,finish,cut,shared,land,r2,surfacePass);
            if(!any(((own>0.f)|star)&(out>in))){color=shared;return;}
            V localPass;
            direct(d,depth,pixel,color,celestial,beams,camera,screenX,screenY,obscured,land,t,q,r2,airChord,in,out,columns,cloudChord,coreChord,start,finish,openStart,openFinish,cut,iceGrid,incident,fallback,surfacePass?&localPass:nullptr);
            own=hi(own,mask(smooth(.1f,.5f,maxComp(color)/hi(.001f,maxComp(shared))-1.f),star));
            if(surfacePass){
                const V both=mix(*surfacePass,localPass,own);
                *surfacePass=sel(own>.9999f,localPass,sel(own>0.f,both,*surfacePass));
            }
            color=sel(own>.9999f,color,sel(own>0.f,daylight::root(mix(shared*shared,color*color,own)),shared));
            return;
        }
    }
    direct(d,depth,pixel,color,celestial,beams,camera,screenX,screenY,obscured,land,t,q,r2,airChord,in,out,columns,cloudChord,coreChord,start,finish,openStart,openFinish,cut,iceGrid,incident,fallback,surfacePass);
}
void Weather::direct(V d,F depth,F pixel,V& color,F celestial,pelagic::Beam* beams,const Camera* camera,int screenX,int screenY,F obscured,const daylight::LandSample* land,
        F t,V q,F r2,F airChord,F in,F out,const pelagic::Radial& columns,F cloudChord,F coreChord,F start,F finish,F openStart,F openFinish,F cut,bool iceGrid,const sunshower::Beam& incident,bool fallback,V* surfacePass)const{
    F background=1,range=0,directClear=-1;
    V pass(-1.f);
    V clouds(0);
    const F activeSpan=iceGrid?
        hi(0,finish-hi(start,columns.exit(inner,coreChord)))+
        hi(0,lo(finish,columns.enter(inner,coreChord))-start):finish-start;
    if(any(activeSpan>0)){
        if(beams&&camera&&dynamic&&id==0){
            pelagic::Medium field{R,tau,seconds,p,light,&eclipse,nimbus::Stack(seconds),pressure,altitude};
            if(!any(cut>0.f))beams->resolve(field,*camera,screenX,screenY,d,pixel,start,finish,t,coreChord,cloudChord,r2,depth,clouds,background,range);
            else{
                if(!all(cut>0.f))beams->resolve(field,*camera,screenX,screenY,d,pixel,openStart,sel(cut>0.f,openStart,openFinish),t,coreChord,cloudChord,r2,depth,clouds,background,range);
                V light_(0);F clear_=1,range_=0;const F end=sel(cut>0.f,finish,start);
                column(d,hi(start,columns.exit(inner,coreChord)),end,pixel,light_,clear_,range_);
                column(d,start,lo(end,columns.enter(inner,coreChord)),pixel,light_,clear_,range_);
                clouds=sel(cut>0.f,light_,clouds);background=sel(cut>0.f,clear_,background);range=sel(cut>0.f,range_,range);
            }
        }
        // Limit the neglected direct radiance, not only the attenuation.
        // At a physical photosphere the incident energy can be >10^4
        // times a diffuse white surface. A diffuse convergence bound
        // would leave a bright disc behind an opaque cloud.
        const F peak=maxComp(color);
        const auto stellar=(peak>2.f)&(depth>t+airChord)&(finish>start);
        const bool bright=ephemeris::enabled()&&any(stellar);
        F cutoff=.0004f;
        if(bright)cutoff=sel(stellar,0x1p-22f/hi(1.f,sq(peak)),cutoff);
        if(!(beams&&camera&&dynamic&&id==0)){
            F chart=0;
            strata::Sample result;
            if(iceGrid&&camera&&beams&&beams->strataBody==id&&camera->w<=4096&&screenY>=0&&screenY<camera->h&&screenX<camera->w){
                chart=interpolate(*beams,*camera,screenX,screenY,d,pixel,t,r2,depth,columns.exit(outer,cloudChord),color,activeSpan,result);
            }
            // Do not interpolate a pressure path from neighboring rays in
            // front of a photosphere. The visible radiance can change
            // by orders of magnitude for a small optical depth error.
            // Keep both world-space integration lattices fixed. Only
            // the continuous energy weights change with disc coverage.
            F disk=iceGrid&&bright?mask(smooth(2.f,6.f,peak),stellar):F(0);
            auto coarse=(chart<1.f)&(disk<1.f);
            if(any(coarse&(finish>start))){
                auto end=sel(coarse,finish,start);
                column(d,hi(start,columns.exit(inner,coreChord)),end,pixel,clouds,background,range,incident.screen,cutoff);
                column(d,start,lo(end,columns.enter(inner,coreChord)),pixel,clouds,background,range,incident.screen,cutoff);
            }
            auto merge=[&](auto a,auto b){return sel(chart>0.f,sel(chart<1.f,mix(a,b,chart),b),a);};
            clouds=merge(clouds,result.source);
            background=merge(background,result.through.x);
            range=merge(range,result.distance);
            if(any(disk>0.f)){
                const auto solar=beamToStars(beams,camera,screenX,screenY,d,pixel,t,r2,disk);
                auto combine=[&](auto a,auto b){return sel(disk>0.f,sel(disk<1.f,mix(a,b,disk),b),a);};
                clouds=combine(clouds,solar.source);
                background=combine(background,solar.through.x);
                range=combine(range,solar.distance);
            }
        }
        if(bright&&dynamic&&id==0&&nimbus::water()){
            // A pressure beam averages in-scattered diffuse light
            // over neighboring rays. Its interpolated opacity cannot
            // resolve holes in front of an intense point source.
            pelagic::Medium field{R,tau,seconds,p,light,&eclipse,nimbus::Stack(seconds),pressure,altitude};
            V unused(0);
            F clear=1,moment=0;
            F end=sel(stellar,finish,start);
            // Resolve the part of the detector along the apparent
            // normal of the cloud surface. Only a source seen through
            // the entire atmospheric chord can use these end points.
            const V axis=q*(1.f/sqrtF(hi(1.f,r2)));
            const F du=pixel*(camera?sqrtF(hi(0.f,1.f-sq(dot(axis,V(camera->forward))))):F(1));
            const F footprint=du*hi(0.f,t);
            // A partially occluded detector sees the open part
            // of the column, including below the wide-pupil threshold.
            const F cover=mask(sat(obscured),stellar);
            const auto summit=cover>0.f;
            const F blur=smooth(.00018f,.00072f,footprint)*smooth(.80f,1.10f,out-in);
            const F amount=mask(blur,stellar);
            const F probe=sel(summit,F(1),amount);
            if(beams&&camera&&any(probe>0.f)){
                const auto lamp=beams->observatory?*beams->observatory:
                    LightTransport::Binary(ephemeris::at(0,seconds));
                // The foreground already owns the fractional coverage.
                // Integrate over its exposed interval and normalize by
                // the power of the star visible on that interval.
                const F fraction=sat(.5f+(sqrtF(r2)-R-.00779f)/hi(.000001f,footprint));
                const F pupil=sel(summit,1.f-cover,mix(1.f,fraction,amount));
                // Resolve the upper edge and transverse variation
                // together when several pressure knots fit inside the
                // detector. Outside the cloud shell keep the original
                // three-tap chromatic solve.
                constexpr float onset=.0014f,limitPitch=.0030f;
                constexpr int across=2;
                const F elevation=sqrtF(r2)-R-.00779f;
                const F span=.707106781187f*footprint;
                const F gain=smooth(onset,limitPitch,footprint)*smooth(.020f,.014f,elevation-span)
                    *smooth(-.004f,.0f,elevation+span);
                const F support=pixel*sqrtF(1.f-(1.f-1.f/(4*across))*sq(gain));
                const V sx=camera->right,sy=camera->up;
                const F ax=dot(axis,sx),ay=dot(axis,sy);
                const F inverse=1.f/sqrtF(hi(1.e-10f,sq(ax)+sq(ay)));
                const F nx=ax*inverse,ny=ay*inverse;
                const V tangent=sy*nx-sx*ny;
                const V radial=sx*nx+sy*ny;
                // Deform the repeated middle point of a three-point
                // Gaussian rule into the two inner points of a four-
                // point rule. Preserve its mass and both even moments.
                constexpr float m2=1.f/12.f,m4=1.f/80.f;
                const F small=.169990521792f*gain;
                const F large=sqrtF((m4-m2*sq(small))/(m2-sq(small)));
                const F outerMass=.5f*(m2-sq(small))/(sq(large)-sq(small));
                const F innerMass=.5f-outerMass;
                const F row[4]{-large,large,-small,small};
                const F column[4]{outerMass,outerMass,innerMass,innerMass};
                constexpr float footprintX[across]{-.288675134595f,.288675134595f};
                constexpr float mass[across]{.5f,.5f};
                constexpr auto gasPath=radiometry::GasPath::mixture(0);
                const V beta(float(gasPath.ray[0]),float(gasPath.ray[1]),float(gasPath.ray[2]));
                const V ozone(float(gasPath.ozone[0]),float(gasPath.ozone[1]),float(gasPath.ozone[2]));
                const V haze(float(gasPath.aerosol[0]),float(gasPath.aerosol[1]),float(gasPath.aerosol[2]));
                struct StellarRay{V power=V(0);F energy=0.f,clear=1.f;};
                auto direction=[&](int k){
                    const F shift=.5f*(1.f-pupil)+row[k%4]*amount*pupil;
                    const V base=axis*(du*shift);
                    const V offset=radial*shift+tangent*(amount*footprintX[k/4]);
                    return sel(probe>0.f,norm(d+mix(base,offset*pixel,gain)),d);
                };
                auto integrate=[&](V view,F support,F cutoff,F active){
                    const auto live=active>0.f;
                    const F center=sel(live,-dot(p,view),t);
                    const V closest=p+view*center;
                    const F impact=sel(live,dot(closest,closest),r2);
                    const pelagic::Radial limit(R,altitude,center);
                    const F upper=limit.root(outer,impact);
                    const F bottom=limit.root(inner,impact);
                    const F begin=sel(live,hi(0.f,limit.enter(outer,upper)),start);
                    const F exit=sel(live,limit.exit(outer,upper),end);
                    // Use the physical molecular and cloud path
                    // together on the same tilted direction.
                    const F chord=sqrtF(hi(0.f,sq(R+air)-impact));
                    const F enter=hi(0.f,center-chord);
                    const F length=hi(0.f,center+chord-enter);
                    const F centre=sat((center-enter)/hi(.000001f,length));
                    const F aerosol=particles(closest);
                    constexpr float compression=.672f;
                    const F bias=compression*cube(centre);
                    const F normal=1/(1-compression+bias+compression*cube(1-centre));
                    V tau(0);
                    for(auto knot:daylight::quadrature){
                        const F x=knot.t-centre;
                        const F distance=enter+length*((1-compression)*knot.t+bias+compression*cube(x))*normal;
                        const F ds=length*knot.fine*((1-compression)+3*compression*sq(x))*normal;
                        const F h=hi(0.f,sqrtF(impact+sq(center-distance))-(R+.00779f));
                        const F density=daylight::transmission(h*(1.f/float(gasPath.hm)));
                        const F dust=sq(cube(density))*ds*(1.f+aerosol);
                        const F gas=hi(0.f,1.f-absF(h-.025f)*(1.f/.015f))*ds;
                        tau=tau+(beta*(density*ds)+haze*dust+ozone*gas);
                    }
                    const F energy=maxComp(lamp.linear(view,support,V(0)));
                    const V transmission=daylight::transmission(tau);
                    // The total direct throughput is gas times the two
                    // cloud paths. Stop when that product is below the
                    // radiance budget, including the path already solved.
                    // A contributing tap weighs at least .086. Below
                    // this energy the single-direction fallback may be
                    // needed, so retain its original cloud-only cutoff.
                    const auto resolved=(energy>1.e-6f)&live;
                    const F first=sel(resolved,cutoff/hi(1.e-20f,maxComp(transmission)),cutoff);
                    F lightThrough=1.f,unusedMoment=0.f;
                    if(any(first<1.f))
                        field.column<true>(view,hi(begin,limit.exit(inner,bottom)),exit,support,
                            unused,lightThrough,unusedMoment,nullptr,first);
                    const F second=sel(resolved,first/hi(1.e-15f,lightThrough),first);
                    if(any(second<1.f))
                        field.column<true>(view,begin,lo(exit,limit.enter(inner,bottom)),support,
                            unused,lightThrough,unusedMoment,nullptr,second);
                    return StellarRay{transmission*(energy*lightThrough),energy,lightThrough};
                };
                constexpr int width=int(sizeof(F)/sizeof(float)),count=4*across;
                const F taps=sel(gain>0.f,F(float(count)),sel(amount>0.f,F(3.f),F(1)));
                const int order=any(gain>0.f)?count:any(amount>0.f)?3:1;
                V rays[count];
                for(int k=0;k<order;++k)rays[k]=direction(k);
                StellarRay samples[count];
                int index[count*width],used=0;
                for(int i=0;i<width;i++)if(probe.v[i]>0.f){
                    for(int k=0;k<int(taps.v[i]);k++)index[used++]=k*width+i;
                }
                if(!any(stellar&(probe<1.e-30f))){
                    if(used>width){
                        // Similar impact parameters give similar chord
                        // lengths. Process neighboring rays together
                        // and restore each answer to its own detector.
                        F along[count];
                        for(int k=0;k<order;++k)along[k]=dot(p,rays[k]);
                        auto key=[&](int i){return along[i/width].v[i%width];};
                        std::sort(index,index+used,[&](int a,int b){return key(a)<key(b);});
                    }
                    // Pack directions, never coefficients. Each active
                    // detector retains its own cone, integration limits
                    // and maximum permissible radiance error.
                    for(int base=0;base<used;base+=width){
                        V ray;
                        F cone,bound;
                        for(int i=0;i<width;++i){
                            const int idx=index[std::min(base+i,used-1)],lane=idx%width;
                            const auto& original=rays[idx/width];
                            ray.x.v[i]=original.x.v[lane];
                            ray.y.v[i]=original.y.v[lane];
                            ray.z.v[i]=original.z.v[lane];
                            cone.v[i]=support.v[lane];
                            bound.v[i]=cutoff.v[lane];
                        }
                        auto sample=integrate(ray,cone,bound,F(1));
                        for(int i=0;i<width&&base+i<used;++i){
                            const int idx=index[base+i],lane=idx%width;
                            auto& target=samples[idx/width];
                            target.power.x.v[lane]=sample.power.x.v[i];
                            target.power.y.v[lane]=sample.power.y.v[i];
                            target.power.z.v[lane]=sample.power.z.v[i];
                            target.energy.v[lane]=sample.energy.v[i];
                            target.clear.v[lane]=sample.clear.v[i];
                        }
                    }
                }else for(int i=0;i<order;i++)samples[i]=integrate(rays[i],support,cutoff,probe);
                F sum=0.f;
                V ray(0.f);
                for(int k=0;k<order;++k){
                    const F weight=sel(gain>0.f,column[k%4]*mass[k/4],
                        sel(amount>0.f,k<2?outerMass:k==2?innerMass*2.f:F(0),F(k?0.f:1.f)));
                    sum=sum+weight*samples[k].energy;
                    ray=ray+samples[k].power*weight;
                }
                pass=sel((probe>0.f)&(sum>1.e-8f),ray*(1.f/hi(1.e-8f,sum)),V(-1.f));
                clear=samples[0].clear;
            }else{
                field.column<true>(d,hi(start,columns.exit(inner,coreChord)),end,pixel,unused,clear,moment,nullptr,cutoff);
                field.column<true>(d,start,lo(end,columns.enter(inner,coreChord)),pixel,unused,clear,moment,nullptr,cutoff);
            }
            F blend=smooth(2.f,6.f,peak);
            directClear=sel(stellar,sel(blend>.9999999f,clear,mix(background,clear,blend)),background);
        }
    }
    if(id==0){
        F distant=mask(F(1),depth>t+airChord);
        if(fallback)weather.transport(d,light,incident,clouds,background,range);
        if(dynamic)clouds=daylight::root(clouds*(1-background));
        F aerosol=particles(p+d*hi(in,lo(out,t)));
        color=daylight::scatter(R,altitude,p,light,d,t,r2,in,out,distant,celestial,color,clouds,background,range,aerosol,incident.beam,directClear,&pass,land,surfacePass);
        return;
    }
    if(id==4&&dynamic&&ephemeris::enabled()){
        F distant=mask(F(1),depth>t+airChord);
        clouds=daylight::root(clouds*(1-background));
        color=daylight::scatter<4>(R,altitude,p,light,d,t,r2,in,out,distant,celestial,color,clouds,background,range,0,1,-1,nullptr,nullptr,surfacePass);
        return;
    }
    // Compute molecular and aerosol optical lengths independently.
    // Gauss-Legendre on the clipped segment is symmetric whether the
    // camera or the surface is at the dense end of the column.
    F span=hi(0,out-in);
    F mid=(in+out)*.5f,step=span*.430568156f;
    const F radius=R;
    auto y=[&](F s){return hi(0,sqrtF(r2+sq(t-s))-radius-.0079f);};
    const F a=y(mid-step),b=y(mid+step),c=y(mid-.16999052f*span),e=y(mid+.16999052f*span);
    auto optical=[&](float invHeight){
        return span*(.173927423f*(transmit(a*invHeight)+transmit(b*invHeight))
            +.326072577f*(transmit(c*invHeight)+transmit(e*invHeight)));
    };
    F column=optical(id==1?19.f:id==3?90.f:97.f);
    F aerosols=optical(id==1?57.f:id==3?248.f:360.f);
    // Select the dense part of the column to evaluate sky hue near
    // sunset. The star can remain visible above the local terminator.
    const F nearest=hi(in,lo(t,out));
    const V n=(p+d*nearest)*(1/radius);
    const F solar=dot(n,light);
    const F mu=lo(dot(d,light),1);
    const F horizon=.093f/(.093f+absF(dot(n,d)));
    const F sunward=sat(.5f+.5f*mu);
    const F daylight=smooth(-.141f,.077f,solar);
    const F twilight=smooth(.214f,-.024f,solar);
    const F local=smooth(.111f,.016f,altitude);
    const F sunBehind=1-mu;
    const F phase=.012f/(.012f+sunBehind)+.12f/(.248f+sunBehind);
    const V base=LightTransport::zenith(id),rim=LightTransport::horizon(id);
    const V warmth=V(1,.477f,.239f);
    const F sunset=twilight*(.28f+.68f*sq(sunward));
    const V sun=mix(V(1.0f,.942f,.821f),V(1.32f,.457f,.117f),twilight);
    const V sunsetRim=mix(rim,warmth,sunset);
    const F airMass=id==1?5.8f:id==3?21.f:14.5f;
    F tau=column*airMass+(id==1?9.5f:id==3?48.f:17.f)*aerosols;
    F trans=transmit(tau);
    // Atmospheric scattering brightens against a sunlit sky as the
    // eye adapts. This exposure change never alters surface detail.
    const F elevated=1-transmit(column*72+aerosols*202);
    V sky=mix(base*(.927f+.164f*sq(mu)),sunsetRim,horizon);
    sky=sky+sun*(phase*(.214f+.132f*horizon));
    sky=mix(V(.007f,.019f,.047f)+base*(.07f+.126f*horizon),sky,daylight);
    F adapt=local*daylight;
    F distant=mask(F(1),depth>t+airChord);
    V glow=sky*mix(1-trans,sqrtF(elevated),adapt*distant);
    F starlight=mix(1,.018f+.69f*celestial,adapt*distant);
    V illuminant=color*(starlight*trans);
    // Soft additive scattering from the solar disc. Do not recover
    // the star when a cloud or opaque body blocks it.
    F glare=ephemeris::enabled()?smooth(2.f,6.f,maxComp(color)):
                                 sat(hi(0,maxComp(color)-.76f)*3.f);
    illuminant=illuminant+color*(adapt*distant*(1-celestial)*glare*sqrtF(trans));
    // A daylight object behind the air column contributes linear
    // energy to an already bright sky. Veiling luminance reduces its
    // contrast in every channel, including overlapping ring shadows.
    V irradiance=illuminant*illuminant+glow*glow;
    V through(sqrtF(irradiance.x),sqrtF(irradiance.y),sqrtF(irradiance.z));
    color=mix(illuminant+glow,through,adapt*distant);
    // Attenuate light scattered by cloud only on the part of its path
    // inside the atmosphere. Vacuum before entry contributes no air.
    F cloudRange=range/hi(.001f,1-background);
    F cloudAir=0;
    if(any(background<1.f)){
        F extent=hi(0,lo(out,cloudRange)-in);
        F center=in+extent*.5f;
        F a1=y(center-extent*.430568156f),a2=y(center+extent*.430568156f);
        F a3=y(center-extent*.16999052f),a4=y(center+extent*.16999052f);
        auto segment=[&](float invHeight){
            return extent*(.173927423f*(transmit(a1*invHeight)+transmit(a2*invHeight))
                +.326072577f*(transmit(a3*invHeight)+transmit(a4*invHeight)));
        };
        F molecular=segment(id==1?19.f:id==3?90.f:97.f);
        F dust=segment(id==1?57.f:id==3?248.f:360.f);
        F head=molecular*airMass+(id==1?9.5f:id==3?48.f:17.f)*dust;
        cloudAir=1-transmit(head);
    }
    color=color*background+mix(clouds,sky*(1-background),cloudAir*daylight);
}
}
