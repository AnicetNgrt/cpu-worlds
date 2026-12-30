// The root collar and three central segments remain the collision hull.
// Lateral axes inherit distinct patterns of apical dominance, reiteration,
// leaf rank and load. A shoot grows from the same joint at every scale.
// Local dimensions are (crown radius, tree height, crown radius).
struct Scaffold {
    static bool birchCrown(){static const bool v=[]{const char* s="1";return s&&*s=='1';}();return v;}
    struct Link {
        Vec p;
        int parent;
        float neck,pipe,phase,size,aspect,tilt,tint;
        uint32_t key;
    };
    Link links[88];
    Vec daughter[88]{};
    // One entry per inherited joint. Complete these during measure(),
    // after the growth pass has fixed both positions and pipe loads.
    // No camera, placed tree, wind, sun or time enters this table.
    struct Joint {
        float reach,age,compliance,support,childPipe;
        bool terminal,longArm;
    };
    Joint joints[88]{};
    int count=0;

    // With islands in the world eight of the 48 habits of the fan trees are palms: one bare stem, all fronds from its top.
    static bool palm(int form,uint32_t slot){return form==2&&slot>=40u&&(isles::on()||warmcoast::on());}
    void grow(int form,uint32_t code,uint8_t family=0){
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
        auto sideLight=[&](float a){return .5f+.5f*std::cos(a-release);};
        auto limb=[&](Axis site,float az,float reach,float y,float size=0.f,float ratio=0.f,float tilt=0.f){
            if(count>=88)std::abort();
            int id=count++;
            auto& target=links[id];
            float gap=1.f+asymmetry*std::cos(az-initial);
            float r=reach*gap*full;
            target.p={r*std::cos(az),y,r*std::sin(az)};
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

        constexpr int boughs=12;
        struct Pendant {int index;float swing;};
        Pendant pendant[boughs];
        int hanging=0;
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
        }else if(palm(form,code%48u)){
            // Young fronds stand up in the middle, grown ones arch over, the oldest hang down beside the stem.
            const int fronds=12+int(1.99f*phase[4]);      // three leaf clusters each: with the leader at most 40, the crown tables hold 41
            for(int i=0;i<fronds;i++){
                auto t=draws();
                const float q=(i+.25f+.5f*t[0])/fronds,a=initial+turn*i+.23f*(t[1]-.5f);
                const float r=(1.04f-1.25f*(q-.42f)*(q-.42f))*(.90f+.16f*t[2]),lift=.02f+.15f*q*std::sqrt(q),load=(.36f-.32f*q)*(.78f+.44f*t[3]),side=.10f*spin*(t[4]-.2f);
                // The cluster lies along its part of the rib. A tree is about 2.6 crown radii high.
                const auto along=[&](float slope,float reach){if(std::abs(slope)<.07f)slope=slope<0.f?-.07f:.07f;return 1.f/(slope*reach);};
                const Axis rib=limb(collar(.912f),a,.27f*r,.914f+.75f*lift);
                const Axis lip=limb(rib,a+.5f*side,.60f*r,.914f+lift-.16f*load);
                limb(rib,a+.25f*side,.44f*r,.914f+.97f*lift-.05f*load,.128f,2.3f,along(2.6f*(.6f*lift-.16f*load)/(.33f*r),.44f*r));
                limb(lip,a+.75f*side,.74f*r,.914f+lift-.38f*load,.146f,2.3f,along(-2.6f*.46f*load/(.28f*r),.74f*r));
                limb(lip,a+side,r,.914f+lift-load,.124f,2.4f,along(-2.6f*.62f*load/(.26f*r),r));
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
        }else if(birchCrown()){
            // Each bough climbs first, carries leaves along its whole length, and only its last twigs hang.
            static_assert(boughs*6<=88&&boughs*5+1<=bunches);      // 72 links of 88, 60 leaf bunches
            for(int i=0;i<boughs;i++){
                auto t=draws();auto u=draws();
                const float rank=(i+.8f*t[0])/float(boughs);
                const float a=initial+spin*turn*i+.42f*(t[1]-.5f);
                const float neck=.215f+.625f*rank;
                const float oval=std::sqrt(std::max(.05f,1.f-1.62f*(rank-.34f)*(rank-.34f)/.41f));
                const float r=(.24f+.62f*oval)*(.80f+.28f*t[2])*std::min(1.f,(1.13f-rank)*2.6f);
                const float y=neck+.105f+.070f*t[3]+.020f*rank;
                Axis arm=limb(collar(neck),a-.12f*spin,.42f*r,neck+.66f*(y-neck));
                limb(arm,a+(.55f+.5f*t[5])*spin,.52f*r,y-.030f+.050f*u[6],.330f+.060f*u[7],1.02f+.18f*u[8],.05f);
                Axis arch=limb(arm,a,.74f*r,y,.290f+.050f*t[6],1.00f+.16f*t[7],.07f);
                limb(arch,a+.30f*spin,.90f*r,y+.034f,.290f+.050f*t[4],1.02f+.16f*t[8],.09f);
                // The length of a hanging shoot follows its rank.
                const float fall=.070f+.075f*u[0]*(1.f-.55f*rank);
                Axis veil=limb(arch,a-.17f*spin,r*(.96f+.10f*u[1]),y-.40f*fall,.262f+.050f*u[2],1.16f+.18f*u[3],.08f);
                Axis tip=limb(veil,a-.20f*spin,r*(1.f+.08f*u[9]),y-1.35f*fall,.196f+.046f*u[4],1.42f+.32f*u[5],-.07f);
                pendant[hanging++]={tip.id,2.f*u[10]-1.f};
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
        // Lay the last twig to either side of the supporting branch after
        // allocating leaf area. Keep its radius about the bole and spend at
        // most half the squared drop on lateral reach. Use the same maximal
        // span as the stand bounds so the support path cannot get longer.
        for(int i=0;i<hanging;++i){
            auto& tip=links[pendant[i].index];
            const Vec p=links[tip.parent].p,q=tip.p;
            const float span=1.14f*1.183f*reach,drop=p.y-q.y;
            const float r2=p.x*p.x+p.z*p.z,s2=q.x*q.x+q.z*q.z;
            const float rs=std::sqrt(r2*s2);
            if(!(drop>0.f&&rs>1.e-6f))continue;
            const float c0=std::min(1.f,(p.x*q.x+p.z*q.z)/rs);
            // The other lateral bud starts .47 radians from this one.
            const float limit=std::cos(.47f);
            if(c0<=limit)continue;
            const float across=drop*pendant[i].swing/span;
            const float c=std::max(limit,c0-.25f*across*across/rs);
            const float s=std::copysign(std::sqrt(1.f-c*c),pendant[i].swing);
            const float k=rs/r2;
            const float fall=std::sqrt(std::max(0.f,drop*drop-2.f*rs*(c0-c)*span*span));
            tip.p={k*(c*p.x-s*p.z),p.y-fall,k*(s*p.x+c*p.z)};
        }
        // No bundle hangs clear of its bough at the end of a bare shoot. An end shoot is as short as it takes for its leaves to reach
        // the wood or the leaves it grows from, or the leaves around a carrying joint of the same bough, in the narrowest crowns too:
        // .80 is the least draw of their spread. The joints that carry stay where they are, so every end hangs on something fixed.
        // A shoot is only shortened, along itself, and keeps at least .4 of its length.
        // A bundle fills about .72 of its radius and .8 of its height, and lies .15 of that height below its joint.
        if(form==7&&birchCrown()){
            const float wide=.80f*breadth(form,family);
            const auto bough=[&](int k){while(links[k].parent>=0)k=links[k].parent;return k;};
            bool carries[88]{};
            for(int i=0;i<count;++i)if(links[i].parent>=0)carries[links[i].parent]=true;
            for(int i=0;i<count;++i){
                auto& tip=links[i];
                if(carries[i]||!(tip.size>0.f)||tip.parent<0)continue;
                const Vec from=links[tip.parent].p,way=diff(tip.p,from);
                const float high=tip.size*tip.aspect;
                float keep=.4f;
                for(int j=0;j<count;++j){
                    const auto& hold=links[j];
                    if(j!=tip.parent&&!(carries[j]&&hold.size>0.f&&bough(j)==bough(i)))continue;
                    // The largest share t of the shoot with |a*t+b| <= .85, where 1 is the distance at which both bodies touch.
                    const float rise=hold.size*hold.aspect,side=1.f/(.72f*(tip.size+hold.size)),up=1.f/(.8f*(high+rise));
                    const Vec a{way.x*side,way.y*up/wide,way.z*side};
                    const Vec b{(from.x-hold.p.x)*side,((from.y-hold.p.y)/wide-.15f*(high-rise))*up,(from.z-hold.p.z)*side};
                    const float A=dot3(a,a),B=dot3(a,b),C=dot3(b,b)-.7225f;
                    if(A+2.f*B+C<=0.f){keep=1.f;break;}
                    const float D=B*B-A*C;
                    if(!(D>=0.f&&A>1.e-12f))continue;
                    const float t=(std::sqrt(D)-B)/A;
                    if(t<=1.f)keep=std::max(keep,t);
                }
                if(keep<1.f)tip.p=step(from,way,keep);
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
    // The crown is a volume of foliage. A terminal facing upward still
    // receives less light when other tips are above it. Integrate their
    // mean projected areas once in the same frame as the branch model.
    // Each angular term w(1 + dot(direction, sun))^2 is non-negative.
    // Store its coefficients, never the light, hour or view direction.
    struct Gap {
        float base=0.f;
        Vec slope{},square{},cross{};
        void deposit(Vec u,float w){
            base+=w;
            slope=step(slope,u,2.f*w);
            square=step(square,{u.x*u.x,u.y*u.y,u.z*u.z},w);
            cross=step(cross,{u.x*u.y,u.y*u.z,u.z*u.x},2.f*w);
        }
        float direct(Vec s,float projected=1.f)const{
            float d=base+dot3(slope,s)+dot3(square,{s.x*s.x,s.y*s.y,s.z*s.z})+
                                        dot3(cross,{s.x*s.y,s.y*s.z,s.z*s.x});
            return 1.f/(1.f+projected*std::max(0.f,d));
        }
        float sky(float projected=1.f)const{
            // Cosine-weighted upper hemisphere. The vertical moments are
            // 2/3 and 1/2, each transverse second moment is 1/4.
            float d=base+(2.f/3.f)*slope.y+.5f*square.y+.25f*(square.x+square.z);
            return 1.f/(1.f+projected*std::max(0.f,d));
        }
    };
    // Normalized projected area of an ellipsoidal leaf fan. The
    // top and side projected areas for axes r,h,r are pi*r*r and
    // pi*r*h. Their ratio varies significantly from a low palm fan
    // to a drooping raceme.
    float topArea=1.f,sideArea=1.f,skyArea=1.f;
    float projection(float mu)const{
        float side=sideArea*sideArea;
        return std::sqrt(std::max(.0001f,side+mu*mu*(topArea*topArea-side)));
    }
    static constexpr int bunches=64;
    Gap exposure[bunches]{},axial[4]{};
    uint8_t channel[89]{};
    const Gap& aperture(int tip)const{return exposure[channel[tip]];}
    static constexpr float birchSpread=.70f;
    static float breadth(int form,uint8_t family){
        if(form==7&&birch::is(family))return .307f*birchSpread;
        return (form&3)==0?.178f:(form&3)==2?.371f:.307f;
    }
    void measure(int form,uint8_t family=0){
        const float spread=breadth(form,family);
        struct Crown {Vec p;float area;};
        Crown lobes[bunches];
        float vertical=0.f,horizontal=0.f;
        int n=0;
        auto put=[&](Vec p,float r,float h,int index){
            p.y/=spread;
            vertical+=r*r;horizontal+=r*h;
            if(n>=bunches)std::abort();      // a crown larger than its tables must never pass unseen
            channel[index]=uint8_t(n);
            lobes[n++]={p,.5f*r*(r+h)};
        };
        for(int i=0;i<count;i++){
            const auto& a=links[i];
            if(a.parent>=0){
                Vec next=diff(a.p,links[a.parent].p);
                next.y/=spread;
                float scale2=a.pipe*a.pipe/std::sqrt(std::max(.00001f,dot3(next,next)));
                daughter[a.parent]=step(daughter[a.parent],next,scale2);
            }
            if(a.size>0.f)put(a.p,a.size,a.size*a.aspect,i);
        }
        for(int i=0;i<count;i++){
            Vec d=daughter[i];
            daughter[i]=scale(d,1.f/std::sqrt(std::max(1.e-12f,dot3(d,d))));
            const auto& a=links[i];
            auto& j=joints[i];
            const float depth=a.neck;
            Vec chord=a.parent<0?Vec{0,depth,0}:links[a.parent].p;
            Vec delta=diff(a.p,chord);
            j.reach=std::sqrt(delta.x*delta.x+delta.z*delta.z);
            j.age=std::clamp(.441f*j.reach+delta.y,.023f,.763f);
            float flex=1.f/(1.f+2.86f*a.pipe);
            j.compliance=.36f+.867f*flex;
            j.terminal=dot3(daughter[i],daughter[i])<.01f;
            j.longArm=dot3(delta,delta)>.017f;
            // A lateral draws support from the parent pipe. A primary
            // has the height-dependent diameter of the trunk instead.
            if(a.parent<0){
                j.support=depth<.313f?1.f-.256f*depth/.313f:
                          depth<.603f?.774f*(1.f-.256f*(depth-.313f)/.29f):
                                       .51f*(1.f-.256f*(depth-.603f)/.319f);
            }else{
                j.support=a.pipe/links[a.parent].pipe;
                auto& child=joints[a.parent].childPipe;
                if(j.longArm)child=std::max(child,a.pipe);
            }
        }
        put({0,.922f+Arboretum::apex(form),0},Arboretum::tuft(form),Arboretum::plumb(form),count);
        float normalize=2.f/(vertical+horizontal);
        topArea=vertical*normalize;sideArea=horizontal*normalize;
        // Integrate the same projected area over the hemisphere.
        // Cosine weighting makes mu squared uniform on [0,1].
        skyArea=(4.f-topArea*sideArea)*(1.f/3.f);
        // A trunk receives the sky through its own terminal fans.
        // Four stations preserve the open lower bole, shadowed crown
        // interior and exposed leader. The same cosine moments also
        // give a separate aperture in the second sun's direction.
        for(int i=0;i<n;i++){
            const auto& a=lobes[i];
            for(int j=0;j<4;j++){
                Vec u=a.p;
                u.y-=j/(3.f*spread);
                float d=dot3(u,u);
                Vec v=scale(u,1.f/std::sqrt(std::max(.00001f,d)));
                axial[j].deposit(v,.387f*a.area/(d+a.area));
            }
        }
        for(int i=0;i<n;i++)for(int j=0;j<i;j++){
            const auto& a=lobes[i];const auto& b=lobes[j];
            Vec r=diff(a.p,b.p);
            float d=dot3(r,r);
            Vec u=scale(r,1.f/std::sqrt(std::max(.00001f,d)));
            // Include the finite size of both ends of a light path.
            // Saturate overlaps between neighbouring terminal fans.
            exposure[j].deposit(u,.387f*a.area/(d+a.area+.49f*b.area));
            exposure[i].deposit(scale(u,-1.f),.387f*b.area/(d+b.area+.49f*a.area));
        }
    }
    // A birch and a pendulous seed tree share their growth seed and
    // trunk plan. Their terminal joints, solar apertures and bounds differ.
    static constexpr int diversity=48,models=9*diversity;
    static int modelIndex(int species,uint32_t code,uint8_t family){
        int habit=species==7&&birch::is(family)?8:species;
        return habit*diversity+int(code%diversity);
    }
    IN_TREES static const Scaffold& model(int species,uint32_t code,uint8_t family=0)
#ifdef PART_TREES
    {
        static Scaffold shapes[models];
        static std::once_flag done[models];
        int i=modelIndex(species,code,family);
        std::call_once(done[i],[&](){
            shapes[i].grow(species,species*diversity+int(code%diversity),family);
            shapes[i].measure(species,family);
        });
        return shapes[i];
    }
#else
    ;
#endif
};
