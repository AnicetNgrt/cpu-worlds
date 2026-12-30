#pragma once
// What the raft city is made of: skins stretched over ribs, and woven panels. A copy with dress 900 + trade wears them (steps.hpp, dressed): every plaster of the kit becomes a skin
// in one of the trade's five pigments, Clay becomes woven fibre. No stone, brick or plaster is left on a raft. Material numbers 70 + 6 * trade + slot.
#include <atomic>
namespace civ::hide {
inline thread_local double clock=0;                                      // seconds of the world in the picture this thread draws: civ-city.cpp sets it from the View
inline constexpr int first=70,slots=6,sets=7,dress=900;
inline bool is(int m){return m>=first&&m<first+slots*sets;}
inline int of(int k,int m){                                               // slots: 0 the trade's leading colour, 1 bleached, 2 deep, 3 wall, 4 second wall, 5 woven
    if(is(m))return m;const int tone=k>=920?(k-920)/7:0;if(k>=920)k=dress+(k-920)%7;int s=m==White||m==Lime||m==Ashlar?0:m==Pale?1:m==Rose?2:m==Ochre||m==Sand||m==Plaster?3:m==Sage?4:m==Clay||m==Brick||m==Earth?5:-1;if(tone&&s>=0&&s<3)s=tone;return s<0?m:first+slots*std::clamp(k-dress,0,sets-1)+s;}
inline P tint(int m){static const P t[sets][slots]={
    {{.62,.33,.07},{.70,.51,.24},{.42,.16,.05},{.70,.62,.49},{.55,.29,.15},{.46,.34,.19}},      // market: saffron
    {{.52,.13,.21},{.68,.40,.41},{.27,.06,.13},{.73,.69,.61},{.31,.23,.35},{.45,.35,.22}},      // weavers: madder rose
    {{.10,.37,.29},{.33,.53,.41},{.05,.19,.15},{.67,.67,.55},{.42,.47,.25},{.43,.35,.19}},      // growers: sea green
    {{.14,.17,.21},{.37,.41,.45},{.07,.08,.10},{.53,.54,.53},{.59,.26,.07},{.36,.30,.22}},      // gas works: slate
    {{.66,.20,.12},{.73,.46,.35},{.37,.09,.06},{.75,.69,.59},{.16,.35,.39},{.46,.35,.21}},      // harbour: coral
    {{.08,.18,.41},{.35,.46,.63},{.04,.08,.19},{.65,.63,.56},{.63,.43,.11},{.44,.35,.22}},      // rope makers: blue
    {{.76,.66,.50},{.80,.76,.68},{.51,.36,.24},{.63,.41,.35},{.36,.50,.50},{.47,.36,.22}}};     // homes: cream
    const P c=t[(m-first)/slots][(m-first)%slots];const double grey=.30*c.x+.59*c.y+.11*c.z,k=(m-first)%slots==5?.12:(m-first)%slots<2?.47:.36;return c*(1-k)+P{1.05,1.,.93}*(grey*k);}      // weathered dye: a third of its strength is gone
// Skin of a lifting cell, p from its middle: strips from several dye lots, bleached by years of sun above, dirty below, streaks run down from the walks, some strips renewed.
// lot: brightness of the strip; fade: 0..1 towards bleached; dirt: 0..1. Used for the skin's colour and for the light that shines through it.
// The bag of trade t: 2 * ropes[t] load ropes from pole to pole, a gore of cloth between each two. The body (raft-city.hpp, cell) and its paint take the same number, so the seams lie in the grooves.
inline constexpr int ropes[7]={12,21,8,16,10,14,18};      // market broad gores, weavers narrow ones, growers a pumpkin, gas works and rope makers under a net, harbour few, homes many old strips
inline int ropesOf(int m){const int t=(m-first)/slots;return t>=0&&t<7?ropes[t]:12;}
inline double gore(P p,int n){return (std::atan2(p.x,p.z)-M_PI/2)*n/M_PI+.5;}      // whole numbers: the ropes; the crest of a gore lies half way
struct Worn {double lot,fade,dirt,warm,canvas=0,stitch=1e9;};      // stitch: metres to the edge of the repair one looks at, 1e9 beside them
inline P pale(P c){const double grey=.30*c.x+.59*c.y+.11*c.z;return c*.54+P{1.04,1.,.94}*(grey*.46);}      // a bag this large is dyed thinly: half the strength of a roof
inline bool large(int m,P p){return (m-first)%slots!=5&&p.size()>70;}
// Cloth runs from pole to pole: three widths to a gore, each dyed in one go, so no row lies level. A repair is rare (one in eight fields of 34 m), has its own size and place, and a stitched edge.
inline Worn worn(P p,int n_=12){using namespace skin;constexpr double Q=200;const double a=std::atan2(p.x,p.z),up=p.y/p.size(),G_=gore(p,n_);const int i_=int(std::floor(G_));const double g=((i_%(2*n_))+2*n_)%(2*n_),f_=G_-i_,wide_=M_PI/n_*std::hypot(p.x,p.z);
    const double r3=rnd(int(g),5,73);Worn w;w.lot=1+.20*(r3-.5)+.11*(rnd(int(g)*3+int(std::min(2.,f_*3)),6,71)-.5);w.warm=(rnd(int(g),4,74)-.5)*.22;
    {constexpr double H=34;const double b=p.y/H+rnd(int(g),7,71);const int j=int(std::floor(b));if(rnd(int(g),j,72)<.13){const double hh=1.4+8.*std::pow(rnd(int(g),j,75),2.),hw=std::min(wide_*.40,1.3+4.6*rnd(int(g),j,76)),cy=hh+1+(H-2*hh-2)*rnd(int(g),j,77),cx=(rnd(int(g),j,78)-.5)*std::max(0.,wide_-2*hw-1.5);
        const double e=std::min(hw-std::abs((f_-.5)*wide_-cx),hh-std::abs((b-j)*H-cy));if(e>0){const double k=rnd(int(g),j,79);w.stitch=e;w.lot*=k<.5?.84:1.13;w.warm=(k-.5)*.30;w.canvas=k<.22?.45:0;}}}
    const double cloudy=noise(a*Q/21,p.y/27,75);w.fade=soft((up+.12)*1.25)*(.45+.55*cloudy);const double streak=soft((noise(a*Q/1.7,p.y/60,76)-.50)*3.2);w.dirt=std::min(1.,soft((.10-up)*1.1)*(.35+.75*noise(a*Q/16,p.y/44,77))+.38*streak*(.4+.6*soft(.6-up))+.50*soft((up-.22)*1.6)*soft((noise(a*Q/2.4,p.y/110,78)-.44)*3.2)+.30*soft((up-.62)*3));return w;}
// The sign painted on a trade's bag, 0..1, a the angle round it, up -1..1: a sun, two woven zigzags, leaves, hazard stripes, three bars, two ropes laid round each other; homes carry none, only patches.
inline double sign(int trade,double a,double up){
    const auto fold=[](double x,double w){return x-w*std::floor(x/w+.5);};
    switch(trade){
        case 0:{const double x=fold(a-.4,M_PI),y=(up-.10)*1.15,r=std::hypot(x,y);return r<.20||(r>.25&&r<.40&&std::sin(14*std::atan2(y,x))>.15);}
        case 1:{const double z=std::abs(fold(a*22/(2*M_PI),1.))*.17;return std::abs(up-.30+z)<.028||std::abs(up-.20+z)<.012||std::abs(up+.30-z)<.028;}
        case 2:{const double x=fold(a,2*M_PI/6),w=.15*std::cos(std::min(1.,std::abs(up-.02)/.42)*M_PI/2);return std::abs(up-.02)<.42&&std::abs(x)<w&&std::abs(x)>.010&&std::abs(fold(up-std::abs(x)*.8,.11))>.008;}
        case 3:return std::abs(up-.22)<.055&&std::sin(a*44+up*70)>0;
        case 4:return std::abs(up-.36)<.030||std::abs(up-.24)<.050||std::abs(up+.02)<.022;
        case 5:return std::abs(up-.10-.085*std::sin(7*a))<.022||std::abs(up-.10+.085*std::sin(7*a))<.022;
    }return 0;
}
inline double veil(int m,P p){if(!large(m,p))return 1;const Worn w=worn(p,ropesOf(m));return w.lot*(1+.18*w.fade)*(1-.62*w.dirt);}      // share of the light let through, against clean cloth
inline constexpr double pass=.45,back=.40;                                // share of light one layer of skin lets through and throws back, before its colour; ASSUMED, thin coated cloth
inline P through(int m){const P c=tint(m);const double k=std::max({c.x,c.y,c.z});return (m-first)%slots>=3?P{0,0,0}:P{std::pow(c.x/k,.7),std::pow(c.y/k,.7),std::pow(c.z/k,.7)}*(pass*std::pow(k,.35));}
// p, n in the part's metres. Widths of cloth sewn side by side, tight between the ribs, bleached where they look up, stained by the haze where they look down.
inline Surface surface(int m,P p,P n,double px,unsigned id,const Weather& w){
    using namespace skin;Surface s;px=std::max(px,1e-5);const bool wide=large(m,p),bag=wide&&std::abs(p.dot(n))>.45*p.size();const P u=std::abs(n.y)>(bag?.9995:.7)?P{0,0,1}:P{0,1,0},x=u.cross(n).unit(),y=n.cross(x);const bool cloth=(m-first)%slots<3||((m-first)%slots<5&&std::abs(n.y)>.15);      // boards and sheet stand upright; a wall colour on a roof or on something round is skin
    if((m-first)%slots==5&&(m-first)/slots==8){      // only the sail town: its two main ropes, running along x. Four strands laid round each other, each of many yarns; tarred, bleached above, chafed. Surface only, the body stays round
        const P t=P{1,0,0}.cross(n).unit();const double turn=std::atan2(n.y,n.z)/(2*M_PI),lay=turn*4+p.x/1.15,i=std::floor(lay),f=lay-i-.5,k=keep(.8,px),groove=soft((std::abs(f)-.30)*5);
        const double yarn=lay*9-p.x/.42,g=yarn-std::floor(yarn)-.5,ky=keep(.09,px),worn_=soft((noise(p.x/5.5,turn*3,61)-.40)*2.4),up=soft(.5+.6*n.y);
        P c=mix(P{.20,.155,.105},P{.44,.37,.27},.30*up+.45*worn_);c=c*(1+.22*(noise(p.x/3.,i,62)-.5)*k)*(1-.34*ky*soft((std::abs(g)-.26)*5))*(1-.62*k*groove);s.colour=c;s.rough=.9;s.metal=0;
        const double tilt=1.5*k*f+.35*ky*g;s.normal=(n+(t*.93+P{.36,0,0})*tilt).unit();return s;}
    double a=bag?std::atan2(p.x,p.z)*200:p.dot(x),b=bag?std::asin(std::clamp(p.y/p.size(),-1.,1.))*200:p.dot(y);
    if(!bag&&cloth){if(std::abs(n.y)>.7){a=p.x;b=p.z;}else{a=std::abs(n.x)>std::abs(n.z)?p.z:p.x;b=p.y;}}      // small round cloth: fixed axes, or the turning normal draws contour rings like wood grain
    P c=tint(m);double da=0,db=0;
    if((m-first)%slots==5){                                                 // woven: strips 2.4 to 3.6 cm wide over and under, in panels of 1.9 by 1.3 m: each cut from another mat, so its own width, tone and pull; strips gone brown, slipped or broken
        const double a0=a,b0=b;{const int ip=int(std::floor(a0/1.9)),jp=int(std::floor(b0/1.3));const double own=rnd(ip,jp,13),tone=rnd(ip,jp,14)-.5,W=.024+.012*own,sag=(.05*(noise(a0/.7,b0/.55,15)-.5)+.02*(noise(a0/.23,b0/.31,16)-.5))*(n.y>.8?.35:1.);const double a=(a0+b0)*.70710678+sag+own,b=(b0-a0)*.70710678+sag*.7-own;const double i=std::floor(a/W),j=std::floor(b/W),k=keep(W*.45,px),fa=a/W-i-.5,fb=b/W-j-.5;const bool over=(int(i)+int(j))&1;const int si=over?int(i):int(std::floor(a/1.1)),sj=over?int(std::floor(b/1.1)):int(j);const double r=rnd(si,sj,over?11:12)-.5,old=rnd(si,sj,over?17:18);
        const double gap=std::max(std::abs(fa),std::abs(fb));c=c*(1+.26*tone*keep(.6,px))*(1+.38*r*k-.45*k*soft((gap-.40)*10)+.22*grain(a,b,1.3,6,px,id));c=mix(c,{.40,.36,.30},.35*w.age);if(old>.93)c=mix(c,{.25,.18,.11},.55*k);else if(old<.018)c=mix(c,{.05,.04,.03},.80*k);
        const double run=soft((noise(a0/.16,b0/2.4,19)-.60)*4)*keep(.16,px);c=c*(1-.20*run);const double e1=over?-.9*k*fa:0,e2=over?0:-.9*k*fb;da+=(e1-e2)*.70710678;db+=(e1+e2)*.70710678;s.colour=c;s.rough=.85;}      // on the slant: a straight weave reads as brick
        const double q=(a/1.9-std::floor(a/1.9)-.5)*1.9,line=soft(1.6-(.95-std::abs(q))/std::max(.02,.6*px));s.colour=s.colour*(1-.5*line*keep(1.,px)*(n.y<.8));
        if(n.y>.8){const double tread=soft(noise(p.x/6.5,p.z/6.5,91)*1.5-.25),wet=soft((noise(p.x/2.1,p.z/2.6,92)-.60)*4);s.colour=mix(s.colour,{.27,.215,.165},.42+.34*tread);s.colour=s.colour*(1-.40*wet);s.rough=.97-.22*wet;da*=.55;db*=.55;
            const bool runner=(m-first)/slots==7;      // only the sail town: a strip of canvas matting down the middle of its street
            if(runner){const double trod=soft((noise(p.x/2.3,p.z/2.3,88)-.34)*2.2),thin=soft((noise(p.x/.9,p.z/1.1,89)-.56)*7);s.colour=mix(P{.47,.41,.31},{.27,.225,.17},.70*trod)*(1+.16*grain(p.x,p.z,.05,5,px,id));s.colour=mix(s.colour,{.20,.15,.10},.85*thin);da*=.6;db*=.6;s.rough=.9;}
            else{      // mats of unequal width and length: each row has its own width, each mat its own end, age and dirt
            const double A=2.3,ea=p.x/A;const auto cut=[](double i,int j,int key){return i+.66*(rnd(int(i),j,key)-.5);};double i=std::floor(ea);if(ea<cut(i,3,87))i-=1;else if(ea>=cut(i+1,3,87))i+=1;const double x0=cut(i,3,87)*A,x1=cut(i+1,3,87)*A;
            const double B=2.4+4.2*rnd(int(i),7,86),eb=p.z/B+rnd(int(i),8,86);double j=std::floor(eb);if(eb<cut(j,int(i),85))j-=1;else if(eb>=cut(j+1,int(i),85))j+=1;const double z0=(cut(j,int(i),85)-rnd(int(i),8,86))*B,z1=(cut(j+1,int(i),85)-rnd(int(i),8,86))*B;
            const double ed=std::min({p.x-x0,x1-p.x,p.z-z0,z1-p.z}),k=rnd(int(i),int(j),93),age=rnd(int(i),int(j),92);if(k<.15){s.colour=mix(s.colour,k<.04?P{.30,.32,.33}:k<.09?P{.36,.25,.16}:P{.41,.36,.27},.85)*(1+.2*grain(p.x,p.z,.6,5,px,id));if(k<.04)s.rough=.5;da*=.2;db*=.2;}
            s.colour=s.colour*(.70+.30*(age-.5)*keep(A,px))*(1-.16*soft(1.5-ed/std::max(.02,.6*px))*keep(A,px));s.colour=mix(s.colour,{.12,.095,.07},.55*soft(1-ed/(.05+.22*noise(p.x/.8,p.z/.8,84)))*soft(noise(p.x/3.1,p.z/2.7,83)*2-.5)*keep(.3,px));}      // mats laid like slabs, one in eight replaced by sheet, boards or new mat
            const double soot=soft((noise(p.x/11,p.z/9,95)-.42)*2.6);s.colour=mix(s.colour,{.13,.105,.085},.42*soot);const double spill=soft((noise(p.x/.75,p.z/.9,96)-.60)*6)*keep(.7,px),drag=soft((noise(p.x/6,p.z/.30,97)-.54)*5)*soft((noise(p.x/14,p.z/14,98)-.40)*4)*keep(.3,px),bare=soft((noise(p.x/9,p.z/12,99)-.47)*3.5);s.colour=mix(s.colour,{.10,.075,.055},.66*spill);s.colour=mix(s.colour,{.15,.12,.09},.55*drag);s.colour=mix(s.colour,s.colour*1.45,.55*bare);da*=1-.6*bare;db*=1-.6*bare;s.rough-=.12*spill;}      // underfoot: trodden dark, with wear in long patches, no panels to read as squares
    }else if(!cloth&&(m-first)%slots==3){                                           // first wall: upright boards, each with its own length, tone and grain, open joints, two nails at every rail
        const double W=.19,i=std::floor(a/W),q=(a/W-i-.5)*W,e=W/2-std::abs(q),k=keep(W,px),L=2.6+1.5*rnd(int(i),21,id%997),o=L*rnd(int(i),22,id%997),j=std::floor((b+o)/L),bb=b+o-j*L,end=std::min(bb,L-bb);
        const double r=rnd(int(i),int(j),id%997+23)-.5;const unsigned g=unsigned(id%997+int(i)*7+int(j)*31);c=c*(1+.34*r*k);if(rnd(int(i),int(j),id%997+24)<.07)c=mix(c,{.50,.41,.30},.6*k);      // a board renewed, not yet painted
        const double ring=noise(a/.011+2.2*noise(a/.09,b/.7,g),b/.75,g+1),fine=noise(a/.0035,b/.16,g+2);c=c*(1+.26*(ring-.5)*keep(.02,px)+.12*(fine-.5)*keep(.007,px));
        const double bare=soft((noise(a/.05,b/.55,g+3)+.5*w.age-.78)*4);c=mix(c,{.45,.39,.31},.62*bare*keep(.10,px));const double foot=soft((noise(a/1.1,b/2.4,id+4)-.55)*3);c=c*(1-.15*foot);
        const double joint=std::max(soft(1.6-e/std::max(.0035,.6*px)),soft(1.4-end/std::max(.003,.6*px)));c=c*(1-.62*joint*k);const double nx=std::abs(std::abs(q)-.055),ny=std::abs(bb-L*.5-std::round((bb-L*.5)/.9)*.9);if(std::hypot(nx,ny)<.0045)c=mix(c,{.17,.13,.11},.8*keep(.009,px));
        if(e<.012)da+=(q>0?1:-1)*.55*(1-e/.012)*keep(.024,px);da+=.10*(ring-.5)*keep(.02,px);s.colour=c;s.rough=.74+.14*bare;
    }else if(!cloth&&(m-first)%slots==4){                                           // second wall: painted sheet, folded ribs, lapped edges with rivets, chalked paint, rust at the laps
        const double W=.92,H=2.05,i=std::floor(a/W),q=(a/W-i)*W,j=std::floor(b/H+.37*rnd(int(i),31,id%997)),bb=b+.37*rnd(int(i),31,id%997)*H-j*H,k=keep(W,px);const double r=rnd(int(i),int(j),id%997+32)-.5;c=c*(1+.20*r*k);if(rnd(int(i),int(j),id%997+33)<.06)c=mix(c,{.42,.43,.43},.7*k);
        const double t=a/.115-std::floor(a/.115)-.5,rib=std::clamp((std::abs(t)-.22)*9,-1.,1.);if(std::abs(t)>.11&&std::abs(t)<.33)da+=(t>0?-1:1)*.55*keep(.115,px);c=c*(1-.07*rib*keep(.115,px));      // rib and valley
        const double lap=std::min(q,bb),edge=soft(1.5-lap/std::max(.004,.6*px));c=c*(1-.45*edge*k);const double rv=std::hypot(std::abs(bb-.045),std::abs(q-std::floor(q/.115)*.115-.0575)),rs=std::hypot(std::abs(q-.03),std::abs(bb-std::floor(bb/.24)*.24-.12)),rivet=std::min(rv,rs);if(rivet<.008){c=c*(1+.25*keep(.016,px));}else if(rivet<.013)c=c*(1-.35*keep(.02,px));
        const double rust=soft((noise(q/.06,bb/.5+3*rnd(int(i),int(j),34),id+35)-.45-.9*std::min(lap,.4))*4)*(.35+.65*w.age);c=mix(c,{.30,.15,.075},.75*rust*keep(.12,px));const double run=soft((noise(a/.05,b/2.6,id+36)-.60)*3)*keep(.1,px);c=mix(c,{.38,.28,.20},.22*run);c=mix(c,mix(c*1.2,{.68,.66,.62},.5),.20*w.age*(.6+.8*noise(a/1.4,b/1.1,id+37)));
        s.colour=c;s.rough=.46+.34*rust;
    }else{
        const double W=1.55,i=std::floor(a/W+.13),q=(a/W+.13-i-.5)*W,e=W/2-std::abs(q),k=keep(W,px);const double H=3.4+1.3*rnd(int(i),3,id%997),j=std::floor(b/H+rnd(int(i),4,id%997));const double r=rnd(int(i),int(j),id%997+5)-.5;
        c=c*(1+((m-first)%slots>=3?.10:.17)*r*k+((m-first)%slots>=3?.06:.16)*grain(a,b,5.,8,px,id)+.05*(noise(a/.0016,b/.0016,7)-.5)*keep(.003,px));
        const double up=soft(.5+.6*n.y),sun_=w.age*(.10+.30*up)*(.85+.3*noise(a/7,b/7,id+3));c=mix(c,mix(c*1.25,{.74,.69,.60},.55),sun_);      // the light takes the colour out from above
        const double low=soft(-.15-n.y)*.36*(.8+.4*noise(a/2.7,b/9,id+4));c=mix(c,{.36,.25,.19},low*.55);const double run=soft((noise(a/.35,b/11,id+6)-.62)*3)*keep(.4,px)*(1-std::abs(n.y));c=c*(1-.09*run);
        const double lap=soft(1.5-e/std::max(.018,.6*px));c=c*(1-.26*lap*k);const double sew=std::abs(e-.028)<.0035&&std::sin(b*420)>.1?keep(.012,px):0;c=mix(c,{.62,.57,.48},.7*sew);
        if(rnd(int(i),int(j),id%991+8)<.05)c=mix(c,{.64,.58,.47},.45*k);                                 // a width renewed
        if(!wide){const auto slack=[&](double a_,double b_){return noise(a_/.40,b_/2.1,id+61)+.45*noise(a_/.16,b_/1.1,id+62)+.8*noise(a_/1.7,b_/.75,id+63);};const double kf=keep(.30,px);da+=.55*(slack(a+.05,b)-slack(a-.05,b))*kf;db+=.55*(slack(a,b+.05)-slack(a,b-.05))*kf;}      // slack folds along the fall of a roof or cover
        const double pull=std::exp(-e/.16);da+=k*(q>0?-1:1)*.10*pull+.05*std::sin(b*7.5+3*noise(a,b/2,id))*pull*keep(.5,px);db+=.06*std::sin(b*7.5+3*noise(a,b/2,id))*pull*keep(.5,px);da+=.05*(noise(a/.6,b/1.7,id+9)-.5)*keep(.8,px);
        if(wide&&!bag){                                                  // a kite as big as a street: panels 11 m wide in lots of dye, sewn double, patched, salt and soot run down from the battens
                const double A=11,B=17+6*rnd(int(std::floor(a/A)),41,id%997),i=std::floor(a/A),j=std::floor(b/B),q=(a/A-i-.5)*A,g=(b/B-j-.5)*B,ed=std::min(A/2-std::abs(q),B/2-std::abs(g));const double r=rnd(int(i),int(j),id%997+42)-.5;c=pale(tint(m))*(1+.42*r);
                const double pa=rnd(int(i),int(j),id%997+43);if(pa<.10&&std::abs(q)<3.6&&std::abs(g)<4.4)c=mix(c,pa<.05?P{.62,.55,.43}:c*.62,.75);const double sun=noise(a/42,b/36,id+44);c=mix(c,mix(c*1.2,{.72,.67,.58},.6),.50*sun);
                const double run=soft((noise(a/2.1,b/46,id+45)-.50)*3.2);c=mix(c,{.25,.20,.16},.46*run);c=c*(1+.16*grain(a,b,7.,7,px,id));const double seam=soft(1.5-ed/std::max(.16,.6*px))*keep(A,px);c=c*(1-.34*seam);
                da+=.34*(noise((a+.8)/4.6,b/21,id+46)-noise((a-.8)/4.6,b/21,id+46))*keep(4.,px);db+=.22*(noise(a/13,(b+.8)/5.2,id+47)-noise(a/13,(b-.8)/5.2,id+47))*keep(4.,px);const double T=clock;db+=.05*std::cos(b/9-T*.9+a/31);da+=.04*std::cos(a/11+T*.6);}
        if(bag){const Worn o=worn(p,ropesOf(m));c=pale(tint(m));c=mix(c,{.50,.43,.33},o.canvas)*o.lot;const int tr=(m-first)/slots;const double paint=sign(tr,std::atan2(p.x,p.z),p.y/p.size());if(paint>0){const double left=.80*(1-.45*soft((noise(a/13,b/30,84)-.52)*2.6))*(1-.5*soft((noise(a/1.1,b/2.3,85)-.60)*4)*keep(1.1,px));c=mix(c,tr==0?P{.40,.17,.07}:tr==3?P{.60,.33,.10}:P{.70,.66,.57},left);}      // old paint, flaking
            c={c.x*(1+o.warm),c.y,c.z*(1-o.warm)};c=mix(c,mix(c*1.25,{.72,.67,.58},.6),.62*o.fade);c=mix(c,{.23,.18,.145},.58*o.dirt);c=c*(1+.16*(grain(a,b,5.,8,px,id)-.0))*(1-.20*lap*k);
            if(o.stitch<1e8){const double hem=soft(1.5-std::abs(o.stitch-.28)/std::max(.05,.6*px))*keep(.8,px),thread=std::abs(o.stitch-.14)<.05&&std::sin((a+b)*9.)>0?keep(.5,px):0;c=c*(1-.34*hem);c=mix(c,{.66,.61,.52},.6*thread);}      // a repair: double hem and a thread on the slant
            const int nr_=ropesOf(m);const double gr_=gore(p,nr_),wg_=M_PI/nr_*std::hypot(p.x,p.z),near=std::abs(gr_-std::round(gr_))*wg_,taut=std::max(std::exp(-near/std::max(.5,.10*wg_)),soft((p.y/p.size()-.80)*6));      // taut: 1 at a rope and round the crown, 0 where the gas fills the cloth out
            {const double tape=soft(1.5-near/std::max(.30,.6*px))*keep(12.,px);c=mix(c,mix(c*1.15,{.66,.60,.51},.45),.55*tape);c=c*(1-.16*soft(1.5-std::abs(near-.50)/std::max(.05,.6*px))*keep(1.,px));}      // the gores: one sewn tape at each rope, pale, unbroken from pole to pole
            const double arc=std::atan2(p.x,p.z)*200;const auto fold=[&](double u_){return noise(u_/3.4,p.y/70,81)+.4*noise(u_/1.5,p.y/40,82);};da+=.62*(.16+.84*taut)*(fold(arc+.35)-fold(arc-.35))*keep(2.,px);db+=.26*std::exp(-near/std::max(.4,.08*wg_))*std::cos(2*M_PI*(p.y/1.35+1.6*noise(arc/7,p.y/9,88)))*keep(1.3,px);      // short creases run out from each rope; the middle of a gore is smooth
            const auto sag=[&](double y_){return noise(arc/9,y_/5.5,83);};db+=.42*(.30+.70*taut)*(sag(p.y+.6)-sag(p.y-.6))*keep(4.,px);
            const double T=clock,s1=p.y/19-T*.46+arc/57,s2=arc/14+T*.31+p.y/43;db+=.036*std::cos(s1)*(.6+.4*std::sin(T*.09+arc/90));da+=.034*std::cos(s2);}      // the skin breathes: swells of about 0.6 m run over it, one in 14 to 20 s. Only its slope, the outline stays
      // slack folds hang down between the bands
        s.colour=c;s.rough=.68;s.through=(m-first)%slots<3?pass:0;}
    s.metal=0;s.normal=(n+x*da+y*db).unit();return s;
}
// A closed cell: what enters through the whole skin is thrown about inside and leaves through every part of it, so the side away from the sun glows. Share of the sun's strength
// (a ball meets it with a quarter of its surface) and of the sky's, before the last passage, which is through().
inline constexpr double inSun=.25*pass/(1-back),inSky=pass/(1-back);
// The burners in the mouth of a cell light it from inside, day and night; by day one does not see it. They replace the heat the skin loses, ASSUMED 100 W/m2 of skin, and a sooty flame gives .4 lm/W: 40 lm for each m2.
// The flames stand in the lowest tenth of the cell; every place gets their direct light and what the skin throws about inside. They fire in turns, so the light swells and sinks a little, each cell by itself.
// p from the middle, half width R, half height H; result in the units of out.glow (cd/m2 * pi / 250).
inline P lantern(int m,P p,double R,double H,double own,double px){
    if((m-first)%slots>=3)return P{0,0,0};const P to=P{0,-.90*H,0}-p,in=P{p.x/(R*R),p.y/(H*H),p.z/(R*R)}.unit()*-1.;const double far=std::max(to.size(),.12*R),flux=40*std::min(1.,std::pow(34/R,.75)),up=(p.y+H)/(2*H),lit=(1.5*flux*R*R/(far*far+.10*R*R)*std::max(.15,in.dot(to*(1/to.size())))+.6*flux*back/(1-back))*(.05+.95*std::exp(-3.4*up*up-1.1*up));
    const double T=clock,fire=.80+.13*std::sin(T*.23+own*6.28)+.07*std::sin(T*.61+own*17.);const int n=ropesOf(m);const double g=gore(p,n),near=std::abs(g-std::round(g))*M_PI/n*std::hypot(p.x,p.z),tape=skin::soft(1.5-near/std::max(.30,.6*px))*skin::keep(12.,px);
    const P c=through(m);return P{c.x*1.38,c.y*.88,c.z*.36}*(lit*fire*veil(m,p)*(1-.80*tape)/250);}
}
