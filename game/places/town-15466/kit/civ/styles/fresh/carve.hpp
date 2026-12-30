#pragma once
// CARVERS: rooms cut into standing rock. The rock is thick, every opening is a mouth of its own size with an arch over it, whitewashed inside; above the last room the rock ends as weather made it.
// Row for the engine: `carve 0 0 0 0 TYPE SEED`, TYPE 140..149. Frame: front to -z, x 0 = middle, y = 0 the ground, feet 0.6 m under it. The land is taken as level.
//   140 hollow rock   141 two mouths     142 cave terraces  143 needle        144 great mouth
//   145 twin needles  146 mushroom rock  147 walked roof    148 sunken court  149 dove tower
// The place must have PERI_CIV_PLASTER=0: with 1 the engine turns thick Quarry bodies into plaster. `Rock` is drawn as board-marked concrete, so it is not used here.
#include "mono.hpp"
namespace civ::fresh {
struct Carve:Mono {
    using Mono::Mono;
    void traces(const Tier&,const std::vector<Slit>&,double)override{}
    // The rock the house was cut from: a chamber behind the rear door, stone round and over it, and a cliff that rises behind the roof in broken steps.
    void behind(const Tier& t,double c)override{
        const double zf=t.z1+th(0)+.02,W=(t.x1-t.x0)/2+th(0)+.75,cx=(t.x0+t.x1)/2,w=1.95,deep=d.of(3.2,3.9),y0=.13,y1=2.78,zb=zf+deep,zE=zb+d.of(2.2,3.2),x0=cx-W,x1=cx+W,a=c-w,e=c+w;
        if(a-.2>x0+.1)b.box(x0,a-.10,-.6,3.06,zf,zE-.03,shellM);if(e+.2<x1-.1)b.box(e+.10,x1,-.61,3.05,zf,zE-.05,shellM);b.box(a-.11,e+.11,-.62,3.04,zb+.10,zE,shellM);
        b.box(a-.12,e+.12,-.3,y0,zf-.16,zb+.12,Quarry);b.box(a-.12,a,y0-.02,y1+.02,zf-.14,zb+.12,innerM);b.box(e,e+.12,y0-.02,y1+.02,zf-.14,zb+.12,innerM);b.box(a-.02,e+.02,y0-.02,y1+.02,zb,zb+.12,innerM);b.box(a-.12,e+.12,y1,3.02,zf-.12,zb+.13,innerM);
        room({c,y0,zf+deep*.5},"storeroom");
        const int n=std::max(3,int(2*W/2.4));double u=x0-.3;const double lean=d.of(0,6.28);for(int i=0;i<n;++i){const double v=i+1<n?x0+2*W*(i+1+d.of(-.22,.22))/n:x1+.3,top=std::max(5.2,all+d.of(.6,1.4)+2.6*(.5+.5*sure::sin(lean+i*1.7)));double y=3.0+.004*i,f=zf-.10,g=zE+d.of(.2,.9),p=u,q=v+.05;const int m=2+int(d.of(0,1.99));for(int k=0;k<m;++k){const double up=k+1<m?y+(top-y)*d.of(.35,.6):top,back=d.of(.12,.4);
                b.loft(y,up,{(p+q)/2,(f+g)/2,(q-p)/2,(g-f)/2,.12},{(p+q)/2+d.of(-.06,.06),(f+g)/2+back*.4,(q-p)/2-.10,(g-f)/2-back,.30},shellM);y=up-.03;f+=back+d.of(.1,.7);g-=d.of(.3,1.);p+=d.of(.02,.22);q-=d.of(.02,.22);if(g-f<1.||q-p<.7)break;}
            u=v;}
        for(int k:{-1,1}){const double x=k<0?x0:x1,r=d.of(.7,1.1),z=(zf+zE)/2;b.loft(-.6,d.of(3.3,4.6),{x,z,r,(zE-zf)*.44,.3},{x-k*.35,z+.3,r*.55,(zE-zf)*.30,.3},shellM);}      // its flanks run out to the ground
    }
    Sec across(int dir,const Tier& t,double a,double e,double in,double out)const{      // a..e along the side, from `in` behind its face to `out` before it
        const bool fr=dir==0||dir==2;const double f=dir==0?t.z0:dir==1?t.x1:dir==2?t.z1:t.x0,s=dir==0||dir==3?-1:1,p=f-s*in,q=f+s*out;if(fr)return {(a+e)/2,(p+q)/2,(e-a)/2,std::abs(q-p)/2};return {(p+q)/2,(a+e)/2,std::abs(q-p)/2,(e-a)/2};}
    void rock(int dir,const Tier& t,double a,double e,double y0,double y1,double out){if(e-a<.03||y1-y0<.03)return;const Sec s=across(dir,t,a,e,.02,out);b.loft(y0,y1,s,s,shellM);}
    void shell(int dir,const Tier& t,double ua,double ub,double y0,double y1,std::vector<Slit> s,double rag)override{
        const bool fr=dir==0||dir==2;const double U0=fr?t.x0:t.z0,U1=fr?t.x1:t.z1;std::sort(s.begin(),s.end(),[](const Slit& a,const Slit& c){return a.c<c.c;});
        double f=.15+h*std::lround((std::max(y0,.15)-.15)/h);bool first=true;double low=y0;const bool c0=fr&&ua<U0+.001,c1=fr&&ub>U1-.001;
        for(;f+h<=y1+.1;f+=h,first=false){const double hi=std::min(f+h,y1),k=th(f+h/2);const double L=ua-(c0?k:0),R=ub+(c1?k:0);
            for(size_t i=0;i<std::max<size_t>(1,s.size());++i){const double own=d.of(0,.13),out=k+own;if(s.empty()){rock(dir,t,L,R,low,hi,out);break;}
                const Slit& q=s[i];const double a=i?(s[i-1].c+q.c)/2:L,e=i+1<s.size()?(q.c+s[i+1].c)/2:R;const bool door=q.door&&first;const double room_=std::min(q.c-std::max(a,ua),std::min(e,ub)-q.c)-.2,r=std::clamp(q.w/2+d.of(.03,.62),q.w/2+.02,std::max(q.w/2+.03,room_));
                const double foot=door?f:f+.66,line=f+(door?d.of(1.62,1.8):d.of(1.35,1.75)),top=hi-d.of(.42,.62),rise=std::max(.5,top-line);
                if(!door)rock(dir,t,q.c-r-.02,q.c+r+.02,low,foot,out-.05);else if(f>.2)rock(dir,t,q.c-r-.02,q.c+r+.02,low,f-.03,out);
                rock(dir,t,a,q.c-r,low,line,out);rock(dir,t,q.c+r,e,low,line,out);
                const double half=r+.18;const Sec z=across(dir,t,q.c-half,q.c+half,.02,out);b.arch(z.x,z.z,line,hi,half,(fr?z.hz:z.hx),r,rise,d.odds(.5)?Kit::Rise:Kit::Round,shellM,fr?0:M_PI/2);rock(dir,t,a,q.c-half,line,hi,out);rock(dir,t,q.c+half,e,line,hi,out);
                const auto at=[&](double u,double y,double o){const Sec v=across(dir,t,u,u,0,o);const double fz=dir==0?t.z0-o:dir==2?t.z1+o:v.z,fx=dir==1?t.x1+o:dir==3?t.x0-o:v.x;return fr?P{u,y,fz}:P{fx,y,u};};
                if(d.odds(.55)){const double g=.15;b.tube(at(q.c-r-g,line+.1,out),at(q.c,line+.1+2*(rise+g*.6),out),at(q.c+r+g,line+.1,out),.075,shellM);}      // a brow that throws the rain off
                // the rock between two mouths bulges: a foot, a waist, a shoulder
                if(q.c+r+.5<e+(i+1<s.size()?(s[i+1].c-s[i+1].w/2-e)*.5:0)){const double u0=q.c+r+.12,u1=i+1<s.size()?std::max(u0+.2,s[i+1].c-s[i+1].w/2-.75):R-.12;if(u1-u0>.35){const double m=f+h*d.of(.25,.5),w=std::min(.2,(u1-u0)*.2);const double b0=d.of(.16,.36),b1=d.of(.10,.24);Sec A=across(dir,t,u0,u1,-out+.2,out+(first&&low<0?b0+.12:.02)),B_=across(dir,t,u0+w*.4,u1-w*.3,-out+.2,out+b1),C=across(dir,t,u0+w,u1-w,-out+.2,out+.03);A.cut=.06;B_.cut=.09;C.cut=.05;b.loft(low+.012,m,A,B_,shellM);b.loft(m,hi-.05,B_,C,shellM);}}}
            low=hi;}
        if(y1>low+.05){const double k=th(low);const double L=ua-(c0?k:0),R=ub+(c1?k:0);const int edge_=(int(all*10)+(hand>0))%3,n=std::max(1,int(std::lround((R-L)/(edge_==1?1.5:1.15))));const double ph=d.of(0,6.28);double u=L;      // the edge of the rock: one long worn line, low swells and here and there a broken place; no gaps, so no teeth
            for(int i=0;i<n;++i){const double e=i+1<n?L+(R-L)*(i+1+d.of(-.25,.25))/n:R,m=(u+e)/2,swell=.5+.32*sure::sin(m*.37+ph)+.18*sure::sin(m*.93+ph*2.3),broken=edge_!=1&&d.odds(.14)?d.of(.10,.24):0.,top=y1+(edge_==1?.34:rag*(edge_==0?.42:.60)*swell+d.of(0,.05)-broken)+.08,mid=low+(top-low)*.55,out=k+d.of(-.02,.05);
                const double la=i?.05:0,ra=i+1<n?.05:0;Sec A=across(dir,t,u-la,e+ra,.02,out),B_=across(dir,t,u-la+(c0&&!i?.05:0),e+ra-(c1&&i+1==n?.05:0),.02,out-.05),C=across(dir,t,u-la*.4+(c0&&!i?.12:0),e+ra*.4-(c1&&i+1==n?.12:0),-.10,out-(edge_==1?.03:edge_==2?.26:.15));C.cut=edge_==1?.02:.06;b.loft(low,mid,A,B_,shellM);b.loft(mid,top,B_,C,shellM);
                if(edge_==1){const double j_=.004*(i%2);rock(dir,t,u-(i?0:.06),e+(i+1<n?0:.06),top-.02+j_,top+.13+j_,out+.09);}u=e;}}
    }
    // The rock above the last room: uneven masses that grow narrower, the highest off the middle.
    void crest(const Tier& t,double tall,double sharp){
        const double y=roofY-.03,W=(t.x1-t.x0)/2-.30,D=(t.z1-t.z0)/2-.30,cx=(t.x0+t.x1)/2,cz=(t.z0+t.z1)/2;double x=cx,z=cz,hx=W,hz=D,v=y;const int n=3;const double lx=d.of(-.3,.3)*W,lz=d.of(-.1,.35)*D;for(int i=0;i<n;++i){const double q=double(i+1)/n,k=1-(1-sharp)*sure::pow(q,1.5);const double nx=cx+lx*q,nz=cz+lz*q,hx1=W*k,hz1=D*k,up=y+tall*sure::pow(q,.8);b.loft(v,up,{x,z,hx,hz,std::min(hx,hz)*.25},{nx,nz,hx1,hz1,std::min(hx1,hz1)*.35},shellM);x=nx;z=nz;hx=hx1*.94;hz=hz1*.95;v=up-.02;}
        const double r=std::min(W,D);for(int i=0;i<2;++i){const double px=cx+(i?1:-1)*W*d.of(.35,.6),pz=cz+d.of(-.6,.2)*D,w=r*d.of(.24,.36),q=tall*d.of(.45,.8);b.loft(y+.01+.01*i,y+q,{px,pz,w,w*1.15,w*.3},{px+d.of(-.2,.2),pz+.2,w*.4,w*.45,w*.15},shellM);}
    }
    void house(int type){
        static const char* const names[10]={"hollow rock","two mouths","cave terraces","needle","great mouth","twin needles","mushroom rock","walked roof","sunken court","dove tower"};const int t=type%10;layout=names[t];plot={40,40,0,0,1,0};hand=d.odds(.5)?1:-1;static const int sh[4]={Quarry,Tuff,Quarry,Quarry};shellM=sh[int(d.of(0,3.999))];innerM=d.odds(.6)?Bone:Tuff;skylight=false;h=3.3;B=.95;Tp=.55;
        const auto rect=[&](double X,double z0,double D,int n){return Tier{-X/2,X/2,z0,z0+D,n};};const double z=B+.5;
        switch(t){
        case 0:{const double X=d.of(9.,11.5),D=d.of(8.8,9.8);const Tier a=rect(X,z,D,1);mono({a});crest(a,d.of(1.8,3.),.35);break;}
        case 1:{const double X=d.of(6.,7.2),D=d.of(8.8,9.8);const Tier a=rect(X,z,D,2);mono({a});crest(a,d.of(1.6,2.8),.3);break;}
        case 2:{const double X=d.of(9.6,11.8),D=d.of(12.,12.8),f=d.of(2.5,2.8);Tier a=rect(X,z,D,1),e=a;e.z0+=f;(hand>0?e.x0:e.x1)+=hand*d.of(1.6,2.2);mono({a,e});crest(e,d.of(1.4,2.2),.4);break;}
        case 3:{B=1.;Tp=.4;const double X=d.of(5.2,5.8),D=d.of(8.8,9.4);const Tier a=rect(X,B+.5,D,3);mono({a});crest(a,d.of(3.6,5.6),.10);break;}
        case 4:{const double X=d.of(8.4,10.4),D=d.of(8.8,9.6),dp=1.2,z0=2*dp+2.2+B;const Tier a=rect(X,z0,D,2);mono({a});const double W=X/2+B,top=.15+2*h+1.,r=W-1.3,sp=d.of(1.3,2.1),rise=std::min(top-1.1-sp,r*1.3);for(int e:{-1,1}){b.box(e<0?-W:r,e<0?-r:W,-.6,sp,.1,.1+2*dp,shellM);b.box(e<0?-W+.03:W-.8,e<0?-W+.8:W-.03,-.6,top-.8,.08+2*dp,z0-B*.5,shellM);b.loft(-.6,sp+rise*.7,{e*(r+(W-r)*.55),.25,(W-r)*.40,.6,.15},{e*(r+(W-r)*.6),.5,(W-r)*.3,.45,.1},shellM);}b.arch(0,.1+dp,sp,top,W,dp,r,rise,Kit::Rise,shellM);b.box(-W+.05,W-.05,top-1.02,top-.62,.08+2*dp,z0-.1,shellM);for(int i=0;i<3;++i){const double x=-W*.62+W*.62*i+d.of(-.3,.3),w=d.of(.9,1.5);b.loft(top-.03-.01*i,top+d.of(.5,1.5),{x,.1+dp,w,dp*.9,.3},{x+.2,.3+dp,w*.45,dp*.4,.2},shellM);}room({0,0,dp*2+.6},"porch",true);crest(a,d.of(1.6,2.6),.35);break;}
        case 5:{const double X=d.of(5.2,5.6),D=d.of(8.8,9.4);const int m=hand;B=.85;Tp=.4;for(int e:{-1,1}){hand=e;farOpen=false;const P mid{e*(X/2+B+.32),0,e*m>0?0:d.of(.6,1.4)};In f(b,mid,0);const Tier a=rect(X,B+.5,D,e*m>0?3:2);mono({a});if(!entries.empty())entries.back()=entries.back()+mid;crest(a,d.of(2.2,4.2),.14);}hand=m;break;}
        case 6:{B=.9;Tp=.75;const double X=d.of(9.6,11.4),D=d.of(9.,9.8),o=d.of(1.5,1.9),q=d.of(1.8,2.4);Tier u=rect(X,B+.5,D+o,1),l=u;l.z0+=o;(hand>0?l.x0:l.x1)+=hand*q;mono({l,u});crest(u,d.of(1.8,2.8),.3);for(double v:{u.z0+.5,u.z0+(D+o)*.62})b.loft(-.6,.15+h-.6,{hand>0?u.x0+.3:u.x1-.3,v,.7,.55,.2},{hand>0?u.x0+.1:u.x1-.1,v,.5,.42,.12},shellM);break;}
        case 7:{B=1.;Tp=.7;const double X=d.of(7.6,9.4),D=d.of(8.8,9.8);mono({rect(X,B+.5,D,d.odds(.5)?2:1)},true);break;}
        case 8:{const double X=d.of(7.4,9.4),D=d.of(8.6,9.4),c=d.of(3.2,3.8),z0=c+B+.5;const Tier a=rect(X,z0,D,d.odds(.5)?2:1);mono({a});crest(a,d.of(1.4,2.4),.4);const double W=X/2+B,H=d.of(1.9,2.7),g=entries.empty()?0:std::clamp(entries.back().x-hand*1.3,-W+2.2,W-2.2);
            const auto wild=[&](double x0,double x1,double z_0,double z_1){const bool ax=x1-x0>z_1-z_0;const double l=ax?x1-x0:z_1-z_0;const int n=std::max(1,int(l/1.5));for(int i=0;i<n;++i){const double u=l*i/n,v=l*(i+1)/n,p=H*d.of(.7,1.15);const Sec s=ax?Sec{x0+(u+v)/2,(z_0+z_1)/2,(v-u)/2,(z_1-z_0)/2}:Sec{(x0+x1)/2,z_0+(u+v)/2,(x1-x0)/2,(v-u)/2};Sec q=s;q.hx-=ax?.06:.2;q.hz-=ax?.2:.06;q.cut=.08;b.loft(-.6,p*.5,s,s,shellM);b.loft(p*.5,p,s,q,shellM);}};
            wild(-W,g-.85,.15,.85);wild(g+.85,W,.15,.85);b.box(g-.84,g+.84,-.5,.02,-.05,1.,Quarry);for(int e:{-1,1})wild(e<0?-W:W-.7,e<0?-W+.7:W,.86,z0-B*.75);b.box(-W+.72,W-.72,-.3,-.012,.88,z0-B*.6,Quarry);room({g,0,2.},"court",true);entries.back()={g,0,-.6};break;}
        default:{const double X=d.of(5.6,6.8),D=d.of(8.8,9.6);const Tier a=rect(X,z,D,d.odds(.5)?2:1);mono({a});const double r=d.of(1.05,1.35),tx=(hand>0?-1:1)*(X/2-r-.4),tz=z+D-r-.5,H=roofY+d.of(4.,6.);b.loft(roofY-.03,H,{tx,tz,r*1.15,r*1.15,.2},{tx,tz,r*.85,r*.85,.2},shellM);b.loft(H-.01,H+.5,{tx,tz,r*.98,r*.98,.25},{tx,tz,r*.5,r*.5,.2},shellM);for(int i=0;i<4;++i){const double y=roofY+1.1+i*(H-roofY-1.4)/4,w=r*(1.15-.3*(y-roofY)/(H-roofY));b.box(tx-w-.16,tx+w+.16,y,y+.07,tz-w-.16,tz+w+.16,Timber);}break;}
        }
        P lo{1e9,0,1e9},hi{-1e9,0,-1e9};for(const Solid& q:b.all){std::vector<Face> f;if(q.kind==Loft)facesOf(q,0,f);const P r=q.reach();const auto take=[&](P p){lo.x=std::min(lo.x,p.x);lo.z=std::min(lo.z,p.z);hi.x=std::max(hi.x,p.x);hi.z=std::max(hi.z,p.z);};if(f.empty()){take(q.c-r);take(q.c+r);}else for(const Face& g:f)for(P p:g.q)take(p);}block[0]=lo.x;block[1]=hi.x;block[2]=std::min(0.,lo.z);block[3]=hi.z+.1;finish();
    }
};
}
