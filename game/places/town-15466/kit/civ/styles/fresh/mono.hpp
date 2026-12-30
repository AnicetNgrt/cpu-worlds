#pragma once
// MONOLITH: houses carried by mass. An inner house of thin walls stands in a shell of cast pieces, thick at the foot and leaning in; every opening is a GAP between two pieces that runs from the ground to the sky.
// Row for the engine: `mono 0 0 0 0 TYPE SEED`, TYPE 120..129. Frame: front to -z, x 0 = middle, y = 0 the ground, feet 0.6 m under it. The land is taken as level.
//   120 lying slab   121 walled forecourt   122 stepped mass   123 leaning tower   124 two slabs and a crack
//   125 heavy crown  126 fins               127 great arch     128 stair to the roof 129 wind tower
#include "neon.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
namespace civ::fresh {
struct Mono:Neon {
    using Neon::Neon;
    struct Slit {double c,w;int door=0;};                            // door 1: a doorway in it on the tier's lowest floor
    struct Tier {double x0,x1,z0,z1;int n;};                         // outer faces of the inner walls; n storeys
    double B=1.4,Tp=.6,all=8,h=3.7;int shellM=Concrete,innerM=Cast;int shutSides=0;bool fins=false,farOpen=true,skylight=true;double noTop0=0,noTop1=0;int cast=0;bool openHall=false,stairLit=false;      // cast: how the shell was made: 0 tall slabs of uneven height, 1 flat courses with a level top, 2 few large smooth faces
    struct Win {int dir;double c,w,y0,y1;};std::vector<Win> wins;      // deep single windows in the shell of the tier being built
          // shell thickness at the ground and at the top, height of the whole, storey; noTop: part of the front where one walks out over the shell
    // The dress of the house, with dice of its own: a coat of plaster (coatM, -1 none) above a foot of stone, the wood of its windows, shutters or cloths before them
    int ordered=-1;bool mayCoat=false;      // coatrow.py: coat by the plan of the town
    int coatM=-1,frameM=Timber,leafM=Timber;double foot_=1.;int before=0;Dice dress{1},panel_{1};bool upright_=true;int roofM_=Concrete;int layM=-1;bool coating=false;
    static int limeOf(double tone){      // landlimes.py: the shares of the coats, from the town's land
        static const std::array<double,6> part=[]{std::array<double,6> v{0.213,0.302,0.114,0.134,0.061,0.176};double all=0;for(double& x:v)all+=x=std::max(0.,x);for(double& x:v)x/=std::max(1e-9,all);return v;}();
        static const int coat[5]={White,Rose,Ochre,Sage,BlueLime};double u=tone;for(int i=0;i<5;++i){if(u<part[size_t(i)])return coat[i];u-=part[size_t(i)];}return u<part[5]/2?int(Plaster):int(Pale);
    }
    void dressUp(unsigned s,bool may){      // the coats are the engine's own lime renders; Lime itself is a cast stone there
        dress=Dice(s);panel_=Dice(s*7u+3u);const double k=dress.of(0,1),tone=dress.of(0,1);foot_=dress.of(.75,1.5);static constexpr double coated_=0.791;if(may&&k<coated_)coatM=limeOf(tone);mayCoat=may;if(may&&ordered>=0){static const int plan_[8]={-1,White,Rose,Ochre,Sage,BlueLime,Plaster,Pale};coatM=plan_[std::min(ordered,7)];}
        static const int wood_[6]={Timber,White,Bark,Timber,Sage,Dark};frameM=wood_[int(dress.of(0,5.999))];leafM=portalM==Ashlar?int(Timber):portalM;before=int(dress.of(0,3.999));if(coatM==White||coatM==Rose||coatM==Ochre||coatM==Sage||coatM==BlueLime){if(!before)before=1;if(coatM==BlueLime)leafM=White;if(coatM==White)leafM=Ceramic;else if(leafM==coatM)leafM=White;roofM_=coatM==White?int(White):int(Brick);}
    }
    double th(double y)const{return B-(B-Tp)*std::clamp(y/all,0.,1.);}
    void piece(int dir,const Tier& t,double a,double e,bool c0,bool c1,double y0,double y1,double off){
        const auto sec=[&](double y){const double k=th(y)+off;if(dir==0||dir==2){const double p=a-(c0?k:0),q=e+(c1?k:0),u=dir==0?t.z0-k:t.z1-.02,v=dir==0?t.z0+.02:t.z1+k;return Sec{(p+q)/2,(u+v)/2,(q-p)/2,(v-u)/2};}const double u=dir==3?t.x0-k:t.x1-.02,v=dir==3?t.x0+.02:t.x1+k;return Sec{(u+v)/2,(a+e)/2,(v-u)/2,(e-a)/2};};
        Sec A=sec(y0),C=sec(y1);A.cut=C.cut=.035;if(coating){b.loft(y0,y1,A,C,layM>=0?layM:y1>foot_+.01?coatM:shellM);return;}const int m_=mixed&&y0>0&&own_.odds(.13)?patchM:shellM;if(coatM<0)b.loft(y0,y1,A,C,m_);      // edges as they come out of the mould; now and then a piece that was cast again later
    }
    // What makes one house differ from the next: stone at the foot, another mix above, replaced pieces, a painted portal, cloth. own_: its own dice, so that the plan of the house stays as it was
    double overDoor=3.2;bool mixed=false;int footM=Concrete,upM=Concrete,patchM=Cast,portalM=Concrete,clothM=Wool;Dice own_{1};
    void shade(double x,double half,double y0,double z0,double y1,double z1,double belly){      // cloth between two bars, in strips along one hanging curve
        const int n=7;std::vector<P> p;for(int i=0;i<=n;++i){const double t=double(i)/n;p.push_back({x,y0+(y1-y0)*t-4*belly*t*(1-t),z0+(z1-z0)*t});}
        for(int i=0;i<n;++i){const P e=p[size_t(i)+1]-p[size_t(i)];bar((p[size_t(i)]+p[size_t(i)+1])*.5,{1,0,0},e,{half,e.size()/2+.006,.006},clothM);}bar(p.back()+P{0,-.085,0},{1,0,0},{0,1,0},{half,.085,.006},clothM);for(const P& q:{p.front(),p.back()})b.rod(q-P{half+.08,0,0},q+P{half+.08,0,0},.02,Dark);
    }
    bool outerGlass(int dir)const{return mixed&&!inHill&&!openHall&&!(dir==1&&(shutSides&2))&&!(dir==3&&(shutSides&1));}      // windowsIn() puts the glass of this side into the shell
    // One piece of the shell, left open where a deep window goes through it
    void around(int dir,const Tier& t,double a,double e,bool c0,bool c1,double y0,double y1,double off){
        if(e-a<.12||y1-y0<.12)return;for(const Win& q:wins){if(q.dir!=dir)continue;const double u=q.c-q.w/2,v=q.c+q.w/2;if(v<a+.01||u>e-.01||q.y1<y0+.01||q.y0>y1-.01)continue;const double ya=std::max(y0,q.y0),yb=std::min(y1,q.y1);
            around(dir,t,a,e,c0,c1,y0,ya-(ya>y0?.004:0),off);around(dir,t,a,e,c0,c1,yb+(yb<y1?.004:0),y1,off);around(dir,t,a,std::max(a,u),c0,false,ya,yb,off);around(dir,t,std::min(e,v),e,false,c1,ya,yb,off);return;}
        piece(dir,t,a,e,c0,c1,y0,y1,off);
    }
    // A plastered stretch of the shell: laid stone at the foot, a ledge on it, plaster in panels above, mortar behind the joints
    void coatWall(int dir,const Tier& t,double a,double e,bool c0,bool c1,double y0,double y1,double footOff,double off){
        coating=true;const int was=layM;double y=y0;if(y0<foot_-.2){layM=Ashlar;around(dir,t,a,e,c0,c1,y0,foot_,footOff);layM=Quarry;around(dir,t,a,e,c0,c1,foot_+.002,foot_+.14,footOff+.045);y=foot_+.142;}
        if(y1-y>.12){layM=shellM==Concrete?int(Cast):int(Concrete);around(dir,t,a+(c0?0:.012),e-(c1?0:.012),c0,c1,y,y1-.01,off-.024);layM=-1;const double keep_=foot_;foot_=-1e9;
            for(int row=0;y<y1-.05;++row){const double g=y1;const int many=1;const double lean=(row%2?.16:-.16)+panel_.of(-.06,.06);double u=a;
                for(int i=0;i<many;++i){const double v=i+1<many?a+(e-a)*(i+1+lean)/many:e;around(dir,t,u+(i?.006:0),v-(i+1<many?.006:0),c0&&!i,c1&&i+1==many,y,g-(g<y1?.013:0),off);u=v;}y=g;}
            foot_=keep_;}
        layM=was;coating=false;
    }
    // A cast balcony before a gap of the front: floor, three low walls, sometimes a cloth over the edge; water marks below its corners
    void balcony(const Tier& t,double c,double w,double y,double foot){
        const double z=t.z0-th(y)-.12,f=z-1.05,W=w/2+.36;b.box(c-w/2+.02,c+w/2-.02,y-.24,y-.02,z-.3,t.z0+.03,shellM);b.box(c-W,c+W,y-.30,y-.034,f,z+.16,shellM);b.box(c-W-.012,c+W+.012,y-.33,y+1.03,f-.13,f+.012,shellM);for(int e:{-1,1})b.box(c+e*(W-.07)-.082,c+e*(W-.07)+.082,y-.318,y+1.018,f,z+.17,shellM);
        const double k=own_.of(0,1),l=own_.of(.45,.8),u=own_.of(-W+.45,W-.45);if(k<.65){const double a=std::max(c-W+.03,c+u-l/2),e=std::min(c+W-.03,c+u+l/2),down=own_.of(.35,.8);b.box(a,e,y+1.034-down,y+1.037,f-.152,f-.136,clothM);b.box(a+.002,e-.002,y+1.026,y+1.046,f-.155,f+.10,clothM);}
        for(int e:{-1,1}){const double len=own_.of(.9,2.2),much=own_.of(.6,.9);if(y-.5-len>foot)drips(c+e*(W-.12),y-.36,t.z0-th(y-1.),.07,len,much);}
    }
    // The shell of one side between ua and ub, open at the slits. rag: how much the tops may differ
    virtual void shell(int dir,const Tier& t,double ua,double ub,double y0,double y1,std::vector<Slit> s,double rag){
        const bool fr=dir==0||dir==2;const double U0=fr?t.x0:t.z0,U1=fr?t.x1:t.z1;std::sort(s.begin(),s.end(),[](const Slit& a,const Slit& c){return a.c<c.c;});std::vector<std::array<double,2>> run_;double at=ua;for(const Slit& q:s){if(q.c-q.w/2>at+.2)run_.push_back({at,q.c-q.w/2});at=std::max(at,q.c+q.w/2);}if(ub>at+.2)run_.push_back({at,ub});
        for(const auto& r:run_){const double wide_=cast==1?d.of(5.5,9.):cast==2?d.of(7.,12.):d.of(3.4,4.8);const int n=std::max(1,int(std::ceil((r[1]-r[0])/wide_)));std::vector<double> cut{r[0]};for(int i=1;i<n;++i)cut.push_back(r[0]+(r[1]-r[0])*(i+d.of(-.16,.16))/n);cut.push_back(r[1]);
            for(int i=0;i<n;++i){const double a=cut[size_t(i)]+(i?.003:0),e=cut[size_t(i)+1]-(i+1<n?.003:0),own=d.of(0,.09);const bool c0=fr&&a<U0+.001,c1=fr&&e>U1-.001;const double high_=d.of(0,2.999),top=y1+(rag>0?rag*(cast?.5:std::floor(high_)/2):0);double y=y0;int lift_=0;
                while(y<top-.05){double g=y+(cast==1?d.of(.95,1.6):cast==2?d.of(4.5,7.5):d.of(2.5,4.4));if(top-g<(cast==1?.6:1.3))g=top;const double off=(cast?.03:own)+(lift_++%2?(cast==1?.05:cast?.0:.075):0)+d.of(-.018,.018);around(dir,t,a,e,c0,c1,y,g-(g<top?.012:0),std::max(0.,off));y=g;}
                if(fins&&dir==0&&y0<0){const double c=(a+e)/2,w=d.of(.20,.28),D=d.of(1.5,2.),z=t.z0-th(0)-own+.1;b.loft(-.6,y1+.9,{c,z-D/2,w,D/2+.1},{c,t.z0-th(y1)-.06,w*.8,.22},shellM);}}
            if(mixed&&coatM<0&&!fins){const bool c0=fr&&r[0]<U0+.001,c1=fr&&r[1]>U1-.001;coating=true;const int was=shellM;shellM=shellM==Concrete?int(Cast):int(Concrete);const double keep_=foot_;foot_=1e9;around(dir,t,r[0]+(c0?0:.015),r[1]-(c1?0:.015),c0,c1,y0,y1-.02,-.018);foot_=keep_;shellM=was;coating=false;}
            if(coatM>=0)coatWall(dir,t,r[0],r[1],fr&&r[0]<U0+.001,fr&&r[1]>U1-.001,y0,y1,.18,.155);}
    }
    // Where rain runs off: a point of the wall, the way it faces, half the width, how far down, how much. The street writes them as lines `wet`
    struct Run {P at,n;double half,len,much;};std::vector<Run> runs;
    void drips(double x,double y,double z,double half,double len,double much){const P p=out({x,y,z}),q=out({x,y,z-1});runs.push_back({p,q-p,half,len,much});}
    // stones with a groove that throw the water of the roof clear of the wall, and what still runs down below them
    template<class Face,class Free> void outlets(double u0,double u1,double top,const Face& face,const Free& free){
        int n=0;for(double u=u0+own_.of(.8,1.8);u<u1-.6&&n<3;u+=.4){if(!free(u))continue;const double y=top-.42,z=face(y),o=own_.of(.26,.40);for(int e:{-1,1})b.box(u+e*.085-.035,u+e*.085+.035,y,y+.17,z-o,z+.25,Quarry);b.box(u-.12,u+.12,y-.08,y+.012,z-o,z+.25,Quarry);drips(u,y-.06,face(y-1.2),.09,std::min(top-.6,own_.of(2.6,5.4)),own_.of(.6,.95));++n;u+=own_.of(2.2,4.);}
        own_.of(0,1);own_.of(0,1);      // no wide run-off from the coping: tops differ in height, it began in the middle of a wall
    }
    // Painted leaves folded back beside a deep window, rain marks from both ends of its sill; soot over the door of a hall. In the frame of a front
    void winLife(const Tier& t,const std::vector<Win>& W,const std::vector<Slit>& s,bool foot){
        Dice e=own_;own_.of(0,1);const auto z=[&](double y){return t.z0-th(y)-.21;};
        for(const Win& q:W){if(e.odds(.7))for(int k:{-1,1}){const double w=q.w/2-.02,x=q.c+k*(q.w/2+.05+w/2);bool free=x-w/2>t.x0+.1&&x+w/2<t.x1-.1;for(const Slit& a:s)free&=std::abs(a.c-x)>a.w/2+w/2+.06;for(const Win& a:W)free&=&a==&q||a.y0>q.y1||a.y1<q.y0||std::abs(a.c-x)>a.w/2+w/2+.06;if(!free)continue;
                const auto sec=[&](double y,double o){return Sec{x,z(y)+.05-o,w/2,.055};};b.loft(q.y0+.02,q.y1-.02,sec(q.y0,0),sec(q.y1,0),portalM);for(double v:{q.y0+.16,q.y1-.26}){const auto rail=[&](double g){return Sec{x,z(g)+.028,w/2-.05,.055};};b.loft(v,v+.09,rail(v),rail(v+.09),portalM);}}
            for(int k:{-1,1}){const double l=e.of(.7,2.);if(q.y0-l>.3)drips(q.c+k*(q.w/2-.06),q.y0-.02,t.z0-th(q.y0-1.),e.of(.05,.08),l,e.of(.6,.95));}}
        if(foot&&openHall)for(const Slit& q:s)if(q.door)for(int i=0;i<9;++i){const double x=q.c+(i-4)*.21+e.of(-.05,.05),y=3.34+e.of(.5,1.)+(1.6-.32*std::abs(i-4));drips(x,y,t.z0-th(y),e.of(.07,.10),y-3.32,e.of(.75,1.));}
    }
    // The windows in the gaps of one tier: at every floor a parapet with a sill, a frame at the face of the wall, and what the household hangs before it. yt: the tier's lowest floor, top: where its shell ends
    void windowsIn(const Tier& t,const std::array<std::vector<Slit>,4>& s,double yt,double top,double S_,int bDir,int bAt,double bC,bool ground){
        for(int dir=0;dir<4;++dir){if((dir==1&&(shutSides&2))||(dir==3&&(shutSides&1)))continue;const double sign=dir==0||dir==1?1.:-1.;In f(b,dir==0?P{0,0,t.z0}:dir==2?P{0,0,t.z1}:P{dir==1?t.x1:t.x0,0,0},dir==0?0.:dir==2?M_PI:dir==1?-M_PI/2:M_PI/2);
            const double e0=dir==0?t.x0:dir==2?-t.x1:dir==1?t.z0:-t.z1,e1=dir==0?t.x1:dir==2?-t.x0:dir==1?t.z1:-t.z0;
            const auto plate=[&](double u,double half,double y0,double y1,double out0,double thick,int m){if(y1-y0<.03||half<.02)return;Sec A{u,-th(y0)-out0+thick/2,half,thick/2},C{u,-th(y1)-out0+thick/2,half,thick/2};b.loft(y0,y1,A,C,m);};      // out0: how far its face stands before the bare wall line
            // a frame with clear glass in it; the opening is listed here, a little lower than the glass is high, so that a curtain ends above the sill
            const auto glazed=[&](double u,double w,double a,double z){if(w<.2||z-a<.25)return;const double bar_=.036;for(int k:{-1,1})plate(u+k*(w/2-bar_),bar_,a,z,-.02,.09,frameM);plate(u,w/2-2*bar_,a,a+.07,-.02,.09,frameM);plate(u,w/2-2*bar_,z-.07,z,-.02,.09,frameM);const int n=w>1.7?3:w>.75?2:1;for(int k=1;k<n;++k)plate(u-w/2+w*k/n,.022,a+.07,z-.07,-.03,.06,frameM);if(z-a>1.5)plate(u,w/2-2*bar_,z-.62,z-.57,-.03,.06,frameM);
                const double m=(a+z)/2;const P v{0,z-a-.08,th(a+.04)-th(z-.04)};const P at{u,m,-th(m)+.062};bar(at,{1,0,0},v,{w/2-.05,v.size()/2,.007},Pane);open.push_back({out(at+P{0,.04,0}),b.turn({0,0,-1}),w-.16,z-a-.14});};
            for(const Win& q:wins)if(q.dir==dir&&q.y0>yt&&q.y1<yt+h*t.n){const double u=sign*q.c;plate(u,q.w/2+.06,q.y0-.03,q.y0+.045,.22,.42,Quarry);glazed(u,q.w-.01,q.y0+.045,q.y1-.005);}
            for(const Slit& q:s[size_t(dir)]){const double u=sign*q.c,w=q.w,half=w/2+.03;const int wall_=coatM>=0?coatM:shellM;double from=q.door?yt+(ground?overDoor:2.5):ground?.60:yt-.03;
                for(int i=q.door?1:0;i<t.n;++i){const double floor_=yt+h*i,sill=floor_+.72,head=floor_+h-S_-.42;if(dir==bDir&&i==bAt&&q.c==bC){plate(u,half,from,floor_-.34,-.13,.12,wall_);from=head;continue;}
                    plate(u,half,from,sill,-.13,.12,wall_);from=head;plate(u,w/2+.07,sill-.01,sill+.07,.23,.50,Quarry);
                    const double a=sill+.07,z=head-.01;glazed(u,w,a,z);
                    const bool leaves_=before==1||(before==3&&dress.odds(.5)),cloth_=!leaves_&&before>=2&&dress.odds(.6);const double lw=std::clamp(w/2,.32,.60);
                    if(leaves_)for(int k:{-1,1}){const double x=u+k*(w/2+.05+lw/2);bool free=x-lw/2>e0+.1&&x+lw/2<e1-.1;for(const Slit& o:s[size_t(dir)])if(&o!=&q)free&=std::abs(sign*o.c-x)>(o.door?1.3:o.w/2)+lw/2+.08;for(const Win& o:wins)if(o.dir==dir&&o.y0<z&&o.y1>a)free&=std::abs(sign*o.c-x)>o.w/2+lw/2+.08;if(!free)continue;
                        plate(x,lw/2,a,z,.225,.05,leafM);for(double v:{a+.18,z-.28})plate(x,lw/2-.04,v,v+.09,.247,.05,leafM);}
                    else if(cloth_&&z-a>1.2){const double y0=z+.05,y1=z-.38,f0=-th(y0)-.19,f1=-th(y1)-.80;shade(u,w/2+.12,y0,f0,y1,f1,.03);for(int k:{-1,1})b.rod({u+k*(w/2+.12),y1-.02,-th(y1-.02)-.10},{u+k*(w/2+.12),y1,f1},.013,Dark);}
                    if(dress.odds(.45))for(int k:{-1,1})if(sill-.2-(ground?.3:yt)>.5)drips(u+k*(w/2+.02),sill-.02,-th(sill-1.),.06,std::min(sill-(ground?.3:yt),dress.of(.6,1.7)),dress.of(.5,.85));}
                plate(u,half,from,top,-.13,.12,wall_);}}
    }
    // Two painted leaves folded back beside the portal, and a low bank of stone along the wall with what the household keeps outside. Only where the wall is free; the bank reaches into the ground, so a sloping street does not matter
    void atDoor(const Tier& t,const std::vector<Slit>& front,const Slit& door){
        const auto face=[&](double y){return t.z0-th(y)-.20;};const auto free_=[&](double x,double half){if(x-half<t.x0-.2||x+half>t.x1+.2)return false;for(const Slit& q:front)if(&q!=&door&&std::abs(x-q.c)<(q.door?1.3:q.w/2+.06)+half)return false;return true;};
        const auto skin=[&](double x,double half,double y0,double y1,double o,int m){b.loft(y0,y1,{x,face(y0)-o/2+.02,half,o/2+.02},{x,face(y1)-o/2+.02,half,o/2+.02},m);};
        for(int e:{-1,1}){const double x=door.c+e*(1.02+.05+.36);if(!free_(x,.37)){const double a=door.c+e*.722,z0=face(0)-.28,z1=z0+.72;b.box(a-.026,a+.026,.16,2.36,z0,z1,leafM);for(double y:{.34,1.24,2.06})b.box(a-.040,a+.040,y,y+.11,z0+.05,z1-.05,leafM);continue;}      /* no room outside: it stands open inside the portal */
            skin(x,.36,.16,2.36,.055,leafM);for(double y:{.34,1.24,2.06})skin(x,.32,y,y+.11,.080,leafM);b.rod({x-e*.27,1.12,face(1.12)-.12},{x-e*.27,1.30,face(1.3)-.12},.013,Dark);}
        if(!dress.odds(.72))return;const double half=dress.of(.55,1.05),side=dress.odds(.5)?1:-1;double x=1e9;for(double e:{side,-side})for(double u=1.86+half;u<5.5&&x>1e8;u+=.2)if(free_(door.c+e*u,half))x=door.c+e*u;if(x>1e8)return;
        const double f=t.z0-th(0)-.17,top=dress.of(.38,.46);b.box(x-half,x+half,-.6,top,f-.38,f+.1,footM);b.box(x-half-.03,x+half+.03,top-.01,top+.06,f-.42,f+.1,Quarry);
        const double y=top+.06;double u=x-half+.06;const int many=1+int(dress.of(0,2.999));for(int i=0;i<many&&u<x+half-.3;++i){const int k=int(dress.of(0,3.999));const double r=dress.of(.11,.16),c=u+r,z=f-.20;
            if(k<2){b.loft(y-.01,y+r*1.7,{c,z,r*.72,r*.72},{c,z,r,r},k?int(Clay):int(Brick));b.box(c-r*.8,c+r*.8,y+r*1.2,y+r*1.72,z-r*.8,z+r*.8,Earth);bed({c,y+r*1.72,z},r*.7,r*.7,.2,false);}
            else if(k==2){b.drum(c,z,y-.01,y+r*2.6,r,r,Clay);b.drum(c,z,y+r*2.6-.01,y+r*3.1,r*.55,r*.62,Clay);}
            else{b.box(c-r,c+r,y-.01,y+r*1.5,z-r*.8,z+r*.8,Timber);for(double q:{.2,.75})b.box(c-r-.008,c+r+.008,y+r*q,y+r*q+.045,z-r*.8-.008,z+r*.8+.008,Bark);}
            u+=2*r+dress.of(.05,.3);}
    }
    // What use leaves on the big faces of the lowest tier: a portal at the street door, lamps in the gaps, rain pipes that follow the leaning wall. Carvers have none of it.
    virtual void traces(const Tier& t,const std::vector<Slit>& front,double top){
        const int m=mixed?portalM:shellM==Cast?Concrete:Cast;const auto face=[&](double y){return t.z0-th(y)-.185;};const auto free_=[&](double x){for(const Slit& q:front)if(std::abs(x-q.c)<(q.door?1.55:q.w/2+.42))return false;return true;};
        if(!fins)for(const Slit& q:front){if(q.door){const double z=face(0),in_=t.z0-th(0)+.42;for(int e:{-1,1})b.box(q.c+(e<0?-1.02:.755),q.c+(e<0?-.755:1.02),-.6,2.86,z-.36,in_,m);b.box(q.c-1.24,q.c+1.24,2.85,3.30,z-.86,in_+.10,m);hang.push_back({out({q.c,2.42,z-.42}),.41});if(mixed)atDoor(t,front,q);}
            else if(q.w>=.8){if(mixed){const double z=face(3.2)-.34;b.rod({q.c,3.22,z},{q.c,3.22,face(3.2)+.36},.018,Dark);hang.push_back({out({q.c,2.80,z}),.41});}else{const double z=t.z0-th(3.4)*.62;b.box(q.c-q.w/2-.06,q.c+q.w/2+.06,3.34,3.42,z-.04,z+.04,Dark);hang.push_back({out({q.c,2.86,z}),.46});}if(mixed&&own_.odds(.6)){const double f=face(3.5)-.02,o=own_.of(.65,.8),w=q.w/2+.22;shade(q.c,w,3.56,f,3.12,f-o,.03);for(int e:{-1,1}){b.rod({q.c+e*w,3.56,f+.30},{q.c+e*w,3.56,f-.02},.016,Dark);b.rod({q.c+e*w,3.56,f},{q.c+e*w,3.13,f-o},.014,Dark);}}}}
        if(mixed&&!fins){Dice e=panel_;for(const Slit& q:front)if(q.door){const int first=e.odds(.5)?1:-1;for(int k:{first,-first}){const double x=q.c+k*e.of(1.85,2.15);bool room=x>t.x0+.45&&x<t.x1-.45;for(double d_:{-.32,0.,.32})room&=free_(x+d_);if(!room)continue;      // wallmarks.py
                static const int lid_[4]={Dark,Olive,Rust,Quarry};const int lid=lid_[int(e.of(0,3.999))];const double w=e.of(.15,.21),y0=e.of(1.02,1.22),y1=y0+e.of(.46,.62),z=std::min(face(y0),face(y1));
                b.box(x-w,x+w,y0,y1,z-.13,z+.24,Quarry);b.box(x-w+.025,x+w-.025,y0+.025,y1-.025,z-.142,z-.12,lid);b.box(x+w-.07,x+w-.05,(y0+y1)/2-.03,(y0+y1)/2+.03,z-.156,z-.14,Bone);
                const double u=x-w*.5,up=top-.35;if(up>y1+.8){b.rod({u,y1-.02,face(y1)-.03},{u,up,face(up)-.03},.014,Dark);b.rod({u,up,face(up)-.03},{u,up,face(up)+.22},.014,Dark);for(double y=y1+.45;y<up;y+=1.25)b.box(u-.032,u+.032,y,y+.03,face(y)-.046,face(y)+.16,Dark);}
                const double s=y1+.30,h_=.17,f=std::min(face(s),face(s+h_));b.box(x+.02,x+.28,s,s+h_,f-.022,f+.20,portalM);b.box(x+.035,x+.265,s+.015,s+h_-.015,f-.029,f-.012,Ceramic);
                break;}}}
        if(fins)return;int n=0;const double from=hand>0?t.x0:t.x1,W=t.x1-t.x0;for(double u=.55;u<W-.4&&n<2;u+=.35){const double x=from+(hand>0?u:-u);if(!free_(x))continue;const double r=n?.032:.058,y0=n?2.2:.12,y1=top-.25,o=r+.045;if(y1-y0<2.6)break;const int k=n?Dark:Rust;b.rod({x,y0,face(y0)-o},{x,y1,face(y1)-o},r,k);if(!n)b.rod({x,y1,face(y1)-o},{x,y1+.02,t.z0-.05},r,k);for(double y=y0+.5;y<y1;y+=1.7){b.rod({x,y,face(y)-o},{x,y+.05,face(y+.05)-o},r+.016,Dark);b.box(x-.02,x+.02,y,y+.045,face(y)-o,face(y)+.20,Dark);}++n;u+=.5;}
        if(mixed)outlets(t.x0+.3,t.x1-.3,top,[&](double y){return t.z0-th(y);},free_);
    }
    // What use leaves on a side wall: a course of worn stones at the foot, a slab set in later, climbing irons, a pipe into a butt, a niche with a shelf. Nothing stands out more than 40 cm, the lanes between the houses stay open.
    void sideLife(const Tier& t,const std::vector<Slit>& gaps,double top,int dir){
        Dice e=own_;own_.of(0,1);const bool right=dir==1,rear=dir==2;const double U0=rear?-t.x1:right?t.z0:-t.z1,U1=rear?-t.x0:right?t.z1:-t.z0;In f(b,rear?P{0,0,t.z1}:P{right?t.x1:t.x0,0,0},rear?M_PI:right?-M_PI/2:M_PI/2);std::vector<std::array<double,2>> used;for(const Slit& q:gaps){const double c=right?q.c:-q.c,k=q.door?1.35:q.w/2+.12;used.push_back({c-k,c+k});}if(rear){used.push_back({U0,U0+1.3});used.push_back({U1-1.3,U1});}
        const auto face=[&](double y){return -th(y)-.185;};const auto place=[&](double w)->double{for(int i=0;i<14;++i){const double u=e.of(U0+.25+w/2,U1-.25-w/2);bool free=true;for(const auto& q:used)free&=u+w/2<q[0]||u-w/2>q[1];if(free){used.push_back({u-w/2-.15,u+w/2+.15});return u;}}return 1e9;};
        const auto skin=[&](double u,double w,double y0,double y1,double proud,int m){Sec A{u,(face(y0)-proud-th(y0)+.10)/2,w/2,(-th(y0)+.10-face(y0)+proud)/2},Z{u,(face(y1)-proud-th(y1)+.10)/2,w/2,(-th(y1)+.10-face(y1)+proud)/2};A.cut=Z.cut=.02;b.loft(y0,y1,A,Z,m);};
        for(double u=U0+.1;u<U1-.3;){const double w=std::min(e.of(.45,.95),U1-.1-u),h_=e.of(.28,.62);bool free=true;for(const auto& q:used)free&=u+w<q[0]+.1||u>q[1]-.1;if(free&&e.odds(.82))skin(u+w/2,w-.02,-.6,h_,e.of(.02,.09),Quarry);u+=w;}      // stones at the foot, some gone
        for(int i=0;i<2;++i)if(e.odds(.7)){const double w=e.of(.9,1.7),h_=e.of(.8,1.5),y0=e.of(.9,std::max(1.,top-h_-.6)),u=place(w);if(u<1e8)skin(u,w,y0,y0+h_,.025,patchM);}
        if(!rear&&top>4.2&&e.odds(.2)){const double u=place(.5);if(u<1e8){const double y1=top-.12;for(int k:{-1,1}){b.rod({u+k*.21,.35,face(.35)-.16},{u+k*.21,y1,face(y1)-.16},.028,Rust);for(double y=.7;y<y1;y+=1.9)b.rod({u+k*.21,y,face(y)-.16},{u+k*.21,y,face(y)+.22},.022,Rust);}for(double y=.55;y<y1-.05;y+=.33)b.rod({u-.21,y,face(y)-.16},{u+.21,y,face(y)-.16},.018,Rust);}}      // a ladder of two rails: single irons looked like scribbles from a distance
        if(!rear){const double u=place(.8);if(u<1e8){const double o=.10;b.rod({u,.86,face(.86)-o},{u,top-.2,face(top-.2)-o},.05,Rust);b.rod({u,top-.2,face(top-.2)-o},{u,top-.2,face(top-.2)+.3},.05,Rust);for(double y=1.5;y<top-.4;y+=1.6){b.rod({u,y,face(y)-o},{u,y+.05,face(y+.05)-o},.066,Dark);b.box(u-.02,u+.02,y,y+.045,face(y)-o,face(y)+.2,Dark);}
            const double z=face(0)-.20;b.drum(u,z+.02,-.3,.80,.19,.19,Timber);for(double y:{.14,.60})b.drum(u,z+.02,y,y+.035,.20,.20,Rust);}}
        if(e.odds(.65)){const double u=place(1.);if(u<1e8){const double z=face(1.2);for(int k:{-1,1})b.box(u+k*.40-.07,u+k*.40+.07,.85,1.80,z-.20,z+.25,portalM);b.box(u-.55,u+.55,1.79,1.95,z-.27,z+.25,portalM);b.box(u-.47,u+.47,.76,.86,z-.25,z+.25,Quarry);const double r=e.of(.07,.10);b.drum(u-.12,z-.08,.85,.85+r*2.4,r,r,Clay);b.drum(u+.14,z-.06,.85,.96,.06,.06,Bone);}}
    }
    // A line with washing across a yard, between two posts
    void washing(double x0,double x1,double z,double high,double foot=.3){
        for(double x:{x0,x1})b.box(x-.04,x+.04,-foot,high+.06,z-.04,z+.04,Timber);const int n=6;std::vector<P> p;for(int i=0;i<=n;++i){const double k=double(i)/n;p.push_back({x0+(x1-x0)*k,high-.32*k*(1-k),z});}for(int i=0;i<n;++i)b.rod(p[size_t(i)],p[size_t(i)+1],.006,Dark);
        static const int cl_[5]={Wool,Indigo,Olive,Wool,Saffron};for(double x=x0+.3;x<x1-.5;){const double w=own_.of(.35,.8),l=own_.of(.45,1.05),k=(x+w/2-x0)/(x1-x0),y=high-.32*k*(1-k);bar({x+w/2,y-l/2,z},{1,0,0},{0,1,0},{w/2,l/2,.006},cl_[int(own_.of(0,4.999))]);x+=w+own_.of(.06,.4);}
    }
    bool stepsUp=false,inHill=false;virtual void behind(const Tier&,double){}      // inHill: rock stands behind the house, its rear door leads into a chamber
    // A stair as heavy as the house, along the wall that has no gaps: from the ground up to the front terrace (z a..e is the opening in its low wall)
    void massStair(const Tier& t,double a,double e,double y){
        const double X=hand>0?t.x1:t.x0,top=y-.014,w=th(0)+1.42,go=.29;const int n=int(std::ceil(top/.185));const double r=top/n;const auto put=[&](double u,double v,double lo,double hi,double z0,double z1,int m){const double p=X+hand*u,q=X+hand*v;b.box(std::min(p,q),std::max(p,q),lo,hi,z0,z1,m);};
        put(.02,w,-.6,top,a-.02,e+.02,shellM);put(.30,w+.26,-.62,y+1.02,a-.28,a-.015,shellM);put(w-.02,w+.262,-.61,y+1.02,a-.02,e+.02,shellM);
        for(int i=0;i<n-1;++i)put(.30,w-.006*(i%2),-.6-.01*(i%2),top-r*(i+1),e+go*i-.01,e+go*(i+1)+.012,shellM);
        for(int i=0;i<n-1;i+=4){const int k=std::min(i+4,n-1);put(w-.022,w+.25-.012*(i/4%2),-.63,top-r*(i+1)+.98,e+go*i+.021,e+go*k+.03,shellM);}
    }
    // Everything of one house: tiers from the bottom up, each with its slits.
    void mono(std::vector<Tier> L,bool roofWalk=false,int front=1){      // front: 1 the door to the street is in the front
        Own own(*this);const bool deck=roofWalk||outStair;const double S_=.30;int N=0;for(const Tier& t:L)N+=t.n;all=.15+h*N;if(upright_||coatM>=0)Tp=std::max(Tp,B-.0349*all);const double len=run(h);const Tier& up_=L.back();const double wallX=hand>0?L[0].x1:L[0].x0,sx=wallX-hand*(T+.56),in=sx-hand*.55;double zmax=-1e9;for(const Tier& t:L)zmax=std::max(zmax,t.z0);const double zs=std::min(zmax+T+1.35,up_.z1-T-len-.95);
        double y=.15;int k=0;
        for(size_t j=0;j<L.size();++j){if(mixed)shellM=j?upM:footM;const Tier& t=L[j];const double yt=y,far=hand>0?t.x0+T:t.x1-T,span=std::abs(in-far),lo=std::min(in,far),hi=std::max(in,far);const bool wide=span>7.2;const double xm=(in+far)/2+hand*d.of(-.5,.5),zp=std::clamp((t.z0+t.z1)/2+d.of(-.4,.6),std::max(zs+1.3,t.z0+3.2),std::max(zs+1.4,t.z1-3.2));const Tier* un=j?&L[j-1]:nullptr;const Tier* ov=j+1<L.size()?&L[j+1]:nullptr;
            // where the gaps are: at least one for every room; they stay in line through all storeys of the tier
            std::array<std::vector<Slit>,4> s;const bool out_=j&&t.z0-un->z0>2.2;for(int dir:{0,2}){std::vector<std::array<double,2>> r;if(wide){r.push_back({lo,hand>0?xm:xm});r.push_back({xm,hi});}else r.push_back({lo,hi});
                for(size_t i=0;i<r.size();++i){double a=r[i][0]+.35,e=r[i][1]-.35;const bool near=wide?(hand>0?i==1:i==0):true;const bool door=near&&((dir==0&&((!j&&front)||out_))||(dir==2&&!j));if(dir==2&&!near&&outStair)(hand>0?a:e)+=hand*1.25;if(door){const double c=wide?(a+e)/2-hand*.2:hand>0?a+.75:e-.75;if(dir==2)rearX=c;s[size_t(dir)].push_back({c,1.5,1});if(e-a>4.4){const double q=hand>0?std::min(e-.6,c+2.4):std::max(a+.6,c-2.4);if(std::abs(q-c)>1.7)s[size_t(dir)].push_back({q,d.of(1.,1.5)});}continue;}
                    const double w=fins&&dir==0?std::min(2.2,e-a):std::min(d.of(1.1,2.2),e-a);if(e-a>5&&d.odds(.6)){const double m=(a+e)/2;s[size_t(dir)].push_back({m-d.of(.9,1.2),w*.7});s[size_t(dir)].push_back({m+d.of(.9,1.2),w*.7});}else s[size_t(dir)].push_back({(a+e)/2+d.of(-.5,.5)*(e-a-w),w});}}
            if(farOpen){const int q=hand>0?3:1;s[size_t(q)].push_back({(t.z0+zp)/2+d.of(-.4,.4),d.of(.8,1.3)});s[size_t(q)].push_back({(zp+t.z1)/2+d.of(-.4,.4),d.of(.55,.9)});
                if(mixed){auto& v=s[size_t(q)];const size_t n=v.size();for(size_t i=n-2;i<n;++i){const double wide_=std::min(1.55,(i+2==n?zp-t.z0-T:t.z1-T-zp)-1.6);v[i].w=std::max(v[i].w,wide_);const double lo_=i+2==n?t.z0+T+.3:zp+.4,hi_=i+2==n?zp-.4:t.z1-T-.3;const Slit at_=v[i];const double left=at_.c-at_.w/2-lo_,right=hi_-at_.c-at_.w/2;const bool l=left>right;const double free=l?left:right;if(free<1.9)continue;const double w=std::min(own_.of(.8,1.25),free-1.0);v.push_back({l?lo_+(free-.9)/2:hi_-(free-.9)/2,w});}}}      // a second gap where a room has the wall for it
            if(gables&&!(shutSides&(hand>0?2:1))&&!(stepsUp&&!j)){auto& q=s[size_t(hand>0?1:3)];q.push_back({zs+len*.55,.62});const double a=zs+len+.35,e=t.z1-T-.25;if(e-a>.8)q.push_back({(a+e)/2,mixed?std::min(1.5,e-a-.1):std::min(.8,e-a-.1)});if(mixed){const double a_=t.z0+T+.35,e_=zs-.45;if(e_-a_>.75)q.push_back({(a_+e_)/2,std::min(1.3,e_-a_)});}}      // light on the stair
            if(inHill){std::vector<Slit> v;if(!j)for(const Slit& q:s[2])if(q.door)v.push_back({q.c,q.w,2});s[2]=v;}
            for(auto& v:s){std::sort(v.begin(),v.end(),[](const Slit& a,const Slit& c){return a.c<c.c;});for(size_t i=1;i<v.size();){Slit& a=v[i-1];const Slit& e=v[i];const double gap=e.c-e.w/2-a.c-a.w/2;if(gap>=.7){++i;continue;}
                if(a.door||e.door){Slit& w_=a.door?v[i]:v[i-1];const double cut=.7-gap;if(w_.w-cut>=.6){w_.c+=(a.door?.5:-.5)*cut;w_.w-=cut;++i;}else v.erase(v.begin()+long(a.door?i:i-1));continue;}      // beside a door the window gives way
                const double u0=a.c-a.w/2,u1=std::max(a.c+a.w/2,e.c+e.w/2),w_=std::min(u1-u0,2.2),c_=(u0+u1)/2;a.c=c_;a.w=w_;v.erase(v.begin()+long(i));}}
            wins.clear();int bDir=-1,bAt=0;double bC=0;if(mixed&&!inHill){std::vector<std::array<double,2>> r;if(wide&&!openHall){r.push_back({lo,xm});r.push_back({xm,hi});}else r.push_back({lo,hi});
                for(int i=0;i<t.n;++i)for(int dir:{0,2}){if((fins&&dir==0)||(outStair&&dir==2))continue;for(const auto& q:r){const double pick=own_.of(0,1),w=j?own_.of(.7,1.35):own_.of(.55,.78),l=own_.of(.7,1.6),low=own_.of(.85,1.25);if(pick>(j+i?.62:.3)||q[1]-q[0]<w+1.4)continue;
                        for(int n=0;n<9;++n){const double c=own_.of(q[0]+.5+w/2,q[1]-.5-w/2);bool ok=true;for(const Slit& a:s[size_t(dir)])ok&=std::abs(a.c-c)>w/2+(a.door?1.3:a.w/2+.55);if(!ok)continue;const double y0=y+h*i+low;wins.push_back({dir,c,w,y0,std::min(y0+l,y+h*(i+1)-S_-.40)});break;}}}
                const double want=own_.of(0,1);if(!fins&&!openHall&&want<.75)for(int dir:{0,2}){if(bDir>=0||(dir==2&&outStair)||(un&&(dir==0?t.z0>un->z0+.05:t.z1<un->z1-.05)))continue;for(int i=t.n-1;i>=(j?0:1)&&bDir<0;--i)for(const Slit& q:s[size_t(dir)])if(!q.door&&q.w>=1.14&&bDir<0){bDir=dir;bAt=i;bC=q.c;}}}
            for(int i=0;i<t.n;++i,++k,y+=h){const double y1=y+h-S_;const bool last=k+1==N;const bool first=i==0;
                const bool hole=k>0;slab(t.x0+(k?0:.02),t.x1-(k?0:.02),t.z0+(k?0:.02),t.z1-(k?0:.02),y,k?S_:.42,Concrete,hole?sx-.5:0,hole?sx+.5:0,hole?zs:0,hole?zs+len:0);
                if(first&&un){const Tier& u=*un;const double R=y-.03;const auto cap=[&](double a,double c,double e,double g){if(c-a>.06&&g-e>.06)b.box(a,c,R-S_+.02,R,e,g,Concrete);};cap(u.x0,u.x1,u.z0,std::min(t.z0,u.z1));cap(u.x0,u.x1,t.z1,u.z1);cap(u.x0,t.x0,std::max(u.z0,t.z0),std::min(u.z1,t.z1));cap(t.x1,u.x1,std::max(u.z0,t.z0),std::min(u.z1,t.z1));
                    if(t.x0<u.x0-.3||t.x1>u.x1+.3||t.z0<u.z0-.3){const double q=th(y)-.05;const double x0=t.x0-(t.x0<u.x0-.3?q:-.03),x1=t.x1+(t.x1>u.x1+.3?q:-.03),z0=t.z0-(t.z0<u.z0-.3?q:-.03);const bool f=t.z0<u.z0-.3;if(f)b.box(x0,x1,y-S_-.42,y-S_+.01,z0,u.z0+.05,shellM);const double z2=f?u.z0+.05:t.z0+.03;if(t.x0<u.x0-.3)b.box(x0,u.x0+.05,y-S_-.42,y-S_+.01,z2,t.z1-.03,shellM);if(t.x1>u.x1+.3)b.box(u.x1-.05,x1,y-S_-.42,y-S_+.01,z2,t.z1-.03,shellM);}}      // the belly of what hangs over
                for(int dir=0;dir<4;++dir){std::vector<Hole> H;for(const Slit& q:s[size_t(dir)]){if(q.door&&first){H.push_back({q.c-.5,q.c+.5,y,y+2.3,2});if(q.door==1&&y1-.35-(y+2.52)>.5)H.push_back({q.c-.5,q.c+.5,y+2.52,y1-.35,1});}else if(dir==bDir&&i==bAt&&q.c==bC){H.push_back({q.c-.5,q.c+.5,y,y+2.3,2});if(y1-.35-(y+2.52)>.3)H.push_back({q.c-.5,q.c+.5,y+2.52,y1-.35,1});if(dir==0)balcony(t,q.c,q.w,y,.4);else{Tier u=t;u.x0=-t.x1;u.x1=-t.x0;In f(b,{0,0,t.z0+t.z1},M_PI);balcony(u,-q.c,q.w,y,.4);}}else if(!(inHill&&dir==2))H.push_back({q.c-q.w/2+.05,q.c+q.w/2-.05,y+.72,y1-.42,outerGlass(dir)?4:1});}
                    for(const Win& q:wins)if(q.dir==dir&&q.y0>y&&q.y1<y+h)H.push_back({q.c-q.w/2+.04,q.c+q.w/2-.04,q.y0+.03,q.y1-.03,outerGlass(dir)?4:1});
                    const double a=k?y-.02:-.6;if(dir==0)leaf(0,t.z0,t.x0,t.x1,a,y1+.01,H,innerM);else if(dir==2)leaf(2,t.z1,t.x0,t.x1,a,y1+.01,H,innerM);else leaf(dir,dir==1?t.x1:t.x0,t.z0+T-.01,t.z1-T+.01,a,y1+.01,H,innerM);}
                if(!last||roofWalk)flight({sx,y,zs},0,h,.9,Ashlar);if(k)well(sx-.5,sx+.5,zs,zs+len,y,(hand>0?1:2)|(!last||roofWalk?0:4));if(stairLit&&k%2&&k+2<N)hang.push_back({out({sx,y+.55*h+2.35,zs+len*.55}),h-S_-2.35-.12});      // a lamp over every second flight: it burns all night behind the gap in the gable
                if(stairLit&&(k==2||k==4||k==5)){double c=1e9;for(const Slit& q:s[size_t(hand>0?3:1)])if(!q.door&&std::abs(q.c-zp)>.7&&std::abs(q.c-zp)<std::abs(c-zp))c=q.c;if(c<1e8)hang.push_back({out({far+hand*.95,y+2.45,c}),h-S_-2.45-.10});}      // workshop and watch: a lamp by the window of the other gable
                if(mixed&&!openHall&&!stairLit&&!inHill&&k==(N>1?1:0)){Dice up=own_;int n=0;if(up.odds(.8))for(const Slit& q:s[2])if(!q.door&&n<2&&std::abs(q.c-sx)>1.&&std::abs(q.c-xm)>.6&&q.c>t.x0+T+.5&&q.c<t.x1-T-.5){hang.push_back({out({q.c,y+2.35,t.z1-T-.95}),h-S_-2.35-.10});++n;}}
                if(openHall){const double zm=(t.z0+t.z1)/2,x=(t.x0+t.x1)/2;for(int e:{-1,1})hang.push_back({out({x+e*2.1,y+3.7,zm}),h-S_-3.7-.10});for(int e:{-1,1})for(double q:{-.25,.25}){const double u=x+e*(t.x1-t.x0)*.23,v=zm+q*(t.z1-t.z0);b.loft(y-.02,y1+.01,{u,v,.50,.62},{u,v,.40,.50},shellM);}room({x,y,zm-(t.z1-t.z0)*.30},"workshop");room({x,y,zm+(t.z1-t.z0)*.30},"storeroom");continue;}
                const double p=hand>0?far-.01:in+.12,r=hand>0?in-.12:far+.01,c=hand>0?r-.56:p+.56;wall(p,r,zp,.14,y-.02,y1+.01,{{c-.45,c+.45,y,y+2.1,2,-1}},k%2?Lime:Plaster);
                const char* A=k==0?"kitchen":"living";const char* C=k==0?"living":"sleeping";if(wide){for(int e:{0,1}){const double za=e?zp+.06:t.z0+T-.01,zb=e?t.z1-T+.01:zp-.06,q=e?zp+.95:zp-.95;In f(b,{xm,0,0},-M_PI/2);wall(za,zb,0,.14,y-.02,y1+.01,{{q-.45,q+.45,y,y+2.1,2,1}},Plaster);}
                    room({(xm+in)/2,y,(t.z0+zp)/2},A);room({(xm+in)/2,y,(zp+t.z1)/2},C);room({(xm+far)/2,y,(t.z0+zp)/2},k?"sleeping":"workshop");room({(xm+far)/2,y,(zp+t.z1)/2},k?"sleeping":"storeroom");}else{room({(in+far)/2,y,(t.z0+zp)/2},A);room({(in+far)/2,y,(zp+t.z1)/2},C);}}
            // the shell round this tier; a side that hangs free begins at its belly
            for(int dir=0;dir<4;++dir){const bool fr=dir==0||dir==2;const bool hang=un&&(dir==0?t.z0<un->z0-.3:dir==1?t.x1>un->x1+.3:dir==3?t.x0<un->x0-.3:false);const double y0=!j?-.6:hang?yt-S_-.42:yt-.02;if(outStair&&!ov&&dir==2){shell(2,t,t.x0,t.x1,y0,y-.02,s[2],0);shell(2,t,t.x0,t.x1,y+.012,y+1.02,{{-hand*((t.x1-t.x0)/2-.725),1.05}},0);}else shell(dir,t,fr?t.x0:t.z0,fr?t.x1:t.z1,y0,ov?y-.02:y+(deck?1.02:.5),s[size_t(dir)],0);
                for(const Slit& q:s[size_t(dir)])if(!j&&!q.door){const double g=th(0)*.62;if(dir==0)b.loft(-.6,.62,{q.c,t.z0-g/2,q.w/2+.02,g/2+.01},{q.c,t.z0-g*.36,q.w/2+.02,g*.36+.01},Ashlar);else if(dir==2)b.loft(-.6,.62,{q.c,t.z1+g/2,q.w/2+.02,g/2+.01},{q.c,t.z1+g*.36,q.w/2+.02,g*.36+.01},Ashlar);else if(dir==3)b.loft(-.6,.62,{t.x0-g/2,q.c,g/2+.01,q.w/2+.02},{t.x0-g*.36,q.c,g*.36+.01,q.w/2+.02},Ashlar);else b.loft(-.6,.62,{t.x1+g/2,q.c,g/2+.01,q.w/2+.02},{t.x1+g*.36,q.c,g*.36+.01,q.w/2+.02},Ashlar);}
                    else if(q.door&&!j){if(dir==0){b.box(q.c-.73,q.c+.73,-.5,.13,t.z0-th(0)-.42,t.z0+.01,Granite_());entries.push_back({q.c,0,t.z0-th(0)-.9});}else{b.box(q.c-.73,q.c+.73,-.5,.13,t.z1-.01,t.z1+th(0)+.42,Granite_());if(inHill)behind(t,q.c);else room({q.c,0,t.z1+th(0)+1.2},"yard",true);}}}
            if(mixed&&!inHill&&!openHall)for(int dir=0;dir<4;++dir)if(!outerGlass(dir))for(const Slit& q:s[size_t(dir)]){if(q.door)continue;const double g0=!j?-.6:yt-.02,g1=ov?y-.03:y+(deck?1.0:.48),in_=.34;      // no glass on this side: a wall in the gap, set back
                const auto sec=[&](double y_){const double o=std::max(.1,th(y_)-in_);if(dir==0)return Sec{q.c,t.z0-o/2+.01,q.w/2+.02,o/2+.01};if(dir==2)return Sec{q.c,t.z1+o/2-.01,q.w/2+.02,o/2+.01};if(dir==3)return Sec{t.x0-o/2+.01,q.c,o/2+.01,q.w/2+.02};return Sec{t.x1+o/2-.01,q.c,o/2+.01,q.w/2+.02};};b.loft(g0,g1,sec(g0),sec(g1),coatM>=0?coatM:shellM);}
            if(mixed&&!inHill&&!openHall)windowsIn(t,s,yt,ov?y-.03:y+(deck?1.0:.48),S_,bDir,bAt,bC,!j);
            // A neighbour stands against this side: both shells lean away from each other, so the wedge between them is walled up, set back from street and yard, a little lower than the shell
            if(shutSides)for(int dir:{1,3})if(shutSides&(dir==3?1:2)){if(dir==3?t.x0>L[0].x0+.05:t.x1<L[0].x1-.05)continue;if(stepsUp&&dir==(hand>0?1:3))continue;const double k0=th(0)-.012,top_=yt+h*t.n-.45;b.box(dir==3?L[0].x0-k0:L[0].x1-.05,dir==3?L[0].x0+.05:L[0].x1+k0,j?yt-.5:-.6,top_,t.z0+1.35,t.z1-1.35,shellM);}
            if(mixed&&!j&&!fins)for(int dir:{1,3}){const bool stair_=dir==(hand>0?1:3);if((stair_&&stepsUp)||(!stair_&&!farOpen)||(shutSides&(dir==3?1:2))||(ov&&(ov->x0<t.x0-.3||ov->x1>t.x1+.3)))continue;sideLife(t,s[size_t(dir)],y,dir);}
            std::vector<Slit> f0=s[0],f2=s[2];for(const Win& q:wins)(q.dir?f2:f0).push_back({q.c,std::min(q.w,.79)});if(mixed&&!fins){std::vector<Win> a,c;for(Win q:wins){if(!q.dir)a.push_back(q);else if(q.dir==2){q.c=-q.c;c.push_back(q);}}std::vector<Slit> m=s[2];for(Slit& q:m)q.c=-q.c;winLife(t,a,s[0],!j);Tier u=t;u.x0=-t.x1;u.x1=-t.x0;In f(b,{0,0,t.z0+t.z1},M_PI);winLife(u,c,m,!j);}wins.clear();if(mixed&&!j&&!fins)sideLife(t,f2,y,2);
            if(!j){traces(t,f0,y);std::vector<Slit> m=f2;for(Slit& q:m)q.c=-q.c;Tier u=t;u.x0=-t.x1;u.x1=-t.x0;In f(b,{0,0,t.z0+t.z1},M_PI);traces(u,m,y);}      // the rear is used as much as the front
            // what the next tier leaves open: a terrace with walls one can lean on
            if(ov){const Tier& o=*ov;const auto para=[&](int dir,double ua,double ub){if(ub-ua<.3)return;const double at=dir==0?t.z0:dir==1?t.x1:dir==2?t.z1:t.x0;leaf(dir,at,ua,ub,y-.05,y+1.05,{},innerM);const bool side_=dir%2;shell(dir,t,side_&&std::abs(ua-t.z0-T)<.02?t.z0+.02:ua,side_&&std::abs(ub-t.z1+T)<.02?t.z1-.02:ub,mixed?y-.012:y+.012,y+1.10,{},0);if(!mixed)return;
                    const double k=th(y+1.1)+.19;Dice e=dress;for(double u=ua-(dir%2?0:k);u<ub+(dir%2?0:k)-.02;){const double end_=ub+(dir%2?0:k);double w=e.of(.8,1.5);if(end_-u-w<.5)w=end_-u;const double p=u+.004,q=u+w-.004;if(dir==0)b.box(p,q,y+1.09,y+1.17,t.z0-k,t.z0+T+.05,Quarry);else if(dir==2)b.box(p,q,y+1.09,y+1.17,t.z1-T-.05,t.z1+k,Quarry);else if(dir==1)b.box(t.x1-T-.05,t.x1+k,y+1.092,y+1.168,p,q,Quarry);else b.box(t.x0-k,t.x0+T+.05,y+1.092,y+1.168,p,q,Quarry);u+=w;}};const double f=o.z0-t.z0,g=t.z1-o.z1,l=o.x0-t.x0,r=t.x1-o.x1;
                if(f>.3)para(0,t.x0,t.x1);if(g>.3)para(2,t.x0,t.x1);for(int e:{0,1}){const double q=e?r:l;const int dir=e?1:3;if(q>.3)para(dir,t.z0+(f>.3?T:0),t.z1-(g>.3?T:0));else{if(f>.3){const double e_=o.z0-th(y)-.02;if(stepsUp&&!j&&dir==(hand>0?1:3)){const double w=std::min(1.15,e_-t.z0-T-.05);para(dir,t.z0+T,e_-w);massStair(t,e_-w,e_,y);}else para(dir,t.z0+T,e_);}if(g>.3)para(dir,o.z1+th(y)+.02,t.z1-T);}}
                if(f>2.2){room({(t.x0+t.x1)/2,y-.03,t.z0+(f-th(y))*.55},"terrace",true);const double c=hand>0?t.x1-1.9:t.x0+1.9;b.box(c-1.1,c+1.1,y-.05,y+.45,t.z0+T-.02,t.z0+T+.62,shellM);b.box(c-1.0,c+1.0,y+.3,y+.455,t.z0+T+.02,t.z0+T+.52,Earth);bed({c,y+.455,t.z0+T+.27},.98,.24,.35,true);}
                for(int i:{0,1}){const double x=t.x0+(t.x1-t.x0)*(i?.78:.2);if(f>.3)b.rod({x,y+.06,t.z0-th(y)-.42},{x,y+.06,t.z0+.05},.055,Dark);}}
        }
        const Tier& t=L.back();const double a=t.x0,c=t.x1;slab(a+.0,c-.0,t.z0,t.z1,y,S_,roofM_,roofWalk?sx-.5:0,roofWalk?sx+.5:0,roofWalk?zs:0,roofWalk?zs+len:0);roofY=y;const double pr=deck?1.04:.46;if(mixed){Top q{out({a,y,t.z0}),out({c,y,t.z1}),deck,pr,{}};const double zm=(t.z0+t.z1)/2,xm=(a+c)/2;const auto way=[&](double x0,double x1,double z0,double z1){const P u=out({std::min(x0,x1),y,std::min(z0,z1)}),v=out({std::max(x0,x1),y,std::max(z0,z1)});q.keep.push_back({u.x,v.x,u.z,v.z});};
            if(roofWalk){way(sx-1.7,sx+1.7,std::min(zs-1.6,zm-.9),std::max(zs+len+1.6,zm+.9));way(sx,(in+(hand>0?a:c))/2,zm-.9,zm+.9);}if(outStair){const double o=(c-a)/2-.2,gx_=hand>0?xm-o+.525:xm+o-.525;way(gx_-.9,gx_+.9,zm-.9,t.z1+.1);way(gx_,xm,zm-.7,zm+1.1);}tops.push_back(q);}leaf(0,t.z0,a,c,y-.02,y+pr,{},innerM);if(outStair){const double o=(c-a)/2-.2,m=(a+c)/2;if(hand>0){leaf(2,t.z1,a,m-o,y-.02,y+pr,{},innerM);leaf(2,t.z1,m-o+1.05,c,y-.02,y+pr,{},innerM);}else{leaf(2,t.z1,a,m+o-1.05,y-.02,y+pr,{},innerM);leaf(2,t.z1,m+o,c,y-.02,y+pr,{},innerM);}}else leaf(2,t.z1,a,c,y-.02,y+pr,{},innerM);if(outStair&&!roofWalk)room({(a+c)/2,y,(t.z0+t.z1)/2+.3},"roof",true);for(int e:{1,3})leaf(e,e==1?c:a,t.z0+T-.01,t.z1-T+.01,y-.02,y+pr,{},innerM);
        if(roofWalk){room({(in+(hand>0?a:c))/2,y,(t.z0+t.z1)/2},"roof",true);well(sx-.5,sx+.5,zs,zs+len,y,(hand>0?1:2)|4);const double zb=zs+len,H=2.5;for(int e:{0,1})b.box(e?sx+.50:sx-.62,e?sx+.62:sx-.50,y-.02,y+H-.18,zs-.1,zb-.9,innerM);b.box(sx-.62,sx+.62,y-.02,y+H-.18,zs-.22,zs-.09,innerM);b.box(sx-.80,sx+.80,y+H-.20,y+H-.05,zs-.34,zb+.30,Concrete);}      // the stair comes up in a hut, open at its upper end
        else if(skylight){const double x=(a+c)/2-hand*(c-a)*.18;b.box(x-1.3,x+1.3,y-.02,y+.62,t.z1-3.6,t.z1-1.4,shellM);b.box(x-1.18,x+1.18,y+.60,y+.66,t.z1-3.48,t.z1-1.52,Pane);b.box(x-.03,x+.03,y+.60,y+.69,t.z1-3.5,t.z1-1.5,Dark);}      // a skylight's box
    }
    static int Granite_(){return Quarry;}
    // ---- behind and on top of the house
    bool gables=false,outStair=false,stairOut=false;double rearX=0;std::vector<P> gates;      // gables: gaps on the stair side too; outStair: one more way up, outside, from the yard to the roof
    static constexpr double Go=.29;
    double stairRun()const{return Go*(std::ceil((roofY-.014)/.185)-1);}
    // A walled yard on the rear: leaning walls, a way out at the back, a lean-to in one corner; in the other corner a cistern, or the stair to the roof
    void rearYard(const Tier& t,double deep){
        const double z0=t.z1+th(0),W=(t.x1-t.x0)/2+th(0)-.04,z1=z0+deep,H=d.of(2.1,2.7);const int s=-hand;const auto put=[&](double u,double v,double lo,double hi,double a,double c,int m){b.box(std::min(s*u,s*v),std::max(s*u,s*v),lo,hi,a,c,m);};
        const auto lean=[&](double u,double v,double a,double c,double top,double in0,double in1,double iz){const double p=std::min(s*u,s*v),q=std::max(s*u,s*v),l=s>0?in0:in1,g=s>0?in1:in0;b.loft(-.6,top,{(p+q)/2,(a+c)/2,(q-p)/2,(c-a)/2},{(p+l+q-g)/2,(a+c-iz)/2,(q-g-p-l)/2,(c-a-iz)/2},shellM);
            if(mixed){const double x0=p+l-.05,x1=q-g+.05,z0_=a-.03,z1_=c-iz+.05;const bool ax=x1-x0>z1_-z0_;const double from_=ax?x0:z0_,to=ax?x1:z1_,H_=top+(ax?.004:0);Dice e=dress;for(double v=from_;v<to-.02;){double w=e.of(.8,1.5);if(to-v-w<.5)w=to-v;if(ax)b.box(v+.004,v+w-.004,H_-.02,H_+.07,z0_,z1_,Quarry);else b.box(x0,x1,H_-.02,H_+.07,v+.004,v+w-.004,Quarry);v+=w;}}};      // u..v counted towards the far side
        put(-W+.5,W-.5,-.31,-.013,z0-.5,z1-.3,Quarry);const double step=d.of(.25,.5);lean(-W,-W+.56,z0-th(0)*.5,z1,H,.16,.04,.0);
        const double gx=std::clamp(s*rearX+d.of(1.9,2.3),-W+4.2,W-3.2);      // the way out
        lean(-W+.02,gx-.68,z1-.55,z1+.02,H-.02,.0,.02,.12);lean(gx+.68,W-.02,z1-.55,z1+.02,H+step,.02,.0,.12);put(gx-.72,gx+.72,-.5,.03,z1-.62,z1+.12,Granite_());gates.push_back({s*gx,0,z1+.12});stairOut|=outStair;
        for(int e:{-1,1})put(gx+e*.60-.055,gx+e*.60+.055,.02,2.02,z1-.33,z1-.22,Dark);put(gx-.66,gx+.66,2.02,2.13,z1-.33,z1-.22,Dark);
        {const double a=-W+.5,c=-W+2.75,q=z1-2.45,top=2.28;put(c-.14,c,-.3,top,q+.02,z1-.4,innerM);put(a,a+.55,-.31,top,q,q+.14,innerM);put(a+1.45,c+.012,-.31,top,q,q+.14,innerM);put(a,c+.14,top-.012,top+.14,q-.32,z1-.35,Concrete);      // lean-to: two walls, a slab, a timber leaf standing open
            put(a+.50,a+.55,.03,2.1,q-.86,q+.01,Timber);for(double y:{.45,1.65})put(a+.545,a+.575,y,y+.11,q-.84,q-.02,Rust);put(a+.25,c-.35,.5,.545,z1-1.05,z1-.56,Timber);for(double u:{a+.3,c-.5})put(u,u+.06,-.02,.51,z1-1.0,z1-.6,Timber);}
        if(mixed){const double u=-W+1.6,z=z1-1.3;hang.push_back({out({s*u,1.92,z}),.33});      // a lamp in the lean-to, and cloth over the way from the rear door
            if(!outStair&&own_.odds(.75)){const double a=gx+1.15,e=W-.95;if(e-a>1.6){const double p=s*a,q=s*e;washing(std::min(p,q),std::max(p,q),z0+std::min(1.5,deep*.27),1.95);}}
            const double r=s*rearX,q=1.1;if(std::abs(r-q-gx)>.95&&std::abs(r+q-gx)>.95&&r-q>-W+3.2&&(!outStair||r+q<W-2.2)){shade(s*r,q,3.44,z0+.02,2.58,z1-.75,.16);for(int e:{-1,1}){b.rod({s*r+e*q,3.44,z0-.45},{s*r+e*q,3.44,z0+.04},.02,Dark);b.box(s*r+e*q-.045,s*r+e*q+.045,-.3,2.62,z1-.80,z1-.71,Timber);}}}
        if(outStair){
            const double y=roofY,top=y-.014,X=(t.x1-t.x0)/2,o=X-.2,in=o-1.05,za=t.z1-.03,zl=z0+1.05;const int n=int(std::ceil(top/.185));const double r=top/n;
            put(in,o,-.6,top,za,zl,shellM);put(in-.22,in+.012,-.61,y+1.0,za+.01,zl,shellM);put(o-.012,W+.02,-.61,y+1.0,za+.02,zl,shellM);
            for(int i=0;i<n-1;++i)put(in-.004*(i%2),o,-.6-.01*(i%2),top-r*(i+1),zl+Go*i-.01,zl+Go*(i+1)+.012,shellM);
            for(int i=0;i<n-1;i+=4){const int k=std::min(i+4,n-1);const double q=top-r*(i+1)+.98,a=zl+Go*i-.01,c=zl+Go*k+.03;put(in-.21-.01*(i/4%2),in+.012,-.63,q,a,c,shellM);put(o-.012,W+.01-.012*(i/4%2),-.63,std::max(q-.004,H-.3),a,c,shellM);}
            const double e=zl+Go*(n-1);if(z1-.02>e+.1)lean(W-.56,W,e,z1,H+step-.03,.04,.16,.0);
        }else{
            lean(W-.56,W,z0-th(0)*.5,z1,H+step-.03,.04,.16,.0);const double x=s*(W-1.75),z=z0+deep*.52,q=.82;b.ring(x,z,-.4,.78,q,q,.17,shellM);b.drum(x,z,.74,.815,q-.13,q-.13,Timber);b.drum(x,z,.81,.85,.05,.05,Dark);b.rod({s*(W-.52),1.35,z},{x+s*.45,1.35,z},.035,Dark);b.rod({x+s*.45,1.37,z},{x+s*.45,.98,z},.035,Dark);
            const double g0=gx+1.15,g1=W-.75;if(g1-g0>1.){put(g0,g1,-.2,.46,z1-1.25,z1-.5,shellM);put(g0+.14,g1-.14,.35,.468,z1-1.11,z1-.64,Earth);bed({s*(g0+g1)/2,.468,z1-.875},(g1-g0)/2-.16,.21,.4,false);}
        }
        yardSkin(W,z0,z1,H,gx,s);
    }
    // The outer faces of a yard's walls: worn stones at the foot, set-in patches, wet runs from the top. s*u counts towards the far side, gx the gate
    void yardSkin(double W,double z0,double z1,double H,double gx,int s){
        if(!mixed)return;Dice e=own_;own_.of(0,1);
        for(double u=-W+.05;u<W-.3;){const double w=std::min(e.of(.45,1.),W-.05-u),h_=e.of(.22,.6),o=e.of(.02,.08);if((u>gx+.95||u+w<gx-.95)&&e.odds(.8)){const double p=std::min(s*u,s*(u+w)),q=std::max(s*u,s*(u+w));b.box(p+.01,q-.01,-.6,h_,z1-.25,z1+.02+o,Quarry);}u+=w;}
        for(int k:{-1,1})for(double z=z0+.4;z<z1-.5;){const double w=e.of(.45,.95),h_=e.of(.22,.6),o=e.of(.02,.08);if(z+w<z1-.05&&e.odds(.8))b.box(k*(W-.12)-.12-o,k*(W-.12)+.12+o,-.6,h_,z+.01,z+w-.01,Quarry);z+=w;}
        for(int i=0;i<3;++i){const double w=e.of(.7,1.5),y0=e.of(.7,1.),h_=e.of(.5,.9),u=e.of(-W+.8+w/2,W-.8-w/2);if(std::abs(u-gx)<1.25+w/2||y0+h_>H-.2)continue;const auto sec=[&](double y){return Sec{s*u,z1+.02-.12*(y+.6)/(H+.6)-.045,w/2,.07,.015};};b.loft(y0,y0+h_,sec(y0),sec(y0+h_),patchM);}
    }
    // What a flat roof is for. Every roof has ONE use, laid out along its parapet: drying, garden, sitting under cloth, or stores; beside it water, vents and a hatch, close together. Only where the finished house left room.
    bool ownCope=false;struct Top {P a,c;bool walk;double high;std::vector<std::array<double,4>> keep;};std::vector<Top> tops;struct Seat {P at;double yaw;int what;};std::vector<Seat> seats;      // seats: where somebody may be, on roofs one can reach
    void cope(const Top& r,Dice& e){const double y=r.a.y;
        // the coping: one closed ring over the inner wall and the shell, tight joints, one stone in five newer
        if(ownCope)return;const double k_=th(y)+.25;for(int side=0;side<4;++side){const bool zs=side<2;const double q0=zs?r.a.z-k_:r.a.x+T+.05,q1=zs?r.c.z+k_:r.c.x-T-.05,top=y+r.high;for(double u=q0;u<q1-.02;){double w=e.of(.95,1.7);if(q1-u-w<.5)w=q1-u;const double g0=u+.004,g1=u+w-.004,in=T+.05;const double a0=zs?(side?r.c.x-in:r.a.x-k_):g0,a1=zs?(side?r.c.x+k_:r.a.x+in):g1,c0=zs?g0:(side==2?r.a.z-k_:r.c.z-in),c1=zs?g1:(side==2?r.a.z+in:r.c.z+k_);bool open_=false;for(const auto& q:r.keep)open_|=a0<q[1]&&a1>q[0]&&c0<q[3]&&c1>q[2];
                if(!open_)b.box(a0,a1,top-.03,top+.115,c0,c1,e.odds(.2)?patchM:roofM_!=Concrete?roofM_:upM==Concrete?int(Cast):int(Concrete));u+=w;}}
    }
    void roofLife(Top r){
        Dice e=own_;own_.of(0,1);const double y=r.a.y,x0=r.a.x+T+.12,x1=r.c.x-T-.12,z0=r.a.z+T+.12,z1=r.c.z-T-.12;if(x1-x0<1.6||z1-z0<1.6){cope(r,e);return;}auto K=r.keep;
        for(const Solid& q:b.all){const P h_=q.reach();if(q.c.y+h_.y>y+.06&&q.c.y-h_.y<y+1.9)K.push_back({q.c.x-h_.x,q.c.x+h_.x,q.c.z-h_.z,q.c.z+h_.z});}
        const auto lay=[&](double w,double dp,double gap,int corner,P& at){for(double v=0;v<=z1-z0-dp+1e-6;v+=.15)for(double u=0;u<=x1-x0-w+1e-6;u+=.15){const double x=corner&1?x1-w/2-u:x0+w/2+u,z=corner&2?z1-dp/2-v:z0+dp/2+v;bool ok=true;for(const auto& q:K)ok&=x+w/2+gap<q[0]||x-w/2-gap>q[1]||z+dp/2+gap<q[2]||z-dp/2-gap>q[3];if(ok){K.push_back({x-w/2,x+w/2,z-dp/2,z+dp/2});at={x,y,z};return true;}}return false;};      // the first free place from a corner on
        P p;const int home=int(e.of(0,3.999)),use=int(e.of(0,3.999));
        const auto pot=[&](double w,double dp,bool wood){b.box(p.x-w/2,p.x+w/2,y-.03,y+.42,p.z-dp/2,p.z+dp/2,wood?int(Timber):patchM);b.box(p.x-w/2+.05,p.x+w/2-.05,y+.1,y+.432,p.z-dp/2+.05,p.z+dp/2-.05,Earth);bed({p.x,y+.432,p.z},w/2-.06,dp/2-.06,.34,false);};
        // water and vents stand together in one corner
        {const double q=e.of(.55,.74),l=e.of(.5,.9),t=e.of(1.2,1.55);if(lay(2*q+.1,2*q+.1,.05,home,p)){for(int i:{-1,1})for(int k:{-1,1})b.box(p.x+i*q*.62-.05,p.x+i*q*.62+.05,y-.04,y+l+.02,p.z+k*q*.62-.05,p.z+k*q*.62+.05,Timber);for(int i:{-1,1})b.box(p.x+i*q*.62-.06,p.x+i*q*.62+.06,y+l-.08,y+l+.03,p.z-q*.95,p.z+q*.95,Timber);b.drum(p.x,p.z,y+l+.02,y+l+t,q,q*.96,Timber);for(double k:{.12,.5,.88})b.drum(p.x,p.z,y+l+t*k,y+l+t*k+.04,q+.012,q+.012,Rust);b.drum(p.x,p.z,y+l+t-.01,y+l+t+.05,q+.04,q+.04,Timber);b.drum(p.x,p.z,y+l+t+.04,y+l+t+.12,.16,.16,Dark);b.rod({p.x,y+l+.05,p.z},{p.x,y-.04,p.z},.032,Rust);}}
        for(int i=0;i<2;++i){const double t=i?.7:1.05;if(!lay(.42,.42,.08,home,p))continue;b.loft(y-.04,y+t,{p.x,p.z,.19,.19},{p.x,p.z,.15,.15},innerM);for(int k:{-1,1})b.box(p.x+k*.10-.03,p.x+k*.10+.03,y+t-.01,y+t+.11,p.z-.12,p.z+.12,Dark);b.box(p.x-.21,p.x+.21,y+t+.10,y+t+.16,p.z-.21,p.z+.21,Concrete);}
        if(!r.walk&&lay(.95,1.15,.15,home,p)){b.box(p.x-.475,p.x+.475,y-.03,y+.26,p.z-.575,p.z+.575,innerM);b.box(p.x-.51,p.x+.51,y+.25,y+.31,p.z-.61,p.z+.61,portalM);for(int k:{-1,1})b.box(p.x-.50,p.x+.50,y+.30,y+.325,p.z+k*.36-.04,p.z+k*.36+.04,Rust);}
        const int far_=home^3;
        int corner_=far_;const auto awning=[&](double w,double dp){if(!lay(w,dp,.12,corner_,p))return false;const double hi=2.42,lo=2.16;for(int i:{-1,1})for(int k:{-1,1})b.box(p.x+i*(w/2-.06)-.04,p.x+i*(w/2-.06)+.04,y-.03,y+(k<0?hi:lo),p.z+k*(dp/2-.06)-.04,p.z+k*(dp/2-.06)+.04,Timber);shade(p.x,w/2-.04,y+hi+.01,p.z-dp/2+.05,y+lo+.01,p.z+dp/2-.05,.10);
            b.box(p.x-w/2+.35,p.x+w/2-.35,y+.40,y+.46,p.z+dp/2-.62,p.z+dp/2-.22,Timber);for(int i:{-1,1})b.box(p.x+i*(w/2-.6)-.05,p.x+i*(w/2-.6)+.05,y-.03,y+.405,p.z+dp/2-.58,p.z+dp/2-.26,Timber);b.box(p.x-.55,p.x+.55,y+.66,y+.71,p.z-.42,p.z+.26,Timber);for(int i:{-1,1})b.box(p.x+i*.42-.05,p.x+i*.42+.05,y-.03,y+.665,p.z-.34,p.z+.18,Timber);seats.push_back({out({p.x+.42,y,p.z-dp/2-.12}),-.40,1});seats.push_back({out({p.x-.06,y+.01,p.z+dp/2-.42}),M_PI,2});seats.push_back({out({p.x-.44,y,p.z-dp/2-.16}),.62,3});      /* before the table, between the posts, looking at it */ hang.push_back({out({p.x,y+2.02,p.z}),.24});return true;};
        const double area=(r.c.x-r.a.x)*(r.c.z-r.a.z);const int uses=area>170?3:area>95?2:1;for(int turn_=0;turn_<uses;++turn_){const int use_=(use+turn_)%4;const int far_=turn_==1?home^1:turn_==2?home^2:home^3;corner_=far_;      // a big roof has several uses, each in its own corner
        if(use_==0){      // drying: two or three lines one behind the other
            const double w=std::min(4.2,x1-x0-.6);for(int n=3;n>1;--n)if(w>1.6&&lay(w,.5+1.15*(n-1),.15,far_,p)){In f(b,{0,y,0},0);for(int i=0;i<n;++i)washing(p.x-w/2+.05,p.x+w/2-.05,p.z+(i-(n-1)*.5)*1.15,1.85,.04);seats.push_back({out({p.x,0,p.z+.55}),0.,0});      /* this frame already stands at the height of the roof */ break;}
            if(lay(1.5,.6,.1,far_,p))pot(1.5,.6,true);
        }else if(use_==1){      // a garden: long beds in rows, a path between them
            const double w=std::clamp(x1-x0-1.2,1.4,3.6);for(int i=0;i<4;++i)if(lay(w,.74,.26,far_,p))pot(w,.74,i%2);awning(2.2,1.9);
        }else if(use_==2){      // sitting under cloth, pots beside it
            if(!awning(3.4,2.6))awning(2.2,1.9);for(int i=0;i<3;++i)if(lay(.56,.56,.10,far_,p))pot(.56,.56,false);
        }else{      // stores: planks on bearers, barrels in a row, two chests
            if(lay(2.6,.9,.1,far_,p)){for(int i:{-1,1})b.box(p.x+i*.9-.05,p.x+i*.9+.05,y-.03,y+.10,p.z-.42,p.z+.42,Timber);for(int k=0;k<3;++k)for(int i=0;i<4;++i){const double a=e.of(-.07,.07);b.box(p.x-1.22+a,p.x+1.22+a,y+.095+.075*k,y+.165+.075*k,p.z-.42+.215*i,p.z-.42+.215*i+.2,(i+k)%3?int(Timber):int(Bark));}}
            for(int i=0;i<4;++i)if(lay(.58,.58,.04,far_,p)){b.drum(p.x,p.z,y-.03,y+.8,.27,.25,Timber);for(double k:{.1,.6})b.drum(p.x,p.z,y+k,y+k+.035,.28,.28,Rust);}for(int i=0;i<2;++i)if(lay(1.1,.62,.08,far_,p)){b.box(p.x-.55,p.x+.55,y-.03,y+.52,p.z-.31,p.z+.31,Timber);b.box(p.x-.58,p.x+.58,y+.51,y+.56,p.z-.34,p.z+.34,portalM);}if(e.odds(.5))awning(2.2,1.9);
        }}
        if(r.walk&&seats.empty()&&lay(.7,.7,.2,far_,p))seats.push_back({out(p),2.6,1});
        const auto chair=[&](){if(!lay(.52,.52,.16,far_,p))return;const int w_=e.odds(.5)?int(Timber):portalM;const double s_=e.odds(.5)?1:-1;b.box(p.x-.21,p.x+.21,y+.42,y+.455,p.z-.20,p.z+.20,w_);for(int i:{-1,1})for(int k:{-1,1})b.box(p.x+i*.18-.018,p.x+i*.18+.018,y-.03,y+(k*s_>0?.86:.43),p.z+k*.17-.018,p.z+k*.17+.018,w_);for(double v:{.60,.76})b.box(p.x-.19,p.x+.19,y+v,y+v+.07,p.z+s_*.17-.012,p.z+s_*.17+.012,w_);};
        chair();chair();if(use!=0){const double w=std::min(3.2,x1-x0-.6);if(w>1.6&&lay(w,.5,.15,home^1,p)){In f(b,{0,y,0},0);washing(p.x-w/2+.05,p.x+w/2-.05,p.z,1.85,.04);}}
        cope(r,e);
    }
    // What stands on a big flat roof: a cast water basin with its lid and overflow, and vent shafts of unequal height
    void onRoof(const Tier& t){
        const double y=roofY,X=t.x1-t.x0,D=t.z1-t.z0;if(X<6.5||D<8.5)return;const int s=-hand;const double w=d.of(.27,.36)*X,l=d.of(.20,.28)*D,h_=d.of(1.1,1.9),x=s*(X/2-T-.45-w/2)+(t.x0+t.x1)/2,z=t.z0+T+.45+l/2;
        b.loft(y-.05,y+h_,{x,z,w/2,l/2},{x,z,w/2-.10,l/2-.10},shellM);b.box(x-w/2-.06,x+w/2+.06,y+h_-.01,y+h_+.16,z-l/2-.06,z+l/2+.06,Concrete);b.box(x-.35,x+.35,y+h_+.15,y+h_+.23,z-.35,z+.35,Dark);b.rod({x-s*(w/2-.03),y+h_*.62,z+l*.2},{x-s*(w/2+.32),y+h_*.62,z+l*.2},.045,Dark);b.rod({x-s*(w/2+.30),y+h_*.62+.03,z+l*.2},{x-s*(w/2+.30),y-.02,z+l*.2},.045,Dark);
        const double vx=hand*(X/2-T-.75)+(t.x0+t.x1)/2,v=t.z0+T+.62,g=d.of(.9,2.2);for(int i:{0,1}){const double u=vx-hand*i*.78,q=g*(i?.62:1);b.loft(y-.05,y+q,{u,v,.27,.36},{u,v,.21,.30},shellM);b.box(u-.13,u+.13,y+q-.01,y+q+.16,v-.05,v+.05,Dark);b.box(u-.33,u+.33,y+q+.15,y+q+.23,v-.42,v+.42,Concrete);}
    }
    void windTower(double x,double z,double y0,double y1,double r){      // four posts at its head, open to every wind
        b.loft(y0,y1-2.2,{x,z,r*1.18,r*1.18},{x,z,r,r},shellM);for(int i:{-1,1})for(int k:{-1,1})b.box(x+i*r*.72-r*.2,x+i*r*.72+r*.2,y1-2.21,y1-.7,z+k*r*.72-r*.2,z+k*r*.72+r*.2,shellM);b.box(x-.06,x+.06,y1-2.21,y1-.7,z-r*.8,z+r*.8,Dark);b.box(x-r*.8,x+r*.8,y1-2.205,y1-.705,z-.06,z+.06,Dark);b.loft(y1-.71,y1,{x,z,r*1.02,r*1.02},{x,z,r*.96,r*.96},shellM);
    }
    void house(int type){
        static const char* const names[13]={"lying slab","walled forecourt","stepped mass","leaning tower","two slabs and a crack","heavy crown","fins","great arch","stair to the roof","wind tower","hall","high tower","long house"};const int t=type>=1300?10+type-1300:type%10;upright_=t!=3&&t!=11;layout=names[t];plot={40,40,0,0,1,0};hand=d.odds(.5)?1:-1;if(shutSides&(hand>0?1:2))farOpen=false;static const int mix_[8][3]={{Concrete,Concrete,Cast},{Quarry,Concrete,Cast},{Tuff,Tuff,Bone},{Cast,Cast,Concrete},{Granite,Concrete,Cast},{Tuff,Bone,Tuff},{Granite,Cast,Concrete},{Quarry,Tuff,Cast}};static const int door_[6]={Ceramic,Ochre,Sage,Brick,Rose,Timber},cl_[4]={Wool,Saffron,Indigo,Olive};
        const double draw_=d.of(0,4.999);own_=Dice(unsigned(draw_*20000)+977u);mixed=true;const int pick=int(own_.of(0,7.999));footM=mix_[pick][0];upM=mix_[pick][1];patchM=mix_[pick][2];portalM=door_[int(own_.of(0,5.999))];if((shutSides&64)&&(portalM==Brick||portalM==Rose))portalM=Ashlar;/* put-portal.py */clothM=cl_[int(own_.of(0,3.999))];{const double q=own_.of(0,1);cast=t==10?2:t==11?2:t==12?1:t==6||t==3?0:q<.36?0:q<.70?1:2;}shellM=footM;innerM=shellM==Cast?Concrete:Cast;gables=true;
        dressUp(unsigned(draw_*30011)+4129u,t!=7&&t!=10&&t!=11);const auto back=[&](const Tier& q){rearYard(q,outStair?1.05+stairRun()+1.35:d.of(5.4,6.8));};const auto inset=[&](Tier& q,double w){(hand>0?q.x0:q.x1)+=hand*w;};
        const auto rect=[&](double X,double z0,double D,int n){return Tier{-X/2,X/2,z0,z0+D,n};};
        switch(t){
        case 0:{B=d.of(1.4,1.7);Tp=d.of(.6,.8);const double X=d.of(13.4,16.4);h=3.8;
            if(d.odds(.5)){const double D=d.of(13.2,14.2);Tier a=rect(X,B+.1,D,1),e=a;e.z0+=d.of(3.,3.4);(hand>0?e.x0:e.x1)+=hand*d.of(1.8,3.);if(d.odds(.4))e.n=2;stepsUp=true;mono({a,e});stepsUp=false;onRoof(e);back(a);break;}      // set back over the street, a stair up its side
            const double D=9.8,c=d.of(4.6,5.6),z1=B+.1+D+B,zb=z1+c,W=X/2+B;mono({rect(X,B+.1,D,1)});      // two wings and a yard between them
            {In f(b,{0,0,zb},0);const size_t was=entries.size();mono({rect(X,B+.1,D,d.odds(.6)?2:1)});entries.resize(was);}
            for(int e:{-1,1}){const double H=d.of(2.7,3.7),x=e*(W-.42),z=(z1+zb)/2,q=(zb-z1)/2+.55;b.loft(-.6,H,{x,z,.42,q},{x+e*.08,z,.26,q-.02},shellM);}
            b.box(-W+.8,W-.8,-.3,-.012,z1-.3,zb+.3,Quarry);room({0,0,(z1+zb)/2},"yard",true);const double q=-hand*(W-2.6);b.box(q-1.3,q+1.3,-.2,.48,(z1+zb)/2-.8,(z1+zb)/2+.8,shellM);b.box(q-1.1,q+1.1,.4,.485,(z1+zb)/2-.6,(z1+zb)/2+.6,Earth);bed({q,.485,(z1+zb)/2},1.05,.55,.5,false);break;}
        case 1:{B=1.2;Tp=.55;const double X=d.of(9.6,12.4),D=d.of(9.8,10.6),c=d.of(4.2,5.);h=3.6;const double z0=c+B+.6;const Tier lo_=rect(X,z0,D,1);if(d.odds(.6)){Tier up=lo_;inset(up,d.of(2.1,2.8));mono({lo_,up});onRoof(up);}else{outStair=true;mono({lo_});onRoof(lo_);}back(lo_);outStair=false;const double W=X/2+B,H=d.of(2.8,3.6),g=entries.empty()?0:std::clamp(entries.back().x+hand*-1.6,-W+2.4,W-2.4);
            const auto lean=[&](double x0,double x1,double z_0,double z_1,double top){const bool ax=x1-x0>z_1-z_0;b.loft(-.6,top,{(x0+x1)/2,(z_0+z_1)/2,(x1-x0)/2,(z_1-z_0)/2},{(x0+x1)/2,(z_0+z_1)/2,(x1-x0)/2-(ax?0:.16),(z_1-z_0)/2-(ax?.16:0)},shellM);};
            lean(-W,g-.85,.1,.9,H);lean(g+.85,W,.1,.9,H+.35);b.box(g-1.6,g+1.6,2.75,H+.2,.22,.78,shellM);b.box(g-.86,g+.86,-.5,.02,-.1,1.1,Quarry);for(int e:{-1,1})lean(e<0?-W-.0:W-.8,e<0?-W+.8:W,.88,z0-B*.7,H+(e<0?0:.35)-.02);b.box(-W+.8,W-.8,-.3,-.012,.9,z0-B*.6,Quarry);room({g,0,2.4},"forecourt",true);const double q=g>0?-W+2.4:W-2.4;b.box(q-1.2,q+1.2,-.2,.5,2.2,z0-B-1.1,shellM);b.box(q-1.,q+1.,.4,.505,2.4,z0-B-1.3,Earth);bed({q,.505,(2.4+z0-B-1.3)/2},.95,(z0-B-3.7)/2-.05,.5,false);entries.back()={g,0,-.5};break;}
        case 2:{B=1.3;Tp=.5;h=3.5;const double X=d.of(12.6,15.4),D=d.of(13.2,14.2),f=d.of(3.,3.4),q=d.of(2.0,2.6);stepsUp=true;Tier a=rect(X,B+.1,D,1),e=a,g=a;e.z0+=f;(hand>0?e.x0:e.x1)+=hand*q;g=e;g.z0+=.0;(hand>0?g.x0:g.x1)+=hand*(X-q-7.2>2?d.of(1.6,2.2):0);if(d.odds(.5))g.n=2;mono({a,e,g});stepsUp=false;onRoof(g);back(a);break;}
        case 3:{B=d.of(1.1,1.35);Tp=.32;h=3.5;const double X=d.of(6.,6.7),D=d.of(12.6,13.4);Tier a=rect(X,B+.1,D,d.odds(.5)?3:2),e=a;e.n=1;e.z0+=d.of(2.5,2.8);mono({a,e});back(a);break;}
        case 4:{h=3.6;const double X=d.of(5.6,6.2),D=d.of(9.9,10.8);const int m=hand;for(int e:{-1,1}){B=1.05;Tp=.5;hand=e;farOpen=false;const P mid{e*(X/2+B+.28),0,e*m>0?0:d.of(.6,1.6)};In f(b,mid,0);mono({rect(X,B+.1,D,e*m>0?3:2)});if(!entries.empty())entries.back()=entries.back()+mid;}hand=m;
            {const double k=.30+B,z0_=std::max(.1,0.)+2.3,z1_=D+B-.5,high=.15+h*2-.25;b.box(-k,k,-.6,high,z0_,z1_,upM);b.box(-k+.02,k-.02,high-.01,high+.09,z0_-.09,z1_+.05,Quarry);for(int e:{-1,1})b.box(e*.27-.012,e*.27+.012,-.55,high-.02,z0_-.006,z0_+.05,Cast);}break;}
        case 5:{B=1.1;Tp=.8;h=3.7;const double X=d.of(11.4,13.4),D=d.of(10.8,11.8),o=d.of(1.9,2.4),q=d.of(2.6,3.4);Tier u=rect(X,B+.1,D+o,d.odds(.45)?2:1),l=u;l.n=1;l.z0+=o;(hand>0?l.x0:l.x1)+=hand*q;mono({l,u});const double x=hand>0?u.x0-.2:u.x1+.2,w=hand;for(double z:{u.z0+.4,u.z0+(D+o)*.62})b.loft(-.6,.15+h-.7,{x+w*.35,z,.75,.42},{x+w*.1,z,.42,.34},shellM);b.loft(-.6,.15+h-.7,{hand>0?u.x1-.4:u.x0+.4,u.z0+.1,.42,.8},{hand>0?u.x1-.4:u.x0+.4,u.z0-.2,.34,.5},shellM);room({hand>0?u.x0+q*.55:u.x1-q*.55,0,u.z0+D*.45},"under the crown",true);break;}
        case 6:{B=.7;Tp=.45;h=3.6;fins=true;const double X=d.of(10.8,13.6),D=d.of(10.2,11.2);Tier a=rect(X,B+2.1,D,d.odds(.5)?2:1),e=a;e.n=1;inset(e,d.of(2.2,3.));mono({a,e});onRoof(e);break;}
        case 7:{B=1.1;Tp=.6;h=3.7;const double X=d.of(9.8,11.8),D=d.of(9.8,10.6),dp=1.5,z0=dp+2.6+B;mono({rect(X,z0,D,2)});const double W=X/2+B,top=.15+2*h+1.9,r=W-1.5,sp=d.of(1.6,2.4),rise=std::min(top-1.3-sp,r*1.15);for(int e:{-1,1})b.box(e<0?-W:r,e<0?-r:W,-.6,sp,.1,.1+2*dp-.6,shellM);b.arch(0,.1+dp-.3,sp,top,W,dp-.3,r,rise,Kit::Round,shellM);for(int e:{-1,1})b.box(e<0?-W:W-.7,e<0?-W+.7:W,-.6,top-1.1,.1+2*dp-.62,z0-B*.5,shellM);b.box(-W+.02,W-.02,top-1.5,top-1.1,.1+2*dp-.62,z0-.1,shellM);if(d.odds(.6))back(rect(X,z0,D,2));room({0,0,dp*2+.6},"porch",true);hang.push_back({out({0,2.9,dp*2+.7}),top-1.5-2.9-.02});break;}
        case 8:{B=1.2;Tp=.75;h=3.6;const double X=d.of(8.8,10.8),D=d.of(10.,11.);const Tier a=rect(X,B+.1,D,1);outStair=true;mono({a},true);onRoof(a);back(a);outStair=false;break;}
        case 10:{B=1.35;Tp=.95;h=6.3;openHall=true;skylight=false;const double X=d.of(16.,17.2),D=d.of(14.4,15.2);const Tier a=rect(X,B+.1,D,1);mono({a});openHall=false;skylight=true;back(a);      // one room under a saw-tooth roof, shutters in the upright faces
            const int n=4;const double p=(D-2*T-.3)/n,x=X/2-T-.12,y=roofY;for(int i=0;i<n;++i){const double za=a.z0+T+.15+p*i,q=za+p-.02;b.loft(y-.03,y+2.5,{0,(za+q)/2,x,(q-za)/2},{0,za+.16,x-.03,.16},i%2?patchM:upM);for(double u=-x+.5;u<x-1.2;u+=2.6){const double v=std::min(u+2.2,x-.4);b.box(u-.07,u+.01,y+.75,y+2.2,za-.07,za+.05,Concrete);b.box(v-.01,v+.07,y+.75,y+2.2,za-.07,za+.05,Concrete);for(double w=y+.85;w<y+2.1;w+=.21)b.box(u,v,w,w+.05,za-.055,za+.05,Dark);}}break;}
        case 11:{B=1.5;Tp=.5;h=3.6;skylight=false;const double X=d.of(6.4,6.9),D=d.of(12.6,13.2);Tier a=rect(X,B+.1,D,5),e=a;e.n=1;e.z0+=2.6;stairLit=true;mono({a,e});stairLit=false;skylight=true;back(a);      // the mark of the quarter: a slab of six storeys, on its head a gate with a lamp
            const double y=roofY,z=e.z0+1.7,W=X/2+Tp-.06,r_=W-1.35,sp=y+2.3,top=sp+r_+1.25;for(int k:{-1,1})b.box(k<0?-W:r_,k<0?-r_:W,y-.6,sp,z-.62,z+.62,upM);b.arch(0,z,sp,top,W,.62,r_,r_,Kit::Round,upM);hang.push_back({out({0,sp+.35,z}),r_-.37});break;}
        case 12:{B=1.15;Tp=.9;h=4.1;const double X=d.of(18.6,19.8),D=d.of(9.8,10.4);const Tier a=rect(X,B+2.5,D,1);mono({a});back(a);const double W=X/2+B,f=a.z0-B;      // low and long, a walk under a slab along the street
            b.box(-W,W,3.42,3.74,.12,f+.3,upM);const int n=5;for(int i=0;i<=n;++i){const double x=-W+.42+(2*W-.84)*i/n;bool door=false;for(const P& q:entries)door|=std::abs(q.x-x)<1.;if(!door)b.loft(-.6,3.44,{x,.62,.30,.42},{x,.62,.24,.36},footM);}
            for(int i=0;i<4;++i){const double x=(i-1.5)*X*.21;b.loft(roofY-.04,roofY+1.7,{x,a.z1-1.15,.42,.42},{x,a.z1-1.15,.30,.30},patchM);b.box(x-.36,x+.36,roofY+1.69,roofY+1.82,a.z1-1.51,a.z1-.79,Concrete);}break;}
        default:{B=1.2;Tp=.55;h=3.5;const double X=d.of(7.6,9.4),D=d.of(9.8,10.8);const Tier a=rect(X,B+.1,D,1);Tier e=a;if(d.odds(.6)){inset(e,d.of(1.2,1.6));mono({a,e});}else mono({a});back(a);const double r=d.of(1.1,1.4),x=hand>0?e.x0+r+.5:e.x1-r-.5;windTower(x,B+D-r-.7,roofY-.03,roofY+d.of(6.,9.5),r);break;}
        }
        {const auto all_=tops;tops.clear();for(const Top& q:all_)roofLife(q);}
        P lo{1e9,0,1e9},hi{-1e9,0,-1e9};for(const Solid& q:b.all){std::vector<Face> f;if(q.kind==Loft)facesOf(q,0,f);const P r=q.reach();const auto take=[&](P p){lo.x=std::min(lo.x,p.x);lo.z=std::min(lo.z,p.z);hi.x=std::max(hi.x,p.x);hi.z=std::max(hi.z,p.z);};if(f.empty()){take(q.c-r);take(q.c+r);}else for(const Face& g:f)for(P p:g.q)take(p);}block[0]=lo.x;block[1]=hi.x;block[2]=std::min(0.,lo.z);block[3]=hi.z+.1;finish();
    }
};
}
