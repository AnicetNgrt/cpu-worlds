#pragma once
// SUIT. Somebody in a pressure suit, for the moon, the ring and the outside of ships: hard shell, soft joints, pack, mirrored visor, a working lamp.
// Joints and poses come from people.hpp, the surface is its own field and the SAME at every distance: details finer than a picture point fade, nothing is swapped.
// The lamp's lens glows here; its light comes from a lamp of the place at suitLamp(): never a glow without light.
#include "street.hpp"
namespace civ::life {
enum SuitPose {SuitStands,SuitRail,SuitCarries,SuitPushes,SuitClimbs,SuitSits};
struct Suit {
    enum Part {Fabric=1,Shell,Trim,Rubber,Visor,Metal,Pack,Lens,Case};
    struct Hit {float d=1e9f,rim=1;int m=0;void take(float e,int k,float r=1){if(e<d){d=e;m=k;rim=r;}}};
    struct Limb {Frame f;float l=0;V a,b;};
    struct Ball {V c;float r=0;};
    Person p;float k=1,H=1.72f;Limb up[2],fo[2],th[2],sh[2];Frame box;bool carries=false,dark=false;      /* dark: the lamp is off */V paint,trim,cloth,dust,film;int sign=0;float worn=.5f,id=0;V lo,hi;
    // Tight bounds: each part lies inside its capsules (checked by suit3/check.cpp). Rays drop the parts they never come near before anything is marched.
    struct Cap {V a,b;float r=0;int part=0;};
    Cap cap[17];int caps=0;
    void cover(int part,V a,V b,float r){cap[caps++]={a,b,r,part};}
    static float along(V x,const Cap& c){const V e=c.b-c.a,q=x-c.a;const float n=dot(e,e),t=n>1e-9f?sat(dot(q,e)/n):0.f;return len(q-e*t)-c.r;}
    // Shortest way between the ray's piece o + d t, t from a to b, and a capsule's axis.
    static float apart(V o,V d,float a,float b,const Cap& c){const V u=d*(b-a),v=c.b-c.a,w=o+d*a-c.a;const float A=dot(u,u),B=dot(u,v),C=dot(v,v),D=dot(u,w),E=dot(v,w),n=A*C-B*B;if(C<=1e-9f)return len(w+u*(A>1e-9f?sat(-D/A):0.f))-c.r;float s=n>1e-9f?sat((B*E-C*D)/n):0.f,t=(B*s+E)/C;
        if(t<0){t=0;s=A>1e-9f?sat(-D/A):0.f;}else if(t>1){t=1;s=A>1e-9f?sat((B-D)/A):0.f;}return len(w+u*s-v*t)-c.r;}
    Ball ball[8];                                                                  // helmet, trunk with pack, hips, arms, legs, case: only for the box round all
    static Limb limb(V a,V b,V side){Limb g;g.a=a;g.b=b;g.l=len(b-a);g.f.o=a;g.f.y=unit(a-b);g.f.x=unit(side-g.f.y*dot(side,g.f.y));g.f.z=cross(g.f.x,g.f.y);return g;}
    static float brick(V q,V h,float r){const V a{std::abs(q.x)-h.x+r,std::abs(q.y)-h.y+r,std::abs(q.z)-h.z+r};return len(V{std::max(a.x,0.f),std::max(a.y,0.f),std::max(a.z,0.f)})+std::min(std::max({a.x,a.y,a.z}),0.f)-r;}
    static float ring(V q,float R,float r){return std::hypot(std::hypot(q.x,q.z)-R,q.y)-r;}
    static float wide(float x,float z){const float a=x*x,b=z*z;return .5f*(std::sqrt(a+b)+std::sqrt(std::sqrt(a*a+b*b)));}      // between round and square
    static float drum(float across,float along,float r,float half,float round_){return smax(across-r,std::abs(along)-half,round_);}
    static float groove(float d,float line,float deep,float half){return std::min(d+deep,smax(d,half-std::abs(line),.0015f));}      // a cut along line = 0, never deeper than deep
    // A plate round a limb between s0 and s1 metres from its start.
    static void plate(Hit& h,const Limb& g,V p,float s0,float s1,float r0,float r1,int m,V off={0,0,0},float room=1){const V q=g.f.in(p);const float s=-q.y+.22f*q.z,e=std::max(s0-s,s-s1),t=sat((s-s0)/(s1-s0));float d=wide(q.x,q.z)-mix(r0,r1,t)-.10f*r0*t*(1-t)*4*(m==Shell?1.f:0.f);if(m==Shell)d=groove(d,std::abs(q.x)-.62f*r1,.0016f,.0009f);const float side=dot(q,off)-room*mix(r0,r1,t)+.10f*r0*t*(1-t)*4;const float cut=std::max(e,room<1?side:-1.f);h.take(smax(d*.93f,cut,.006f),m,-cut);}
    // Soft joint: a tapered rod whose cloth lies in rings near the bend.
    static float bell(float x){return same::exp(-x*x);}
    float soft(const Limb& g,V p,float r0,float r1,float near0,float near1,float px)const{float t;const float d=bone(p,Bone{g.a,g.b,r0,r1},t);if(d>.03f)return d-.006f;const float s=t*g.l,L=.0145f*k,w=std::max(bell(s/(.085f*k))*near0,bell((g.l-s)/(.085f*k))*near1);
        return d-.0026f*k*w*keep(L,px)*same::sin(s/L*6.2831853f)-.0016f*(noise(p*38.f+V{id,0,0})-.5f)*keep(.026f,px);}
    Suit(uint32_t seed,double time,int pose=SuitStands,float railH=1.05f,float railD=.40f,float railR=.021f){
        const int me=int(seed);Who w=someone(seed,Place{},24+float(seed*7919u%31u),Leisure);w.coat=0;w.skirt=w.scarf=w.vest=w.apron=w.cap=w.gloves=w.veil=w.shawl=false;w.hat=0;w.build=mix(.25f,.50f,rnd(me,151));w.tall=std::clamp(w.tall,1.62f,1.86f);H=w.tall;k=H/1.72f;id=float(seed%31);
        const Turn g({0,0,0},0);const float turn=(rnd(me,152)-.5f)*3.f;Stance s=standing(w,{0,0,0},0,Wait+9,V{turn,1.35f,-4},seed);
        for(int i=0;i<2;++i){const float q=i?-1.f:1.f,ahead=(.060f+.05f*rnd(me,153,i))*k;s.foot[i].x+=q*.022f*k;s.hand[i]=rest(g(q*.278f*k,s.hips.y-.035f*H,ahead),g.dir(-q*.10f,-1,.22f),g.dir(-q,-.05f,-.25f),.85f);s.hand[i].spread=.02f;s.hand[i].pole=g.dir(q*.55f,-.1f,-1);}
        const int one=int(seed>>2&1);const float e1=one?-1.f:1.f;
        if(pose==SuitRail){s.lean+=.05f;s.hand[one]=hold(g(e1*.23f*k,railH,railD),unit(g.dir(-e1*.10f,-.20f,1)),{0,-1,0},railR+.005f,k,g.r);s.hand[one].pole=g.dir(e1*.8f,-1,-.2f);s.look=s.look+V{0,-.4f,0};}
        V grip;if(pose==SuitCarries){carrying(s,w,one,.125f,.017f,&grip);s.hand[one].pole=g.dir(e1*.4f,-.1f,-1);carries=true;}
        if(pose==SuitPushes){      // both hands on a bar across, one leg far behind on its toes, the weight ahead of the feet; now and then a harder push
            const float shove=.5f+.5f*float(same::sin(std::fmod(time*.9+double(seed%97)*.7,6.283185307179586)));s.firm=false;s.lean=.40f+.05f*shove;s.tilt=.20f;s.roll=0;s.twist=0;s.cock=0;s.hips=g(0,Person::hips(w)-.09f*k,-.02f*k+.02f*shove);s.look={0,1.25f,-6};
            for(int i=0;i<2;++i){const float q=i?-1.f:1.f;s.foot[i]=i==one?g(q*.10f*k,0,-.62f*k):g(q*.10f*k,0,.14f*k);s.heel[i]=i==one?.62f:0.f;s.toe[i]=q*.10f;s.hand[i]=hold(g(q*.21f*k,1.25f,.55f),g.dir(-q*.06f,.10f,1),{0,-1,0},.026f,k,g.r);s.hand[i].pole=g.dir(q*.9f,-1,-.1f);}}
        if(pose==SuitClimbs){      // four times two rungs up, a rest, down again, a rest; one hand and the other foot go together, the other two hold
            const double beat=2.6,go=4*beat,rest_=7,T=2*(go+rest_),c=std::fmod(time+double(seed%211)*.37,T);float p=float(c<go?c/beat:c<go+rest_?4.:c<2*go+rest_?4-(c-go-rest_)/beat:0.);const float whole=std::min(std::floor(p),3.f),u=p-whole,rise=.60f*p;
            const float step[2]={.60f*(whole+ease(.06f,.44f,u)),.60f*(whole+ease(.56f,.94f,u))},out[2]={same::sin(3.14159265f*ease(.04f,.46f,u)),same::sin(3.14159265f*ease(.54f,.96f,u))};const auto away=[](float x){return x*x;};
            s.firm=false;s.lean=.24f;s.tilt=.12f;s.roll=.035f*(out[one?1:0]-out[one?0:1]);s.twist=0;s.cock=0;s.look={0,1.75f+rise,-1.6f};s.hips=g(0,.80f*k+rise+.02f,-.19f);
            for(int i=0;i<2;++i){const float q=i?-1.f:1.f;const int f=i==0?0:1,h=1-f;      // the right foot goes first, with the left hand
                s.foot[i]=g(q*.105f,(f?.30f:0.f)+step[f]+.016f+.05f*away(out[f]),.215f-.09f*away(out[f]));s.toe[i]=q*.03f;s.heel[i]=.10f;
                const float up=(h?1.50f:1.20f)+step[h],free_=away(out[h]);s.hand[i]=hold(g(q*.14f,up+.02f*free_,.32f-.07f*free_),g.dir(-q*.05f,.45f,1),{0,-1,0},.021f,k,g.r);s.hand[i].pole=g.dir(q*.8f,-1,-.35f);}
            dark=true;}
        if(pose==SuitSits){s=sitting(w,{0,0,0},0,.48f,.72f,.30f,Listen,V{turn*.5f,1.15f,-4},seed|1u);s.lean=.02f;s.tilt=-.06f;s.roll=0;s.twist=0;
            for(int i=0;i<2;++i){const float q=i?-1.f:1.f;s.foot[i]=g(q*.13f*k,0,(i==one?.40f:.47f)*k);s.toe[i]=q*.12f;s.heel[i]=0;const float push=.03f*float(same::sin(std::fmod(time*(i?.31:.23)+double(seed%89),6.283185307179586)));(void)push;
                s.hand[i]=hold(g(q*.25f,.85f,.45f),g.dir(-q*.25f,.05f,1),g.dir(-q,0,-.1f),.022f,k,{0,1,0});s.hand[i].pole=g.dir(q*.7f,-1,-.3f);}}
        if(pose<SuitPushes)settle(w,s);s=living(s,w,time,pose==SuitRail||pose>=SuitPushes?0.f:1.f);if(carries)grip=grip+s.moved;
        p=Person(w,s,0);
        for(int i=0;i<2;++i){up[i]=limb(p.sh[i],p.el[i],p.che.x);fo[i]=limb(p.el[i],p.wr[i],p.hand[i].z);th[i]=limb(p.hip[i],p.kn[i],p.pel.x);sh[i]=limb(p.kn[i],p.an[i],p.foot[i].x);}
        if(carries){box.o=grip-V{0,.158f*k,0};box.y={0,1,0};box.z=unit(V{p.pel.z.x,0,p.pel.z.z});box.x=cross(box.y,box.z);}
        static const V coat[7]={{.46f,.44f,.395f},{.33f,.205f,.075f},{.120f,.165f,.215f},{.29f,.105f,.050f},{.150f,.165f,.095f},{.27f,.275f,.27f},{.40f,.335f,.225f}},mark[6]={{.52f,.17f,.030f},{.50f,.48f,.43f},{.055f,.055f,.058f},{.10f,.24f,.33f},{.50f,.36f,.06f},{.33f,.045f,.035f}};
        static const V weave[6]={{.055f,.056f,.060f},{.235f,.205f,.155f},{.070f,.092f,.120f},{.185f,.090f,.050f},{.275f,.265f,.245f},{.100f,.105f,.070f}};
        const auto light=[](V c){return .21f*c.x+.72f*c.y+.07f*c.z;};const int c=int(rnd(me,154)*6.99f);paint=coat[c]*mix(.85f,1.10f,rnd(me,155));const float own=light(paint);
        int f=int(rnd(me,156)*5.99f);for(int i=0;i<6&&std::abs(light(weave[f])/own-1)<.55f;++i)f=(f+1)%6;cloth=weave[f]*mix(.85f,1.15f,rnd(me,158));int m=int(rnd(me,159)*5.99f);for(int i=0;i<6&&std::abs(light(mark[m])/own-1)<.60f;++i)m=(m+1)%6;trim=mark[m];
        sign=int(rnd(me,160)*3.99f);static const V glass[3]={{.62f,.44f,.20f},{.50f,.47f,.43f},{.36f,.42f,.48f}};film=glass[int(rnd(me,161)*2.99f)];dust={.175f,.160f,.140f};worn=mix(.35f,1.f,rnd(me,157));
        ball[0]={p.hd.out({0,0,0}),.225f*k};ball[1]={p.che.out({0,-.01f*H,.045f*k}),.38f*k};ball[2]={p.mid.o,.28f*k};
        for(int i=0;i<2;++i){const V m=mix(p.sh[i],p.wr[i],.5f);ball[3+i]={m,std::max({len(p.sh[i]-m)+.10f*k,len(p.el[i]-m)+.09f*k,len(p.wr[i]-m)+.24f*k})};const V n=mix(p.hip[i],p.an[i],.5f);ball[5+i]={n,std::max({len(p.hip[i]-n)+.12f*k,len(p.kn[i]-n)+.12f*k,len(p.an[i]-n)+.24f*k})};}
        cover(0,ball[0].c,ball[0].c,ball[0].r+.017f*k);
        cover(1,p.che.out(V{0,-.050f,-.012f}*H),p.che.out(V{0,.050f,-.012f}*H),.128f*H);cover(1,p.che.out(V{0,-.060f,.092f}*H),p.che.out(V{0,.075f,.092f}*H),.125f*H);
        cover(2,p.mid.o,p.pel.o,.128f*H);
        for(int i=0;i<2;++i){const Frame& g=p.hand[i];V tip{0,0,0};for(int j=0;j<5;++j)tip=tip+p.fj[i][j][3]*.2f;Cap h{p.wr[i],tip,.066f*k,3+i};for(int j=0;j<5;++j)for(int n=0;n<4;++n)h.r=std::max(h.r,along(p.fj[i][j][n],Cap{h.a,h.b,0,0})+.020f*k);h.r=std::max(h.r,along(g.out(V{0,.056f,-.02f}*k),Cap{h.a,h.b,0,0})+.050f*k);
            cover(3+i,p.sh[i],p.el[i],.056f*H);cover(3+i,p.el[i],p.wr[i],.045f*H);cap[caps++]=h;
            cover(5+i,p.hip[i],p.kn[i],.066f*H);cover(5+i,p.kn[i],p.an[i],.056f*H);cover(5+i,p.foot[i].out(V{0,.036f,.026f}*H),p.foot[i].out(V{0,.030f,-.066f}*H),.064f*H);}
        if(carries)cover(7,box.o-box.z*(.13f*k),box.o+box.z*(.13f*k),.190f*k);
        ball[7]={carries?box.o:p.mid.o,carries?.30f*k:0.f};lo={1e9f,1e9f,1e9f};hi=lo*-1.f;
        for(int i=0;i<(carries?8:7);++i){const Ball& b=ball[i];lo={std::min(lo.x,b.c.x-b.r),std::min(lo.y,b.c.y-b.r),std::min(lo.z,b.c.z-b.r)};hi={std::max(hi.x,b.c.x+b.r),std::max(hi.y,b.c.y+b.r),std::max(hi.z,b.c.z+b.r)};}lo.y=std::max(lo.y,-.02f);
    }
    // ---- the parts ---------------------------------------------------------------------------------------------------------------------
    // Below 0 on the visor: round corners in the angles round the helmet.
    static float window(V q){const float a=same::atan2(q.x,-q.z),b=same::atan2(q.y+.012f,std::hypot(q.x,q.z)),x=std::abs(a)-.86f,y=std::abs(b+.02f+.07f*a*a)-.24f;return std::hypot(std::max(x,0.f),std::max(y,0.f))+std::min(std::max(x,y),0.f)-.30f;}
    V lampAt()const{return p.hd.out(V{.126f,.060f,-.074f}*k);}
    void helmet(Hit& h,V x)const{V q=p.hd.in(x)*(1/k);const V q0=q;const float jaw=mix(.84f,1.f,ease(-.130f,.030f,q.y));q.x/=jaw;const float d=(.65f*egg(q-V{0,.012f,.006f},{.1230f,.1500f,.1480f})+.35f*brick(q-V{0,.010f,.008f},{.1180f,.1440f,.1420f},.0750f))*.84f;q=V{q0.x,q.y,q.z};
        if(d<.05f&&q.z<.06f){const float w=window(q)*.15f;if(w<0)h.take((d+.0045f)*k,Visor,-w);else h.take(d*k,Shell,w);h.take(smax(d-.0042f,std::abs(w)-.0070f,.003f)*k,Pack,.0070f-std::abs(w));}else h.take(d*k,Shell);
        h.take(smax(egg(q-V{0,.02f,.050f},{.098f,.112f,.118f}),.045f-q.z,.02f)*k,Shell);                       // hump behind: the air comes in here
        for(float e:{1.f,-1.f}){const V a=q-V{e*.118f,-.014f,.026f};h.take(drum(std::hypot(a.y,a.z),a.x,.027f,.013f,.004f)*k,Pack,.013f-std::abs(a.x));}
        const V a=q-V{.126f,.060f,-.040f};const float r=std::hypot(a.x,a.y);h.take(drum(r,a.z,.0155f,.030f,.003f)*k,Metal);h.take(drum(r,a.z+.0290f,.0122f,.0045f,.0015f)*k,Lens);
        const V n=p.che.in(x)*(1/H);h.take(ring(n-V{0,.122f,.006f},.0690f,.0080f)*H,Metal);h.take(ring(n-V{0,.108f,.006f},.0730f,.0120f)*H,Shell);h.take(drum(std::hypot(n.x,n.z-.006f),n.y-.115f,.066f,.018f,.004f)*H,Fabric);}
    void trunk(Hit& h,V x,float px)const{const V c=p.che.in(x)*(1/H);const float s=mix(.76f,1.05f,ease(-.105f,.050f,c.y))*mix(1.f,.80f,ease(.060f,.125f,c.y));
        float d=brick(V{c.x/s,c.y,(c.z-.003f)/mix(.90f,1.f,ease(-.10f,.02f,c.y))},{.0930f,.1080f,.0640f},.0480f)*.80f;
        if(c.z<0){const float edge=std::max(std::abs(c.x)-.058f*s,std::abs(c.y-.022f)-.052f);d=groove(d,edge,.0022f,.0011f)-.0035f*ease(.002f,-.004f,edge);h.take(d*H,Shell,std::abs(edge)*H);}else h.take(d*H,Shell);      // the chest plate stands out
        const V b=c-V{0,-.046f,-.0660f};h.take(brick(b,{.0370f,.0210f,.0135f},.0045f)*H,Pack,.5f);for(int i=0;i<3;++i){const V u=b-V{-.021f+.021f*i,.004f,-.0145f};h.take(drum(std::hypot(u.x,u.y),u.z,.0042f,.0035f,.0010f)*H,i==1?Trim:Rubber);}      // controls
        for(float e:{1.f,-1.f}){const V a=c-V{e*.062f,-.052f,-.050f};h.take(drum(std::hypot(a.x,a.y),a.z,.0115f,.0130f,.002f)*H,Metal);
            const V m[4]={{e*.062f,-.052f,-.066f},{e*.090f,-.078f,-.052f},{e*.099f,-.082f,.010f},{e*.066f,-.074f,.070f}};float r=1e9f;for(int i=0;i<3;++i)r=std::min(r,bone(c,m[i],m[i+1],.0066f,.0066f));if(r<.02f)r-=.0009f*keep(.0062f*H,px)*same::sin((c.z*1.3f+c.x)/.0062f*6.2831853f);h.take(r*.9f*H,Rubber);      // hoses
            const float z=std::min(bone(c,V{e*.050f,.050f,-.066f},V{e*.052f,.112f,-.020f},.0060f,.0060f),bone(c,V{e*.052f,.112f,-.020f},V{e*.050f,.104f,.060f},.0060f,.0060f));h.take(z*H,Fabric);}      // straps
        V a=c-V{0,.004f,.1040f};a.z+=.012f*ease(-.03f,.12f,a.y);h.take(groove(brick(a,{.0790f,.1220f,.0390f},.0180f)*.95f,a.y-.050f,.002f,.0012f)*H,Pack,1);      // the pack, its bottles, vents and handle
        for(float e:{1.f,-1.f}){h.take(bone(a,V{e*.0800f,-.070f,.004f},V{e*.0800f,.058f,.004f},.0200f,.0200f)*H,Pack);for(float y:{-.045f,.035f})h.take(ring(a-V{e*.0800f,y,.004f},.0222f,.0024f)*H,Rubber);}
        if(a.z>.02f){const V v=a-V{0,-.040f,.0390f};h.take(smax(brick(v,{.0480f,.0420f,.0040f},.002f),.0036f-std::abs(std::remainder(v.y,.017f)),.0010f)*H,Metal);}
        h.take(brick(a-V{0,.128f,-.004f},{.030f,.010f,.016f},.005f)*H,Metal);}
    void hips(Hit& h,V x,float px)const{const V b=p.mid.in(x)*(1/H),a=p.pel.in(x)*(1/H);float w=egg(b-V{0,-.010f,0},{.0790f,.0980f,.0620f});if(w<.02f)w-=.0026f*keep(.0125f*H,px)*same::sin(b.y/.0125f*6.2831853f)*ease(.075f,.045f,std::abs(b.y));h.take(w*.85f*H,Fabric);
        h.take(brick(a-V{0,-.008f,.002f},{.0920f,.0330f,.0690f},.0300f)*H,Shell);h.take(drum(wide(a.x*.78f,a.z-.002f),a.y-.0270f,.0735f,.0075f,.002f)*.9f*H,Rubber,(.0075f-std::abs(a.y-.0270f))*H);
        for(float e:{1.f,-1.f})h.take(brick(a-V{e*.0600f,-.004f,-.0770f},{.0200f,.0230f,.0105f},.0050f)*H,Pack,.5f);h.take(egg(a-V{0,-.040f,.002f},{.0640f,.0400f,.0560f})*H,Fabric);
        const V t=a-V{(id>15?-1.f:1.f)*.1030f,-.020f,.012f};h.take(brick(t,{.0085f,.0360f,.0190f},.004f)*H,Pack,.5f);h.take(bone(t,V{0,.030f,0},V{0,.052f,.004f},.0070f,.0060f)*H,Metal);}      // a tool at the belt
    void arm(Hit& h,V x,int i,float px)const{const Limb& u=up[i];const Limb& f=fo[i];const float bent=sat(p.bend[i]/1.4f);
        h.take(smin(soft(u,x,.0335f*H,.0275f*H,.8f,.45f+.55f*bent,px),soft(f,x,.0275f*H,.0215f*H,.45f+.55f*bent,.2f,px),.010f*H),Fabric);
        const V q=u.f.in(x);const float e=-q.y+.30f*q.x*(i?-1.f:1.f)-.044f*H;h.take(smax(egg(V{q.x,q.y+.006f*H,q.z},V{.0455f,.0500f,.0455f}*H),e,.006f),Shell,-e);h.take(drum(wide(q.x,q.z),e+.010f*H,.0428f*H,.0032f*H,.0015f),Trim,.0032f*H-std::abs(e+.010f*H));
        const float o=i?1.f:-1.f;plate(h,u,x,.34f*u.l,.82f*u.l,.0355f*H,.0318f*H,Shell,V{o,0,0},.30f);plate(h,u,x,.56f*u.l,.56f*u.l+.012f*H,.0330f*H,.0325f*H,Rubber);plate(h,f,x,.16f*f.l,.91f*f.l,.0325f*H,.0258f*H,Shell);plate(h,f,x,.91f*f.l,.965f*f.l,.0262f*H,.0258f*H,Metal);
        if(bent>.05f){const V out=unit(p.el[i]-mix(p.sh[i],p.wr[i],.5f));Frame g;g.o=p.el[i]+out*(.0235f*H);g.y=unit(p.sh[i]-p.wr[i]);g.z=unit(out-g.y*dot(out,g.y));g.x=cross(g.y,g.z);h.take(egg(g.in(x),V{.0210f,.0290f,.0110f}*H),Shell);}
        if(i==1){const V r=f.f.in(x);h.take(brick(V{r.x,r.y+.56f*f.l,r.z}*(1/H)-V{-.0310f,0,0},{.0055f,.0230f,.0165f},.003f)*H,Pack,.5f);}      // instrument on the left forearm
        // glove: soft over the finger bones, hard on the back of the hand
        const Frame& g=p.hand[i];h.take(smin(egg(g.in(x)-V{0,.046f,0}*k,V{.0480f,.0580f,.0225f}*k),bone(x,p.wr[i],g.out(V{0,.030f,0}*k),.0290f*k,.0300f*k),.015f),Rubber);
        for(int j=0;j<5;++j){const V* a=p.fj[i][j];float r=1e9f;const float w=(j==4?.0145f:.0122f)*k;for(int n=0;n<3;++n)r=std::min(r,bone(x,a[n],a[n+1],w*(1-.05f*n),w*(1-.05f*(n+1))));h.take(r,Rubber);}
        h.take(brick(g.in(x)-V{0,.056f,-.0205f}*k,V{.0340f,.0260f,.0070f}*k,.0055f*k),Shell);}
    void leg(Hit& h,V x,int i,float px)const{const Limb& u=th[i];const Limb& f=sh[i];const float bent=sat(p.knee[i]/1.2f);
        h.take(smin(soft(u,x,.0520f*H,.0375f*H,.55f,.55f+.45f*bent,px),soft(f,x,.0385f*H,.0310f*H,.55f+.45f*bent,.6f,px),.014f*H),Fabric);
        const float o=i?1.f:-1.f;const V away=unit(V{o*.75f,0,.66f});plate(h,u,x,.17f*u.l,.83f*u.l,.0550f*H,.0435f*H,Shell,away,.42f);plate(h,f,x,.17f*f.l,.88f*f.l,.0405f*H,.0335f*H,Shell,unit(V{o*.25f,0,.97f}),.40f);
        for(float at:{.32f,.68f})plate(h,u,x,at*u.l,at*u.l+.017f*H,mix(.0535f,.0410f,at)*H,mix(.0530f,.0405f,at)*H,Rubber);for(float at:{.34f,.66f})plate(h,f,x,at*f.l,at*f.l+.013f*H,mix(.0395f,.0330f,at)*H,mix(.0392f,.0328f,at)*H,Rubber);
        const V fw=unit((p.pel.z+p.foot[i].z)*-1.f);Frame g;g.o=p.kn[i]+fw*(.0270f*H);g.y=p.lg[i].round*-1.f;g.z=unit(fw-g.y*dot(fw,g.y));g.x=cross(g.y,g.z);h.take(egg(g.in(x),V{.0305f,.0420f,.0155f}*H),Shell);
        const V q=p.foot[i].in(x)*(1/H);float b=smin(bone(q,V{0,.0440f,.0230f},V{0,.0310f,-.0660f},.0310f,.0245f),bone(q,V{0,.0440f,.0260f},V{0,.0980f,.0270f},.0315f,.0335f),.022f);b=smax(b,.0100f-q.y,.004f);h.take(b*H,Shell);
        h.take(drum(smin(std::hypot(q.x,q.z-.0220f)-.0340f,bone(V{q.x,0,q.z},V{0,0,.0220f},V{0,0,-.0670f},.0340f,.0290f),.01f),q.y-.0085f,0,.0085f,.0020f)*H,Rubber);
        h.take(smax(std::abs(b)-.0030f,std::abs(q.z+.0250f-(q.y-.03f)*.5f)-.0075f,.002f)*H,Pack);h.take(drum(std::hypot(q.x,q.z-.0270f),q.y-.0980f,.0360f,.0045f,.002f)*H,Rubber);}
    void goods(Hit& h,V x)const{const V q=box.in(x)*(1/k);h.take(brick(q,{.075f,.105f,.200f},.016f)*k,Case,.5f);h.take(smax(brick(q,{.0775f,.1075f,.2025f},.016f),std::abs(q.y-.052f)-.004f,.001f)*k,Metal);
        for(float e:{1.f,-1.f}){h.take(bone(q,V{0,.100f,e*.068f},V{0,.158f,e*.058f},.0085f,.0085f)*k,Metal);h.take(brick(q-V{0,.052f,e*.120f},{.0800f,.0170f,.0140f},.002f)*k,Metal);}h.take(bone(q,V{0,.158f,-.060f},V{0,.158f,.060f},.0165f,.0165f)*k,Rubber);}
    // Parts further away than 3 cm only say how far their capsules are. want: the parts a ray can meet at all.
    unsigned met(V o,V d,float a,float b,float room)const{unsigned want=0;for(int i=0;i<caps;++i)if(!(want>>cap[i].part&1)&&apart(o,d,a,b,cap[i])<room)want|=1u<<cap[i].part;return want;}
    void part(Hit& h,int i,V x,float px)const{switch(i){case 0:helmet(h,x);break;case 1:trunk(h,x,px);break;case 2:hips(h,x,px);break;case 3:case 4:arm(h,x,i-3,px);break;case 5:case 6:leg(h,x,i-5,px);break;default:goods(h,x);}}
    Hit field(V x,float px,unsigned want=255)const{Hit h;float far[8];for(float& f:far)f=1e9f;for(int i=0;i<caps;++i)if(const int g=cap[i].part;want>>g&1)far[g]=std::min(far[g],along(x,cap[i]));
        float beyond=1e9f;for(int i=0;i<8;++i)if(want>>i&1&&far[i]<1e8f){if(far[i]>.03f)beyond=std::min(beyond,far[i]);else part(h,i,x,px);}
        if(beyond<h.d){h.d=beyond;h.m=0;}return h;}
    bool enter(V o,V d,float& a,float& b)const{const float q[3]={o.x,o.y,o.z},e[3]={d.x,d.y,d.z},l[3]={lo.x,lo.y,lo.z},m[3]={hi.x,hi.y,hi.z};
        for(int i=0;i<3;++i){if(std::abs(e[i])<1e-9f){if(q[i]<l[i]||q[i]>m[i])return false;continue;}float u=(l[i]-q[i])/e[i],v=(m[i]-q[i])/e[i];if(u>v)std::swap(u,v);a=std::max(a,u);b=std::min(b,v);}return a<b;}
    // shade: a ray that starts on the surface is not stopped by that same place.
    bool march(V o,V d,float most,float px,float before,float& t,Hit& h,bool shade,float begin=0)const{float a=begin,b=shade?most:1e9f;if(!enter(o,d,a,b))return false;t=a;const unsigned want=met(o,d,a,b,std::max(.031f,.6f*px*(b+before)));if(!want)return false;b=std::min(b,most);      // which parts are asked must not depend on how near another form already stands: else the order of asking moves the surface
        
        for(int i=0;i<220&&t<b;++i){const float w=px*(t+before);h=field(o+d*t,w,want);if(h.m&&h.d<std::max(.0004f,.35f*w)&&(!shade||t>.03f||h.d<-.0008f))return true;t+=std::max(h.d*.88f,shade?.0025f:.0005f);}return false;}
    // Shadow rays from one point that spread less than `wide` a metre round d: how far the whole bundle is free for sure. One walk instead of one for each.
    float clear(V o,V d,float wide,float most)const{const unsigned want=met(o,d,0,most,.032f+wide*most);if(!want)return most;float t=0,was=0;
        for(int i=0;i<160&&t<most;++i){const float w=wide*t,e=field(o+d*t,0,want).d-w;if(e<(t>.03f?.0008f:-.0006f))return was;was=t;t+=std::max(e*.88f,.0025f);}return t<most?was:most;}
    V normal(V x,float w)const{const float e=std::max(.0007f,.5f*w);const V a{1,-1,-1},b{-1,-1,1},c{-1,1,-1},d{1,1,1};return unit(a*field(x+a*e,w).d+b*field(x+b*e,w).d+c*field(x+c*e,w).d+d*field(x+d*e,w).d);}
    // ---- what it is made of --------------------------------------------------------------------------------------------------------------
    struct Face {V hue,glow;float rough=.6f,metal=0;};
    float marked(V x,float w)const{const float e=.5f*w+.0007f;const auto in=[&](float d){return sat(.5f-d/(2*e));};float a=0;const V q=p.hd.in(x)*(1/k);
        if(len(q)<.24f)a=std::max(a,sign==0?in(std::abs(q.x)-.016f):sign==1?std::max(in(std::abs(q.x-.030f)-.007f),in(std::abs(q.x+.030f)-.007f)):sign==2?in(std::abs(q.y-.094f)-.011f):in(.020f-q.x-.25f*q.y));
        const int one=int(id)&1;for(int i=0;i<2;++i){const V u=up[i].f.in(x),t=th[i].f.in(x);if(len(u)<.10f*H&&(sign!=2||i==one))a=std::max(a,sign==3&&i==one?1.f:in(std::abs(-u.y-.018f*H)-.0065f*H));if(len(V{t.x,0,t.z})<.08f*H&&(sign&1||i==one))a=std::max(a,in(std::abs(-t.y-.62f*th[i].l)-.0075f*H));}
        const V c=p.che.in(x)*(1/H);if(c.z<-.05f&&std::abs(c.x)<.06f)a=std::max(a,in((std::max(std::abs(c.x+.030f)-.016f,std::abs(c.y-.052f)-.0085f))*H));return a;}
    Face look(V x,const Hit& h,float w)const{Face s;const V z{id,id*.37f,0};const float big=noise(x*5.f+z),mid=noise(x*23.f+z),grain=mix(.5f,noise(x*120.f+z),keep(.009f,w)),low=ease(.62f,.03f,x.y/k)*.95f+.08f;
        const float runs=noise(V{x.x*70,x.y*6,x.z*70}+z);float dirt=sat(low*(.35f+.9f*big)+.55f*ease(.50f,.85f,runs)*keep(.014f,w)*big+.30f*(mid-.5f))*(.55f+.45f*worn);
        switch(h.m){
            case Shell:case Pack:case Case:case Trim:{V c=h.m==Shell?mix(paint,trim,marked(x,w)):h.m==Trim?trim:h.m==Pack?mix(paint*.42f,V{.10f,.10f,.10f},.4f):V{.17f,.155f,.12f};c=c*(1+.16f*(big-.5f)+.10f*(grain-.5f));
                // paint chipped to the metal along the edges and here and there on the faces; fine scratches
                const float chip=sat((mid*.65f+grain*.35f-mix(.80f,.55f,worn*ease(.012f,.001f,h.rim)))*14.f)*(h.m==Case?.6f:1.f),scratch=ease(.80f,.90f,noise(V{x.x*160,x.y*9,x.z*160}+z))*keep(.006f,w)*worn*.5f;
                s.hue=mix(mix(c,c*1.35f+V{.02f,.02f,.02f},scratch),V{.215f,.205f,.190f},chip);s.metal=.85f*chip;s.rough=mix(mix(.36f,.56f,mid),.40f,chip);s.hue=s.hue*(1-.38f*ease(.030f,.002f,h.rim)*(.4f+.6f*mid))*(1-.22f*ease(.45f,.75f,big));if(h.m==Shell&&h.rim<.0028f)s.hue=s.hue*mix(1.f,.50f,keep(.005f,w));}break;
            case Fabric:s.hue=cloth*(1+.35f*(big-.5f)+keep(.003f,w)*.16f*same::sin(x.y*2200.f/k)*same::sin((x.x+x.z)*2200.f/k));s.rough=.95f;break;
            case Rubber:s.hue=V{.026f,.025f,.026f}*(1+.4f*(mid-.5f));s.rough=.46f;break;
            case Metal:s.hue=V{.250f,.240f,.225f}*(1-.3f*mid);s.metal=.9f;s.rough=mix(.30f,.50f,big);break;
            case Visor:s.hue=film;s.metal=1;s.rough=.040f+.05f*dirt*mid;dirt*=.10f+.5f*ease(.020f,.002f,h.rim);break;
            case Lens:s.hue=dark?V{.30f,.30f,.29f}:V{.7f,.68f,.62f};s.rough=.25f;s.glow=V{1.f,.90f,.74f}*(dark?0.f:5.f);dirt=0;break;
            default:s.hue={.2f,.2f,.2f};}
        dirt=sat(dirt);s.hue=mix(s.hue,dust,dirt*.75f);s.rough=mix(s.rough,.92f,dirt*.8f);s.metal*=1-dirt*.8f;return s;}
};
// In a place (glow-form.hpp there) the lamp really lights: 350 cd on its axis (about 400 lm in all), that is 1.4 of the engine's 250 lux at 1 m, turned down to the ground 2.5 m ahead and fading all the way to 50 degrees: no edge. In sunlight it is lost, in the black shadow of a world without air it is seen.
#if __has_include("glow-form.hpp")
#define CIV_SUIT_LAMP
#endif
}
#ifdef CIV_SUIT_LAMP
#include "glow-form.hpp"
#include <map>
#include <mutex>
#include <optional>
#endif
namespace civ::life {
#ifdef CIV_SUIT_LAMP
struct SuitForm final : civcity::Form, civcity::glow::Bright {
    // Lamps use the resting pose, even for an animated suit. Store just the local
    // emitter, including the off state. The town still places it anew on each visit.
    using Lamp=std::optional<civ::glow::Spot>;
    static Lamp restingLamp(uint32_t seed,int pose){
        const Suit rest(seed,0,pose);
        if(rest.dark)return {};
        const V o=rest.lampAt(),a=unit(rest.p.hd.out(V{0,-.62f,-1})-rest.p.hd.out(V{0,0,0}));
        const Q at=out(o+a*.035f),aim=out(a);
        civ::glow::Spot s;
        s.at=decltype(s.at){at.x,at.y,at.z};
        s.aim=decltype(s.aim){aim.x,aim.y,aim.z};
        s.power=decltype(s.power){1.4,1.4*.90,1.4*.74};
        s.size=.018;s.edge=.643;s.full=1.;s.reach=16;
        return s;
    }
    static Lamp lampFor(uint32_t seed,int pose){
        using Key=std::pair<uint32_t,int>;
        static std::mutex guard;
        static std::map<Key,Lamp> lamps;
        const Key key{seed,pose};
        {
            std::lock_guard<std::mutex> lock(guard);
            auto it=lamps.find(key);
            if(it!=lamps.end())return it->second;
        }
        // Two workers can miss together. Solve without the lock and let the first
        // publish. Beyond the bound new identities keep the original exact solve.
        Lamp lamp=restingLamp(seed,pose);
        std::lock_guard<std::mutex> lock(guard);
        if(lamps.size()<4096)lamps.try_emplace(key,lamp);
        return lamp;
    }
    std::vector<civ::glow::Spot> spots()const override{
        if(auto lamp=lampFor(seed_,pose_))return {*lamp};
        return {};
    }
#else
struct SuitForm final : civcity::Form {
#endif
    using Q=civcity::P;Suit q;uint32_t seed_;int pose_;
    explicit SuitForm(uint32_t seed,double time,int pose=SuitStands):q(seed,time,pose),seed_(seed),pose_(pose){lo={double(-q.hi.x),double(q.lo.y),double(-q.hi.z)};hi={double(-q.lo.x),double(q.hi.y),double(-q.lo.z)};}
    static V in(Q p){return {float(-p.x),float(p.y),float(-p.z)};}
    static Q out(V p){return Q{double(-p.x),double(p.y),double(-p.z)};}
    double begin(Q O,Q D,double from)const{const Q c=(lo+hi)*.5;const double s=(c-O).dot(D)-(hi-lo).size()*.5-.1;return s-from>12?s:from;}      // far off: begin before the box, worked out in 64 bit
    bool trace(Q O,Q D,double from,double far,double pixel,civcity::FormHit& h)const override{const double a=begin(O,D,from);if(far<=a)return false;const V o=in(O+D*a),d=in(D);float t;Suit::Hit e;if(!q.march(o,d,float(std::min(far-a,1e4)),float(pixel),float(a),t,e,false))return false;
        const float w=float(pixel*(t+a));const V x=o+d*t;V n=q.normal(x,w);if(dot(n,d)>0)n=unit(n-d*(1.001f*dot(n,d)));const Suit::Face s=q.look(x,e,w);h.t=a+t;h.flat=h.normal=out(n);h.colour={s.hue.x,s.hue.y,s.hue.z};h.glow={s.glow.x,s.glow.y,s.glow.z};h.rough=s.rough;h.metal=s.metal;h.soft=0;return true;}
    bool blocks(Q O,Q D,double from,double far,double pixel)const override{const double a=begin(O,D,from);if(far<=a)return false;float t;Suit::Hit e;return q.march(in(O+D*a),in(D),float(std::min(far-a,1e4)),float(pixel),float(a),t,e,true);}
    // A lamp's disc or the sun's: the bundle first, then single rays from where it is no longer free.
    unsigned bundle(Q O,const Q* D,const double* far,unsigned want)const{const V o=in(O);V d[8],mid{0,0,0};float most=0,wide=0;for(int i=0;i<8;++i)if(want>>i&1){d[i]=in(D[i]);mid=mid+d[i];most=std::max(most,float(far[i]));}mid=unit(mid);
        for(int i=0;i<8;++i)if(want>>i&1)wide=std::max(wide,len(d[i]-mid));if(wide>.12f){unsigned shut=0;for(int i=0;i<8;++i)if(want>>i&1&&blocks(O,D[i],1e-3,far[i],0))shut|=1u<<i;return shut;}
        const float from=q.clear(o,mid,wide*1.02f+1e-5f,most);if(from>=most)return 0;unsigned shut=0;for(int i=0;i<8;++i)if(want>>i&1){int same_=-1;for(int j=0;j<i&&same_<0;++j)if(want>>j&1&&D[j].x==D[i].x&&D[j].y==D[i].y&&D[j].z==D[i].z&&far[j]==far[i])same_=j;
            if(same_>=0){shut|=(shut>>same_&1u)<<i;continue;}float t;Suit::Hit e;if(q.march(o,d[i],float(far[i]),0,0,t,e,true,from))shut|=1u<<i;}return shut;}
    bool eight(const Q* O,const Q* D,const double* far,unsigned want,int,unsigned& shut)const{int f=-1;for(int i=0;i<8;++i)if(want>>i&1){if(f<0)f=i;else if(O[i].x!=O[f].x||O[i].y!=O[f].y||O[i].z!=O[f].z)return false;}if(f<0||O[f].size()>200)return false;shut=bundle(O[f],D,far,want);return true;}      // these three without `override`: an engine that asks for them finds them, one that does not know them still builds
    bool fan(Q O,const Q* way,const double* far,int rays,double,int,unsigned& shut)const{if(O.size()>200||rays>8)return false;shut=bundle(O,way,far,(1u<<rays)-1);return true;}
    bool sunFan(Q O,const Q* way,int rays,double,double far,unsigned& shut)const{if(O.size()>200||rays>8)return false;double f[8];for(double& e:f)e=std::min(far,1e4);shut=bundle(O,way,f,(1u<<rays)-1);return true;}
};
inline std::shared_ptr<const civcity::Form> suitForm(uint32_t seed,double time,int pose=SuitStands){return std::make_shared<SuitForm>(seed,time,pose);}
// Where the lamp's lens is, in the form's axes: the place puts its lamp there.
inline civcity::P suitLamp(uint32_t seed,double time,int pose=SuitStands){return SuitForm::out(Suit(seed,time,pose).lampAt());}
}
