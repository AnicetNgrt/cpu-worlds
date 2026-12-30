#pragma once
// TREES AND SHRUBS AS PARTS of a form of its own (tube town, ring city): only rods and ovals of the civ kit.
// Foot of the stem at 0, y up, metres. The branching is the planet's own (render/scaffold.hpp, copied with its numbers),
// so a tree here has the build of a tree on the land. Nothing here is lit or painted: two materials, leaves and bark.
//
//   civtree::Look look; look.leaves=Crown; look.bark=Bark; look.bodies=1500; look.shrubBodies=400;
//   std::vector<int> tree=civtree::parts(f,look);      // 6 full, 2 slim, 4 shrubs; numbers of the parts in your Forest
//
// bodies: at most so many solids per tree. Fewer are larger, the cover of the crown stays about the same.
// warmth, wet: 0..1, choose the kinds. The defaults are temperate. seed: another set of the same kinds.
// far=true makes the light parts (look.farBodies solids, 10 to 30) of the SAME trees: same seed, same order.
// Random numbers: one per statement. Sines from sure.hpp, so the trees are the same on every machine, up to the rounding of the last digits.
#include "civ/structure/bodies.hpp"
#include "civ/structure/steps.hpp"
#include "civ/styles/sure.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace civtree {
using civ::P;namespace sure=civ::sure;
struct Look {
    int leaves=civ::Leaf,bark=civ::Bark;      // civ::Leaf is thrown away by a Forest with bare=true: give a material of your own there
    int bodies=1500,shrubBodies=400,farBodies=24;
    double warmth=.5,wet=.6;
    unsigned seed=1;
    bool far=false;
};
struct Size {double height=0,radius=0;int solids=0;};      // what was built, metres
namespace own {
struct Vec {float x=0,y=0,z=0;};
inline float dot3(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec add(Vec a,Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec diff(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec scale(Vec a,float s){return {a.x*s,a.y*s,a.z*s};}
inline Vec step(Vec a,Vec d,float s){return {a.x+d.x*s,a.y+d.y*s,a.z+d.z*s};}
inline float smooth1(float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);}
inline float cos_(float a){return float(sure::cos(double(a)));}
inline float sin_(float a){return float(sure::sin(double(a)));}
inline uint32_t mixBits(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
struct Dice {uint32_t h;float operator()(){h=mixBits(h+2992727u);return float(h>>8)*(1.f/16777216.f);}double of(double a,double b){return a+(b-a)*double((*this)());}};
struct Skeleton {
    struct Link {
        Vec p;
        int parent;
        float neck,pipe,phase,size,aspect,tilt,tint;
        uint32_t key;
    };
    Link links[88];
    int count=0;

    void grow(int form,uint32_t code){
        Dice dice{mixBits(code*75237u+uint32_t(form)*9179u+1737u)};
        // Draw in a fixed order on every compiler, before evaluating
        // sibling expressions. An attachment has either a bole height
        // or a preceding link, so that no branch can drift free.
        auto draws=[&](){
            std::array<float,12> s;
            for(float& v:s)v=dice();
            return s;
        };
        struct Axis {int id;float height;};
        auto collar=[](float h){return Axis{-1,std::clamp(h,.16f,.916f)};};
        constexpr float tau=6.283185307f,turn=2.39996323f;
        const auto phase=draws();
        const float initial=tau*phase[0],spin=phase[1]<.5f?-1.f:1.f;
        const float asymmetry=.028f+.079f*phase[2];
        const float full=.913f+.158f*phase[3];
        // Orientation of the opening occupied by the strongest old
        // leader, relative to the tree's inherited branching phase.
        const float release=initial+tau*phase[9];
        auto sideLight=[&](float a){return .5f+.5f*cos_(a-release);};
        auto limb=[&](Axis site,float az,float reach,float y,float size=0.f,float ratio=0.f,float tilt=0.f){
            int id=count++;
            auto& target=links[id];
            float gap=1.f+asymmetry*cos_(az-initial);
            float r=reach*gap*full;
            target.p={r*cos_(az),y,r*sin_(az)};
            target.parent=site.id;
            target.neck=site.height;
            target.size=size;
            target.aspect=ratio;
            target.tilt=tilt;
            target.tint=dice();
            target.phase=tau*dice();
            float load=(.393f+.082f*dice())*size;
            target.pipe=load*load;
            target.key=dice.h;
            return Axis{id,y};
        };

        if(form==0){
            // A long clean trunk supports smaller vertical leaders.
            // Each rises from a heavy old horizontal. New upper spurs
            // belong to the main axis and retain its narrow outline.
            int towers=3+int(2.f*phase[4]);
            float line=.284f+.227f*phase[5];
            for(int i=0;i<towers;i++){
                auto t=draws();
                float a=initial+turn*i+.29f*(t[0]-.5f);
                float y=line+.153f*i/towers+.127f*(t[1]-.5f);
                float clear=sideLight(a);
                float radius=.423f+.248f*t[2]+.156f*clear;
                float length=std::min(.967f-y,.121f+.154f*t[3]+.181f*clear);

                Axis elbow=limb(collar(y),a,.71f*radius,y+.019f);
                Axis crown=limb(elbow,a+.096f*spin,radius,y+.053f);
                // A reiterated trunk rises from the bend. Its side
                // sprays emerge from successive stations with a free
                // leader, not from four copies of the original fork.
                for(int j=0;j<4;j++){
                    auto u=draws();
                    float f=(j+.417f+.42f*u[0])*.25f;
                    float station=y+.053f+f*(length-.064f);
                    float az=a+.091f*spin*f+.093f*(u[1]-.5f);
                    crown=limb(crown,az,radius*(1.f-.079f*f),station);
                    float flank=(j&1)?.297f:-.297f;
                    float extension=(.217f+.053f*u[2])*(1.f-.61f*f);
                    float area=.284f+.116f*u[3];
                    limb(crown,az+flank*(1.f-.21f*f),radius+extension,station+.024f,
                         area,.674f+.539f*u[4],-.13f+.461f*u[5]);
                }
                limb(crown,a+.104f*spin,.935f*radius,y+length,.227f+.051f*t[4],1.61f+.37f*t[5],.107f);
            }
            int spurs=14+int(5.f*phase[6]);
            for(int i=0;i<spurs;i++){
                auto t=draws();
                float q=(i+.13f+.63f*t[0])/spurs;
                float a=initial+turn*i+.4f*(t[1]-.5f);
                float y=.489f+.494f*q;
                float w=(.918f-.658f*q)*(.691f+.316f*t[2]);
                float size=(.432f-.153f*q)*(.9f+.2f*t[3]);
                limb(collar(y-.025f-.048f*t[4]),a,w,y,size,.809f+.831f*q,.169f+.321f*q);
            }
        }else if(form==4){
            // Fir-like winter whorls share a year's attachment. The
            // proximal axis rises slightly before the laden tip drops.
            // Short interior shoots bridge older skirts to the trunk.
            float line=.218f+.18f*phase[4];
            for(int year=0;year<5;year++){
                auto t=draws();
                int n=5+int(2.f*t[0]);
                float q=year*.25f,h=line+(.897f-line)*q;
                float a0=initial+year*.59f*spin+.32f*(t[1]-.5f);
                for(int j=0;j<n;j++){
                    auto u=draws();
                    float a=a0+tau*j/n+.137f*(u[0]-.5f);
                    float reach=.797f+.211f*u[1]+.164f*sideLight(a);
                    float r=(.995f-.759f*q)*reach;
                    float y=h+.034f*(u[2]-.5f);
                    float load=r*(.046f+.026f*u[3]);
                    float size=(.508f-.223f*q)*(.912f+.183f*u[4]);
                    Axis elbow=limb(collar(y+.014f),a+.064f*spin,.45f*r,y+.023f);
                    limb(elbow,a,r,y+.024f*q-load,size,.87f+.686f*q,.597f+.373f*u[5]);
                    if(j%3==0)
                        limb(elbow,a+.121f,r*.534f,y+.044f,.82f*size,1.19f+.29f*q,.37f);
                }
            }
        }else if(form==1){
            // Broad humid crowns rise in off-centre domes. The primary
            // limbs share load with two or three upward-curving forks.
            int arms=4+int(2.f*phase[4]);
            for(int i=0;i<arms;i++){
                auto t=draws();
                float a=initial+tau*i/arms+.272f*(t[0]-.5f);
                float light=sideLight(a);
                float foot=.185f+.25f*t[1];
                float h=.584f+.149f*light+.147f*t[2];
                float reach=.65f+.203f*t[3]+.172f*light;
                Axis crotch=limb(collar(foot),a-.175f*spin,.201f+.131f*t[4],foot+.168f);
                for(int j=-1;j<2;j++){
                    auto u=draws();
                    float b=a+j*.442f+.267f*(u[0]-.5f);
                    float length=reach*(.796f+.247f*u[1]);
                    float head=h+.138f*(u[2]-.5f)-.082f*j*j;
                    Axis fork=limb(crotch,b,.695f*length,head-.099f);
                    limb(fork,b-.163f,length,head,.341f+.082f*u[3],.72f+.19f*u[4],.309f);
                    limb(fork,b+.183f,.867f*length,head+.064f,.384f+.061f*u[5],.89f+.31f*u[6],.219f);
                }
                limb(crotch,a+.269f*spin,.368f,h+.116f,.318f,1.15f,.202f);
                // Old bark can resprout below a damaged primary. The
                // lower section stays woody where the light is poor.
                if(t[6]<.73f&&light>.36f){
                    float heading=a+spin*(.448f+.33f*t[7]);
                    Axis spur=limb(collar(foot-.073f),heading,.24f,foot+.049f);
                    limb(spur,heading+.13f*spin,.487f,foot+.157f,.241f,.796f,.387f);
                }
            }
        }else if(form==5){
            // Two competing leaders sweep through opposite sides of a
            // cleft. Lower forks travel farther and keep the rim open.
            for(int i=0;i<2;i++){
                auto t=draws();
                float a=initial+3.14159265f*i+.275f*(t[0]-.5f);
                float light=sideLight(a);
                float foot=.184f+.112f*t[1];
                float r=.349f+.143f*light+.171f*t[2];
                Axis leader=limb(collar(foot),a-.23f*spin,.69f*r,foot+.163f);
                leader=limb(leader,a,r,.492f+.121f*t[3]);
                for(int j=0;j<4;j++){
                    auto u=draws();
                    float q=j/3.f;
                    float b=a+(j-1.5f)*.456f+.26f*(u[0]-.5f);
                    float y=.537f+.14f*light+.194f*q+.117f*(u[1]-.5f);
                    float d=.804f+.153f*light+.106f*u[2]-.087f*q;
                    Axis fork=limb(leader,b-.14f*spin,.781f*d,y-.089f);
                    limb(fork,b-.177f,d,y,.411f+.077f*u[3],.674f+.297f*u[4],.42f);
                    limb(fork,b+.137f,.967f*d,y+.033f,.39f+.087f*u[5],.793f+.164f*u[6],.37f);
                    limb(fork,b,.68f*d,y+.127f,.378f+.061f*u[7],.901f+.21f*u[8],.12f);
                }
                limb(leader,a+.174f*spin,r,.891f+.046f*t[4],.417f,.831f,.19f);
                // Axillary shoots break the exposed throat of the fork
                // without closing the channel between the outer arms.
                float knot=a+spin*(.976f+.57f*t[5]);
                Axis shoot=limb(collar(.597f+.073f*t[6]),knot,.21f,.764f);
                limb(shoot,knot+.251f,.337f,.839f+.061f*t[7],.318f,.82f,.199f);
                limb(shoot,knot-.296f,.283f,.915f,.317f,.797f,.31f);
            }
        }else if(form==2){
            // A compact whorl of leaf bases opens into recurved fronds.
            // Younger inner fronds stand upright. An older rib turns
            // under its own mass and carries two opposing terminal fans.
            int fronds=12+int(4.f*phase[4]);
            for(int i=0;i<fronds;i++){
                auto t=draws();
                float q=(i+.382f+.33f*t[0])/fronds;
                float a=initial+turn*i+.137f*(t[1]-.5f);
                float rise=.792f+.156f*q+.058f*(t[2]-.5f);
                float r=(1.03f-.576f*q*q)*(.868f+.152f*t[3]);
                float load=(.109f+.226f*t[4])*(1.f-q);
                Axis rib=limb(collar(.698f+.181f*q),a-.314f*spin,.27f*r,rise-.032f);
                Axis lip=limb(rib,a-.157f*spin,.607f*r,rise);
                float size=(.297f+.098f*t[5])*(1.136f-.31f*q);
                limb(lip,a-.099f*spin,.753f*r,rise-.31f*load,size,.543f+.153f*t[6],.326f);
                limb(lip,a+.113f*spin,r,rise-load,size*.864f,.651f+.131f*t[7],.78f-.631f*q);
                if(i%3==0)limb(rib,a-.374f*spin,.424f*r,rise+.016f,size*.939f,.57f,.061f);
            }
        }else if(form==6){
            // Scarce water favours short horizontal tables. The rachis
            // forks below its first pad and fans out in two flat ranks.
            int tables=4+int(2.f*phase[4]);
            for(int i=0;i<tables;i++){
                auto t=draws();
                float a=initial+tau*i/tables+.257f*(t[0]-.5f);
                float light=sideLight(a);
                float root=.236f+.174f*t[1],h=.688f+.131f*light+.091f*t[2];
                float r=.674f+.197f*light+.183f*t[3];
                Axis elbow=limb(collar(root),a-.237f*spin,.287f*r,root+.182f);
                Axis fork=limb(elbow,a,.565f*r,h-.063f);
                for(int j:{-1,1}){
                    auto u=draws();
                    float b=a+j*(.241f+.129f*u[0]);
                    float level=h+.051f*(u[1]-.5f);
                    Axis arm=limb(fork,b-.067f*j,.733f*r,level);
                    limb(arm,b-.143f*j,.842f*r,level+.049f,.398f+.066f*u[2],.376f,.171f);
                    limb(arm,b+.142f*j,r,level-.029f,.378f+.064f*u[3],.333f,.257f);
                }
                limb(elbow,a+.07f,.53f*r,h+.091f,.418f,.43f,.095f);
            }
        }else if(form==3){
            // Rhythmic lateral growth builds a helix of upright hands.
            // All three digits spring from the same organ. The lower
            // hands turn outwards to keep their neighbours clear.
            int arms=8+int(4.f*phase[4]);
            for(int i=0;i<arms;i++){
                auto t=draws();
                float q=(i+.31f+.3f*t[0])/arms;
                float a=initial+turn*spin*i+.148f*(t[1]-.5f);
                float y=.432f+.332f*q;
                float r=(1.003f-.674f*q*q)*(.861f+.175f*t[2]);
                float spike=.12f+.078f*t[3];
                Axis wrist=limb(collar(y-.106f),a-.46f*spin,.387f*r,y-.023f);
                Axis palm=limb(wrist,a-.079f*spin,r*.861f,y-.046f);
                float size=.281f+.078f*t[4];
                limb(palm,a-.221f,r,y+.031f,size,.751f,-.41f);
                limb(palm,a+.24f,.932f*r,y+.066f,size,.869f,.48f);
                limb(palm,a+.097f*spin,.837f*r,y+spike,size*.914f,1.29f,.241f);
                if((i&1)==0)
                    limb(wrist,a-.419f*spin,.437f*r,y+.076f,.33f,.889f,-.163f);
            }
        }else{
            // A stem contributes six shoots plus alternate leaders. A
            // shoot that would have shaded another leader can reiterate
            // lower on the bole, preferentially on its released flank.
            // There are at most 39 leafing tips plus the apical flush.
            int stems=5+int(2.f*phase[4]);
            for(int i=0;i<stems;i++){
                auto t=draws();
                float a=initial+tau*i/stems+.382f*(t[0]-.5f);
                float clear=sideLight(a);
                float h=.684f+.126f*clear+.132f*t[1];
                float r=.745f+.166f*clear+.174f*t[2];
                float neck=std::min(h-.217f,.319f+.222f*t[3]+.106f*(1.f-clear));
                Axis arm=limb(collar(neck),a-.231f*spin,.347f*r,h-.138f);
                Axis arch=limb(arm,a,.65f*r,h);
                limb(arch,a-.212f*spin,.543f*r,h+.048f,.328f,1.229f,.08f);
                if((i&1)==0){
                    float heading=a+spin*(.349f+.347f*t[10]);
                    float open=sideLight(heading);
                    if(.411f*phase[8]+.49f*open+.099f*t[11]>.411f){
                        float y=.226f+.136f*t[6]+.043f*(1.f-open);
                        float spread=.386f+.214f*open+.103f*t[5];
                        float high=std::max(.412f,y+.137f+.086f*t[7]);
                        Axis knee=limb(collar(y),heading-.127f*spin,.48f*spread,high-.046f);
                        Axis spur=limb(knee,heading,.857f*spread,high);
                        limb(spur,heading+.114f*spin,spread,high-.027f,
                             .237f+.082f*open,1.023f+.177f*t[8],.191f);
                    }else{
                        limb(arm,a+.46f*spin,.36f*r,h+.103f,.31f,1.16f,.12f);
                    }
                }
                // A supporting rachis rolls over the rim of the arch,
                // elongated by the weight of the hanging leaves. The
                // longer veil has an extra productive intermediate bud.
                int laden=t[9]<.5f?-1:1;
                for(int j:{-1,1}){
                    auto u=draws();
                    float b=a+j*(.148f+.094f*u[0]);
                    float y=h-.019f-.061f*u[1];
                    float load=(j==laden?.173f:.093f)+.186f*u[2];
                    Axis rim=limb(arch,b,.915f*r,y,.246f+.068f*u[3],1.083f,.121f);
                    float az=b+.102f*spin;
                    float out=r*(1.f+.118f*u[6]);
                    float drape=y-(.293f+.129f*u[9])*load;
                    Axis stem=j==laden?
                        limb(rim,az,out,drape,.199f+.062f*u[10],1.33f+.51f*u[11],.126f):
                        limb(rim,az,out,drape);
                    limb(stem,b+.148f*spin,r*(.991f+.108f*u[7]),y-load,
                         .166f+.082f*u[4],2.171f+.749f*u[5],-.103f);
                }
            }
        }
        // A terminal under a competing tip has less sky and a lateral
        // light gradient. Allocate the same foliage budget over the
        // viable tips and let the parent axes carry the reaction down
        // to the nearest fixed insertion. Work in physical metres per
        // unit height so a narrow leader and a broad fan compete over
        // their own leaf area.
        constexpr float vigor[8]={.61f,1.f,.43f,.65f,.73f,1.f,.84f,.57f};
        const float reach=(form&3)==0?.178f:(form&3)==2?.371f:.307f;
        const float growth=vigor[form];
        float allocation[88]{},cost[88]{};
        Vec movement[88]{};
        float oldWeight=0.f,nextWeight=0.f;
        for(int i=0;i<count;i++){
            const auto& a=links[i];
            if(!(a.size>0.f))continue;
            Vec light{};
            float pressure=0.f;
            for(int j=0;j<count;j++){
                const auto& b=links[j];
                if(j==i||!(b.size>0.f))continue;
                Vec gap=diff(a.p,b.p);
                float rise=-gap.y/reach;
                float squared=gap.x*gap.x+gap.z*gap.z;
                float radius=(a.size+b.size)*.5f;
                float burden=b.size*b.size/(radius*radius+squared+.58f*rise*rise);
                float shade=smooth1(.5f+.847f*rise/radius);
                pressure+=burden*shade;
                float weight=burden*(.11f+.89f*shade);
                light.x+=gap.x*weight;
                light.z+=gap.z*weight;
            }
            float foliage=a.size*a.size;
            float survival=1.f/(1.f+.286f*pressure);
            float budget=foliage*(1.f+growth*(survival-.578f));
            float length=std::sqrt(dot3(light,light));
            float shift=.21f*growth/(.427f+length);
            light=scale(light,shift);
            light.y=reach*.24f*growth*(.62f-survival);
            movement[i]=scale(light,budget);
            oldWeight+=foliage;
            nextWeight+=budget;
            cost[i]=budget;
            allocation[i]=budget/foliage;
        }
        for(int i=count;i-->0;){
            auto& tip=links[i];
            if(tip.parent>=0){
                int parent=tip.parent;
                movement[parent]=add(movement[parent],movement[i]);
                cost[parent]+=cost[i];
            }
            Vec reaction=scale(movement[i],1.f/std::max(.0001f,cost[i]));
            float extent=std::sqrt(tip.p.x*tip.p.x+tip.p.z*tip.p.z);
            tip.p=step(tip.p,reaction,smooth1(extent*1.67f));
            if(tip.size>0.f){
                float scale2=allocation[i]*oldWeight/nextWeight;
                tip.size*=std::sqrt(scale2);
                tip.pipe*=scale2;
            }
        }
        // Every interior pipe supplies the cross-sectional areas of its
        // daughter pipes plus its own foliage. No unloaded inner joints.
        for(int i=count;i-->0;){
            auto& tip=links[i];
            if(tip.parent>=0)links[tip.parent].pipe+=tip.pipe;
            tip.pipe=std::sqrt(tip.pipe);
        }
    }
};

struct Fan {P c;double r=0,h=0;};                   // one spray of leaves: middle, half width, half height
struct Bone {P a,b;double r=0;};
struct Tree {std::vector<Bone> bones;std::vector<Fan> fans;double height=0,foot=0;
    // The height asked for is that of the topmost leaves.
    void fit(){double top=1e-9;for(const Fan& f:fans)top=std::max(top,f.c.y+f.h);const double k=height/top;for(Bone& b:bones){b.a=b.a*k;b.b=b.b*k;b.r*=k;}for(Fan& f:fans){f.c=f.c*k;f.r*=k;f.h*=k;}foot*=k;}
};
inline double breadth(int form){return (form&3)==0?.178:(form&3)==2?.371:.307;}      // crown radius over height, as in the garden
inline Tree tree(int form,unsigned code,double H){
    constexpr double tuft[8]={.219,.387,.358,.242,.216,.258,.392,.287},plumb[8]={.351,.347,.196,.327,.397,.288,.161,.467};
    Tree t;t.height=H;Dice d{mixBits(code*40503u+unsigned(form)*977u+11u)};
    static thread_local Skeleton s;s=Skeleton{};s.grow(form,code);
    const double W=H*breadth(form)*d.of(.92,1.14);const double la=d.of(0,6.2831853);const double lean=H*d.of(.01,.045);
    const P off{lean*sure::cos(la),0,lean*sure::sin(la)};
    // The stem: a slight sweep, back over its foot at the top.
    const auto stem=[&](double y){const double k=std::clamp(y,0.,1.);return P{off.x*4*k*(1-k)+off.x*.3*k,H*k,off.z*4*k*(1-k)+off.z*.3*k};};
    const double r0=H*(form==0?.0125:.0175)*d.of(.9,1.15);
    const auto girth=[&](double y){return r0*(1-.80*std::pow(std::clamp(y,0.,1.),.9));};
    double low=1,all=1e-9;for(int i=0;i<s.count;++i)if(s.links[i].parent<0){low=std::min(low,double(s.links[i].neck));all+=double(s.links[i].pipe)*double(s.links[i].pipe);}
    constexpr int stems=7;P from=stem(0)-P{0,.5,0};double y0=0;
    for(int i=1;i<=stems;++i){const double y=.93*i/stems;const P to=stem(y);t.bones.push_back({from,to,girth((y0+y)/2)});from=to;y0=y;}
    t.foot=r0;
    const auto at=[&](int i){const auto& q=s.links[i];const P o=stem(q.p.y);return P{o.x+q.p.x*W,H*q.p.y,o.z+q.p.z*W};};
    for(int i=0;i<s.count;++i){
        const auto& q=s.links[i];const P a=q.parent<0?stem(q.neck):at(q.parent),b=at(i);
        const double r=std::max(.012,std::min(q.parent<0?.72*girth(q.neck):1e9,r0*1.05*q.pipe/std::sqrt(all)));
        if((b-a).size()>.02)t.bones.push_back({a,b,r});
        if(q.size>0)t.fans.push_back({b,q.size*W,q.size*q.aspect*W});
    }
    t.fans.push_back({stem(.93),tuft[form]*W,plumb[form]*W});
    t.fit();return t;
}
// Several stems from one foot, each with two or three sprays; the outer ones lean out and stay lower.
inline Tree shrub(unsigned code,double H,bool dry){
    Tree t;t.height=H;Dice d{mixBits(code*7919u+4099u)};const int n=6+int(d.of(0,4));const double turn=d.of(0,6.2831853),wide=H*(dry?.62:.5)*d.of(.85,1.15);
    for(int i=0;i<n;++i){
        const double q=(i+.5)/n;const double a=turn+i*2.39996323+d.of(-.25,.25);const double out=wide*std::sqrt(q)*d.of(.75,1.05);const double top=H*(.86-.36*q)*d.of(.88,1.08);
        const P foot{.07*out*sure::cos(a),-.25,.07*out*sure::sin(a)},knee{.45*out*sure::cos(a),.48*top,.45*out*sure::sin(a)},tip{out*sure::cos(a),top,out*sure::sin(a)};
        const double r=H*.011*d.of(.8,1.2);t.bones.push_back({foot,knee,r});t.bones.push_back({knee,tip,.68*r});
        const double size=H*d.of(.19,.27);t.fans.push_back({tip,size,size*(dry?.6:.8)});
        for(int k=0;k<2;++k){const double b=a+(k?.8:-.8)+d.of(-.3,.3);const double e=out*d.of(.35,.6);const double y=top*d.of(.40,.72);const P c{knee.x+e*sure::cos(b),y,knee.z+e*sure::sin(b)};
            t.bones.push_back({knee,c,.5*r});const double s=H*d.of(.15,.23);t.fans.push_back({c,s,s*.8});}
    }
    t.fit();return t;
}
inline void leafBody(civ::Build& b,P c,P up,double turn,P h,int mat){
    civ::Solid& q=b.put(civ::Oval,c,h,mat);const P v=b.turn(up.unit());P u=v.cross(std::abs(v.y)<.9?P{0,1,0}:P{1,0,0}).unit();P w=u.cross(v);
    const double s=sure::sin(turn),k=sure::cos(turn);q.u=u*k+w*s;q.w=w*k-u*s;q.v=v;
}
// Leaf bunches lie in the outer part of every spray, tilted outwards, more above than below. Their size follows from the
// number, so that together they cover the sprays to the same share whatever the number is.
inline void full(civ::Build& b,const Tree& t,int bodies,unsigned code,const Look& k){
    for(const Bone& q:t.bones){const P o=(q.b-q.a).unit()*(.35*q.r);b.rod(q.a-o,q.b+o,q.r,k.bark);}      // a little longer than the bone: no slit at a bend
    if(t.foot>0)b.put(civ::Oval,{0,-1.4*t.foot,0},{1.6*t.foot,4.4*t.foot,1.6*t.foot},k.bark);      // the swelling at the ground
    const int n=std::max(int(t.fans.size()),bodies-int(b.all.size()));double area=0;std::vector<double> part;
    for(const Fan& f:t.fans){const double a=f.r*(f.r+f.h);part.push_back(a);area+=a;}
    Dice d{mixBits(code*104729u+31u)};const double mean=std::sqrt(.95*area/n);double sum=0;int made=0;
    for(size_t i=0;i<t.fans.size();++i){
        const Fan& f=t.fans[i];sum+=part[i]/area;const int to=std::min(n,int(sum*n+.5));const int m=to-made;const double start=d.of(0,6.2831853);
        for(int j=0;j<m;++j){
            const double y=1-1.62*(j+.5)/m,ring=std::sqrt(std::max(0.,1-y*y));const double a=start+j*2.39996323+d.of(-.35,.35);const double deep=d.of(.0,1.);const double r=.97-.52*deep*deep;
            const P n0{ring*sure::cos(a),y,ring*sure::sin(a)};const P c{f.c.x+f.r*r*n0.x,f.c.y+f.h*r*n0.y,f.c.z+f.r*r*n0.z};
            const double s=std::min(mean,.62*f.r)*d.of(.72,1.28);const double l=d.of(1.05,1.45);const double tx=d.of(-.35,.35);const double tz=d.of(-.35,.35);const double turn=d.of(0,6.2831853);
            leafBody(b,c,P{n0.x*.8+tx,n0.y*.6+.65,n0.z*.8+tz},turn,{s*l,s*.24,s/l},k.leaves);
        }
        made=to;
    }
}
// Share of a square raster covered by a set of solids, seen along x and along z: outline with its gaps.
inline double covered(const std::vector<civ::Solid>& all,int mat,double H){
    constexpr int N=96;double sum=0;
    for(int side=0;side<2;++side){std::vector<char> map(size_t(N*N),0);const double cell=1.5*H/N;
        for(const civ::Solid& s:all)if(s.mat==mat){
            // The shadow of an ellipsoid on a plane is an ellipse with this matrix.
            const auto h=[&](P q){return side?q.z:q.x;};const P a=s.u*s.h.x,e=s.v*s.h.y,g=s.w*s.h.z;
            const double xx=h(a)*h(a)+h(e)*h(e)+h(g)*h(g),yy=a.y*a.y+e.y*e.y+g.y*g.y,xy=h(a)*a.y+h(e)*e.y+h(g)*g.y,D=xx*yy-xy*xy;if(D<=0)continue;
            const double cx=h(s.c)+.75*H,cy=s.c.y+.1*H,rx=std::sqrt(xx),ry=std::sqrt(yy);
            for(int i=std::max(0,int((cx-rx)/cell));i<=std::min(N-1,int((cx+rx)/cell));++i)for(int j=std::max(0,int((cy-ry)/cell));j<=std::min(N-1,int((cy+ry)/cell));++j){
                const double x=(i+.5)*cell-cx,y=(j+.5)*cell-cy;if(yy*x*x-2*xy*x*y+xx*y*y<=D)map[size_t(i*N+j)]=1;}
        }
        for(char c:map)sum+=c;}
    return sum/(2.*N*N);
}
// The light part: the sprays of the full tree, joined two by two until few are left, then sized until they cover as much
// as the full crown does, gaps included.
inline void light(civ::Build& b,const Tree& t,double want,int bodies,const Look& k){
    double thick=0,top=0;for(const Bone& q:t.bones)thick=std::max(thick,q.r);for(const Fan& f:t.fans)top=std::max(top,f.c.y);
    b.rod({0,-.4,0},{0,.45*top,0},.8*thick,k.bark);b.rod({0,.45*top,0},{0,.9*top,0},.6*thick,k.bark);
    struct Lump {P c,q;double w;};std::vector<Lump> l;      // q: mean of the squares about the middle
    for(const Fan& f:t.fans)l.push_back({f.c,{f.r*f.r/5,f.h*f.h/5,f.r*f.r/5},f.r*f.r*f.h});
    while(int(l.size())>std::max(4,bodies-6)){
        size_t p=0,r=1;double best=1e300;for(size_t i=0;i<l.size();++i)for(size_t j=0;j<i;++j){const P e=l[i].c-l[j].c;const double m=l[i].w*l[j].w/(l[i].w+l[j].w)*e.dot(e);if(m<best)best=m,p=j,r=i;}
        const Lump a=l[p],c=l[r];const double w=a.w+c.w,u=a.w/w,v=c.w/w;const P m=a.c*u+c.c*v,e=a.c-c.c;const double uv=u*v;
        l[p]={m,{a.q.x*u+c.q.x*v+uv*e.x*e.x,a.q.y*u+c.q.y*v+uv*e.y*e.y,a.q.z*u+c.q.z*v+uv*e.z*e.z},w};l.erase(l.begin()+long(r));
    }
    // The four lowest hang on a branch that can be seen.
    std::sort(l.begin(),l.end(),[](const Lump& a,const Lump& c){return a.c.y<c.c.y;});
    for(size_t i=0;i<4&&i<l.size();++i)b.rod({0,.72*l[i].c.y,0},l[i].c,.3*thick,k.bark);
    double lo=.2,hi=2.5;const size_t base=b.all.size();
    for(int go=0;go<18;++go){const double g=(lo+hi)/2;b.all.resize(base);for(const Lump& q:l)b.put(civ::Oval,q.c,{g*std::sqrt(5*q.q.x),g*std::sqrt(5*q.q.y),g*std::sqrt(5*q.q.z)},k.leaves);
        if(covered(b.all,k.leaves,t.height)<want)lo=g;else hi=g;}
}
}      // own
// Which kinds grow here. Numbers are the forms of the planet's own trees: 0 column, 1 broad dome, 4 fir, 5 cleft crown, 6 flat tables, 7 hanging.
inline std::array<int,8> kinds(double warmth,double wet){
    if(warmth<.3)return {4,1,4,5,4,1,0,4};
    if(wet<.35)return {6,5,6,1,6,5,0,0};
    if(warmth>.7)return {1,7,5,1,7,5,0,0};
    return {1,5,1,7,5,1,0,0};
}
// The whole set. Order of the numbers returned: 6 full trees (13 to 23 m), 2 slim ones, 4 shrubs (1 to 6 m).
inline std::vector<int> parts(civ::Forest& f,const Look& k,std::vector<Size>* sizes=nullptr){
    constexpr double tall[8]={.62,.95,.30,.80,.12,.48,.70,.35},low[4]={1.2,2.2,3.6,5.6};
    const auto form=kinds(k.warmth,k.wet);std::vector<int> out;
    for(int i=0;i<12;++i){
        own::Dice d{own::mixBits(k.seed*2654435761u+unsigned(i)*7331u+5u)};const double more=d.of(-.05,.05);const unsigned code=own::mixBits(k.seed*31u+unsigned(i)*131u)%4096u;
        const bool bush=i>=8;const double H=bush?low[i-8]*(1+more):13+10*std::clamp(tall[i]+more,0.,1.);
        const own::Tree t=bush?own::shrub(code,H,k.wet<.35):own::tree(form[size_t(i)],code,H);
        civ::Build b;own::full(b,t,bush?k.shrubBodies:k.bodies,code,k);
        if(k.far){const double want=own::covered(b.all,k.leaves,H);b.take();own::light(b,t,want,k.farBodies,k);}
        if(sizes){Size z;z.solids=int(b.all.size());for(const civ::Solid& s:b.all){const P r=s.reach();z.height=std::max(z.height,s.c.y+r.y);z.radius=std::max(z.radius,std::max(std::abs(s.c.x)+r.x,std::abs(s.c.z)+r.z));}sizes->push_back(z);}
        out.push_back(f.add(b.take()));
    }
    return out;
}
}
