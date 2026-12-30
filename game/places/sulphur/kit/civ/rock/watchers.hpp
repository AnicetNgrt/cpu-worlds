#pragma once
// THE LIGHT WATCHERS' MONASTERY (Glacia). A needle of rock stands out of the ice under the polar light. A few dozen people live on its shoulder and watch the sky:
// cells one over the other against the rock, a round court on the top with the watching stones, stairs cut round the needle, a hoist for everything heavy.
// There is one building material, the needle itself; iron, glass, copper, timber for the doors and dyed cloth are hauled over the ice, and used sparingly. No wood grows here. Walls are an arm's length thick, openings small and at the back of them, and the snow lies
// where the wind lets it: deep behind parapets and on the sheltered half of a roof, a hand high on sills, nothing on the windward edge.
// The needle is a crag of its own (`form needle`), tall and narrow; the maker asks it where the rock is.
#include "ground.hpp"
#include "tell.hpp"
#include "cragform.hpp"
namespace civ::rock {
inline std::shared_ptr<Crag> needleOf(unsigned seed){
    static std::mutex one;static std::map<std::string,std::shared_ptr<Crag>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[siteKey(seed)];
    if(!q){const double a=(seed*2654435761u>>8&1023)/1023.,b=(seed*2246822519u>>9&1023)/1023.;q=std::make_shared<Crag>(seed*7+3,130+40*a,230+90*b);}return q;
}
struct Watchers {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;std::shared_ptr<Crag> rock;int cells=0,flights=0;double top=0,tx=0,tz=0,court=0,wind=0;int seed_=0;
    double at(double x,double z)const{return std::max(g.at(x,z),rock->at(x,z));}
    double radius(double a,double y)const{const double c=std::cos(a),s=std::sin(a);double in=-1;for(double r=0;r<rock->half;r+=1.5){if(rock->at(tx+c*r,tz+s*r)<y)break;in=r;}return in;}
    P on(double a,double y,double out=0)const{const double r=std::max(0.,radius(a,y))+out;return {tx+std::cos(a)*r,y,tz+std::sin(a)*r};}
    // The rock's outline drawn smooth, with the ring of the court where that stands further out: what stairs and ledges follow.
    double ringR=16,sun=0;struct Stop {double y,a;};std::vector<Stop> stop_;
    double round(double a,double y)const{double s_=0;for(int j=-3;j<=3;++j)s_+=std::max(4.,radius(a+j*.05,y));s_/=7;return y>court-40?std::max(s_,ringR+1.3):s_;}
    P along(double a,double y,double out=0)const{const double r=round(a,y)+out;return {tx+std::cos(a)*r,y,tz+std::sin(a)*r};}
    // What the stairs follow: the outline smoothed over 20 degrees to each side and never narrower than anything above it within reach, so a lower flight always lies outside the upper one.
    static constexpr int SA=120;std::vector<float> stair_;int SY=0;
    void survey(){SY=int(top/2.5)+2;std::vector<float> raw(size_t(SA)*SY);for(int j=0;j<SY;++j)for(int i=0;i<SA;++i)raw[size_t(j)*SA+i]=float(std::max(4.,radius(2*M_PI*i/SA,j*2.5)));stair_=raw;
        for(int j=0;j<SY;++j)for(int i=0;i<SA;++i){double q=0;for(int k=-7;k<=7;++k)q+=raw[size_t(j)*SA+(i+k+SA)%SA];q/=15;if(j*2.5>court-40)q=std::max(q,ringR+1.3);stair_[size_t(j)*SA+i]=float(q);}
        for(int j=SY-2;j>=0;--j)for(int i=0;i<SA;++i)stair_[size_t(j)*SA+i]=std::max(stair_[size_t(j)*SA+i],stair_[size_t(j+1)*SA+i]);}
    double way_(double a,double y)const{const double u=std::fmod(std::fmod(a,2*M_PI)+2*M_PI,2*M_PI)/(2*M_PI)*SA,v=std::clamp(y/2.5,0.,SY-1.001);const int i=int(u)%SA,j=int(v);const double f=u-std::floor(u),g_=v-j;const auto t=[&](int I,int J){return double(stair_[size_t(J)*SA+I%SA]);};return (t(i,j)*(1-f)+t(i+1,j)*f)*(1-g_)+(t(i,j+1)*(1-f)+t(i+1,j+1)*f)*g_;}
    P stairs(double a,double y,double out=0)const{const double r=way_(a,y)+out;return {tx+std::cos(a)*r,y,tz+std::sin(a)*r};}
    bool lee(double a)const{return std::abs(std::remainder(a-sun-M_PI,2*M_PI))<1.3;}
    // Three kinds, each where it belongs: a hood of bronze over doors and along the ledges, a caged lantern on the stairs where the wind is worst, an open bowl on three legs on the court, low, so that nobody is dazzled.
    void cage(P c,double r){b.box(c.x-r*1.15,c.x+r*1.15,c.y-r*1.75,c.y-r*1.45,c.z-r*1.15,c.z+r*1.15,Dark);for(int i:{-1,1})for(int k:{-1,1})b.rod({c.x+i*r,c.y-r*1.5,c.z+k*r},{c.x+i*r,c.y+r*1.5,c.z+k*r},r*.10,Copper);b.loft(c.y+r*1.45,c.y+r*2.7,{c.x,c.z,r*1.45,r*1.45,.02},{c.x,c.z,r*.25,r*.25,.02},Copper);b.rod({c.x,c.y+r*2.6,c.z},{c.x,c.y+r*3.2,c.z},r*.12,Dark);b.put(Oval,c,{r*.55,r*1.05,r*.55},Lamp);}
    void bowl(P c,double r){for(int i=0;i<3;++i){const double a=.4+i*2*M_PI/3;b.rod({c.x+std::cos(a)*r*2.1,court,c.z+std::sin(a)*r*2.1},{c.x+std::cos(a)*r*1.2,c.y-r*.4,c.z+std::sin(a)*r*1.2},r*.16,Rust);}b.drum(c.x,c.z,c.y-r*1.15,c.y-r*.85,r*.9,r*.9,Rust);b.drum(c.x,c.z,c.y-r*.85,c.y-r*.25,r*1.45,r*1.45,Copper);b.put(Oval,{c.x,c.y+r*.05,c.z},{r*1.05,r*.55,r*1.05},Lamp);addSoot({c.x,c.y,c.z},r);}
    void lamp(P q,double tall=2.8,int kind=0){b.rod(q,q+P{0,tall,0},.06,Dark);if(kind==1)cage(q+P{0,tall+.30,0},.17);else Houses2::hood(b,q+P{0,tall,0},.16);}
    // Dyed cloth: the only bright thing up here. Carried over the ice with the oil and the timber; bleached, torn by the wind, and hung again every year.
    static int dye(int i){static const int all[5]={Saffron,Cloth,Indigo,Wool,Olive};return all[(i%5+5)%5];}
    void flags(P a,P e,Dice& q){const double l=(e-a).size(),sag=.035*l;const int n=std::max(3,int(l/.62));const auto on_=[&](double u){P v=a+(e-a)*u;v.y-=4*sag*u*(1-u);return v;};P was=a;const P d_=(e-a).unit(),h=P{d_.x,0,d_.z}.unit();
        for(int i=1;i<=8;++i){const P v=on_(i/8.);b.rod(was,v,.012,Dark);was=v;}
        for(int i=0;i<n;++i){if(q.odds(.09))continue;const P v=on_((i+.5)/n);const double w=q.of(.17,.23),t_=q.of(.13,.21);Solid& s=b.put(Box,{v.x,v.y-t_-.01,v.z},{w,t_,.006},dye(i));const double lean=q.of(-.5,.5),y_=std::atan2(-h.z,h.x)+q.of(-.35,.35);const P u{std::cos(y_),0,-std::sin(y_)},k{-u.z,0,u.x};s.u=u;s.v=P{k.x*std::sin(lean),std::cos(lean),k.z*std::sin(lean)};s.w=u.cross(s.v);}}
    // A long strip of cloth on an iron bar, a hand in front of the wall. Frame: x along the wall, out: towards -z or +z.
    void hanging(double x,double top_,double z,double out,double w,double l,int m){b.rod({x-w-.12,top_,z+out*.16},{x+w+.12,top_,z+out*.16},.028,Dark);for(int e:{-1,1})b.rod({x+e*w,top_,z-out*.2},{x+e*w,top_,z+out*.16},.022,Dark);const int n=4;for(int i=0;i<n;++i){const double a=-w+2*w*i/n;b.box(x+a,x+a+2*w/n-.012,top_-l*(1-.05*(i%3)),top_,z+out*(.16+.018*(i%2)),z+out*(.172+.018*(i%2)),m);}b.box(x-w-.02,x+w+.02,top_-l-.02,top_-l+.03,z+out*.15,z+out*.19,Timber);}
    Watchers(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*5323ull+29),rock(needleOf(s)){
        for(double x=-60;x<=60;x+=3)for(double z=-60;z<=60;z+=3){const double y=rock->at(x,z);if(y>top){top=y;tx=x;tz=z;}}
        court=top-d.of(9,14);sun=d.of(0,2*M_PI);wind=sun+M_PI+(d.odds(.5)?1:-1)*d.of(.7,1.2);ringR=16;for(int i=0;i<24;++i)ringR=std::max(ringR,std::min(24.,radius(i*M_PI/12,court-1)+2.));
        survey();
        // Heights first: the court, the ledges people live on, landings below them down to the ice. On the side away from the light a stair climbs in zigzag from landing to landing; every landing is also the end of a ledge.
        const int n=8+int(d.of(0,4.99));stop_.push_back({court,0});double Y=court-13;for(int i=0;i<n&&Y>40;++i){stop_.push_back({Y,0});Y-=d.of(10.5,17);}const size_t lived=stop_.size();while(Y>16){stop_.push_back({Y,0});Y-=d.of(12,16);}stop_.push_back({6,0});
        for(size_t k=0;k<stop_.size();++k){const double down=k+1<stop_.size()?stop_[k].y-stop_[k+1].y:10,r=std::max(8.,way_(sun+M_PI,stop_[k].y));stop_[k].a=sun+M_PI+(k%2?1:-1)*std::clamp((down/.66+10.6)/(2*(r+3)),.3,1.15);}
        {Stop& e=stop_.back();for(int k=0;k<4;++k){const double r=way_(e.a,e.y)+1.5;e.y=at(tx+std::cos(e.a)*r,tz+std::sin(e.a)*r)+.15;}}
        lieWind={std::cos(wind),0,std::sin(wind)};for(const Stop& q:stop_)lieFloor.push_back(float(q.y));
        head();for(size_t k=1;k<lived;++k)ledge(sun+(int(k-1)%3-1)*d.of(.2,.5)+d.of(-.1,.1),stop_[k].y,int(k)-1);for(size_t k=0;k+1<stop_.size();++k)flight(stop_[k+1],stop_[k],int(k));hoist(sun+M_PI);gate(stop_.back().a);
        std::fprintf(stderr,"rock: street 0 at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",tx+std::cos(sun)*20,court-13,tz+std::sin(sun)*20,std::cos(sun),std::sin(sun));
    }
    std::vector<Copy> copies(){checkPaths(b.all);std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: watchers' monastery %u, needle %.0f m, court at %.0f m, %d houses of cells, %d flights of stairs, %zu pieces\n",seed,top,court,cells,flights,r.size());return r;}
    // Snow on a level patch of the builder's frame: thick towards the lee, gone at the windward rim. deep: its height at the best place.
    void snow(double x0,double x1,double z0,double z1,double y,double deep,Dice& q){
        const double hx=(x1-x0)/2,hz=(z1-z0)/2;if(hx<.05||hz<.05)return;const P e=b.turn({1,0,0}),f=b.turn({0,0,1}),w{std::cos(wind),0,std::sin(wind)};const double lx=e.dot(w),lz=f.dot(w),cx=(x0+x1)/2,cz=(z0+z1)/2,big=std::min(hx,hz);
        const int was=big<.6?1:2;double t0=0;for(int k=0;k<was;++k)t0=q.of(.75,1.2);      // (as many draws as before: the houses stay where they are)
        // The snow itself is a cover of the stone (snowlie.hpp), ragged and dirty where it runs out. No body: round mounds never looked like snow the wind had been at.
        const bool along_=hx>=hz;const double L=along_?hx:hz,lv=along_?lz:lx,side=lv>0?1.:-1.;const P at_=b.at+b.turn({cx,y,cz});addLie({at_,along_?e:f,along_?f:e,float(L),float(big),float(deep*t0),float(side)});
    }
    // A house of cells: b stands in the middle of its floor, -z looks out from the needle. Storey on storey, each set back a hand; the wall is built of piers, so every opening is a real shaft with the glass at its inner end.
    // hall: the lowest storey is one high room with slits.
    void cell(double w,int n,bool hall,Dice& q){
        double hx=w/2-.05,y=0,zf=-2.0;const double zb=5.4,thick=.95;const int slots=std::max(1,int((w-1.3)/(hall?1.7:2.1))),door=int(q.of(0,slots-.001));
        for(int s=0;s<n;++s){const bool high=hall&&!s;const double H=high?q.of(7.4,9.2):q.of(3.1,3.8),zc=zf+thick,pitch=(2*hx-1.1)/slots;b.box(-hx,hx,y-(s?0:.5),y+H,zc,zb,Ashlar);double last=-hx;
            for(int i=0;i<slots;++i){const bool gate_=!s&&i==door;if(!gate_&&!q.odds(high?.9:.66))continue;const double h=gate_?.98:high?q.of(.24,.30):q.of(.20,.40),x=std::clamp(-hx+.55+pitch*(i+.5)+(high||gate_?0:q.of(-.25,.25)*(pitch-1)),last+h+.35,hx-h-.35),lo=gate_?y:y+q.of(1.0,1.35),hi=gate_?y+2.8:high?y+H-q.of(1.2,1.5):std::min(y+H-.55,lo+h*q.of(2.4,4.4));if(x-h<last+.3)continue;
                b.box(last,x-h,y,y+H,zf,zc,Ashlar);if(!gate_)b.box(x-h,x+h,y,lo,zf,zc,Ashlar);b.box(x-h,x+h,hi,y+H,zf,zc,Ashlar);last=x+h;b.box(x-h-.28,x+h+.28,hi,hi+(gate_?.42:.26),zf-.09,zf+.25,Granite);
                if(gate_){b.box(x-h,x+h,y,hi,zc-.10,zc-.02,Timber);addSoot(b.at+b.turn({x,hi+.3,zf}),.30);if(seed_++%3==0&&hx>3.2)hanging(x+(x>0?-1:1)*(h+1.15),std::min(y+H-.35,hi+.2),zf,-1,.42,1.9,dye(seed_));for(double t:{.35,1.35,2.35})b.box(x-h,x+h,y+t,y+t+.09,zc-.13,zc-.10,Rust);b.ring(x+.5,zc-.16,y+1.05,y+1.09,.08,.08,.02,Rust);b.box(x-h-.3,x+h+.3,y-.2,y+.10,zf-.5,zf+.1,Granite);Houses2::hood(b,{x,hi-.25,zf+.35},.11);b.rod({x,hi,zf+.35},{x,hi-.2,zf+.35},.03,Dark);continue;}
                b.box(x-h,x+h,lo,hi,zc-.10,zc-.05,Pane);Rooms::glaze(b.all.back(),int(q.next()%100000),h,(hi-lo)/2,2*h+.8,high?Rooms::Study:q.odds(.45)?Rooms::Sleep:q.odds(.5)?Rooms::Study:Rooms::Living,1,hi-lo+1.2);b.box(x-h,x+h,lo+(hi-lo)*.55,lo+(hi-lo)*.55+.04,zc-.14,zc-.09,Dark);if(high)for(double t=lo+1.1;t<hi-.4;t+=1.1)b.box(x-h,x+h,t,t+.035,zc-.14,zc-.09,Dark);
                b.box(x-h-.12,x+h+.12,lo-.17,lo,zf-.14,zf+.2,Granite);snow(x-h,x+h,zf-.08,zc-.12,lo,q.of(.08,.22),q);}
            b.box(last,hx,y,y+H,zf,zc,Ashlar);b.box(-hx-.05,hx+.05,y+H-.16,y+H+.02,zf-.17,zf+.4,Granite);y+=H;if(s+1<n){double x=-hx;while(x<hx-.4){const double l=q.of(1.2,3.6),e=std::min(hx,x+l);if(q.odds(.75))snow(x,e,zf-.14,zf+.26,y+.02,q.of(.06,.20),q);x=e+q.of(0,.5);}}zf+=.30;hx-=q.of(.04,.16);}
        b.box(-hx,hx,y-.02,y+.62,zf-.25,zf+.15,Ashlar);for(int e:{-1,1})b.box(e>0?hx-.4:-hx,e>0?hx:-hx+.4,y-.02,y+.62,zf+.15,zb,Ashlar);snow(-hx+.35,hx-.35,zf+.15,zb-.1,y,q.of(.32,.62),q);snow(-hx,hx,zf-.22,zf+.12,y+.62,q.of(.05,.14),q);
        if(q.odds(.7)){const double X=q.of(-.6,.6)*hx,Z=zf+q.of(1.6,3.6),t=q.of(1.3,2.2);b.loft(y-.1,y+t,{X,Z,.55,.45,.05},{X,Z,.42,.34,.05},Ashlar);b.box(X-.55,X+.55,y+t+.22,y+t+.36,Z-.48,Z+.48,Granite);for(int e:{-1,1})b.box(X+e*.32-.07,X+e*.32+.07,y+t,y+t+.22,Z-.3,Z+.3,Granite);}      // the smoke of a lamp oil stove
    }
    // The bell house, built by many hands over a long time: rough blocks below, dressed courses above, a belt where one builder stopped and the next began, buttresses at the corners, and on three sides a niche with a light for those who did not come back over the ice.
    void tower(Dice& q){
        const double cut[5]={-.2,1.15,4.6,7.9,11.};const auto half=[](double h){return 3.6-1.0*std::max(0.,h)/11;};
        for(int k=0;k<4;++k){const double e=k==0?.34:k==1?.10:0;b.loft(court+cut[k],court+cut[k+1],{tx,tz,half(cut[k])+e,half(cut[k])+e,.10},{tx,tz,half(cut[k+1])+e,half(cut[k+1])+e,.10},k==0?Granite:k==1?Quarry:Ashlar);const double h=half(cut[k+1])+(k==0?.44:.20);if(k<3)b.box(tx-h,tx+h,court+cut[k+1]-.02,court+cut[k+1]+(k==0?.16:.24),tz-h,tz+h,Granite);}
        for(int s:{-1,1})for(int o:{-1,1})b.loft(court-.2,court+6.6+(s*o>0?1.9:0),{tx+s*3.45,tz+o*3.45,.85,.85,.08},{tx+s*2.95,tz+o*2.95,.42,.42,.06},Quarry);
        for(int k=0;k<3;++k){const double a=k*M_PI/2+(k?M_PI/2:0);b.at={tx,court,tz};b.yaw=a;const double z=-half(1.9)-.10;      // -z looks out; the side with the door has none
            for(int e:{-1,1})b.box(e>0?.42:-.70,e>0?.70:-.42,1.16,2.75,z-.46,z+.3,Granite);b.box(-.82,.82,2.75,3.02,z-.56,z+.3,Granite);b.box(-.78,.78,1.02,1.20,z-.60,z+.3,Granite);cage(b.at*0.+P{0,1.62,z-.16},.12);addSoot(b.at+b.turn({0,3.1,z-.1}),.26);
            if(k<2)hanging(q.of(-.4,.4),7.6,-half(6.2)-.05,-1,.62,q.of(2.4,3.),k?Cloth:Saffron);b.at={};b.yaw=0;}
        for(int i=0;i<5;++i){const double a=sun+(i-2)*.62+.3,r=ringR*.70;const P from{tx+std::cos(a)*2.3,court+10.6,tz+std::sin(a)*2.3},to{tx+std::cos(a)*r,court+3.2,tz+std::sin(a)*r};flags(from,to,q);if(true)b.rod({to.x,court,to.z},{to.x,court+3.25,to.z},.05,Timber);}
    }
    // The court on the levelled top: a retaining ring, twelve watching stones, the bell house, and the hall under a steep roof on its lee side.
    void head(){
        const double R=ringR;const int n=28;Dice d_(seed*991ull+3);for(int i=0;i<n;++i){const double a=2*M_PI*(i+.5)/n;const double x=tx+std::cos(a)*(R-1.4),z=tz+std::sin(a)*(R-1.4),low=std::min(rock->at(x,z),court-3)-5;b.at={x,0,z};b.yaw=std::atan2(std::cos(a),std::sin(a));
            const double w=M_PI*R/n+.15;b.loft(std::max(low,court-34),court,{0,0,w,2.6,.3},{0,0,w*.97,1.5,.2},Ashlar);if(std::abs(std::remainder(a-stop_[0].a,2*M_PI))*R>2.6){b.box(-w,w,court,court+.92,.5,1.1,Ashlar);b.box(-w,w,court+.92,court+1.07,.35,1.25,Granite);snow(-w,w,.4,1.2,court+1.07,.10,d_);}ringRoom(i,w,std::max(low,court-34),lee(a));b.at={};b.yaw=0;}
        b.drum(tx,tz,court-1.4,court+.05,R-.6,R-.6,Slab);b.at={tx,court+.05,tz};stand(b,-R*.72,R*.72,-R*.72,R*.72,0,0);b.at={};
        for(int i=0;i<12;++i){const double a=i*M_PI/6;b.at={tx+std::cos(a)*R*.70,court,tz+std::sin(a)*R*.70};b.yaw=std::atan2(std::cos(a),std::sin(a));const double h=i%3?d.of(1.7,2.4):d.of(3.3,4.2);b.loft(-.3,h,{0,0,.75,.42,.12},{0,.1,.5,.3,.12},Ashlar);b.at={};b.yaw=0;}
        // the bell: four piers on a battered foot, a capstone; the old way to call people in when they cannot see the edge any more
        Dice q(seed*3571ull+5);tower(q);b.box(tx-2.8,tx+2.8,court+11,court+11.35,tz-2.8,tz+2.8,Granite);for(int e:{-1,1})for(int o:{-1,1})b.loft(court+11.3,court+16.2,{tx+e*1.95,tz+o*1.95,.68,.68,.06},{tx+e*1.9,tz+o*1.9,.55,.55,.06},Ashlar);b.box(tx-2.75,tx+2.75,court+16.2,court+16.8,tz-2.75,tz+2.75,Granite);b.loft(court+16.8,court+20.5,{tx,tz,2.5,2.5,.1},{tx,tz,.35,.35,.08},Copper);b.rod({tx,court+20.4,tz},{tx,court+22.2,tz},.05,Bronze);b.put(Oval,{tx,court+21.4,tz},{.16,.16,.16},Bronze);
        b.loft(court+13.2,court+15.3,{tx,tz,1.05,1.05,1.04},{tx,tz,.45,.45,.44},Bronze);b.rod({tx,court+15.2,tz},{tx,court+16.2,tz},.08,Dark);b.box(tx-.75,tx+.75,court,court+2.4,tz+3.60,tz+3.74,Timber);for(double t_:{.35,1.2,2.05})b.box(tx-.75,tx+.75,court+t_,court+t_+.08,tz+3.74,tz+3.77,Rust);b.box(tx-1.1,tx+1.1,court+2.4,court+2.8,tz+3.1,tz+4.0,Granite);for(int e:{-1,1})b.box(tx+(e>0?.75:-1.1),tx+(e>0?1.1:-.75),court,court+2.4,tz+3.1,tz+3.9,Ashlar);addSoot({tx,court+3.05,tz+3.7},.34);
        b.at={tx,0,tz};for(int e:{-1,1}){snow(-2.7,2.7,e>0?1.6:-2.7,e>0?2.7:-1.6,court+16.8,.35,q);}{const P w{std::cos(wind),0,std::sin(wind)};for(int k=0;k<9;++k){const double a=wind+q.of(-1.1,1.1),u=R*q.of(.62,.86),s=q.of(1.2,3.2);snow(std::cos(a)*u-s,std::cos(a)*u+s,std::sin(a)*u-s*.8,std::sin(a)*u+s*.8,court+.05,q.of(.12,.40),q);}(void)w;}b.at={};      // blown over the edge on one side, heaped along the wall on the other
        glass(R);
        for(int i=0;i<4;++i){const double a=i*M_PI/2+.5;bowl({tx+std::cos(a)*R*.84,court+.95,tz+std::sin(a)*R*.84},.24);}                // low lamps: nobody wants light in his eyes up here
    }
    // The ring that carries the court is lived in: library and refectory look out through slits as deep as the wall. Frame: x along the wall, z outward.
    void ringRoom(int i,double w,double foot,bool plain_){
        Dice q(seed*7219ull+unsigned(i)*37u);const auto face=[&](double y){return 2.6-1.1*std::clamp((y-foot)/(court-foot),0.,1.);};const double tall=court-foot;
        if(i%4==0){if(plain_)return;b.loft(foot-3,court-2.2,{0,2.3,.95,2.9,.1},{0,1.2,.7,.8,.1},Ashlar);b.box(-.85,.85,court-2.3,court-1.9,.4,2.3,Granite);snow(-.8,.8,1.3,2.25,court-1.9,.18,q);return;}
        b.box(-w,w,court-1.3,court-.9,1.3,face(court-1)+.28,Granite);if(plain_&&i%2)return;
        for(int k=0;k<3;++k){if(q.odds(.25))continue;const double h=q.of(.22,.34),hi=court-2.3-5.2*k-q.of(0,.8),lo=hi-(k==0?q.of(2.2,3.2):q.of(1.,1.9));if(lo<foot+2||tall<8)continue;const double X=q.of(-.35,.35)*w,z=std::max(face(lo),face(hi)),out=z+.62;      // the reveal stands proud of the leaning wall as a deep stone collar
            b.box(X-h,X+h,lo,hi,z-.02,z+.04,Pane);Rooms::glaze(b.all.back(),int(q.next()%100000),h,(hi-lo)/2,2*h+1,k==0?Rooms::Study:Rooms::Tea,1,hi-lo+1);
            for(int e:{-1,1})b.box(e>0?X+h:X-h-.34,e>0?X+h+.34:X-h,lo-.25,hi+.05,z-.7,out,Ashlar);b.box(X-h-.44,X+h+.44,hi,hi+.36,z-.7,out+.14,Granite);b.box(X-h-.34,X+h+.34,lo-.28,lo,z-.7,out+.1,Granite);snow(X-h,X+h,z+.05,out+.05,lo,q.of(.08,.2),q);snow(X-h-.4,X+h+.4,z,out+.1,hi+.36,q.of(.05,.15),q);}
    }
    // Where people may stand, for the tool that sets them down (PERI_ROCK_LIST).
    static void folk(P q,double yaw,const char* as=""){static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;if(on)std::fprintf(stderr,"LIST folk %.3f %.3f %.3f %.4f%s%s\n",q.x,q.y,q.z,yaw,*as?" as:":"",as);}
    static void path(const char* kind,int i,P q){static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;if(on)std::fprintf(stderr,"LIST path %s-%d %.3f %.3f %.3f\n",kind,i,q.x,q.y,q.z);told().push_back({std::string(kind)+"-"+std::to_string(i),q});}
    // What they watch the sky with: a round house whose copper dome stands open by a slit, the long glass in it, and a great quadrant of stone to read the height of a star with the bare eye.
    void glass(double R){
        const double a=d.of(0,6.283),q=R*.52,x=tx+std::cos(a)*q,z=tz+std::sin(a)*q,r=std::min(5.4,R*.27);b.drum(x,z,court,court+4.2,r,r,Ashlar);b.drum(x,z,court+4.1,court+4.6,r+.3,r+.3,Granite);b.dome(x,z,court+4.6,court+4.6+r*.95,r,r*.95,.25,Copper);for(int k=0;k<8;++k){const double e=a+M_PI/8+k*M_PI/4;b.rod({x+std::cos(e)*r*1.0,court+4.6,z+std::sin(e)*r*1.0},{x+std::cos(e)*r*.72,court+4.6+r*.68,z+std::sin(e)*r*.72},.10,Bronze);}b.at={x,court+4.6,z};b.yaw=-a;b.box(.6,r+.25,.3,r*.98,-.55,.55,Dark);b.rod({-1.5,.6,0},{r+3.4,r*.95,0},.42,Dark);b.rod({r+2.6,r*.83,0},{r+3.6,r*.98,0},.52,Rust);b.at={};b.yaw=0;
        const double A=a+2.3,X=tx+std::cos(A)*q*1.1,Z=tz+std::sin(A)*q*1.1;b.at={X,court,Z};b.yaw=-A;const int n=14;for(int i=0;i<n;++i){const double u=(i+.5)/n*M_PI/2,H=7*std::sin(u),D=7*std::cos(u);b.box(D-.75,D+.75,std::max(-.3,H-1.2),H+.35,-.6,.6,i%2?Ashlar:Granite);}b.box(-.6,.6,-.3,7.6,-.6,.6,Ashlar);b.rod({0,7.4,.7},{6.2,.4,.7},.05,Bronze);b.at={};b.yaw=0;
        // Up here everybody has a reason to be out: they lean on the wall and watch the edge of the ice, talk by the fire, clear the snow, carry oil up to the lamps.
        const auto stands=[&](const char* as,double e,double r_,double look){folk({tx+std::cos(e)*r_,court+.05,tz+std::sin(e)*r_},look,as);};for(int i=0;i<4;++i){const double e=sun+(i-1.5)*.36+(i>1?.25:0);stands("leaner",e,R-1.62,M_PI/2-e);}
        {const double e=.5+M_PI/2;for(const char* k:{"circle:3:0","circle:3:1","circle:3:2"})stands(k,e,R*.84-1.5,e);}stands("sweeper",sun+2.2,R*.8,1.);stands("sweeper",sun-2.0,R*.78,3.);stands("hamper",sun+1.45,R*.5,2.2);stands("pair:0",sun-1.2,R*.62,.4);stands("pair:1",sun-1.2,R*.62,.4);
    }
    // Cells against the rock: a shelf on corbels round the needle, houses of one to three storeys with their backs in the stone.
    void ledge(double mid,double y,int i){
        const double reach=std::max(.75,2.3-.14*i)*d.of(.8,1.1),most=M_PI-1.4;double from=std::max(mid-reach,sun-most),to=std::min(mid+reach,sun+most);std::vector<P> p;P last{1e9,0,0};
        // On one side the ledge runs on to the landing of the stair, as a gallery without houses.
        const Stop& e_=stop_[size_t(i)+1];const double turn_=sun+std::remainder(e_.a-sun,2*M_PI);std::vector<bool> bare;const double A=std::min(from,turn_),E=std::max(to,turn_);for(double a=A;a<=E;a+=.005){const P q=along(a,y);if((q-last).size()>7.5){p.push_back(q);bare.push_back(a<from-.02||a>to-7./std::max(8.,round(a,y)));last=q;}}{const P q=along(E,y);if((q-last).size()>1.5){p.push_back(q);bare.push_back(true);}}
        const auto bend=[&](size_t k)->double{if(k<1||k+1>=p.size())return 0;const P u=(p[k]-p[k-1]).unit(),v=(p[k+1]-p[k]).unit();P o{u.z,0,-u.x};if(o.dot({p[k].x-tx,0,p[k].z-tz})<0)o=o*-1.;return std::max(0.,std::asin(std::clamp(o.dot(v),-1.,1.)));};
        for(size_t k=0;k+1<p.size();++k){
            const P t=p[k+1]-p[k],m=(p[k]+p[k+1])*.5;const double w=t.size();if(w>16)continue;P out=P{t.z,0,-t.x}.unit();if(out.dot({m.x-tx,0,m.z-tz})<0)out=out*-1.;const double spin=std::atan2(-out.x,-out.z);b.at=m;b.yaw=spin;const bool turn=b.turn({1,0,0}).dot(t)<0;const double cutA=6.1*std::tan(bend(turn?k+1:k)/2),cutE=6.1*std::tan(bend(turn?k:k+1)/2);const auto corner=[&]{const P j=p[k+1],o2=P{j.x-tx,0,j.z-tz}.unit();path("ledge",i,j+(out+o2).unit()*3.7);};
            if(bare[k]){const P e=b.at+b.turn({0,0,-3.2});path("ledge",i,e);const P land=stairs(e_.a,y,2.6);const bool open=std::hypot(m.x-land.x,m.z-land.z)<6.2+w/2;b.box(-w/2-.3,w/2+.3,-.5,0,-4.8,2.6,Slab);stand(b,-w/2-.3,w/2+.3,-4.7,1.4,0,0);if(!open){b.box(-w/2-.1+cutA,w/2+.1-cutE,0,.95,-4.75,-4.35,Ashlar);b.box(-w/2-.1+cutA,w/2+.1-cutE,.95,1.1,-4.85,-4.25,Granite);}
                {Dice q(seed*911ull+unsigned(i)*77u+unsigned(k));b.loft(-q.of(5,9),-.45,{0,2.4,w*.40,.6,.2},{0,-1.1,w/2+.3,3.5,.05},Ashlar);if(!open)snow(-w/2,w/2,-4.3,-3.5,0,q.of(.10,.28),q);}
                rock->holes.push_back({m+out*1.4+P{0,2.1,0},b.turn({1,0,0}),{0,1,0},b.turn({0,0,1}),{w/2+1.,2.1,3.5}});if(k%2==0&&!open){b.rod({0,0,-4.5},{0,2.7,-4.5},.05,Dark);Houses2::hood(b,{0,2.7,-4.3},.15);}b.at={};b.yaw=0;b.drum(p[k+1].x,p[k+1].z,y-.45,y-.015,4.5,4.5,Slab);corner();continue;}
            if(k+1<p.size()-1){const P j_=p[k+1];b.at={};b.yaw=0;b.drum(j_.x,j_.z,y-.5,y-.015,5.9,5.9,Slab);const P o2=P{j_.x-tx,0,j_.z-tz}.unit(),c2=j_+(out+o2).unit()*6.1;b.at=c2;b.yaw=spin;b.box(-.55,.55,-.6,1.22,-.45,.45,Ashlar);b.box(-.65,.65,1.22,1.4,-.55,.55,Granite);b.at=m;b.yaw=spin;}
            {const P e=b.at+b.turn({0,0,-3.9});path("ledge",i,e);corner();}
            b.box(-w/2-.4,w/2+.4,-.55,0,-6.4,3,Slab);stand(b,-w/2-.4,w/2+.4,-6.2,-2.6,0,0);b.box(-w/2-.4+cutA,w/2+.4-cutE,0,.95,-6.3,-5.85,Ashlar);b.box(-w/2-.4+cutA,w/2+.4-cutE,.95,1.1,-6.4,-5.75,Granite);
            Dice q(seed*911ull+unsigned(i)*77u+unsigned(k));b.loft(-q.of(8,17),-6.4,{0,3.6,w*.34,.8,.3},{0,.6,w/2+.2,3.4,.1},Ashlar);b.loft(-6.5,-.5,{0,.6,w/2+.2,3.4,.1},{0,-1.5,w/2+.4,4.8,.05},Ashlar);b.box(-w/2-.4,w/2+.4,-.95,-.55,-6.45,-5.9,Granite);      // the terrace is a wall that leans out from the rock, not a shelf on sticks
            if(k%2==0)Houses2::hood(b,{0,2.5,-5.7},.15),b.rod({0,.9,-6.05},{0,2.6,-6.05},.05,Dark),b.rod({0,2.58,-6.05},{0,2.6,-5.7},.04,Dark);snow(-w/2,w/2,-5.85,-5.05,0,q.of(.12,.34),q);for(double x=-w/2;x<w/2-.5;){const double e=std::min(w/2,x+q.of(1.,3.4));if(q.odds(.7))snow(x,e,-6.36,-5.8,1.1,q.of(.05,.16),q);x=e;}
            rock->holes.push_back({m+out*-2.6+P{0,5.5,0},b.turn({1,0,0}),{0,1,0},b.turn({0,0,1}),{w/2+.1,5.6,4.6}});if(d.odds(.88)){const bool tall=q.odds(.3),high_=q.odds(.16);const double room=stop_[size_t(i)].y-y-7.;const int most_=std::max(1,int((room-(high_?5.4:0))/3.8));cell(w-q.of(.1,.9),std::min(most_,1+int(q.of(.5,tall?5.4:3.6))),high_&&room>9.4,q);++cells;folk({m.x+out.x*4,y,m.z+out.z*4},spin);}      // now and then a tower among them
            else {b.box(-w/2,w/2,0,1.2,3.2,5.4,Ashlar);snow(-w/2,w/2,-1.6,3.4,0,.55,q);}      // a gap: a yard where the snow stays
            b.at={};b.yaw=0;
        }
    }
    // One climb of the zigzag, from landing to landing across the lee side: steps cut into the stone where the rock stands out, laid on corbels where it falls back, a parapet outside.
    void flight(const Stop& lo_,const Stop& hi_,int k){
        const auto plate=[&](const Stop& e){const P c=stairs(e.a,e.y,2.6);b.drum(c.x,c.z,e.y-.55,e.y,5.,5.,Slab);b.at=c;stand(b,-3.5,3.5,-3.5,3.5,0,0);b.at={};b.loft(e.y-8,e.y-.5,{c.x-std::cos(e.a)*4.4,c.z-std::sin(e.a)*4.4,1.2,1.2,1.1},{c.x,c.z,4.5,4.5,4.4},Ashlar);rock->holes.push_back({c+P{0,2.2,0},{1,0,0},{0,1,0},{0,0,1},{5.2,2.2,5.2}});lamp(stairs(e.a,e.y,7.15),2.6,1);
            {const double r0=round(e.a,e.y)-1,r1=way_(e.a,e.y)-1.8;if(r1-r0>2.5){const double L=r1-r0;b.at={tx+std::cos(e.a)*(r0+r1)/2,e.y,tz+std::sin(e.a)*(r0+r1)/2};b.yaw=-e.a;b.box(-L/2,L/2,-.7,0,-2.2,2.2,Slab);stand(b,-L/2,L/2,-2.1,2.1,0,0);for(double x=-L/2+2;x<L/2;x+=5)b.loft(-9,-.6,{x-2.5,0,1.,1.2,.1},{x,0,2.2,2.0,.1},Ashlar);b.at={};b.yaw=0;}}};
        if(k==0){const P c=along(hi_.a,hi_.y,-1.6);b.drum(c.x,c.z,hi_.y-.5,hi_.y+.03,3.1,3.1,Slab);}plate(lo_);++flights;
        const double span=std::remainder(hi_.a-lo_.a,2*M_PI);const int n=40;std::vector<P> q;P last{1e9,0,0};double way=0;std::vector<P> fine;for(int i=0;i<=n*4;++i){const double t=double(i)/(n*4);{const double e=std::clamp((t-.22)/.56,0.,1.);const double up_=std::clamp((t-.12)/.76,0.,1.);fine.push_back(stairs(lo_.a+span*t,lo_.y+(hi_.y-lo_.y)*up_,.5+(k?4.4*e*e*(3-2*e):0)));}if(i)way+=std::hypot(fine[size_t(i)].x-fine[size_t(i)-1].x,fine[size_t(i)].z-fine[size_t(i)-1].z);}
        const int m=std::max(4,int(way/2.2));if(std::getenv("PERI_ROCK_LIST"))std::fprintf(stderr,"rock: flight %d rises %.1f m on %.1f m, slope %.2f, radius %.1f to %.1f\n",k,hi_.y-lo_.y,way,(hi_.y-lo_.y)/std::max(1.,way-10.4),way_(lo_.a,lo_.y),way_(hi_.a,hi_.y));double gone=0;size_t at_=0;for(int i=0;i<=m;++i){const double want=way*i/m;while(at_+1<fine.size()){const double l=std::hypot(fine[at_+1].x-fine[at_].x,fine[at_+1].z-fine[at_].z);if(gone+l>want+1e-6)break;gone+=l;++at_;}P v=fine[at_];v.y=lo_.y+(hi_.y-lo_.y)*std::clamp((want-5.2)/std::max(1.,way-10.4),0.,1.);q.push_back(v);}(void)last;
        for(int i=0;i<m;++i){const P a=q[size_t(i)],c=q[size_t(i)+1];const P t{c.x-a.x,0,c.z-a.z};const double l=t.size();if(l<.2)continue;b.at={a.x,0,a.z};b.yaw=std::atan2(-t.z,t.x);const double s_=b.turn({0,0,1}).dot({a.x-tx,0,a.z-tz})>0?1:-1;const int u=std::max(1,int(std::ceil((c.y-a.y)/.18)));
            {const double keep=b.at.y;b.at.y=a.y;stand(b,0,l,std::min(-s_*1.6,s_*1.7),std::max(-s_*1.6,s_*1.7),0,c.y-a.y);b.at.y=keep;}
            for(int e=0;e<u;++e){const double Y=a.y+(c.y-a.y)*(e+1)/u;b.box(l*e/u-.04,l*(e+1)/u+.04,Y-.6,Y,std::min(-s_*2.2,s_*1.7),std::max(-s_*2.2,s_*1.7),Slab);}
            const double step=way/m;const bool side=i*step>4.9&&(m-1-i)*step>4.9;if(side)b.box(-.05,l+.05,a.y-(i*2<m?1.:.3),c.y+.98,std::min(s_*1.42,s_*1.72),std::max(s_*1.42,s_*1.72),Ashlar);const double gap=std::max(0.,std::hypot(a.x-tx,a.z-tz)-round(std::atan2(a.z-tz,a.x-tx),a.y)-.5);const double deep_=std::min(gap,9.);if(i%2==0)b.loft(a.y-3.3-deep_*1.2,a.y-.4,{l/2,-s_*(1.6+deep_),.4,.5,.05},{l/2,-s_*(.2+deep_*.4),.36,1.8+deep_*.5,.05},Ashlar);if(gap>.8&&side)b.box(-.05,l+.05,a.y-1.,c.y+.98,std::min(-s_*1.9,-s_*2.2),std::max(-s_*1.9,-s_*2.2),Ashlar);
            rock->holes.push_back({{(a.x+c.x)/2,(a.y+c.y)/2+1.75,(a.z+c.z)/2},b.turn({1,0,0}),{0,1,0},b.turn({0,0,1}),{l/2+.6,1.85,1.75}});if(i%3==1&&side){b.rod({l/2,c.y+.9,s_*1.57},{l/2,c.y+2.9,s_*1.57},.05,Dark);cage({l/2,c.y+3.1,s_*1.57},.17);}b.at={};b.yaw=0;path("stairs",k,a+P{0,.02,0});}
        path("stairs",k,q.back());if(k==0)path("stairs",k,along(hi_.a,hi_.y,-4.));
    }
    // The hoist: a beam house that leans out from the court, ropes down to the ice, a landing with sheds and sledges.
    void hoist(double a){
        const P o{std::cos(a),0,std::sin(a)};const double r=std::max(12.,radius(a,court-2)),far=std::max(r+7,radius(a,15.)+9);b.at={tx,court,tz};b.yaw=std::atan2(-o.z,o.x);
        // The beam leans out only as far as it can; two ropes run slanting down to the landing and carry a cabin, because the needle's foot is wide.
        const double tip=r+7;for(int e:{-1,1}){b.box(r-9,tip+1.5,2.6,3.5,e*1.8-.22,e*1.8+.22,Rust);b.rod({r-1,-6,e*1.8},{tip-1,2.7,e*1.8},.24,Rust);}b.box(r-6,r+3.4,3.4,3.9,-3,3,Granite);{Dice q(seed*17ull+3);snow(r-5.8,r+3.2,-2.9,2.9,3.9,.5,q);}b.box(r-6,r+3.4,0,3.4,-2.6,2.6,Ashlar);b.box(r+3.35,r+3.45,1.1,2.3,-1.2,1.2,Pane);Houses2::hood(b,{tip,2.2,0},.22);
        const double low=g.at(tx+o.x*(far+26),tz+o.z*(far+26))-court;for(int e:{-1,1})b.rod({far+26,low+6,e*.9},{tip,3,e*.9},.05,Dark);for(int e:{-1,1})b.rod({far+26,low-1,e*1.6},{far+26,low+6.4,e*.9},.16,Rust);
        {const double t=d.of(.3,.7),X=tip+(far+26-tip)*t,Y=3+(low+3)*t;b.loft(Y-3.6,Y-1.4,{X,0,1.5,1.2,.2},{X,0,1.4,1.1,.2},SheetBare);for(int e:{-1,1}){b.box(X-1.1,X+1.1,Y-2.8,Y-1.9,e*1.2-.03,e*1.2+.03,Pane);b.rod({X,Y-1.4,e*.5},{X,Y,e*.9},.05,Dark);}Houses2::hood(b,{X,Y-1.9,0},.1);}
        b.drum(far+26,0,low-1,low+.7,7,7,Ashlar);b.drum(far+26,0,low+.7,low+.9,7.3,7.3,Granite);b.at={};b.yaw=0;for(int e:{-1,1}){const P c{tx+o.x*(far+41)-o.z*e*9,0,tz+o.z*(far+41)+o.x*e*9};const double h=g.at(c.x,c.z);const double w_=d.of(7,10);b.at={c.x,h+.8,c.z};b.yaw=std::atan2(-o.x,-o.z);Dice q(seed*613ull+unsigned(e+3));cell(w_,1,false,q);++cells;b.at={};b.yaw=0;b.drum(c.x,c.z,h-2,h+.8,7.2,7.2,Ashlar);}
        lamp({tx+o.x*(far+31),low+court+.8,tz+o.z*(far+31)},3.4);
    }
    // Where the way begins: two pillars and a line of lamp posts across the ice, for those who come on foot in the dark half of the year.
    void gate(double a){const P o{std::cos(a),0,std::sin(a)};const double r=std::max(20.,radius(a,3.)+6);for(int e:{-1,1}){const P c{tx+o.x*r-o.z*e*3,0,tz+o.z*r+o.x*e*3};const double h=at(c.x,c.z);b.loft(h-3,h+6.5,{c.x,c.z,1.2,1.2,.2},{c.x,c.z,.8,.8,.15},Ashlar);b.loft(h+6.4,h+7.4,{c.x,c.z,1.2,1.2,.1},{c.x,c.z,.3,.3,.1},Granite);}
        for(int i=1;i<16;++i){const double q=r+i*17;const P c{tx+o.x*q+2.5*std::sin(i*1.3),0,tz+o.z*q+2.5*std::cos(i*1.7)};if(std::max(std::abs(c.x),std::abs(c.z))>(g.nx-1)*.5*g.step-20)break;lamp({c.x,at(c.x,c.z)-.4,c.z},3.);}}
};
}
