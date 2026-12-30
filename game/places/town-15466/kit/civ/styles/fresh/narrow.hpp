#pragma once
// NARROW MONOLITH HOUSES for closed rows. Row: `mono W D 0 0 TYPE SEED SIDES`; TYPE 130 the gap, 131 the roof stair, 132 the brow; W 5..8, D 7..10 (0: the seed decides).
// SIDES: 1 a neighbour touches the left (-x), 2 the right (+x), 3 both. A touching side is shut; a side that stands free gets a few small high openings and nothing that sticks out.
// Frame: x 0 = middle of the lot, front to -z, y 0 = the street at the door. Everything stays in z 0..D. Feet 5 m deep, rear and sides tight against earth up to 3 m.
// Lot beside lot, no space between: the house reaches 3 cm over its right line and begins 1 cm inside the left one. The front is 1.5 cm open at the line, a joint with the two party walls behind it. Tops and ends of left and right walls differ by some millimetres, so that not even twins share a plane.
#include "mono.hpp"
namespace civ::fresh {
struct NarrowSize {double W,D,x0,x1,z0,z1,wall,high,door;int homes,storeys;double B,Tp,h,zf;int hand;double slide,gap,lean;bool second,slit;};      // wall: top of the side walls; high: with the hut and what stands on the roof; door: x of the street door
inline NarrowSize narrowSize(int type,unsigned seed,double W=0,double D=0){      // cheap: no house is built
    Dice d(seed*7919ull+unsigned(type)*131+3);NarrowSize s{};const double w=d.of(0,12.999),p=d.of(0,6.999),n=d.of(0,1),h=d.of(0,1),b=d.of(0,1),t=d.of(0,1);s.hand=d.odds(.5)?1:-1;s.slide=d.of(0,1);s.gap=d.of(0,1);s.lean=d.of(0,1);s.second=d.odds(.7);s.slit=d.odds(.6);
    s.W=std::clamp(W>0?W:5+.25*std::floor(w),5.,8.);s.D=std::clamp(D>0?D:7+.5*std::floor(p),7.,10.);const bool brow=type==132;s.storeys=brow?1:type==131?(n<.45?1:2):(n<.5?2:3);
    s.B=std::min(.50+(s.D-7)*.09+.22*b,s.D<7.4?.46:.95);s.Tp=s.B*(.45+.3*t);s.zf=s.B+.29+(brow?.30:0);
    const double in=s.D-.09-s.zf-.48;s.h=brow?4.2+.8*h:std::min(3.+.5*h,.185*std::floor((in-1.51)/.26+1e-9));
    const double y=.04+s.h*s.storeys;s.wall=y+(type==131?1.04:brow?.55:.46);s.high=y+(type==131?2.75:2.6);s.homes=1;s.x0=-s.W/2+.01;s.x1=s.W/2+.03;s.z0=0;s.z1=s.D;
    const double T=.24,far=s.hand>0?s.x0+.02+T:s.x1-.02-T,g=brow?1.9:1.35;s.door=far+s.hand*(.35+g/2+.18*s.slide);return s;
}
struct Narrow:Mono {
    using Mono::Mono;static constexpr double Foot=-5;
    // Cast plates before a plain wall, with real joints; left open at the holes. dir 1 right, 2 back, 3 left
    void plate(int dir,double at,double u0,double u1,double y0,double y1,double proud,const std::vector<Hole>& H,int m){
        if(u1-u0<.05||y1-y0<.05)return;for(const Hole& q:H){if(q.x1<u0+.01||q.x0>u1-.01||q.y1<y0+.01||q.y0>y1-.01)continue;const double a=std::max(y0,q.y0),c=std::min(y1,q.y1);plate(dir,at,u0,u1,y0,a,proud,H,m);plate(dir,at,u0,u1,c,y1,proud,H,m);plate(dir,at,u0,std::max(u0,q.x0),a,c,proud,H,m);plate(dir,at,std::min(u1,q.x1),u1,a,c,proud,H,m);return;}
        if(dir==2)b.box(u0,u1,y0,y1,at-.02,at+proud,m);else if(dir==1)b.box(at-.02,at+proud,y0,y1,u0,u1,m);else b.box(at-proud,at+.02,y0,y1,u0,u1,m);
    }
    void plates(int dir,double at,double u0,double u1,double top,double proud,std::vector<Hole> H){
        for(Hole& q:H){q.x0-=.015;q.x1+=.015;q.y0-=.015;q.y1+=.015;}double y=Foot;bool turn_=false;while(y<top-.02){double g=y+own_.of(1.05,1.75);if(top-g<.6)g=top;const int n=std::max(1,int(std::ceil((u1-u0)/3.1)));double a=u0;for(int i=0;i<n;++i){const double e=i+1<n?u0+(u1-u0)*(i+1+(turn_?.18:-.18)+(dir==1?.05:0))/n:u1;const int m_=own_.odds(.09)?patchM:upM;if(coatM<0)plate(dir,at,a+(i?.003:0),e-(i+1<n?.003:0),y,g-(g<top?.012:0),proud,H,m_);a=e;}turn_=!turn_;y=g;}
        if(coatM>=0){coating=true;plate(dir,at,u0,u1,Foot,foot_,proud,H,Ashlar);plate(dir,at,u0,u1,foot_+.002,foot_+.13,proud+.035,H,Quarry);plate(dir,at,u0+.01,u1-.01,foot_+.132,top-.01,proud-.02,H,footM==Concrete?int(Cast):int(Concrete));
            for(double z=foot_+.132;z<top-.05;){const double g=top;const int k=1;const double lean=panel_.of(-.2,.2);double a=u0;for(int i=0;i<k;++i){const double e=i+1<k?u0+(u1-u0)*(i+1+lean)/k:u1;plate(dir,at,a+(i?.006:0),e-(i+1<k?.006:0),z,g-(g<top?.013:0),proud-.004,H,coatM);a=e;}z=g;}coating=false;}
    }
    void narrow(int type,unsigned seed,double W_,double D_,int sides){
        const NarrowSize s=narrowSize(type,seed,W_,D_);const bool brow=type==132,walk=type==131;layout=brow?"brow":walk?"narrow roof stair":"narrow gap";plot={40,40,0,0,1,0};hand=s.hand;h=s.h;B=s.B;Tp=s.Tp;const int N=s.storeys;all=.04+h*N;Tp=std::max(Tp,B-.0349*all);
        static const int mix_[8][3]={{Concrete,Concrete,Cast},{Quarry,Concrete,Cast},{Tuff,Tuff,Bone},{Cast,Cast,Concrete},{Granite,Concrete,Cast},{Tuff,Bone,Tuff},{Granite,Cast,Concrete},{Quarry,Tuff,Cast}};static const int door_[6]={Ceramic,Ochre,Sage,Brick,Rose,Timber},cl_[4]={Wool,Saffron,Indigo,Olive};      // the stones and paints of the wide houses
        own_=Dice(seed*4099ull+unsigned(type)+977);mixed=true;ownCope=true;const int pick=int(own_.of(0,7.999));footM=mix_[pick][0];upM=mix_[pick][1];patchM=mix_[pick][2];portalM=door_[int(own_.of(0,5.999))];if((sides&64)&&(portalM==Brick||portalM==Rose))portalM=Ashlar;/* put-portal.py */clothM=cl_[int(own_.of(0,3.999))];shellM=footM;innerM=shellM==Cast?Concrete:Cast;cast=int(own_.of(0,2.999));dressUp(seed*2741u+unsigned(type)*31u+77u,true);
        const Tier t{s.x0+(sides&1?.018:.085),s.x1-(sides&2?.024:.085),s.zf,s.D-.09,N};const double S_=.30,sx=(hand>0?t.x1:t.x0)-hand*(T+.56),in=brow?(hand>0?t.x1-T:t.x0+T):sx-hand*.55,far=hand>0?t.x0+T:t.x1-T,len=run(h),zs=t.z1-T-.78-len,zp=(t.z0+t.z1)/2+.2*(s.lean-.5),fx0=s.x0,fx1=s.W/2-.005;
        Own own(*this);const double lo=std::min(in,far),hi=std::max(in,far),gw=brow?1.9:1.35;
        // the gaps of the front: they run from the ground to the sky
        std::vector<Slit> gaps{{s.door,gw,1}};{const double from=s.door+hand*gw/2,room_=std::abs(in-from);if(s.second&&room_>1.5){const double w=std::min(room_-.8,.85+.55*s.gap);gaps.push_back({from+hand*room_/2,w});}if(!brow&&s.slit)gaps.push_back({sx,.44});}
        std::sort(gaps.begin(),gaps.end(),[](const Slit& a,const Slit& c){return a.c<c.c;});
        // deep single windows where the front has the wall for one
        wins.clear();for(int k=brow?0:1;k<N;++k){const double y=.04+h*k,w=own_.of(.7,1.15),l=own_.of(.8,1.4),low=own_.of(.85,1.1);if(!own_.odds(.7))continue;for(int i=0;i<12;++i){const double c=own_.of(lo+.35+w/2,hi-.35-w/2);bool ok=true;for(const Slit& q:gaps)ok&=std::abs(q.c-c)>w/2+q.w/2+.36;if(ok){wins.push_back({0,c,w,y+low,std::min(y+low+l,y+h-S_-.4)});break;}}}
        const double ytop=.04+h*N,pr=walk?1.04:brow?.55:.46;
        std::vector<Hole> side_[2],rear;
        for(int k=0;k<N;++k){const double y=.04+h*k,y1=y+h-S_;const bool last=k+1==N;const double a=k?y-.02:Foot;
            slab(t.x0+(k?0:.02),t.x1-(k?0:.02),t.z0+(k?0:.02),t.z1-(k?0:.02),y,k?S_:.42,Concrete,k?sx-.5:0,k?sx+.5:0,k?zs:0,k?zs+len:0);
            std::vector<Hole> F,R,A[2];for(const Slit& q:gaps){if(q.door&&!k){F.push_back({q.c-.5,q.c+.5,y,y+2.2,2});if(y1-.3-3.02>.35)F.push_back({q.c-gw/2+.08,q.c+gw/2-.08,3.02,y1-.3,1});}else F.push_back({q.c-q.w/2+.05,q.c+q.w/2-.05,y+(k?.72:.80),y1-.40,4});}for(const Win& q:wins)if(q.y0>y&&q.y1<y+h)F.push_back({q.c-q.w/2+.04,q.c+q.w/2-.04,q.y0+.03,q.y1-.03,4});
            if(k){const double w=hi-lo;if(w>4.2)for(int e:{-1,1})R.push_back({(lo+hi)/2+e*w*.25-.42,(lo+hi)/2+e*w*.25+.42,y+1.,y+2.05,1});else R.push_back({(lo+hi)/2-.5,(lo+hi)/2+.5,y+1.,y+2.05,1});}
            for(int e:{0,1})if(!(sides&(e?2:1))){const bool st=!brow&&(e?1:-1)==hand;if(!k&&!brow)continue;if(st)continue;for(double z:{(t.z0+T+zp)/2,(zp+t.z1-T)/2})A[e].push_back({z-.24,z+.24,y+(brow?h-1.35:1.35),y+(brow?h-.75:2.1),1});}      // small and high: a neighbour may stand an arm's length away
            leaf(0,t.z0,t.x0,t.x1,a,y1+.01,F,innerM);leaf(2,t.z1,t.x0,t.x1,a,y1+.01,R,innerM);for(int e:{0,1})leaf(e?1:3,e?t.x1:t.x0,t.z0+T-.01,t.z1-T+.01,a,y1+.01,A[e],innerM);
            rear.insert(rear.end(),R.begin(),R.end());for(int e:{0,1})side_[e].insert(side_[e].end(),A[e].begin(),A[e].end());
            if(!last||walk)flight({sx,y,zs},0,h,.9,Ashlar);if(k)well(sx-.5,sx+.5,zs,zs+len,y,(hand>0?1:2)|(!last||walk?0:4));
            const double p=brow?t.x0+T-.01:hand>0?far-.01:in+.12,r=brow?t.x1-T+.01:hand>0?in-.12:far+.01,c=hand>0?r-.62:p+.62;wall(p,r,zp,.14,y-.02,y1+.01,{{c-.45,c+.45,y,y+2.1,2,-1}},k%2?Lime:Plaster);
            const double m=(p+r)/2;room({m,y,(t.z0+T+zp)/2},!k?"kitchen":"living");room({m,y,(zp+t.z1-T)/2},!k&&N>1?"living":"sleeping");
            if(r-p>4.2){steps.push_back(out({m,y,(zp+t.z1-T)/2}));if(k)steps.push_back(out({m,y,(t.z0+T+zp)/2}));}      // a broad room: the way from its door to its middle stays free of furniture
        }
        // the shell of the front: pieces between the gaps, ends straight at the lines of the lot
        {double at=fx0;std::vector<std::array<double,2>> R;for(const Slit& q:gaps){R.push_back({at,q.c-q.w/2});at=q.c+q.w/2;}R.push_back({at,fx1});const double flat=ytop+pr+.09;
            for(const auto& r:R){const double o=own_.of(0,.045),top=flat+(brow?0:cast==1?.05*std::floor(own_.of(0,2.999)):.28*std::floor(own_.of(0,2.999)));double y=Foot;int i=0;shellM=footM;while(y<top-.05){double g=i?y+(cast==1?own_.of(.9,1.5):cast==2?own_.of(3.6,6.):own_.of(2.1,3.6)):own_.of(.35,.9);if(top-g<.7)g=top;around(0,t,r[0],r[1],false,false,y,g-(g<top?.012:0),std::max(0.,o+(i%2?.035:0)+own_.of(-.01,.01)));shellM=g>2.4?upM:footM;y=g;++i;}
                if(!brow)for(double u=r[0]+.003;u<r[1]-.01;){double w=own_.of(.95,1.6);if(r[1]-.003-u-w<.5)w=r[1]-.003-u;b.box(u+.004,u+w-.004,top-.02,top+.105,t.z0-th(top)-o-.15,t.z0+T+.05,own_.odds(.2)?patchM:roofM_!=Concrete?roofM_:upM==Concrete?int(Cast):int(Concrete));u+=w;}
                if(coatM>=0){shellM=footM;coatWall(0,t,r[0],r[1],false,false,Foot,flat,.07,.05);}
                if(coatM<0){coating=true;const int was=shellM;const double keep_=foot_;shellM=upM==Concrete?int(Cast):int(Concrete);foot_=1e9;around(0,t,r[0]+.012,r[1]-.012,false,false,Foot,flat-.02,-.018);foot_=keep_;shellM=was;coating=false;}
                for(double u=r[0]+.04;u<r[1]-.25;){const double w=std::min(own_.of(.55,1.15),r[1]-.04-u),hh=own_.of(.16,.34),k=o+own_.of(.045,.07);if(own_.odds(.88))b.box(u+.006,u+w-.006,-.6,hh,t.z0-B-k,t.z0-B+.2,Quarry);u+=w;}}      // worn stones at the foot
            for(const Slit& q:gaps)if(!q.door)b.loft(Foot,.70,{q.c,t.z0-B*.31,q.w/2+.02,B*.31+.01},{q.c,t.z0-B*.18,q.w/2+.02,B*.18+.01},Ashlar);}
        shellM=upM;
        {const double c=s.door,w=gw/2;b.box(c-w-.02,c+w+.02,Foot,.026,t.z0-B-.02,t.z0+.01,Quarry);const double f=t.z0-B*.82;b.box(c-w-.03,c+w+.03,2.78,2.99,f,t.z0+.03,portalM);for(int e:{-1,1}){const double u=c+e*(w-.05);b.box(u-.07,u+.07,-.2,2.79,t.z0-.22,t.z0+.02,portalM);}hang.push_back({out({c+.2*hand,2.42,t.z0-.33}),.37});entries.push_back({c,0,-.45});      // threshold, lintel and posts in the colour of the house, its lamp under the lintel
            const double u=c-hand*(w-.20);riser(u,t.z0-.11,3.0,ytop+.1,.042,Rust);}
        // a brow: the mass over the door that keeps rain and sun off
        if(brow){const double y0=std::max(3.25,ytop-1.05-.35*s.lean),y1=ytop+.86;double a=fx0;const int n=s.W>6.4?3:2;for(int i=0;i<n;++i){const double e=i+1<n?fx0+(fx1-fx0)*(i+1+own_.of(-.12,.12))/n:fx1,z=t.z0-B-.24-own_.of(0,.05);Sec A{(a+e)/2,(z+.18+t.z0+.03)/2,(e-a)/2-.007,(t.z0+.03-z-.18)/2},C{(a+e)/2,(z+t.z0+.03)/2,(e-a)/2-.007,(t.z0+.03-z)/2};A.cut=C.cut=.03;b.loft(y0,y1,A,C,i==1?patchM:upM);drips((a+e)/2+own_.of(-.4,.4),y0+.5,z+.09,.08,.45,own_.of(.5,.9));a=e;}}
        // roof, parapets, copings; the left wall ends 8 mm under the right one
        {const double y=ytop,x0=t.x0,x1=t.x1;roofY=y;const double cx=(lo+hi)/2,cz=(zp+t.z1-T)/2;if(brow)slab(x0,x1,t.z0,t.z1,y,S_,roofM_,cx-.7,cx+.7,cz-.5,cz+.5);else slab(x0,x1,t.z0,t.z1,y,S_,roofM_,walk?sx-.5:0,walk?sx+.5:0,walk?zs:0,walk?zs+len:0);
            leaf(0,t.z0,x0,x1,y-.02,y+pr,{},innerM);leaf(2,t.z1,x0,x1,y-.02,y+pr,{},innerM);for(int e:{0,1})leaf(e?1:3,e?x1:x0,t.z0+T-.01,t.z1-T+.01,y-.02,y+pr+(e?.004:-.004),{},innerM);
            plates(3,x0,t.z0+.10,t.z1-.012,y+pr-.012,.018,side_[0]);plates(1,x1,t.z0+.13,t.z1-.020,y+pr-.004,.024,side_[1]);plates(2,t.z1,s.x0+.004,s.W/2-.004,y+pr-.008,own_.of(.030,.042),rear);
            for(int e:{0,1}){const double q=y+pr+(e?.004:-.004);const double a=e?x1-T-.05:s.x0+.003,c=e?s.W/2-.003:x0+T+.05;for(double z=t.z0+T+.055;z<t.z1-T-.06;){double w=own_.of(.95,1.6);if(t.z1-T-.055-z-w<.5)w=t.z1-T-.055-z;b.box(a,c,q-.025,q+.07,z+.004,z+w-.004,own_.odds(.2)?patchM:int(Concrete));z+=w;}}
            for(double x=s.x0+.003;x<s.W/2-.01;){double w=own_.of(.95,1.6);if(s.W/2-.003-x-w<.5)w=s.W/2-.003-x;b.box(x+.004,x+w-.004,y+pr-.028,y+pr+.076,t.z1-T-.05,s.D-.002,own_.odds(.2)?patchM:int(Concrete));x+=w;}
            Top q{out({x0,y,t.z0}),out({x1,y,t.z1}),walk,pr,{}};const auto way=[&](double a,double c,double e,double g){q.keep.push_back({std::min(a,c),std::max(a,c),e,g});};
            if(walk){const double zb=zs+len,H=2.5;way(sx-.9,sx+.9,zs-.5,t.z1);way(far,sx,zb-.1,t.z1);room({(in+far)/2,y,(t.z0+zp)/2+.3},"roof",true);way((in+far)/2-.5,(in+far)/2+.5,(t.z0+zp)/2-.2,t.z1);well(sx-.5,sx+.5,zs,zs+len,y,(hand>0?1:2)|4);for(int e:{0,1})b.box(e?sx+.50:sx-.62,e?sx+.62:sx-.50,y-.02,y+H-.18,zs-.1,zb-.9,innerM);b.box(sx-.62,sx+.62,y-.02,y+H-.18,zs-.22,zs-.09,innerM);const double o=(hand>0?t.x1:t.x0)-hand*.012,i=sx-hand*.80;b.box(std::min(o,i),std::max(o,i),y+H-.20,y+H-.05,zs-.34,std::min(zb+.30,t.z1-.02),Concrete);}
            if(brow){for(int e:{-1,1}){b.box(cx+e*.78-.08,cx+e*.78+.08,y-.31,y+.34,cz-.66,cz+.66,innerM);b.box(cx-.71,cx+.71,y-.312,y+.336,cz+e*.58-.08,cz+e*.58+.08,innerM);}b.box(cx-.80,cx+.80,y+.33,y+.36,cz-.60,cz+.60,Pane);b.box(cx-.025,cx+.025,y+.325,y+.375,cz-.62,cz+.62,Dark);way(cx-1.,cx+1.,cz-.8,cz+.8);}      // a real opening with glass over it
            tops.push_back(q);}
        for(int e:{0,1})if(!(sides&(e?2:1))){      // endwall.py: a side no neighbour stands against
            Dice m=panel_;m.of(0,1);if(e)m.of(0,1);const int dir=e?1:3;const double at=e?t.x1:t.x0,skin_=e?.024:.018,u0=t.z0+.32,u1=t.z1-.14,top=ytop+pr-.10;std::vector<std::array<double,4>> used;for(const Hole& q:side_[e])used.push_back({q.x0-.08,q.x1+.08,q.y0-.08,q.y1+.08});
            const auto free_=[&](double a,double c,double y0,double y1){for(const auto& q:used)if(c>q[0]&&a<q[1]&&y1>q[2]&&y0<q[3])return false;return true;};const auto X=[&](double o){return e?at+o:at-o;};
            for(int k=1;k<=N;++k){const double y=.04+h*k-.24;for(double u=u0;u<u1-.02;){double w=m.of(.8,1.5);if(u1-u-w<.5)w=u1-u;plate(dir,at,u+.003,u+w-.003,y,y+.10,skin_+.055,{},Quarry);u+=w;}}
            const double pipe=m.odds(.5)?u0+.40:u1-.40,o=skin_+.115;used.push_back({pipe-.18,pipe+.18,-1,top});
            b.rod({X(o),.22,pipe},{X(o),top-.30,pipe},.045,Rust);b.rod({X(o),.22,pipe},{X(o+.07),.12,pipe},.045,Rust);b.box(std::min(X(-.01),X(o+.07)),std::max(X(-.01),X(o+.07)),top-.31,top-.07,pipe-.11,pipe+.11,Rust);
            for(double y=.8;y<top-.4;y+=1.55){b.rod({X(o),y,pipe},{X(o),y+.05,pipe},.058,Dark);b.box(std::min(X(-.01),X(o)),std::max(X(-.01),X(o)),y+.005,y+.045,pipe-.02,pipe+.02,Dark);}
            {const double c=pipe<(u0+u1)/2?pipe+m.of(.55,.80):pipe-m.of(.55,.80),w=m.of(.16,.21),y0=m.of(1.0,1.2),y1=y0+m.of(.45,.6);if(free_(c-w,c+w,y0,y1)){used.push_back({c-w-.1,c+w+.1,0,y1+.2});const int lid[4]={Dark,Olive,Rust,Quarry};plate(dir,at,c-w,c+w,y0,y1,skin_+.12,{},Quarry);plate(dir,at,c-w+.025,c+w-.025,y0+.025,y1-.025,skin_+.132,{},lid[int(m.of(0,3.999))]);b.rod({X(skin_+.05),.02,c},{X(skin_+.05),y0+.01,c},.016,Dark);}}
            const int mend=coatM<0?patchM:coatM==White?int(Pale):coatM==Plaster?int(Pale):int(Plaster);const int many=2+int(m.of(0,2.999));for(int i=0;i<many;++i)for(int n=0;n<12;++n){const double w=m.of(.55,1.5),l=m.of(.45,1.25),a=m.of(u0+.05,std::max(u0+.06,u1-w-.05)),y=m.of(foot_+.25,std::max(foot_+.26,top-l-.3)),dx=m.of(.10,.28),dy=m.of(.08,.22);if(a+w+dx>u1||!free_(a,a+w+dx,y,y+l+dy))continue;
                used.push_back({a-.3,a+w+dx+.3,y-.2,y+l+dy+.2});plate(dir,at,a,a+w,y,y+l,skin_+.007,{},mend);plate(dir,at,a+dx,a+w+dx,y+dy,y+l+dy,skin_+.004,{},mend);break;}
            for(double u=u0;u<u1-.3;){const double w=std::min(m.of(.5,1.05),u1-u),hh=m.of(.18,.42);if(m.odds(.85))plate(dir,at,u+.006,u+w-.006,-.6,hh,skin_+m.of(.05,.10),{},Quarry);u+=w;}
        }
        {std::array<std::vector<Slit>,4> s_;s_[0]=gaps;overDoor=2.94;windowsIn(t,s_,.04,ytop+pr,S_,-1,0,0,true);}winLife(t,wins,gaps,true);wins.clear();{const auto all_=tops;tops.clear();for(const Top& q:all_)roofLife(q);}
        block[0]=-s.W/2;block[1]=s.W/2;block[2]=0;block[3]=s.D;const auto way_=doors;doors.erase(std::remove_if(doors.begin(),doors.end(),[&](const Way& w){return w.at.y<.5&&std::abs(w.at.z-t.z0)<.6;}),doors.end());finish();doors=way_;      // the street door has its lamp under the lintel: no second one on the wall beside it
    }
};
}
