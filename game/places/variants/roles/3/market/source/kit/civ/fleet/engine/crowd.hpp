#pragma once
// CROWD. The same person at three costs (order of 22 December). Distances are "as seen without zoom": pixel angle times way / 0.001019.
//   near   up to about 8 m    Person (people.hpp): the smooth distance field with face, fingers, folds. The ray starts where it enters the
//                             Figure, blown up by 5 cm, so rays that miss the person cost next to nothing.
//   middle up to about 60 m   Figure: 45 to 65 exact round bodies (tapered rods with round ends, ellipsoids) on the same joints, with the same
//                             radii, clothes and colours. Solved directly, no steps, no facets.
//   far                       Card: for one pose the stored mean of a Figure from 24 directions: how much skin, hair, cloth ... fills each
//                             8 cm, and which way it faces. The person's own colours come in afterwards, so one card serves many people.
// Between two levels both are drawn and mixed, person by person (Fade): nobody changes at once, and never everybody together.
#include "people.hpp"
#include <vector>
namespace civ::life {
enum Goods {Wood=17,Straw=18,Crust=19,Broth=20,Stuffs=21};                                                                            // things in people's hands: round bodies too, group 7
struct Prim {int m=Skin;bool egg_=false,cut=false,dome=false,hung=false;      // dome: part of a hat, ends at its edge; hung: part of a coat, ends at its hem
    V a,b;float ra=0,rb=0,m0=0,rr=0,d2=0;Frame f;V r;};
struct Figure {
    static constexpr int most_=112;Prim q[most_];bool full=false;                    // full: more bodies than fit, the last ones are lost (reachcheck.cpp fails then); never written outside
    Prim& more(){if(n>=most_){full=true;return q[most_-1];}return q[n++];}
    int n=0,from[9]={0};Person::Ball ball[8]{};V lo,hi,mid;Frame hd,pel,che;float hs=1,H=1.72f,k=1,cut=0;Who w;V hue[Stuffs];Tailor ct;V sh[2],el[2];float gap=1,hem=-9,soft=.02f,blink=0,smile=0;V gaze[2];
    void rod(int m,V a,V b,float ra,float rb){Prim& p=more();p.m=m;p.cut=p.dome=p.hung=false;p.a=a;p.b=b;p.ra=ra;p.rb=rb;const V d=b-a;p.m0=dot(d,d);p.rr=ra-rb;p.d2=p.m0-p.rr*p.rr;if(p.d2<1e-7f){p.b=a+V{0,1e-3f,0};p.ra=p.rb=std::max(ra,rb);p.m0=1e-6f;p.rr=0;p.d2=1e-6f;}}
    void oval(int m,const Frame& f,V c,V r){Prim& p=more();p.m=m;p.dome=p.hung=false;p.egg_=true;p.f=f;p.f.o=f.out(c);p.r=r;}
    Figure()=default;
    explicit Figure(const Person& P):hd(P.hd),pel(P.pel),che(P.che),hs(P.hs),H(P.H),k(P.k),w(P.w),ct(P.ct){
        const bool coat=w.coat>0;const float f=(w.shape+1)/2,fat=w.build*w.build,bw=P.bw,easy=coat?ct.easy+.0055f*k:(.0075f+.007f*w.loose+.0061f)*k,h=hs,extra=w.vest?.0065f*k:0;for(int i=0;i<7;++i)ball[i]=P.ball[i];lo=P.lo;hi=P.hi;mid=mix(lo,hi,.5f);for(int i=0;i<2;++i){sh[i]=P.sh[i];el[i]=P.el[i];}cut=w.sleeve*.318f*H;gap=w.gap;blink=P.s.blink;smile=P.s.smile;for(int i=0;i<2;++i)gaze[i]=P.gaze[i];over=P.proud()<.02f;for(int i=0;i<2;++i){lg[i]=P.lg[i];hip_[i]=P.hip[i];}soft=.011f*H;if(w.skirt)hem=mix(mix(P.kn[0],P.an[0],.62f),mix(P.kn[1],P.an[1],.62f),.5f).y;
        from[0]=n;                                                                                       // head
        oval(Skin,hd,V{0,.034f,.012f}*h,V{.0750f,.0905f,.0958f}*h);oval(Skin,hd,V{0,-.030f,-.028f}*h,V{.0580f*mix(1,w.jaw,.5f)+.006f*w.full,.0800f,.0615f}*h);rod(Skin,hd.out(V{0,-.066f,-.050f}*h),hd.out(V{0,-.0975f,-.0690f}*h),.031f*w.jaw*h,.0165f*h);
        if(!w.veil)rod(Skin,hd.out(V{0,.012f,-.0835f}*h),hd.out(V{0,-.0275f,-.0855f-.0195f*w.noseL}*h),.0062f*h,.0105f*mix(1,w.noseW,.5f)*h);for(float e:{1.f,-1.f})oval(Skin,hd,V{e*.0790f,-.002f,.012f}*h,V{.0075f,.0290f*w.ear,.0165f*w.ear}*h);
        const float th=w.hair==Short?.0065f:w.hair==Curly?.028f:w.hair==Bob?.016f:w.hair==Long?.014f:.0088f;if(w.hair!=Shaved){oval(Locks,hd,V{0,.034f,.012f}*h,V{.0745f+th,.0900f+th,.0955f+th}*h);
            if(w.hair==Bob){for(float e:{1.f,-1.f})rod(Locks,hd.out(V{e*.066f,.02f,.018f}*h),hd.out(V{e*.068f,-.075f,.022f}*h),.022f*h,.020f*h);oval(Locks,hd,V{0,-.030f,.062f}*h,V{.072f,.067f,.037f}*h);}
            if(w.hair==Long){for(float e:{.030f,-.030f})rod(Locks,hd.out(V{e,.0f,.060f}*h),hd.out(V{e,-.190f,.070f}*h),.045f*h,.029f*h);for(float e:{1.f,-1.f})rod(Locks,hd.out(V{e*.066f,.02f,.018f}*h),hd.out(V{e*.060f,-.12f,.030f}*h),.020f*h,.014f*h);}
            if(w.hair==Bun)oval(Locks,hd,V{0,.055f,.122f}*h,V{.034f,.031f,.030f}*h);}
        if(w.veil)oval(Scarf,hd,V{0,-.056f,-.045f}*h,V{.0610f,.0500f,.0600f}*h);
        if(w.hat==5){oval(Hood,hd,V{0,.020f,.018f}*h,V{.0995f,.1235f,.1165f}*h);q[n-1].dome=true;rod(Hood,hd.out(V{0,-.050f,.034f}*h),hd.out(V{0,-.115f,.042f}*h),.0770f*h,.0810f*h);q[n-1].dome=true;oval(Hood,hd,V{0,.082f,.082f}*h,V{.053f,.053f,.059f}*h);oval(Hood,hd,V{0,-.142f,.034f}*h,V{.1310f,.0370f,.1030f}*h);q[n-1].dome=true;}
        else if(w.hat==3){oval(Hood,hd,V{0,.034f,.014f}*h,V{.0850f,.0990f,.1060f}*h);q[n-1].dome=true;oval(Hood,hd,V{0,-.022f,.050f}*h,V{.071f,.063f,.053f}*h);q[n-1].dome=true;if(w.hair==Bun)oval(Hood,hd,V{0,.055f,.122f}*h,V{.042f,.039f,.038f}*h);oval(Hood,hd,V{0,-.050f,.106f}*h,V{.021f,.016f,.016f}*h);for(float e:{1.f,-1.f})rod(Hood,hd.out(V{e*.004f,-.054f,.110f}*h),hd.out(V{e*.026f,-.128f-.010f*e,.104f}*h),.008f*h,.013f*h);}
        else if(w.hat>1){oval(Cap,hd,V{0,.038f,.011f}*h,V{.0870f,.1060f,.1080f}*h);q[n-1].dome=true;if(w.hat==4){for(float e:{1.f,-1.f})rod(Cap,hd.out(V{e*.080f,.030f,.010f}*h),hd.out(V{e*.077f,-.050f,-.002f}*h),.0185f*h,.0145f*h);oval(Cap,hd,V{0,.146f,.012f}*h,V{.0185f,.0185f,.0185f}*h);}}
        if(w.cap){oval(Cap,hd,V{0,.036f,.010f}*h,V{.0835f,.1000f,.1045f}*h);q[n-1].dome=true;oval(Cap,hd,V{0,.049f,-.095f}*h,V{.062f,.0055f,.046f}*h);}
        for(int i=0;i<2;++i){from[1+i]=n;const Frame& g=P.hand[i];const float u=k*mix(1.02f,.94f,f);const int hm=w.gloves?Glove:Skin;V kn,tip;for(int e=0;e<4;++e)kn=kn+P.fj[i][e][0]*.25f,tip=tip+P.fj[i][e][3]*.25f;oval(hm,g,g.in(mix(P.wr[i],kn,.56f)),V{.0400f,.0520f,.0150f}*u);V joint_;for(int e=0;e<4;++e)joint_=joint_+P.fj[i][e][1]*.25f;
            for(int e:{0,1}){auto two=[&](int j){return mix(P.fj[i][e*2][j],P.fj[i][e*2+1][j],.5f);};rod(hm,two(0),two(1),.0125f*u,.0115f*u);rod(hm,two(1),two(3),.0115f*u,.0090f*u);}rod(hm,P.fj[i][4][0],P.fj[i][4][3],.0125f*u,.0085f*u);}
        from[3]=n;const float nk=mix(.0345f,.0290f,f)*(1-.10f*w.young())*H*mix(1,bw,.5f);rod(Skin,P.neck-che.y*(.02f*H),hd.out(V{0,-.045f,.012f}*h),nk*1.12f,nk*.94f);                    // neck, trunk, arms
        const V rp=V{mix(.093f,.106f,f)*bw,.066f,mix(.066f,.070f,f)*bw}*H,rb=V{mix(.079f,.070f,f)*bw,.080f,(.055f+.030f*fat)*bw}*H,rc=V{(mix(.095f,.085f,f)-P.slim)*mix(1,bw,.6f),.112f,mix(.066f,.060f,f)*mix(1,bw,.6f)}*H,E=V{1,1,1}*easy,E2=E+V{1,1,1}*extra;const int body=coat?Coat:w.vest?Vest:Shirt,sleeve=coat?Coat:Shirt;
        oval(body,pel,V{0,-.004f,.004f}*H,rp+E2);
        if(coat){const float t=w.thick*.6f,r0=.062f*H+t-P.narrow,r1=.063f*H+t-(w.coat<.5f?.5f*P.narrow:0.f),r2=.070f*H+t;V e[2];for(int i=0;i<2;++i)e[i]=ct.end[i]+unit(ct.end[i]-(w.coat<.5f?P.hip[i]:P.kn[i]))*(.030f*H);const V hp=mix(P.hip[0],P.hip[1],.5f),kp=mix(P.kn[0],P.kn[1],.5f),ep=mix(e[0],e[1],.5f);
            auto hang=[&](V a,V b,float ra,float rb){rod(Coat,a,b,ra,rb);q[n-1].hung=true;};const V r=P.hangR();const float deep=r.z+E2.x,off=std::max(.004f,r.x-r.z);for(float s_:{1.f,-1.f})hang(pel.out(V{s_*off*.62f,P.hangTop()*H,.003f*H}),pel.out(V{s_*off*.80f,-.085f*H,.005f*H}),deep*.80f,deep*.93f);if(ct.front!=0)for(float s_:{1.f,-1.f}){const Person::Fall l=P.fall(s_);const V a=che.out(l.from),b=pel.out(l.to);if(P.waist>0){float rm;const V m=P.fallMid(a,b,l.r0,l.r1,rm);hang(a,m,l.r0+E2.x,rm+E2.x);hang(m,b,rm+E2.x,l.r1+E2.x);}else hang(a,b,l.r0+E2.x,l.r1+E2.x);}
            if(w.coat<.5f){for(int i=0;i<2;++i)hang(P.hip[i],e[i],r0,r1);hang(hp,ep,.064f*H+t,.068f*H+t);}else{for(int i=0;i<2;++i)hang(P.hip[i],P.kn[i],r0,r1),hang(P.kn[i],e[i],r1,r2);hang(hp,kp,.064f*H+t,.069f*H+t);hang(kp,ep,.069f*H+t,.074f*H+t);}for(int i=0;i<2;++i)hang(P.hip[i],ct.drop[i],r0,ct.wide+t+.001f*H);hang(hp,mix(ct.drop[0],ct.drop[1],.5f),.064f*H+t,ct.wide+t+.004f*H);}
        else{const V r=P.hangR();const float deep=r.z+E2.x,off=std::max(.004f,r.x-r.z);for(float e:{1.f,-1.f}){rod(body,pel.out(V{e*off*.62f,P.hangTop()*H,.003f*H}),pel.out(V{e*off,(Person::shirtEnd+.001f)*H,.005f*H}),deep*.80f,deep*.985f);q[n-1].cut=true;}}oval(body,P.mid,V{0,0,-.010f*fat}*H,rb+E2);oval(body,che,{0,0,0},rc+E2);{Frame g=P.mid;g.o=mix(P.mid.o,che.o,.5f);oval(body,g,{0,0,0},mix(rb,rc,.5f)*V{1.03f,.8f,1.03f}+E2);g.o=mix(P.mid.o,pel.o,.5f);oval(body,g,{0,0,0},mix(rb,rp,.5f)*V{1.03f,.8f,1.03f}+E2);}
        rod(sleeve,mix(P.sh[0],che.o,.10f),mix(P.sh[1],che.o,.10f),.033f*H+easy,.033f*H+easy);if(w.age>14&&f>.5f)for(float e:{1.f,-1.f})oval(body,che,V{e*.043f,.020f,-.046f}*H,V{.036f,.036f,.030f}*(H*mix(.7f,1.15f,w.build+.3f))+E2);for(float e:{1.f,-1.f})rod(sleeve,che.out(V{e*.030f,.126f,.010f}*H),che.out(V{e*.078f,.098f,.005f}*H),.024f*H+easy*.6f,.028f*H+easy);
        for(int i=0;i<2;++i){const Bone u=P.upper(i,coat?ct.arm*1.1f+.0045f*k:easy*.95f),l=P.fore(i,coat?ct.arm+.0040f*k:easy*.8f);const float L1=.170f*H,L2=.148f*H;if(cut>L1){const float t=sat((cut-L1)/L2);rod(sleeve,u.a,u.b,u.ra,u.rb);const V c=mix(l.a,l.b,t);rod(sleeve,l.a,c,l.ra,mix(l.ra,l.rb,t));}else{const float t=sat(cut/L1);const V c=mix(u.a,u.b,t);rod(Shirt,u.a,c,u.ra,mix(u.ra,u.rb,t)+.004f);const Bone s=P.upper(i);rod(Skin,c,s.b,mix(s.ra,s.rb,t),s.rb);}const Bone s=P.fore(i);rod(w.gloves?Glove:Skin,s.a,s.b,s.ra,s.rb);}
        if(w.scarf&&!w.shawl){auto ring=[&](int j){const float a=j*.7853982f;const float R=coat?.0545f:.050f;return che.out(V{R*same::sin(a),.118f-.016f*same::cos(a),-.004f-.952f*R*same::cos(a)}*H);};const float th_=(coat?.0232f:.0190f)*H;for(int j=0;j<8;++j)if(w.hat!=5||j<2||j>5)rod(Scarf,ring(j),ring(j+1),th_,th_);for(float e:{-.0125f,.0125f}){const float z=coat?ct.easy/H-.006f:0.f;rod(Scarf,che.out(V{.022f+e,.100f,-.062f-z}*H),che.out(V{.031f+e,-.030f,-.082f-z}*H),.0108f*H,.0128f*H);}}
        from[4]=n;const float eb=(w.skirt?.010f:.0110f+.008f*w.loose)*k,m=mix(.92f,1.16f,w.build);                                                  // legs
        if(w.skirt){const float in_=w.coat>0?.0075f*H:0.f;oval(Trouser,pel,V{0,-.004f,0}*H,V{.104f*bw,.064f,.076f*bw}*H+V{1,1,1}*(.010f*k));for(int i=0;i<2;++i){const V e=mix(P.kn[i],P.an[i],.62f);rod(Trouser,P.hip[i],P.kn[i],.064f*H-in_,.063f*H-in_);rod(Trouser,P.kn[i],mix(P.kn[i],P.an[i],.55f),.063f*H-in_,.064f*H-in_);rod(w.boots?Shoe:Skin,P.kn[i],P.an[i],.030f*H*m+(w.boots?.0075f*k:0),.0185f*H+(w.boots?.0075f*k:0));if(i)rod(Trouser,mix(P.hip[0],P.hip[1],.5f),mix(P.kn[0],P.kn[1],.5f),.066f*H-in_,.070f*H-in_),rod(Trouser,mix(P.kn[0],P.kn[1],.5f),mix(mix(P.kn[0],P.an[0],.55f),e,.5f),.070f*H-in_,.066f*H-in_);}}
        else{oval(Trouser,pel,V{0,-.012f,.004f}*H,V{mix(.093f,.107f,f)*bw,.068f,.065f*bw}*H+V{1,1,1}*eb);for(int i=0;i<2;++i){rod(Trouser,P.hip[i],P.kn[i],.048f*H*m+eb,.0305f*H*m+eb*1.1f);rod(Trouser,P.kn[i],P.an[i]-unit(P.an[i]-P.kn[i])*(.022f*H),.0305f*H*m+eb*1.1f,P.cuffR*H+eb*1.1f);}}
        for(int i=0;i<2;++i){from[5+i]=n;const Frame& g=P.foot[i];oval(Shoe,g,V{0,.0185f,-.050f}*H,V{.0265f,.0185f,.0440f}*H);oval(Shoe,g,V{0,.022f,.022f}*H,V{.0225f,.0290f,.0320f}*H);rod(Shoe,g.out(V{0,.026f,-.026f}*H),g.out(V{0,.046f,.016f}*H),.0165f*H,.0210f*H);}from[7]=from[8]=n;entries(P);hue[Wood]={.20f,.115f,.055f};hue[Straw]={.36f,.26f,.12f};hue[Crust]=newLook()?V{.29f,.150f,.060f}:V{.42f,.27f,.13f};hue[Broth]={.05f,.035f,.02f};
        const float dark=w.melanin;hue[Skin]=mix(Person::flesh(dark,w.red),Person::flesh(dark,w.red)*V{1.12f,.74f,.70f},(.06f+.10f*(1-dark))*(P.fresh?.45f:1.f));hue[Locks]=w.hairHue;const auto weave=[&](V c,int g){return g==1?mix(c,w.under*.9f,.2f):g==2?c*.9f:c;};
        hue[Shirt]=P.fresh?wovenOf(w,false).mean(w.top):weave(w.top,w.weave);hue[Trouser]=weave(w.leg,legWeave(w));hue[Vest]=w.vestHue;hue[Shoe]=w.shoe;hue[Scarf]=P.fresh?wovenOf(w,true).mean(w.scarfHue):mix(w.scarfHue,w.under*.9f,.2f);hue[Cap]=w.hat>1||P.fresh?w.hatHue:mix(w.leg,V{.12f,.10f,.08f},.4f);hue[Hood]=w.hatHue*.9f;hue[Coat]=w.coatHue;hue[Glove]=w.glove;hue[Apron]=P.fresh?P.apronHue()*.93f:V{.19f,.155f,.118f};
    }
    // Things carried: add them with thing(...) after the person is set up, then close().
    void thing(int m,V a,V b,float ra,float rb,bool cut=false){rod(m,a,b,ra,rb);q[n-1].cut=cut;
        if(cut&&rb>ra&&newLook()){const V v=b-a;const float l=len(v),u=(rb-ra)/l,low=rb*u;if(u<1&&low>.003f){const V ax=v*(1/l);const float r=rb*std::sqrt(1-u*u);rod(m,b-ax*(low+.002f),b-ax*.001f,r,r);q[n-1].cut=true;}}      // the side of a widening body ends below its top, where it would touch the ball there: a basket showed a slit under its rim
        from[8]=n;}
    V end[2],axis[2];Person::Leg lg[2];V hip_[2];bool over=true,book=false;V leaf,top,fold,cover;float rolled=0;bool loaves=false;                                                    // a rolled carpet: middle and direction of its two ends, radius
    bool shawled(V p)const{if(!w.shawl||ct.onSleeve(p))return false;const V c=che.in(p);return c.y>shawlEdge(c,H);}
    void close(){V m;int c=0;for(int i=from[7];i<n;++i){m=m+q[i].a+q[i].b;c+=2;}if(!c)return;m=m*(1.f/c);float R=0;for(int i=from[7];i<n;++i)R=std::max({R,len(q[i].a-m)+q[i].ra,len(q[i].b-m)+q[i].rb});ball[7]={m,R};lo={std::min(lo.x,m.x-R),std::min(lo.y,m.y-R),std::min(lo.z,m.z-R)};hi={std::max(hi.x,m.x+R),std::max(hi.y,m.y+R),std::max(hi.z,m.z+R)};}
    // Entry bodies: never drawn. Where the fine cloth or neck leaves the simple bodies of its own part, a ray would begin too late (reachcheck.cpp).
    Prim extra_[12];int own_[12]={0},extras=0;
    void entry(int g,V a,V b,float ra,float rb){Prim& p=extra_[extras];own_[extras++]=g;const V d=b-a;p.a=a;p.b=b;p.ra=ra;p.rb=rb;p.m0=std::max(1e-6f,dot(d,d));}
    void entries(const Person& P){extras=0;const Prim& n=q[from[3]];entry(0,n.a,n.b,n.ra,n.rb);const V hips=mix(P.hip[0],P.hip[1],.5f),knees=mix(P.kn[0],P.kn[1],.5f);
        if(w.shawl)for(int i=0;i<2;++i)entry(3,mix(P.sh[i],P.che.o,.35f),mix(P.el[i],P.che.o,.45f),.077f*H,.070f*H);      // a shawl bridges from the trunk to the arms
        if(w.apron)entry(3,hips,knees,.080f*H,.070f*H);else if(w.coat<=0)for(int i=0;i<2;++i)entry(3,P.hip[i],mix(P.hip[i],P.kn[i],.55f),.066f*H,.062f*H);      // shirt and vest lie over hips and thighs (Person::draped); an apron bridges them
        if(w.coat<=0)entry(3,mix(hips,knees,.28f),P.mid.o,.108f*H,.092f*H);      // and fill the crease before the hip joint
        if(w.apron)for(int i=0;i<2;++i){entry(3,P.hip[i],P.kn[i],.066f*H,.050f*H);entry(3,P.kn[i],mix(P.kn[i],P.an[i],.35f),.050f*H,.050f*H);}      // it hangs over the thighs
        if(w.coat>0){const V ends=mix(ct.end[0],ct.end[1],.5f);if(w.coat<.5f)entry(3,hips,ends,.108f*H,.124f*H);else{entry(3,hips,knees,.108f*H,.108f*H);entry(3,knees,ends,.108f*H,.128f*H);}entry(3,hips,mix(ct.drop[0],ct.drop[1],.5f),.108f*H,.132f*H);}
        if(w.skirt){entry(4,hips,knees,.100f*H,.100f*H);entry(4,knees,mix(mix(P.kn[0],P.an[0],.67f),mix(P.kn[1],P.an[1],.67f),.5f),.100f*H,.110f*H);}}      // cloth spans the legs
    // Room round the bodies of a part, beyond enter()'s `thick` (30 mm). Measured over 72 people; reachcheck.cpp fails when a new garment or hairstyle reaches further.
    float room(int g)const{return g==4&&w.skirt?.045f:g==1||g==2?.010f:g==3?(w.shawl?.036f:w.coat>0?.030f:w.vest?.022f:w.apron?.020f:.015f):g>4?.015f:w.beard>0?.024f:w.cap?.006f:0.f;}      // hair pressed out from under a cap
    // Tight box round all bodies, with the room the exact form needs beyond them (as in enter()). lo and hi above are looser: boxes round balls.
    void box(V& a,V& b)const{a=V{1e9f,1e9f,1e9f};b=a*-1.f;const auto add=[&](const Prim& p,int g){const float more=g==7?.004f:.052f+room(g);V u,v;
            if(p.egg_){const V x=p.f.x*p.r.x,y=p.f.y*p.r.y,z=p.f.z*p.r.z,e{std::sqrt(x.x*x.x+y.x*y.x+z.x*z.x),std::sqrt(x.y*x.y+y.y*y.y+z.y*z.y),std::sqrt(x.z*x.z+y.z*y.z+z.z*z.z)};u=p.f.o-e;v=p.f.o+e;}
            else{const V r=V{1,1,1}*p.ra,s=V{1,1,1}*p.rb,c=p.a-r,d=p.b-s,e=p.a+r,h=p.b+s;u={std::min(c.x,d.x),std::min(c.y,d.y),std::min(c.z,d.z)};v={std::max(e.x,h.x),std::max(e.y,h.y),std::max(e.z,h.z)};}
            a={std::min(a.x,u.x-more),std::min(a.y,u.y-more),std::min(a.z,u.z-more)};b={std::max(b.x,v.x+more),std::max(b.y,v.y+more),std::max(b.z,v.z+more)};};for(int g=0;g<8;++g)for(int i=from[g];i<from[g+1];++i)add(q[i],g);for(int i=0;i<extras;++i)add(extra_[i],own_[i]);}
    bool hair(V p)const{const V c=hd.in(p)*(1/hs);const float f=-c.z,line=mix(mix(-.058f,.010f,ease(-.070f,-.018f,f)),.066f+.026f*w.recede,ease(.022f,.074f,f));return c.y>line&&Person::bare(w,c.y,f)<.5f&&!(w.cap&&c.y>.052f)&&!(w.hat>1&&c.y>hatEdge(w.hat,c.z)+(w.hat==5?.030f:.004f));}
    bool hatted(V p)const{const V c=hd.in(p)*(1/hs);return c.y>hatEdge(w.hat>1?w.hat:0,c.z);}
    // First body along the ray; swell: every body thicker by this much.
    bool trace(V o,V d,float most,float swell,float& t,int& m,V* nn=nullptr,int g0=0,int g1=8,float skip=0)const{const V start=o;
        const float off=dot(mid-o,d);o=o+d*off;float best=most-off;const float least=-off;int which=-1;V bn;
        for(int g=g0;g<g1;++g){if(from[g]==from[g+1])continue;const V c=ball[g].c-o;const float a=dot(c,d),R=ball[g].r+.03f+swell,h=R*R-dot(c-d*a,c-d*a);if(h<=0||a-std::sqrt(h)>best)continue;
            for(int i=from[g];i<from[g+1];++i){const Prim& p=q[i];float s;V nrm;if(skip>0&&away(p,start)<skip)continue;
                if(p.egg_){const V r=p.r+V{1,1,1}*swell,O=p.f.in(o),D{dot(d,p.f.x),dot(d,p.f.y),dot(d,p.f.z)},a_{O.x/r.x,O.y/r.y,O.z/r.z},e{D.x/r.x,D.y/r.y,D.z/r.z};const float A=dot(e,e),B=dot(a_,e),C=dot(a_,a_)-1,q_=B*B-A*C;if(q_<0)continue;s=(-B-std::sqrt(q_))/A;if(s<least){if(swell<=0||C>0)continue;s=least;}if(s>=best)continue;const V l=a_+e*s;nrm=p.f.turn({l.x/r.x,l.y/r.y,l.z/r.z});}
                else{const float ra=p.ra+swell,rb=p.rb+swell;const V ba=p.b-p.a,oa=o-p.a,ob=o-p.b;const float m1=dot(ba,oa),m2=dot(ba,d),m3=dot(d,oa),m5=dot(oa,oa),k2=p.d2-m2*m2,k1=p.d2*m3-m1*m2+m2*p.rr*ra,k0=p.d2*m5-m1*m1+m1*p.rr*ra*2-p.m0*ra*ra,q_=k1*k1-k0*k2;if(q_<0)continue;bool side=false;
                    if(p.cut&&swell<=0){const float y=k2>1e-9f?m1-ra*p.rr+(-std::sqrt(q_)-k1)/k2*m2:-1;if(!(y>0&&y<p.d2)){if(std::abs(m2)<1e-9f)continue;s=((m2>0?0:p.m0)-m1)/m2;const V e=oa+d*s-(m2>0?V{}:ba);if(dot(e,e)>ra*ra)continue;side=true;nrm=ba*(m2>0?-1.f:1.f);}}      // sawn off level
                    if(!side&&k2>1e-9f){s=(-std::sqrt(q_)-k1)/k2;const float y=m1-ra*p.rr+s*m2;if(y>0&&y<p.d2){side=true;nrm=(oa+d*s)*p.d2-ba*y;}}
                    if(!side){const float h1=m3*m3-m5+ra*ra,m6=dot(ob,d),h2=m6*m6-dot(ob,ob)+rb*rb;s=1e20f;if(h1>0){s=-m3-std::sqrt(h1);nrm=oa+d*s;}if(h2>0){const float u=-m6-std::sqrt(h2);if(u<s){s=u;nrm=ob+d*s;}}if(s>1e19f)continue;}
                    if(s<least){if(swell<=0)continue;s=least;}if(s>=best)continue;}
                if((p.m==Trouser||p.hung)&&swell<=0&&o.y+d.y*s<(p.hung?ct.low:hem)){if(d.y<=0)continue;s=((p.hung?ct.low:hem)-o.y)/d.y;if(s>=best||away(p,o+d*s)>0)continue;nrm={0,-1,0};}                 // a skirt ends at its hem, level
                if(p.m==Locks&&swell<=0&&i==from[0]+6&&!hair(o+d*s))continue;if(p.dome&&swell<=0&&!hatted(o+d*s))continue;
                best=s;which=i;bn=nrm;}}
        if(which<0)return false;t=best+off;m=q[which].m;if(!nn)return true;*nn=unit(bn);
        // Cloth runs over from one body to the next: the direction is the mean of the bodies that lie close by, the nearest counts most.
        if((m==Shirt||m==Vest||m==Trouser||m==Coat)&&nn->y>-.99f){const V p=o+d*best;V sum;const int g=m==Trouser?4:3;for(int i=from[g];i<from[g+1];++i){const Prim& b=q[i];if(b.m==Skin||b.m==Scarf)continue;V e;const float a=away(b,p,&e);if(a<4*soft)sum=sum+e*same::exp(-std::max(0.f,a)/soft);}if(dot(sum,*nn)>0&&dot(sum,d)<0)*nn=unit(sum);}
        return true;}
    // Where a ray first comes within `swell` of each part (1e9: never): what the exact form has to look at, and from where.
    bool enter(V o,V d,float most,float thick,float (&in)[7])const{bool any_=false;const float off=dot(mid-o,d);o=o+d*off;for(int g=0;g<7;++g){in[g]=1e9f;const float swell=thick+room(g);      // a skirt spans the legs, toes bend: there the exact form reaches further out
            const V c=ball[g].c-o;const float a=dot(c,d),R=ball[g].r+.03f+swell,h=R*R-dot(c-d*a,c-d*a);if(h<=0)continue;float best=1e9f;
            for(int i=from[g];i<from[g+1]+extras;++i){const int e_=i-from[g+1];if(e_>=0&&own_[e_]!=g)continue;const Prim& p=e_<0?q[i]:extra_[e_];float s;
                if(p.egg_){const V r=p.r+V{1,1,1}*swell,O=p.f.in(o),D{dot(d,p.f.x),dot(d,p.f.y),dot(d,p.f.z)},a_{O.x/r.x,O.y/r.y,O.z/r.z},e{D.x/r.x,D.y/r.y,D.z/r.z};const float A=dot(e,e),B=dot(a_,e),C=dot(a_,a_)-1,q_=B*B-A*C;if(q_<0)continue;const float k_=std::sqrt(q_);if(k_-B<-off*A)continue;s=(-B-k_)/A;}
                else{   // round rod of the larger radius: a little early, never late
                    const float r=std::max(p.ra,p.rb)+swell;const V ba=p.b-p.a,oa=o-p.a,ob=o-p.b;const float bd=dot(ba,d),bo=dot(ba,oa),ea=dot(oa,d),eb=dot(ob,d);if(r-std::min(ea,eb)<-off)continue;
                    const float A=p.m0-bd*bd,B=p.m0*ea-bo*bd,C=p.m0*dot(oa,oa)-bo*bo-r*r*p.m0,q_=B*B-A*C;if(q_<0)continue;float y=bd>0?-1.f:p.m0+1;s=0;if(A>1e-7f*p.m0){s=(-B-std::sqrt(q_))/A;y=bo+s*bd;}
                    if(y<=0||y>=p.m0){const V& e=y<=0?oa:ob;const float b=y<=0?ea:eb,k_=b*b-dot(e,e)+r*r;if(k_<0)continue;s=-b-std::sqrt(k_);}}
                best=std::min(best,s);}
            if(best<1e8f){in[g]=std::max(0.f,best+off);if(in[g]>most)in[g]=1e9f;else any_=true;}}
        return any_;}
    static float away(const Prim& b,V p,V* e=nullptr){if(b.egg_){const V l=b.f.in(p),a{l.x/b.r.x,l.y/b.r.y,l.z/b.r.z},g{a.x/b.r.x,a.y/b.r.y,a.z/b.r.z};const float k0=len(a),k1=std::max(1e-6f,len(g));if(e)*e=b.f.turn(g*(1/k1));return k0*(k0-1)/k1;}
        const V ba=b.b-b.a,q=p-b.a;const float t=sat(dot(q,ba)/b.m0);const V r=q-ba*t;const float l=std::max(1e-6f,len(r));if(e)*e=r*(1/l);return l-mix(b.ra,b.rb,t);}
    // Mean colours; features of the face as long as a pixel can show them; cloth keeps the slow folds.
    // kind: the stuff finally seen there, if the fine form may paint it (Passing::plain).
    Look look(V p,V n,int m,float px,int* kind=nullptr)const{Look l;l.n=n;l.hue=hue[m];l.rough=.93f;l.gloss=.018f;
        if(book&&m==Straw){const float side=dot(n,leaf);const V e=p-fold;const V across_=cross(top,leaf);const float y=dot(e,top),x=std::abs(dot(e,across_));l.rough=.85f;      // an open book: flat pages with lines of print, or the cover; the rods below are not to be seen
            if(side>.5f){l.n=leaf;if(std::abs(y)<.082f&&x>.018f&&x<.128f){const float r=y/.0072f,line=1-ease(.18f,.30f,std::abs(r-std::round(r)));l.hue=l.hue*(1-.45f*mix(.42f,line*(.7f+.6f*noise({x*420,std::round(r)*7,3})),keep(.0036f,px)));}l.hue=l.hue*(1-.35f*(1-ease(0.f,.014f,x)));}
            else if(side<-.5f){l.n=leaf*-1.f;l.hue=cover*(1-.25f*(1-ease(.004f,.010f,x)));l.rough=.6f;}return l;}
        // the basket of loaves: willow woven round stakes, a plaited rim, a linen cloth inside
        if(loaves&&(m==Straw||m==Wood)){const Prim* b=nullptr;for(int i=from[7];i<this->n&&!b;++i)if(q[i].m==m&&!q[i].egg_)b=&q[i];
            if(b){const V ax=unit(b->b-b->a),r=p-b->a,e=unit(cross(ax,V{ax.y,ax.z,ax.x})),f=cross(ax,e);const float up_=dot(r,ax),x=dot(r,e),y=dot(r,f),out=std::sqrt(x*x+y*y),turn=same::atan2(y,x)*.15915494f;l.rough=.8f;l.gloss=.02f;
                if(m==Wood&&out<b->ra*.90f){const float fold=noise({x*24,y*24,up_*9+float(w.seed%13)}),edge=ease(b->ra*.80f,b->ra*.90f,out),k=keep(.012f,px);l.hue=V{.47f,.42f,.33f}*((1+.30f*(fold-.5f)*k)*(1-.45f*edge))*(1+.10f*(noise({x*900,y*900,3})-.5f)*keep(.0011f,px));l.n=unit(l.n+(e*(noise({x*24+.6f,y*24,1})-fold)+f*(noise({x*24,y*24+.6f,1})-fold))*(1.6f*k));l.rough=.9f;return l;}
                const float high=m==Wood?.009f:.0105f,stakes=m==Wood?44.f:26.f,row=std::floor(up_/high),s=turn*stakes+.5f*(row-2*std::floor(row*.5f)),bow=same::cos(6.2831853f*(s-std::floor(s))),v=up_/high-row-.5f,k=keep(.006f,px),own=noise({row*3.7f,std::floor(s)*1.3f,float(w.seed%17)});
                l.hue=l.hue*(1+k*(.34f*(own-.5f)+.30f*bow-.9f*ease(.30f,.50f,std::abs(v))))*(1+.22f*(noise({turn*160,up_*700,1})-.5f)*keep(.002f,px));l.n=unit(l.n+ax*(v*1.3f*k)+(f*(x/std::max(.01f,out))-e*(y/std::max(.01f,out)))*(-.35f*k*same::sin(6.2831853f*s)));return l;}}
        if(m==Crust&&loaves){const Prim* b=nullptr;float d=1e9f;for(int i=0;i<this->n;++i)if(q[i].m==Crust&&q[i].egg_){const float e=away(q[i],p);if(e<d)d=e,b=&q[i];}
            if(b){const V c=b->f.in(p);const float x=c.x/b->r.x,up_=c.y/b->r.y,s=float((b-q)%7)*3.1f,bake=noise({c.x*46+s,c.y*46,c.z*46}),f=(x*2.4f+c.z/b->r.z*.55f+.5f),gap=std::abs(f-std::floor(f)-.5f)*b->r.x/2.4f,on=ease(.35f,.70f,up_)*(1-ease(.70f,.86f,std::abs(x)))*keep(.010f,px),cut_=(1-ease(.0035f,.0060f+.5f*px,gap))*on,lip=(1-ease(.0015f,.0040f,std::abs(gap-.0078f)))*on;
                l.hue=l.hue*(1.18f-.42f*ease(-.2f,.95f,up_)-.20f*ease(.75f,1.f,std::abs(x)))*(1+.55f*(bake-.5f)*keep(.02f,px));l.hue=mix(l.hue,V{.44f,.30f,.155f}*(1+.5f*(noise(c*420.f)-.5f)*keep(.0024f,px)),.80f*cut_);l.hue=l.hue*(1-.45f*lip);
                l.hue=mix(l.hue,V{.50f,.44f,.35f},.38f*ease(.55f,.80f,noise({c.x*75+s,c.y*75,c.z*75+9}))*ease(.1f,.7f,up_)*keep(.012f,px));l.n=unit(l.n+b->f.x*(.55f*(lip-cut_)*(f-std::floor(f)>.5f?1.f:-1.f)));l.rough=.78f;l.gloss=.022f;return l;}}
        if(m>=Wood){l.rough=m==Wood?.5f:.9f;l.hue=l.hue*(1+.5f*(noise(p*V{60,9,60})-.5f)*keep(.03f,px));return l;}
        if(m==Scarf&&rolled>0)for(int i=0;i<2;++i){const V e=p-end[i];const float x=dot(e,axis[i]);if(std::abs(x)<.004f){const V r=e-axis[i]*x,a=unit(cross(axis[i],V{0,1,0})),b=cross(axis[i],a);const float turn=len(r)/.0135f-same::atan2(dot(r,a),dot(r,b))/6.2831853f,gap_=std::abs(turn-std::round(turn));l.hue=mix(l.hue*.75f+V{.05f,.045f,.035f},l.hue*.16f,1-ease(.06f,.20f,gap_*(1.f)));l.n=n;return l;}}      // its turns, seen from the end
        if(m==Locks&&kind)*kind=Locks;if(m==Skin||m==Locks){l.rough=.46f;l.gloss=.03f;l.soft=m==Skin;const V c=hd.in(p)*(1/hs);if(dot(c,c)<.0256f&&c.z<-.03f&&px<.03f){const V a{std::abs(c.x),c.y,c.z};const float on=1-ease(.012f,.03f,px),s=std::max(.0f,px*.25f);
                auto spot=[&](float x,float y,float rx,float ry){const float u=(a.x-x)/(rx+s),v=(a.y-y)/(ry+s);return same::exp(-u*u-v*v)*rx*ry/((rx+s)*(ry+s));};
                const float eye=spot(.0315f*gap,.0045f,.0125f,.0058f),brow=spot(.027f*gap,.0290f,.0145f,.0034f*w.brow),lip=spot(0,-.0640f,.0205f,.0062f*w.lip),shade=spot(.0315f*gap,.0080f,.020f,.0120f);if(m==Skin){l.hue=l.hue*(1-.32f*shade*on);const float open_=keep(.018f,px);l.hue=mix(l.hue,V{.16f,.13f,.11f},.72f*eye*on*(1-open_));l.hue=mix(l.hue,w.hairHue*.8f,sat((colours()?.55f:.9f)*brow*on));
                    if(open_>0&&a.x<.0315f*gap+.021f&&std::abs(c.y-.004f)<.016f){const int i=c.x>0?0:1;const float ex=a.x-.0315f*gap,ey=c.y-.0040f,sl=ey-ex*(w.slant+.05f),half=Person::lens(ex-.0004f,sl+.0004f,.0150f,(.0066f*w.eye-.0014f*ease(38,78,w.age))*(1-.93f*blink)*(1-.18f*smile)),e_=.5f*px+.0003f;      // the same lids, iris and look as in the fine form
                        const float gx=c.x-(i?-1.f:1.f)*.0315f*gap-gaze[i].x*.0122f,gy=ey-gaze[i].y*.0122f,r=std::sqrt(gx*gx+gy*gy);V h=mix(V{.62f,.58f,.53f},V{.48f,.27f,.23f},.45f*ease(.0070f,.0135f,std::abs(ex)));h=mix(w.iris*1.45f,h,ease(.0058f-e_,.0058f+e_,r));h=h*ease(.0023f-e_,.0023f+e_,r)*mix(.45f,1.f,ease(.0045f,-.0008f,ey));
                        l.hue=mix(l.hue,h,open_*ease(e_,-e_,half));l.hue=mix(l.hue,w.hairHue*.5f,open_*(1-ease(.0004f,.0014f+e_,std::abs(half)))*(sl>0?.80f:.30f));}l.hue=mix(l.hue,hue[Skin]*V{.80f,.50f,.48f},sat(.85f*lip*on));
                    if(w.beard>0){const float b=ease(-.030f,-.060f,c.y+.022f*ease(.050f,.015f,a.x))*(1-sat(1.3f*lip));l.hue=mix(l.hue,w.hairHue,b*(.45f+.5f*w.beard));}}}}
        else if(m==Hood||m==Cap||m==Glove){if(m==Cap&&w.hat>1){const V q_=hd.in(p)*(1/hs);const float over=q_.y-hatEdge(w.hat,q_.z);l.hue=mix(l.hue,w.trim,(1-ease(.022f,.026f+px,std::abs(over-.040f)*2.2f))*.8f);}if(m==Hood&&w.hat==5){const V q_=hd.in(p)*(1/hs);l.hue=mix(l.hue,w.trim,1-ease(.010f,.020f+px,std::abs(hoodAt(q_.y,q_.z))));}else if(m==Hood){const V q_=hd.in(p)*(1/hs);l.hue=mix(l.hue,w.trim*.9f,.8f*Tailor::line(q_.y-hatEdge(3,q_.z)-.0095f,.0030f,px));}}
        else if((m==Coat||m==Shirt||m==Vest||m==Apron)&&shawled(p)){l.hue=hue[Scarf];if(newLook())l.hue=mix(l.hue,shawlTrim(w),shawlBorder(che.in(p),H,px));return l;}
        else if(m==Coat){const bool arm=ct.onSleeve(p);const float e=ct.open(p);if(!arm&&!w.scarf&&Person::neckline(che.in(p),H,w.cut)<0){l.hue=hue[Skin];l.rough=.46f;l.gloss=.03f;l.soft=1;return l;}
            l.hue=ct.paint(w.coatHue,w.trim,p,arm,w.weave&3,float(w.seed%97),w.wear,px);if(!arm)l.hue=mix(hue[Shirt],l.hue,ease(-.5f*px-.0005f,.5f*px+.0005f,e));const float b=ct.border(p,arm,px);l.hue=mix(l.hue,mix(w.trim,w.under*.9f,.30f),b);if(!arm&&w.front==0){const V m_=mix(pel.o,che.o,.44f);l.hue=mix(l.hue,w.shoe*1.2f,1-ease(.0165f*k-.5f*px,.0165f*k+.5f*px,std::abs(dot(p-m_,mix(pel.y,che.y,.5f)))));}
            const V e_=p*V{15,2.6f,15}+V{float(w.seed%97),0,0};const float g=(.18f+.22f*w.loose)*keep(.05f,px);if(g>0){const float c=noise(e_);l.n=unit(l.n+V{noise(e_+V{.5f,0,0})-c,(noise(e_+V{0,.5f,0})-c)*.5f,noise(e_+V{0,0,.5f})-c}*(2*g));}}
        else if(m!=Shoe){const V a_=pel.in(p),c_=che.in(p);bool lap=false;if(m==Trouser&&!w.skirt)for(int i=0;i<2;++i)if(lg[i].sit>0){const V q=p-hip_[i],r=q-lg[i].th*dot(q,lg[i].th);lap=lap||(dot(r,r)<.0056f*H*H&&Person::lapEdge(lg[i],q,H)>0);}
            if(m==Trouser&&(lap||(a_.y>Person::shirtEnd*H&&over))){m=Shirt;l.hue=hue[m];}if(m==Vest&&(Person::vestHole(c_,H,k)<0||a_.y<Person::vestEnd*H)){m=Shirt;l.hue=hue[m];}if(m==Shirt){if(a_.y<Person::shirtEnd*H){m=Trouser;l.hue=hue[m];}else if(!w.scarf){const float o_=Person::neckline(c_,H,w.cut);if(o_<0){l.hue=hue[Skin];l.rough=.46f;l.gloss=.03f;l.soft=1;return l;}if(newLook())l.hue=mix(collarOf(w),l.hue,ease(.0125f*k-.5f*px,.0135f*k+.5f*px,o_));}}
            const V e=p*V{15,3.2f,15}+V{float(w.seed%97),0,0};const float g=(.18f+.22f*w.loose)*keep(.05f,px);if(g>0){const float c=noise(e);l.n=unit(l.n+V{noise(e+V{.5f,0,0})-c,(noise(e+V{0,.5f,0})-c)*.5f,noise(e+V{0,0,.5f})-c}*(2*g));}
            const V a=pel.in(p),c=che.in(p);if(m==Shirt||m==Vest){if(w.apron&&a.z<-.015f*H&&std::abs(a.x)<Person::apronWide(ct.fresh,a.y,H)&&a.y<.175f*H)l.hue=hue[Apron];(void)c;}
            else if(m==Trouser&&w.apron&&a.z<-.015f*H&&std::abs(a.x)<.098f*H&&a.y>-.30f*H)l.hue=hue[Apron];
            if(kind&&!(w.apron&&a.z<-.015f*H&&std::abs(a.x)<.098f*H&&a.y>-.30f*H&&a.y<.175f*H))*kind=m;}
        else{l.rough=.45f;l.gloss=.04f;}
        return l;}
};
// ---- one pose from afar -----------------------------------------------------------------------------------------------------------------
struct Card {                                                                                            // cells of 1/22 of the height; 8 ways round, 3 heights of the eye
    enum {WAYS=8,UPS=3,C=14,R=24,PARTS=6};static constexpr float cell=1/22.f;struct Texel {uint8_t part[PARTS];int8_t nx,ny;};std::vector<Texel> at[3];float tall=1.72f;
    static int kind(int m){return m>=Wood?5:m==Skin||m==Nail||m==Eye||m==Glove?0:m==Locks||m==Cap||m==Hood?1:m==Shirt||m==Coat?2:m==Trouser?3:m==Shoe||m==Sole?4:5;}
    static float up(int j){return j*.62f;}
    static void view(float yaw,float rise,V& d,V& x,V& y){d={same::sin(yaw)*same::cos(rise),-same::sin(rise),same::cos(yaw)*same::cos(rise)};x={same::cos(yaw),0,-same::sin(yaw)};y=cross(d,x);if(y.y<0)y=y*-1.f;}
    Card()=default;
    explicit Card(const Figure& f){tall=f.H;for(int l=0;l<3;++l)at[l].resize(size_t(WAYS*UPS*(C>>l)*(R>>l)));const float s=cell*tall;const V c{f.mid.x,tall*.5f,f.mid.z};
        for(int j=0;j<UPS;++j)for(int i=0;i<WAYS;++i){V d,x,y;view(6.2831853f*i/WAYS,up(j),d,x,y);float sum[R][C][PARTS+2]={};for(int r=0;r<R;++r)for(int q=0;q<C;++q){for(int e=0;e<16;++e){const float u=(q+(e%4+.5f)/4-C*.5f)*s,v=(r+(e/4+.5f)/4-R*.5f)*s;float t;int m;V n;if(!f.trace(c+x*u+y*v-d*4,d,8,0,t,m,&n))continue;sum[r][q][kind(m)]+=1/16.f;sum[r][q][PARTS]+=dot(n,x)/16;sum[r][q][PARTS+1]+=dot(n,y)/16;}}
            for(int l=0;l<3;++l)for(int r=0;r<R>>l;++r)for(int q=0;q<C>>l;++q){Texel& t=at[l][size_t(((j*WAYS+i)*(R>>l)+r)*(C>>l)+q)];for(int p=0;p<PARTS+2;++p){float a=0;for(int b=0;b<1<<l;++b)for(int g=0;g<1<<l;++g)a+=sum[(r<<l)+b][(q<<l)+g][p];a/=float(1<<(2*l));if(p<PARTS)t.part[p]=uint8_t(a*255+.5f);else(p==PARTS?t.nx:t.ny)=int8_t(std::clamp(a,-1.f,1.f)*127);}}}}
    size_t bytes()const{size_t b=0;for(const auto& a:at)b+=a.size()*sizeof(Texel);return b;}
    // How much of the pixel the person fills, with mean colour and direction. o relative to the feet, turned so that the person looks along -z.
    float look(const V (&hue)[Stuffs],float own,V o,V d,float px,Look& l,float& t)const{
        const float k=own/tall;const V c{0,own*.5f,0};t=dot(c-o,d);const V p=o+d*t-c;const float yaw=same::atan2(d.x,d.z),rise=same::asin(std::clamp(-d.y,-1.f,1.f));V D,x,y;view(yaw,rise,D,x,y);const float s=cell*own,U=dot(p,x)/s+C*.5f,W=dot(p,y)/s+R*.5f,pad=1+px/s;if(U<-pad||W<-pad||U>C+pad||W>R+pad)return 0;(void)k;
        const float want=std::clamp(1.4426950f*same::log(std::max(1.f,px/s)),0.f,2.f);const int l0=std::min(1,int(want));const float lf=want-l0,wide=std::max(1.f,px/(s*4));float a=yaw/6.2831853f*WAYS;a-=std::floor(a/WAYS)*WAYS;const int a0=int(a)%WAYS;const float af=a-std::floor(a),b=std::clamp(std::abs(rise)/.62f,0.f,UPS-1.001f);const int b0=int(b);const float bf=b-b0;float sum[PARTS+2]={};
        for(int e=0;e<8;++e){const float g=(e&1?af:1-af)*(e&2?bf:1-bf)*(e&4?lf:1-lf);if(g<.004f)continue;const int lv=l0+(e>>2),cw=C>>lv,rh=R>>lv,base=((b0+(e>>1&1))*WAYS+(a0+(e&1))%WAYS)*rh*cw;const float z=1.f/float(1<<lv),u=(U-C*.5f)*z/(lv==2?wide:1)+cw*.5f-.5f,v=(W-R*.5f)*z/(lv==2?wide:1)+rh*.5f-.5f,thin=lv==2?1/(wide*wide):1;const int ui=int(std::floor(u)),vi=int(std::floor(v));for(int h=0;h<4;++h){const int q=ui+(h&1),r=vi+(h>>1);if(q<0||r<0||q>=cw||r>=rh)continue;const float w=g*thin*(h&1?u-ui:1-u+ui)*(h&2?v-vi:1-v+vi);const Texel& T=at[lv][size_t(base+r*cw+q)];for(int i=0;i<PARTS;++i)sum[i]+=w*T.part[i];sum[PARTS]+=w*T.nx;sum[PARTS+1]+=w*T.ny;}}
        static const int M[PARTS]={Skin,Locks,Shirt,Trouser,Shoe,Vest};float all=0;V h;for(int i=0;i<PARTS;++i){all+=sum[i];h=h+hue[M[i]]*sum[i];}if(all<.5f)return 0;l.hue=h*(1/all);const float nx=sum[PARTS]*2/all,ny=sum[PARTS+1]*2/all;l.n=unit(x*nx+y*ny-D*std::sqrt(std::max(.05f,1-nx*nx-ny*ny)));l.rough=.9f;l.gloss=.02f;l.soft=0;return all/255;}
};
// ---- which level, and how one passes into the next ---------------------------------------------------------------------------------------
struct Levels {float near_=0,middle=0,far_=0;};
struct Fade {float level=-1;                                                                               // 0 near, 1 middle, 2 far. Kept per person; moves towards its goal within half a second
    static float goal(float seen){return ease(6.5f,9.f,seen)+ease(48,66,seen);}                         // seen: distance as without zoom, metres
    Levels step(float seen,float dt){const float g=goal(seen);level=level<0?g:level+std::clamp(g-level,-dt*2,dt*2);return at(level);}
    static Levels at(float v){return {sat(1-v),v<1?sat(v):sat(2-v),sat(v-1)};}};
// Near: the exact person, entered through the swollen figure.
inline bool nearTrace(const Person& p,const Figure& f,V o,V d,float most,float px,float& t,int& m){float s;int q;if(!f.trace(o,d,most,.05f,s,q,nullptr,0,7))return false;const V a=o+d*s;if(!p.trace(a,d,most-s,px,t,m,s))return false;t+=s;return true;}
// Near, for a tile of N x N pixels at once (N = 16, 4 or 1): the bundle goes ahead together until the person could be inside it, then splits
// into 4 x 4 smaller ones. dir(x,y): unit direction of a pixel (halves allowed); hit(x,y,t,m) is called for each pixel that finds the person.
template<class Dir,class Out> void nearTile(const Person& p,const Figure& f,V o,int x,int y,int N,Dir&& dir,float most,float px,Out&& hit,float t=0){
    if(N==1){const V d=dir(float(x),float(y)),a=o+d*t;float s;int m;if(p.trace(a,d,most-t,px,s,m,t))hit(x,y,t+s,m);return;}
    const float c=(N-1)*.5f;const V d=dir(x+c,y+c);float wide=0;for(int i=0;i<4;++i)wide=std::max(wide,len(dir(x+(i&1?N-1.f:0.f),y+(i&2?N-1.f:0.f))-d));wide*=1.02f;
    if(N==16){float s;int q;const float far=len(f.mid-o)+1.2f;if(!f.trace(o,d,most,.05f+wide*far,s,q,nullptr,0,7))return;t=std::max(0.f,s-.02f);}
    if(!p.approach(o,d,most,wide,px,t))return;t*=1-wide*wide;                                             // slanted rays reach a depth a little later: never start too far on
    for(int j=0;j<4;++j)for(int i=0;i<4;++i)nearTile(p,f,o,x+i*(N/4),y+j*(N/4),N/4,dir,most,px,hit,t);}
}
