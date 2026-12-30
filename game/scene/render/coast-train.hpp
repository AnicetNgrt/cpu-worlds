#pragma once
// Included in peri::geo::littoral, before swellTrain. The waves of the open sea on their last way: same wind, same strength, but their crests lie on
// lines of equal travel time to the shore (coast-travel.hpp). They turn towards the beach, get shorter and higher as the bottom rises, tip over where the water
// is no deeper than about one and a half times their height, and leave foam that fades by age. All of it follows from place and time alone: nothing is stored.
struct CoastWave {
    static inline bool supported(F delta){return any(delta>-60.f);}
    F share=0;                                                    // 0 open sea .. 1 these waves only
    F height=0,rate=0,tilt=0,previous=0,foam=0,run=0,running=0,energy=1,fresh=0,tall=0,age=0;V toward=V(0);V slope=V(0),drift=V(0);
};
inline F turn(F y,F x){return met::angle(y,x)*.15915494309f;}    // in circles, -.5 .. .5
// ago: the same place, this many seconds earlier, for spray that was thrown up then.
// Foam=false: height and slope only, for the many steps that find where the ray meets the water.
// Run=true: only how far the water runs up the beach.
template<bool Foam=true,bool Run=false> inline CoastWave coastWave(const Frame& f,V d,V n,V p,F pixel,F incidence,F delta,F ago=F(0),
        const SeaParcel::Wind* state=nullptr){
    CoastWave out;if(!CoastWave::supported(delta))return out;      // deep water: only the open sea's own waves
    const auto* field=coastal::field(f);if(!field||!f.sea.weather.active)return out;
    coastal::Look at;if(!field->look(p,n,pixel,at))return out;
    const F deep=hi(.05f,at.deep);
    // Where the bottom begins to feel the wave it belongs to the coast; the long way out and the great depth belong to the open sea.
    out.share=at.trust*smooth(-60.f,-42.f,delta)*smooth(34.f,11.f,deep)*smooth(168.f,105.f,at.time[0]);
    if(!any(out.share>0.f))return out;
    const V view=(d+n*incidence)*(1.f/hi(.023f,incidence));
    // Crests are never ruler-straight: the same slow fields that bend the open sea shift their arrival by a part of a second.
    // Salt already includes the observer's integer lattice address.
    // This phase uses one cell per wavelength, including across eye cells.
    F shift[2];{for(int j=0;j<2;++j){Stratum s=f.layers[j?8:7];s.kind=0;s.salt=int32_t(uint32_t(s.salt)+(j?0x51c39a77u:0x2e6b1d05u));shift[j]=sample<false>(s,p,-f.layers[j?7:6].origin).h;}}
    // Reuse the open-water observation for this exact parcel. Run-up
    // and spray can ask independently and receive the same forcing.
    const auto w=state?*state:swellfield::sample(n,f.sea.epoch);
    const V wind=SeaParcel::course(n,w);
    const F open=smooth(9.f,64.f,at.reach),rms=SeaParcel::rms(w.significant);
    // How ragged the foam is: some of it is gone at once, some stays three times as long.
    F torn=0;bool asked=!Foam;
    // A tile supplies shelter only inside the same depth and travel
    // support as the train. An adjacent lane cannot activate its lee.
    F clear=1.f,weight_=0;out.energy=mix(F(1),open*lo(1.f,rms*2.2f),out.share);
    for(int b=0;b<2;++b){
        const float P=coastal::period[b],ref=.078f*P*P;
        const F part=sat(b?w.shortSea:1.f-w.shortSea);
        const V g=at.slope[b];const F size=sqrtF(hi(1.e-10f,dot(g,g)));
        const F align=.5f-.5f*dot(wind,g)/size,lee=sqrtF(.34f+.66f*sq(sat(align)));
        const F tall=4.f*rms*sqrtF(part+.02f)*open*lee*sqrtF(sqrtF(sqrtF(1.f+sq(ref/hi(.3f,deep)))));
        // Three neighbouring periods: the waves come in sets, a few high ones, then a lull.
        static constexpr float rate[3]={.885f,1.f,1.135f},share[3]={.52f,.74f,.43f},seed[2][3]={{.13f,.57f,.91f},{.71f,.29f,.43f}};
        // The three do not lie on the same line: each is shifted along the shore in its own way. Where they agree a crest stands high and breaks, a hundred metres on it is gone.
        static constexpr float skew[2][3]={{.62f,1.9f,-1.1f},{.9f,-1.7f,2.3f}},bend_[2][3]={{.10f,.42f,-.34f},{.18f,-.55f,.61f}};
        F re=0,im=0;
        for(int j=0;j<3;++j){const double r=rate[j]/P,t=f.sea.epoch*r+seed[b][j];const F x=frac(F(float(t-std::floor(t)))+(at.time[b]-ago)*float(r)+shift[0]*skew[b][j]+shift[1]*bend_[b][j]+.5f)-.5f;re=re+sinus(.25f-absF(x))*share[j];im=im+sinus(x)*share[j];}
        const F group=sqrtF(sq(re)+sq(im)+1.e-6f),x=turn(im,re);
        // The three together have the energy of the open sea: a root mean square height of .71 of the significant one. As high as the water under it carries, and no higher.
        // It breaks where the bottom takes height from it just now: it came higher than what is left, and what is left is more than the .4 of the depth at which a broken wave forms anew, as in the trough behind a bar.
        const F came=tall*group*.707f*hi(.35f,1.f+.55f*shift[1]),H=lo(at.limit,came),ratio=H/(.62f*deep),broken=hi(smooth(.76f,1.f,ratio),smooth(.95f,1.25f,came/hi(.05f,at.limit))*smooth(.645f,.72f,at.limit/(.62f*deep))),high=H/sqrtF(sqrtF(1.f+sq(sq(ratio))));
        if constexpr(!Run){const F steep=lo(1.f,.25f*ratio+.55f*broken);
        // Sharp crest, long trough, and the front steeper than the back.
        const F lean=x+steep*.075f*sinus(x),l=frac(lean+.5f)-.5f,c1=sinus(.25f-absF(l)),s1=sinus(l),two=frac(2.f*l+.5f)-.5f,c2=sinus(.25f-absF(two)),s2=sinus(two);
        const F stretch=1.f+steep*.4712f*sinus(.25f-absF(x));
        const F shape=c1*(1.f-.22f*steep)+.22f*steep*c2,bend=-(s1*(1.f-.22f*steep)+.44f*steep*s2)*stretch;
        const V k=g*(1.f/P);const F span=sq(pixel)*(dot(k,k)+sq(dot(view,k))),seen=smooth(.179f,.0047f,span)*smooth(.02f,.35f,deep);
        const F half=.5f*high*seen;
        out.height=out.height+half*shape;out.slope=out.slope+k*(6.283185307f*half*bend);out.rate=out.rate+half*bend*(6.283185307f/P);
        const F size_=size*(6.283185307f/P);out.tilt=out.tilt+size_*half*shape;out.previous=out.previous+size_*half*(c1*.78f+s1*.62f);out.drift=out.drift-k*(half*s1/hi(.0001f,size*(1.f/P)));
        if constexpr(Foam){const F lace=smooth(.05f,.6f,1.f-at.limit/hi(.05f,tall))*smooth(.41f,.455f,at.limit/hi(.05f,deep))*smooth(.05f,.35f,deep);if(any((broken>0.f)|(lace>0.f))){if(!asked){asked=true;torn=froth(f,9,p,pixel)*.8f+froth(f,10,p,pixel)*1.1f+froth(f,11,p,pixel)*.6f;}
        // Foam: the roller on the front, then the sheet it leaves behind, thinner every second. How wide it is follows from the speed of the wave.
        const F front=frac(x+1.f+torn*(.45f/P)),after=front*P,before=(1.f-front)*P;
        const F edge=.35f+lo(.2f*P,2.f*P*sqrtF(span)),rise=ease(sat(after/edge));
        const F lost=lo(2.f,hi(0.f,H-high)),life=(b?3.2f:7.f)*(1.f+.5f*lost),left=.50f+.20f*lost;      // the more height it loses, the deeper and longer the water stays white
        const F rate=lo(3.2f,hi(.35f,1.f+1.7f*torn))/life;
        auto tail=[](F t){return 1.f/(1.f+t*(1.f+t*(.5f+t*(.16666667f+.0416667f*t))));};
        // The last sheet drains while its successor forms. At a crest
        // both sides carry exactly tail(P*rate) of the previous sheet.
        const F prior=(1.f-rise)*tail((after+P)*rate);
        const F sheet=prior+rise*tail(after*rate);
        const F leading=sat((.55f-before)*2.f),lasts=.9f+.9f*broken,trailing=smooth(1.f,0.f,after*(1.f/lasts));
        const F roller=ease(leading)+trailing;
        // First moment of entrainment during the leading smoothstep.
        // After the crest the same bubbles age as the roller subsides.
        // At passage their mean age is .50/2 + .05 = .30 seconds.
        const F entry=.5f*cube(leading)*(1.f-.5f*leading)+hi(0.f,.05f-before);
        const F rollerTime=entry+trailing*(after+.30f);
        const F strength=.80f*lo(1.f,hi(.15f,.85f-1.3f*torn));
        const F work=broken*smooth(.03f,.20f,high);
        const F local=strength*roller+left*sheet;
        const F moment=strength*rollerTime+left*(after*sheet+P*prior);
        const F now=sat(work*local);
        const F age=moment/hi(.000001f,local);
        // Unresolved foam must have an unresolved age too. Integrate
        // the same roller and exponential lifetime over one period.
        const F decay=tail(P/life);
        const F meanSheet=life*(1.f-decay);
        const F rolls=.768f*(.30f+.5f*lasts),rollMoment=.768f*(.15f*(.25f+sq(lasts))+.01375f+.15f*lasts);
        const F average=work*((rolls+left*meanSheet)*(1.f/P));
        const F averageMoment=work*((rollMoment+left*life*(meanSheet-P*decay))*(1.f/P));
        const F sharp=smooth(.30f,.03f,span);
        // What earlier breakers left lies all over the surf: torn threads, half a minute old. It ends where the waves have come down to what the depth holds and break no more: behind a reef or on a flat the water lies clear.
        const F threads=lace*sat(.24f+.30f*torn),covered=1.f-(1.f-mix(average,now,sharp))*(1.f-threads);
        weight_=weight_+covered;
        out.age=out.age+mix(averageMoment,now*age,sharp)+threads*9.f;
        const F born=broken*smooth(.12f,.5f,high)*sat(roller);out.tall=sel(born>out.fresh,high,out.tall);out.fresh=hi(out.fresh,born);
        clear=clear*(1.f-covered);
        }}}
        // What arrives at the edge runs up the beach: fast up, slowly back.
        const F surge=.36f*lo(1.4f,H)*(.62f*sinus(.25f-absF(frac(x-.09f+.5f)-.5f))+.24f*sinus(frac(2.f*x+.31f+.5f)-.5f));out.run=out.run+surge+.08f*lo(1.4f,H);
        out.running=out.running-.36f*lo(1.4f,H)*(6.283185307f/P)*(.62f*sinus(frac(x-.09f+.5f)-.5f)-.48f*sinus(.25f-absF(frac(2.f*x+.31f+.5f)-.5f)));
    }
    out.fresh=out.fresh*out.share;out.toward=at.slope[0]*(-1.f/sqrtF(hi(1.e-10f,dot(at.slope[0],at.slope[0]))));
    out.foam=1.f-clear;out.age=out.age/hi(1.e-4f,weight_);
    return out;
}
