#pragma once
#include "habitat-seat.hpp"
#include "habitat-orchard.hpp"
#include "habitat-hullwork.hpp"
#include "habitat-radial.hpp"

namespace peri::yard {
// Each glass panel has a physical cabin address. Camera-relative origins,
// rotor phase and station seams do not choose a different occupant. The
// inspector follows a continuous out-and-back walk at every platform.
struct CoachRoom {
    using Select=decltype(F(0)<F(1));
    static Select inspection(const Surface& hit){
        return (hit.kind<.5f)&(((hit.origin>127.5f)&(hit.origin<135.5f))|
            ((hit.origin>RadialLine::glassMark-.5f)&(hit.origin<RadialLine::glassMark+11.5f)));
    }
    struct State {F phase,slot,door,walk;};
    static State state(F origin){
        F car=floorF((origin-Orchard::saloonMark)*.5f);
        F p=origin-Orchard::saloonMark-2.f*car;
        F door=smooth(.041f,.059f,p)-smooth(.136f,.154f,p);
        F pass=smooth(.059f,.091f,p)-smooth(.104f,.136f,p);
        F away=smooth(.195f,.561f,p)-smooth(.604f,1.f,p);
        return {p,car,door,-5.43f-.78f*pass+3.54f*away};
    }
    // The railway cab has a curved loft canopy and the inspection
    // carriage has flat glass. Both contain a pair of launch seats. A
    // rigid translation fits the cell behind each pane at human scale.
    static V pilots(const Surface& hit,F id,F size,F direct,F view,F window,V ray){
        auto car=(hit.kind>2.5f)&(hit.origin>95.5f)&(hit.origin<111.5f);
        auto rail=inspection(hit);
        auto active=car|rail;
        if(!any(active&(window>0)))return PilotCell::receive(hit,id,size,direct,view,window,ray);
        Surface panel=hit;
        auto swap=[&](V a){return sel(rail,V(a.x,a.z,a.y),sel(car,V(-a.z,a.y,-a.x),a));};
        panel.normal=swap(panel.normal);
        panel.extents=absV(swap(panel.extents));
        panel.incident=swap(panel.incident);
        panel.coordinates=swap(panel.coordinates)+V(0.,0.,sel(active,F(.316f),F(0)));
        panel.origin=sel(rail,4.81f,sel(car,3.669f,hit.origin));
        F aperture=sel(active,smooth(1.81f,1.56f,absF(panel.coordinates.x)),F(1));
        return PilotCell::receive(panel,sel(active,hit.origin,id),size,direct,view,window*aperture,ray);
    }
    enum Material { Wall=1,Bench,Panel,Cloth,Seat,Suit,Face,Hair,Visor,Sole,Safety,Sign,Light,
                    Rail,Collar,Screen,Helmet,Trim,Cabinet };
    PilotCell lens;
    void box(int type,V p,V half){lens.box(type,p,half);}
    void oval(int type,V p,V inverse){lens.oval(type,p,inverse);}
    void passenger(float x,State state,int j){
        if(!lens.reaches(V(x,-.56f,-2.61f),V(.48f,.88f,.81f)))return;
        const F seat=state.slot*8.f+float(j+(x<0?4:0)+1);
        const F seed=frac(.41640786f*seat),beat=float(tau)*(state.phase+seed);
        box(Bench,V(x,-1.329f,-2.68f),V(.376f,.033f,.41f));
        box(Bench,V(x,-1.12f,-2.74f),V(.219f,.202f,.232f));
        box(Rail,V(x,-1.02f,-2.74f),V(.231f,.026f,.244f));
        box(Bench,V(x,-.961f,-2.58f),V(.363f,.067f,.38f));
        box(Seat,V(x,-.863f,-2.58f),V(.329f,.066f,.359f));
        box(Bench,V(x,-.475f,-3.02f),V(.338f,.557f,.084f));
        box(Seat,V(x,-.439f,-2.94f),V(.309f,.476f,.089f));
        box(Seat,V(x,-.011f,-2.822f),V(.259f,.122f,.054f));
        F shift=sine(beat+x*.38f)*.037f;
        F height=.088f*(seed-.5f)+.008f*sine(3.f*beat);
        V head(x+shift,-.127f+height,-2.656f+.026f*sine(beat));
        oval(Cloth,V(x,-.543f+height*.48f,-2.691f),V(5.36f,3.102f-height,6.12f));
        oval(Collar,V(x,-.264f+height,-2.681f),V(8.41f,10.6f,8.37f));
        box(Trim,V(x,-.649f,-2.528f),V(.14f,.041f,.029f));
        box(Safety,V(x+.115f,-.456f+height*.4f,-2.554f),V(.036f,.015f,.033f));
        oval(Face,head,V(10.24f,7.96f,9.86f));
        oval(j==1?Helmet:Hair,head+V(.0f,.064f,-.035f),V(9.42f,11.46f,8.94f));
        oval(Visor,head+V(0.,.018f,.062f),V(10.61f,32.51f,17.63f));
        for(float s:{-1.f,1.f}){
            const F leg=x+s*(.097f+.031f*seed),offset=.049f*s*(seed-.5f);
            oval(Suit,V(leg,-.756f,-2.44f+offset),V(11.62f,10.2f,3.27f));
            oval(Trim,V(leg,-.814f,-2.181f+offset),V(11.81f,10.31f,10.41f));
            oval(Suit,V(leg,-1.037f,-2.196f+offset),V(13.f,4.03f,10.46f));
            oval(Sole,V(leg,-1.28f,-2.111f+offset),V(12.74f,13.4f,6.69f));
            oval(Cloth,V(x+s*.207f,-.503f+height*.4f,-2.667f),V(13.45f,5.12f,11.76f));
            oval(Cloth,V(x+s*.189f,-.61f,-2.524f),V(15.96f,16.3f,5.19f));
            oval(Collar,V(x+s*.17f,-.623f,-2.401f),V(14.03f,15.6f,23.3f));
            oval(Face,V(x+s*.152f,-.633f,-2.349f),V(16.23f,15.77f,12.42f));
            box(Trim,V(x+s*.321f,-.768f,-2.674f),V(.034f,.156f,.231f));
            box(Bench,V(x+s*.322f,-.603f,-2.599f),V(.046f,.031f,.286f));
            box(Safety,V(x+s*.323f,-.602f,-2.31f),V(.032f,.018f,.011f));
            oval(Trim,head+V(.098f*s,0.,-.015f),V(34.f,24.f,26.f));
        }
        if(j!=2){
            box(Trim,V(x,-.624f,-2.366f),V(.155f,.018f,.12f));
            box(Screen,V(x,-.605f,-2.376f),V(.14f,.012f,.106f));
        }
    }
    void conductor(State s){
        const F z=s.walk;
        if(!lens.reaches(V(0.,-.45f,z),V(.43f,1.05f,.52f)))return;
        F distance=z+5.43f;
        F reach=sel(distance<0,.78f,3.54f);
        F stroke=sat(absF(distance)/reach);
        F stride=sine(5.3f*distance)*4.f*stroke*(1.f-stroke);
        F rise=.026f*sq(stride),twist=.051f*sine(float(tau)*s.phase);
        V head(twist,.237f+rise,z);
        oval(Face,head,V(9.72f,7.52f,9.24f));
        oval(Hair,head+V(.0f,.068f,-.041f),V(8.92f,10.67f,9.31f));
        oval(Visor,head+V(.0f,.018f,.062f),V(9.62f,34.87f,17.63f));
        oval(Helmet,head+V(0.,.115f,-.01f),V(8.22f,12.7f,7.64f));
        box(Safety,head+V(0.,.103f,.047f),V(.121f,.013f,.143f));
        oval(Collar,V(0.,.079f+rise,z),V(8.43f,11.17f,7.3f));
        oval(Suit,V(0.,-.221f+rise,z),V(4.48f,2.77f,6.81f));
        box(Trim,V(0.,-.403f+rise,z+.018f),V(.183f,.04f,.144f));
        box(Collar,V(0.,-.118f+rise,z+.117f),V(.092f,.101f,.037f));
        box(Screen,V(0.,-.115f+rise,z+.157f),V(.071f,.054f,.006f));
        box(Safety,V(0.,-.267f+rise,z+.072f),V(.197f,.049f,.077f));
        for(float side:{-1.f,1.f}){
            F leg=side*stride,step=.213f*leg;
            F lift=.08f*hi(0.f,leg);
            oval(Sole,V(.112f*side,-.692f+.42f*rise,z+.34f*step),V(10.f,3.31f,8.44f));
            oval(Suit,V(.109f*side,-1.047f+.5f*lift,z+.75f*step),V(12.78f,3.68f,8.96f));
            oval(Sole,V(.109f*side,-1.282f+lift,z+step+.046f),V(12.81f,13.4f,6.75f));
            oval(Cloth,V(.244f*side,-.196f+rise,z-.37f*step),V(12.93f,4.17f,9.94f));
            oval(Cloth,V(.273f*side,-.457f+rise,z-.77f*step),V(14.86f,5.49f,9.47f));
            oval(Face,V(.27f*side,-.66f+rise,z-step),V(15.71f,12.41f,13.29f));
        }
    }
    __attribute__((noinline)) V trace(const Surface& hit,F direct,F width,State s,V ray){
        lens.p=hit.coordinates+V(0.f,.21f,-.115f);
        lens.d=unitOrZero(hit.incident);
        lens.t=12.f;
        auto reciprocal=[](F a){return 1.f/signCopy(hi(.00001f,absF(a)),a);};
        lens.iv=V(reciprocal(lens.d.x),reciprocal(lens.d.y),reciprocal(lens.d.z));
        box(Wall,V(0.,-1.42f,-4.59f),V(10.49f,.062f,4.87f));
        box(Wall,V(0.,1.44f,-3.11f),V(10.49f,.063f,3.42f));
        box(Wall,V(0.,.94f,-5.56f),V(10.44f,.353f,.075f));
        box(Wall,V(0.,-.42f,-9.24f),V(1.43f,1.11f,.093f));
        for(float side:{-1.f,1.f}){
            // The broad boxes enclose whole physical assemblies. A
            // common miss lets a SIMD packet skip all their detail.
            if(!lens.reaches(V(5.21f*side,0.,-4.62f),V(5.27f,1.52f,4.91f)))continue;
            box(Panel,V(5.687f*side,0.,-5.56f),V(4.846f,1.47f,.082f));
            box(Panel,V(10.34f*side,0.,-3.1f),V(.089f,1.46f,3.31f));
            if(lens.reaches(V(.88f*side,-.42f,-7.307f),V(.91f,1.1f,2.073f))){
                box(Bench,V(.924f*side,-.42f,-7.39f),V(.093f,1.07f,1.91f));
                box(Cabinet,V(side*(.438f+.88f*s.door),-.42f,-5.93f),V(.441f,1.02f,.031f));
                box(Safety,V(side*(.034f+.88f*s.door),-.42f,-5.864f),V(.02f,.91f,.039f));
                box(Trim,V(.894f*side,-.41f,-5.391f),V(.068f,1.058f,.114f));
                box(Rail,V(1.023f*side,-.36f,-5.298f),V(.024f,.91f,.025f));
            }
            if(lens.reaches(V(5.26f*side,1.12f,-2.39f),V(4.86f,.312f,1.108f))){
                box(Bench,V(5.26f*side,1.226f,-3.21f),V(4.62f,.161f,.22f));
                box(Light,V(5.26f*side,1.112f,-3.084f),V(4.51f,.056f,.23f));
                box(Bench,V(5.26f*side,1.22f,-1.487f),V(4.77f,.176f,.134f));
                box(Rail,V(5.26f*side,.863f,-1.54f),V(4.78f,.026f,.024f));
                for(int j=0;j<4;j++)
                    box(Rail,V(side*(2.18f+2.031f*j)-.91f*side,.943f,-1.54f),V(.024f,.097f,.027f));
            }
            if(lens.reaches(V(5.41f*side,-.261f,-5.265f),V(4.56f,1.18f,.36f))){
                box(Bench,V(5.41f*side,.311f,-5.286f),V(4.51f,.041f,.186f));
                box(Trim,V(5.41f*side,-1.231f,-5.244f),V(4.51f,.137f,.32f));
                box(Bench,V(3.21f*side,.61f,-5.394f),V(1.268f,.231f,.124f));
                box(Sign,V(3.21f*side,.61f,-5.258f),V(1.193f,.183f,.039f));
            }
            const bool occupied=lens.reaches(V(5.226f*side,-.56f,-2.61f),V(3.55f,.889f,.83f));
            const bool lined=lens.reaches(V(5.165f*side,-.117f,-5.2f),V(4.09f,1.156f,.267f));
            if(!occupied&&!lined)continue;
            for(int j=0;j<4;j++){
                const float x=side*(2.18f+2.031f*j);
                if(occupied)passenger(x,s,j);
                if(!lined||!lens.reaches(V(x,-.117f,-5.2f),V(1.01f,1.156f,.267f)))continue;
                box(Trim,V(x-.91f*side,-.117f,-5.327f),V(.065f,1.13f,.11f));
                box(Cabinet,V(x,-.37f,-5.263f),V(.791f,.571f,.119f));
                box(Panel,V(x,-.377f,-5.116f),V(.704f,.491f,.064f));
                box(Collar,V(x,-.425f,-5.032f),V(.512f,.029f,.038f));
            }
        }
        conductor(s);
        const V p=lens.p+lens.d*lens.t;
        auto is=[&](int k){return absF(lens.slot-float(k))<.5f;};
        const F x=absF(p.x),j=lo(3.f,hi(0.f,floorF((x-2.18f)/2.031f+.5f)));
        const F seat=s.slot*8.f+j+sel(p.x<0,5.f,1.f);
        const F seed=sel(x<1.f,frac(.63f*s.slot),frac(.41640786f*seat));
        auto stripe=[&](F a,float pitch,float half){return HullWork::stripe(a,pitch,half,width);};
        V colour(.174f,.213f,.217f);
        if(any(is(Wall)|(lens.slot<.5f))){
            const F line=hi(stripe(p.z,.973f,.012f),stripe(p.x,1.0155f,.014f));
            const F grip=stripe(p.z+.019f,.118f,.004f)*smooth(1.31f,.68f,x);
            colour=colour*(1.f-.53f*line-.27f*grip);
        }
        if(any(is(Panel)))colour=sel(is(Panel),V(.396f,.44f,.421f)*(1.f-.31f*stripe(p.y,.528f,.008f)),colour);
        colour=sel(is(Cabinet),V(.084f,.123f,.173f),colour);
        colour=sel(is(Bench),V(.118f,.126f,.139f),colour);
        colour=sel(is(Seat),V(.307f,.093f,.041f),colour);
        colour=sel(is(Suit),V(.048f,.139f,.197f),colour);
        V coat=sel(seed>.74f,V(.091f,.321f,.311f),sel(seed>.46f,V(.51f,.583f,.575f),
            sel(seed>.23f,V(.655f,.304f,.077f),V(.071f,.156f,.392f))));
        colour=sel(is(Cloth),coat,colour);
        colour=sel(is(Face),mix(V(.332f,.148f,.071f),V(.831f,.521f,.357f),frac(3.117f*seed)),colour);
        colour=sel(is(Hair)|is(Sole),V(.041f,.038f,.035f),colour);
        colour=sel(is(Rail)|is(Collar),V(.511f,.557f,.523f),colour);
        colour=sel(is(Trim),V(.031f,.048f,.064f),colour);
        colour=sel(is(Safety)|is(Helmet),V(.981f,.613f,.068f),colour);
        colour=sel(is(Visor),V(.016f,.059f,.081f),colour);
        // Strip lights integrate along the length of the cabin. The
        // visible sun is clipped by the actual window bars and its sill.
        const V n=lens.normal;
        const F section=x-lo(9.77f,hi(.75f,x));
        V light=V(.052f,.086f,.111f)+V(.036f,.039f,.041f)*(n.y+1.f);
        F shine=0;
        for(float offset:{-3.084f,-1.487f}){
            const V q(-signCopy(1.f,p.x)*section,1.112f-p.y,offset-p.z);
            const F length2=dot(q,q);
            const V lamp=unitOrZero(q);
            const F blend=sat(dot(lamp,n))/sqrtF(.135f+length2);
            light=light+(offset<-2?V(1.06f,.788f,.51f):V(.689f,.901f,1.066f))*blend;
            shine=shine+sq(pow5(sat(dot(n,unitOrZero(lamp-lens.d)))))*blend;
        }
        if(any(direct>.0001f)){
            V sun=PilotCell::localLight(hit,lens.d,V(0.f,0.f,1.f),ray);
            V q=p+sun*((.115f-p.z)/hi(.079f,sun.z));
            F beam=(1.f-stripe(q.x-1.0155f,2.031f,.052f))*smooth(10.15f,10.06f,absF(q.x));
            beam=beam*smooth(1.58f,1.44f,absF(q.y-.04f));
            light=light+V(.832f,.747f,.612f)*(direct*beam*sat(dot(n,sun)));
        }
        const F chair=x-(2.18f+2.031f*j);
        const F space=sq(chair)+.67f*sq(p.z+2.58f);
        const F crew=sq(p.x)+.62f*sq(p.z-s.walk);
        const F shade=hi(1.f/(1.f+6.114f*space),1.f/(1.f+8.23f*crew));
        const F edge=smooth(.23f,.002f,lo(absF(p.z+5.23f),absF(1.04f-p.y)));
        const F bounce=1.f-.8f*smooth(-.833f,-1.359f,p.y)*shade-.117f*edge;
        V result=colour*light*bounce;
        result=sel(is(Rail)|is(Trim)|is(Visor)|is(Helmet),result+V(.39f,.48f,.572f)*shine,result);
        if(any(is(Screen)))result=sel(is(Screen),V(.126f,.51f,.687f)*(.82f+.39f*stripe(p.x,.039f,.008f)),result);
        if(any(is(Sign))){
            const F node=sq((p.y-.61f)*18.7f)+sq((frac((x-2.18f)/.251f+.5f)-.5f)*4.71f);
            const F path=hi(stripe(p.y-.61f,1.f,.011f),smooth(1.11f,.86f,node));
            const F progress=smooth(.195f,1.f,s.phase),turn=(x-2.18f)*(.125f/.251f)-progress;
            const F address=absF(frac(turn+.5f)-.5f);
            V signal=mix(V(.167f,.399f,.513f),V(.291f,1.15f,.713f),smooth(.032f,.02f,address));
            result=sel(is(Sign),V(.018f,.031f,.036f)+signal*path,result);
        }
        if(any(is(Light)))result=sel(is(Light),V(1.49f,1.16f,.846f)*(1.f-.73f*stripe(p.x,1.0155f,.029f)),result);
        return result;
    }
    static V through(const Surface& hit,F width,F view,F direct,Select live,V& paint,F& metal,F& rough,V ray){
        auto active=live&(hit.normal.z>.5f);
        if(!any(active))return V(0);
        const V p=hit.coordinates;
        F lattice=HullWork::stripe(p.x-1.0155f,2.031f,.052f,width);
        F glass=(1.f-lattice)*smooth(1.58f,1.44f,absF(p.y+.17f));
        glass=mask(glass,active);
        paint=sel(active,mix(V(.297f,.356f,.379f),V(.022f,.051f,.077f),glass),paint);
        metal=sel(active,.61f-.54f*glass,metal);
        rough=sel(active,.39f-.263f*glass,rough);
        F detail=smooth(.187f,.042f,width);
        V cabin(.103f,.128f,.137f);
        if(any((glass*detail)>.001f)){
            CoachRoom hall;
            auto moving=state(sel(active,hit.origin,F(float(Orchard::saloonMark))));
            cabin=mix(cabin,hall.trace(hit,direct,width,moving,ray),detail);
        }
        return cabin*glass*(.79f*(1.f-pow5(1.f-view)));
    }
};
}
