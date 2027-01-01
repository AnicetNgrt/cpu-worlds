// Grow the same finite woody shoots and leaf apertures for both the
// close mesh and the unresolved field. A closest point in the local
// branch frame indexes all possible viewing directions through it.
struct Sprays {
    // Square-root reflectance bounds for the same cuticle at two ages.
    inline static constexpr auto& dark=bladeSense::dark;
    inline static constexpr auto& bright=bladeSense::bright;
    static constexpr int side=24,plane=side*side,count=side*plane;
    static constexpr int variants=8;
    static constexpr float stepSize=2.f/(side-1);
    struct Bud {Vec p;float r;};
    struct Skeleton {
        int count=0;
        Bud buds[160];
        int branches=0,links=0;
        Vec lateral[24],shaft[6];
        int leaders=0,hub[24]{};
        float joint[24]{};
        void addBud(Vec p,float radius){
            float cap=1.f-radius;
            float radius2=dot3(p,p);
            if(radius2>cap*cap)p=scale(p,cap/std::sqrt(radius2));
            buds[count++]={p,radius};
        }
        // The middle and terminal buds of a shoot determine its entire
        // support. Both the explicit leaves and the volume use this same
        // insertion point, including the alternation of paired laterals.
        Vec collar(int i)const{return scale(shaft[hub[i]],joint[i]);}
        // A shaft stores a growth direction and a unit of length for
        // locating the shoots. Its wood stops at the last live collar.
        float lastJoint(int leader)const{
            float end=0.f;
            for(int j=0;j<branches;j++)if(hub[j]==leader)end=std::max(end,joint[j]);
            return end;
        }
        Vec knee(int i)const{return blend(buds[i*links].p,collar(i),.318f);}
        float node(int j)const{
            return .104f+.814f*float(j)/float(links-3);
        }
        Vec root(int i,int j)const{
            return blend(knee(i),buds[i*links+1].p,node(j));
        }
        // Paired shoots grow from a real midrib. Bases are close to
        // the wood, distal leaflets reach the serrated edge. Assign the
        // base of each side shoot by distance along the corresponding
        // half of the midrib. A spray has an unbroken centre, even when
        // the supporting limb is hidden by the foreground leaflets.
        void pinnate(int form,int variant,Dice& roll){
            bool needle=form==0,comb=form==6;
            int pairs=(needle?9:comb?8:7)+int(2.f*roll());
            branches=pairs*2;
            links=needle?6:5;
            leaders=2;
            // The same ancestry controls the arch of a rachis and
            // the side on which daughter shoots grow most strongly.
            float sense=(variant&2)?1.f:-1.f;
            float burden=variant>=4?(needle?.18f:.34f):.07f;
            float twist=roll()-.5f;
            float slope=(needle?.169f:comb?.383f:.489f)*twist;
            shaft[0]={-.744f,-.744f*slope,.018f};
            shaft[1]={.793f,.793f*slope,-.012f};
            for(int j=0;j<branches;j++){
                float sign=(j&1)?1.f:-1.f;
                float age=(float(j/2)+.443f+.141f*sign+.177f*(roll()-.5f))/pairs;
                float x=-.707f+1.422f*age;
                float arch=4.f*age*(1.f-age);
                float opposite=sign*(.641f+.448f*roll());
                hub[j]=x<0.f?0:1;
                joint[j]=x/shaft[hub[j]].x;
                Vec base=collar(j);
                float reach=(needle?.273f+.461f*arch:comb?.194f+.613f*arch:.164f+.54f*arch)*(.721f+.416f*roll());
                float u=age-.5f;
                float ageClass=(variant&1)?arch:1.f-arch;
                reach*=1.f+sense*sign*burden*(.62f+.37f*ageClass);
                float high=(roll()-.5f)*(needle?.42f:comb?.389f:.418f);
                high+=sense*burden*(1.316f*u*sign-.77f*ageClass);
                float cant=(needle?.186f:comb?.284f:.251f)*(.761f+.494f*roll());
                float wave=needle?.126f:comb?.114f-.336f*age:.247f-.483f*age;
                float rib=wave+high+.174f*opposite*arch;
                Vec crotch=step(base,{cant,.194f*opposite,sign},.043f);
                Vec core={x+cant*arch,base.y+rib,sign*reach};
                // Older interior shoots emerge from below the rachis,
                // filling the bare interval and breaking the paired rhythm.
                if(((j+int(4.f*twist))%5)==0){
                    core.z*=.563f;core.y-=.151f;core.x-=.081f;
                }
                float body=(needle?.205f:comb?.207f:.212f)*(.817f+.347f*roll());
                addBud(crotch,body*.844f);
                addBud(core,body);
                Vec forward=unit(diff(buds[j*links+1].p,knee(j)));
                Vec across=unit({forward.z,0.f,-forward.x});
                lateral[j]=across;
                for(int i=0;i<links-2;i++){
                    float age=node(i);
                    float side=(i&1?1.f:-1.f)*(.67f+.66f*roll());
                    float branch=(needle?.142f:.23f)*(1.43f-.561f*age);
                    float lift=(roll()-.5f)*(needle?.284f:comb?.334f:.307f);
                    Vec tip=step(step(root(j,i),across,side*branch),forward,(.486f+.632f*roll())*branch);
                    tip.y+=lift+.144f*high+(needle?.063f:comb?-.087f:.047f);
                    addBud(tip,body*(.466f+.294f*roll()));
                }
            }
        }
        // Grow broad shoots on a few persistent branch axes.
        // The major leader follows the outward x direction of its
        // parent. Shorter laterals share the fork, leaving air and
        // light between neighbouring leaders, including in plan view.
        void lateralSpray(int form,int variant,Dice& roll){
            bool pair=form==5;
            bool fork=variant>=4;
            leaders=fork?4:3;
            int per=fork?(pair?4:5):6;
            branches=leaders*per;
            links=7;
            float swivel=.416f*(roll()-.5f);
            float slope=.36f*(roll()-.5f);
            float spin=(variant&1)?1.f:-1.f;
            float lift=(variant&2)?.383f:-.179f;
            float hand=spin*(fork?.697f:.266f);
            Vec rays[4];
            for(int k=0;k<leaders;k++){
                float angle=swivel+(.243f*roll()-.117f);
                float reach=.583f+.151f*roll();
                float rise=.411f+.467f*(roll()-.5f);
                if(pair){
                    // Two opposing lateral ranks on the cleft leaders.
                    // Additional younger shoots hang below the fork.
                    angle+=spin*(k==0?.819f:k==1?-.82f:k==2?2.21f:-2.461f);
                    reach*=k<2?.98f:.721f;
                    rise+=k<2?lift:.094f-.877f*(k-2);
                }else{
                    // A long upright leader and an uneven pair of
                    // spreading boughs. A fourth, older bough bends
                    // beneath the shoulder on the alternate habit.
                    angle+=spin*(k==0?.11f:k==1?1.69f:k==2?-1.712f:3.093f);
                    rise+=k==0?lift:k==1?.041f:k==2?-.596f:-.97f;
                    reach*=k==0?1.021f:k==1?.902f:k==2?.852f:.621f;
                }
                rise+=slope;
                angle+=.254f*hand*(2.f*roll()-1.f);
                rays[k]=unit({std::cos(angle),rise,std::sin(angle)});
                shaft[k]=scale(rays[k],reach);
            }
            for(int j=0;j<branches;j++){
                int k=j%leaders,order=j/leaders;
                float age=(order+.491f+.339f*(roll()-.5f))/per;
                float side=((order+k)&1)?1.f:-1.f;
                float spread=1.f-age*.431f;
                hub[j]=k;
                joint[j]=.05f+.873f*age;
                // Older twigs near a fork receive less light and
                // project sideways. Apex shoots continue the leader.
                float vigor=.83f+.24f*age+.19f*roll();
                Vec base=collar(j),v=rays[k];
                Vec right=unit({-v.z,0.f,v.x});
                float lateral=side*spread*(pair?.181f:.22f)*(.613f+.681f*roll());
                lateral+=hand*.233f*(age-.52f);
                float extension=.044f+.146f*roll()+.116f*age;
                Vec root=step(base,right,.06f*lateral);
                Vec core=step(step(base,right,lateral),v,extension);
                core.y+=(pair?.017f:.082f)+(.526f-.351f*age)*(roll()-.412f);
                core.y+=.093f*hand*side;
                Vec crotch=blend(root,core,.366f);
                crotch.y-=.061f;
                float body=(pair?.185f:.174f)*(.782f+.447f*roll());
                addBud(crotch,body*.88f);addBud(core,body);
                Vec forward=unit(diff(buds[j*links+1].p,knee(j)));
                Vec across=cross3({0,1,0},forward);
                if(dot3(across,across)<1.e-6f)across=right;
                else across=unit(across);
                this->lateral[j]=across;
                for(int i=0;i<links-2;i++){
                    float a=node(i);
                    float offset=((i&1)?-1.f:1.f)*(.096f+.147f*roll())*spread;
                    offset+=.076f*side*hand;
                    float fore=(.057f+.141f*roll()+.069f*a)*vigor;
                    Vec tip=step(step(this->root(j,i),forward,fore),across,offset);
                    tip.y+=(roll()-.401f)*.161f+.079f*(1.f-a)+.062f*side*hand;
                    addBud(tip,body*(.474f+.276f*roll()));
                }
            }
        }
        void generate(int form,int shape){
            Dice roll{mixBits(uint32_t(form*18345+shape*8117+71337))};
            if(form==0||form==2||form==6){pinnate(form,shape,roll);return;}
            if(form==1||form==5){lateralSpray(form,shape,roll);return;}
            bool pine=form==4;
            int n=(pine?18:form==7?17:15)+int(5.f*roll());
            float initial=roll()*6.283185307f;
            float lean=roll()-.5f;
            roll();
            branches=n;links=pine?6:7;
            for(int j=0;j<n;j++){
                float level=(j+.37f+.381f*roll())/n;
                float high=2.f*level-1.f;
                float lateral=std::sqrt(std::max(.01f,1.f-high*high));
                float noise=roll()-.5f;
                float arch=1.f-high*high;
                float angle=initial+j*2.39996323f+(roll()-.5f)*.561f;
                Vec core{};
                if(form==3){
                    // Pioneer spikes have three to five columns rising
                    // at different rates. Each carries fertile side buds.
                    int arms=3+shape%3;
                    float a=initial+(6.283185307f/arms)*(j%arms);
                    float radius=.307f+.156f*roll();
                    if(shape>=4)radius*=.727f+.39f*std::cos(a);
                    float lateral=.176f+.213f*roll();
                    float height=(.612f+.221f*std::cos(a))*high;
                    core={radius*std::cos(a)+lateral*std::cos(angle),
                          height+.216f*noise-.097f,
                          radius*std::sin(a)+lateral*std::sin(angle)};
                }else if(form==4){
                    // Hanging pine fascicles. Older side shoots bend
                    // beneath their own loading on the outer shoulder.
                    float radius=(.166f+.641f*arch)*(.526f+.617f*roll());
                    if(shape>=4)radius*=.893f+.38f*std::cos(angle);
                    core={radius*std::cos(angle)+.158f,
                          .669f*high-.297f*arch+.151f*noise,
                          radius*std::sin(angle)};
                }else{
                    // The oldest seed tassels descend from the rim.
                    // A shorter central row hangs inside their curtain.
                    float sweep=(j%4)?(.249f+.453f*lateral)*(.794f+.28f*roll()):.113f;
                    if(shape>=4)sweep*=.763f+.279f*std::sin(angle);
                    core={sweep*std::cos(angle)+.142f*lean,
                          .517f-1.026f*level+.223f*noise,
                          sweep*std::sin(angle)};
                }
                Vec radial{core.x,0,core.z};
                Vec out=dot3(radial,radial)>.001f?unit(radial):Vec{1,0,0};
                Vec right={-out.z,0,out.x};
                this->lateral[j]=right;
                float body=(form==7?.216f:pine?.191f:form==3?.174f:.181f)*(.762f+.469f*roll());
                Vec crotch=scale(core,.533f);
                crotch=step(crotch,right,(roll()-.5f)*.223f);
                crotch.y+=form==7?.374f:form==4?.106f:.036f;
                addBud(crotch,body*.948f);
                addBud(core,body);
                int fingers=links-2;
                float spread=(pine?.253f:.299f)*(.734f+.511f*roll());
                for(int i=0;i<fingers;i++){
                    float age=node(i);
                    float side=(i&1?1.f:-1.f)*(.713f+.443f*roll())*(1.16f-.548f*age);
                    float lift=(roll()-.375f)*spread;
                    float extension=spread*(.376f+.319f*age+.319f*roll());
                    Vec insertion=blend(crotch,core,age);
                    if(form==4){
                        lift-=.184f-.041f*age;
                        side*=.815f;
                    }else if(form==7){
                        lift-=.327f;
                        side*=.738f;
                        extension*=.237f;
                    }else if(form==3){
                        lift+=.087f*age;
                        side*=.821f;
                    }
                    Vec bud=step(step(step(insertion,right,side*spread),out,extension),{0,1,0},lift);
                    addBud(bud,body*(.436f+.327f*roll()));
                }
            }
            leaders=pine?6:5;
            Vec rays[6];
            for(int i=0;i<leaders;i++){
                rays[i]=unit(buds[links*(i*n/leaders)+1].p);
                shaft[i]={};
            }
            int sizes[6]{};
            for(int i=0;i<n;i++){
                Vec aim=buds[i*links+1].p;
                float high=-1.e6f;
                for(int j=0;j<leaders;j++){
                    float score=dot3(rays[j],aim)-.021f*sizes[j];
                    if(score>high){high=score;hub[i]=j;}
                }
                int owner=hub[i];
                joint[i]=.559f+.44f*roll();
                ++sizes[owner];shaft[owner]=Garden::add(shaft[owner],aim);
            }
            for(int i=0;i<leaders;i++)
                shaft[i]=scale(shaft[i],(.429f+.236f*roll())/std::max(1,sizes[i]));
        }
    };
    struct Habit {
        // A needle entry describes a small fascicle. Broad blades and
        // leaflets are single laminae. All dimensions below are metres
        // at a one-metre spray radius, never a fraction of camera depth.
        float length,halfWidth,rake,gravity,arch,twist;
        int leaves;
    };
    inline static constexpr auto& packing=bladeSense::packing;
    static constexpr Habit shape[8]={
        {.139f,.137f,1.21f,-.131f,.000f,.77f,8},
        {.174f,.249f,1.18f, .059f,.103f,.56f,6},
        {.201f,.178f,1.49f, .093f,.092f,.47f,7},
        {.165f,.278f,1.29f, .031f,.091f,.81f,6},
        {.136f,.156f,1.33f, .412f,.000f,.56f,8},
        {.196f,.292f,1.14f,-.037f,.139f,.67f,6},
        {.176f,.157f,1.89f, .114f,.081f,.32f,8},
        {.312f,.154f,1.16f, .876f,.148f,.42f,6}
    };
    // The local arrangement of a leaf is part of the parent shoot.
    // The near mesh and the finite-area leaf field share its node,
    // rake, twist and length. Only wind and leaf colour vary per tree.
    inline static constexpr float flange[8]={1.102f,1.161f,1.133f,1.147f,1.113f,1.151f,1.038f,1.132f};

    // This is the live terminal recipe. The unresolved cell and the
    // exposed mesh consume the very same tissue and order of draws.
    struct Cuticle {
        Vec base,young;
        struct Endpoints{Vec base,tip;};
        Cuticle(int species,Vec dye){
            const int family=species&3;
            // The paint is the same pigment as the tight volume. Do not mix the
            // instant sun direction into it. The two stars, sky and local lights
            // illuminate this tissue independently in the shared leaf receiver.
            static constexpr Vec mature[4]={{.129f,.331f,.216f},{.294f,.467f,.154f},
                                             {.188f,.417f,.256f},{.497f,.271f,.093f}};
            static constexpr Vec flush[4]={{.243f,.509f,.247f},{.473f,.648f,.207f},
                                            {.326f,.614f,.394f},{.724f,.416f,.140f}};
            // Reserve part of the mean tissue return for a pale vein network
            // and fresh wounds. The integrated shoot already includes these
            // areas. Preserve the inherited hue in the exposed chlorophyll.
            constexpr Vec tissue[8]={
                {.84f,.967f,1.f},{.91f,.971f,.844f},{.88f,.983f,.997f},{.88f,.913f,.831f},
                {.86f,.981f,.977f},{.90f,.979f,.881f},{.91f,.991f,.964f},{.844f,.903f,.807f}
            };
            dye=Arboretum::tint(dye,tissue[species]);
            base=scale(Arboretum::tint(mature[family],dye),Sprays::packing[species]);
            young=scale(Arboretum::tint(flush[family],dye),Sprays::packing[species]);
        }
        Vec bud(float tint,float variance,float age,Dice& dice)const{
            float ripeness=.17f+.51f*tint+.25f*variance;
            float gain=.823f+.318f*dice();
            float fresh=(.064f+.462f*dice())*ripeness;
            return scale(blend(base,young,fresh*(1.f+.893f*age)),gain);
        }
        static Endpoints grow(Vec green,Dice& dice){
            const Vec low{.071f,.129f,.068f};
            const Vec tintA=blend(low,green,.538f+.241f*dice());
            const Vec tintB=scale(green,.836f+.33f*dice());
            return {tintA,tintB};
        }
    };
    struct LeafPlan {
        float age,node,rake,rise,rim,length;
    };
    struct ShootPlan {
        LeafPlan leaves[8];
        float age,reach;
        void grow(int form,uint32_t code){
            reach=0.f;
            const auto& habit=shape[form];
            Dice die{mixBits(code^0x17867e9u)};
            float twist=habit.twist*(die()-.5f),phase=die()*6.283185307f;
            float amplitude=.784f+.423f*die();
            // Orientation is inherited along a shoot. Old arms develop
            // in parallel fans while exposed tips spiral around a stem.
            // Every blade participates in the same roll and camber.
            Dice mother{mixBits((code/familyStride)^0xa219158du)};
            float turn=mother()>.5f?1.f:-1.f;
            float load=2.f*mother()-1.f;
            // Each branch breaks bud in a short wave. Adjacent terminal
            // leaflets share most of their colour through that history.
            age=.73f*load+.27f*(2.f*Dice{mixBits(code^0x8721du)}()-1.f);
            float formTilt=2.f*mother()-1.f;
            float shelter=(die()-.5f)*.65f+.62f*load;
            float posture=(die()-.5f)*.87f+.71f*formTilt;
            float flush=std::clamp(.983f+.254f*shelter,.632f,1.311f);
            for(int k=0;k<habit.leaves;k++){
                float sign=(k&1)?1.f:-1.f;
                float age=(k+.812f)/habit.leaves;
                float node=age;
                float rake=sign*habit.rake*amplitude*(1.268f-.634f*age);
                float rise=twist*sign+.398f*(die()-.5f);
                float rim=sign*habit.twist*(die()-.5f);
                float length=(1.089f-.16f*age)*(.787f+.413f*die());
                float droop=(1.f-age)*load;
                if(form==0||form==4){
                    // Two ranks of brittle needles or a drooping spiral.
                    float angle=phase+turn*(form==0?2.39996323f:1.829f)*k;
                    float a=Wind::pulse(angle),b=Wind::pulse(angle+1.57079633f);
                    rake=habit.rake*amplitude*a;
                    rise+=.869f*b+.508f*posture+.216f*age;
                    rim+=.617f*a+.531f*shelter;
                }else if(form==1||form==5){
                    // Small broad rosettes seek the upper aperture.
                    // Paired lobed blades share the same node.
                    float angle=phase+turn*(form==1?2.39996323f:1.071f)*k;
                    float arc=Wind::pulse(angle);
                    bool opposite=form==5;
                    if(opposite){
                        node=(k/2+.781f)/(habit.leaves/2);
                        rake*=.971f+.291f*arc;
                    }else{
                        node=.094f+.882f*age;
                        rake=habit.rake*amplitude*(arc+.231f*sign);
                    }
                    rise+=.883f*posture+.241f*arc+.51f*(age-.41f);
                    rim+=.864f*shelter-.32f*sign*age+.211f*arc;
                }else if(form==2){
                    // The pinnae of a fan share a cambered, widening rim.
                    float angle=turn*1.173f*(k-3.f)+.07f*phase;
                    node=.548f+.439f*age;
                    rake=habit.rake*amplitude*Wind::pulse(angle);
                    rise+=.516f*Wind::pulse(angle+1.57079633f)+.672f*posture;
                    rim+=.729f*shelter+.124f*rake;
                }else if(form==3){
                    rise+=.827f*posture+.311f*age;
                    rim+=.643f*shelter+.347f*droop;
                    rake*=1.f-.317f*age;
                }else if(form==6){
                    node=(k/2+.697f)/(habit.leaves/2);
                    rise+=.753f*posture+.361f*droop;
                    rim+=.512f*shelter+.427f*posture*sign;
                }else{
                    // Tassels spiral and hang under the older seed mass.
                    float turnAngle=phase+turn*2.39996323f*k;
                    rake=habit.rake*amplitude*Wind::pulse(turnAngle);
                    rise+=.337f*posture-.094f*droop;
                    rim+=.537f*shelter-.296f*age;
                }
                leaves[k]={age,node,rake,rise,rim,length*flush};
                reach=std::max(reach,leaves[k].length);
            }
        }
    };
    static constexpr int stems=24,fingers=6;
    static constexpr uint32_t familyStride=297187u;
    struct Album {ShootPlan fans[stems][fingers];};
    static const Album& album(int form,int variant){
        static Album pages[8*variants];
        static std::once_flag done[8*variants];
        int slot=form*variants+variant;
        std::call_once(done[slot],[&](){
            for(int i=0;i<stems;i++){
                uint32_t id=uint32_t(i+variant*stems)*familyStride;
                for(int j=0;j<fingers;j++)pages[slot].fans[i][j].grow(form,id+uint32_t(j));
            }
        });
        return pages[slot];
    }
    // Integrate light at the actual leaf surface. The five sweeps
    // are static branch-space quadrature and shared by every tree.
    struct Orientation {
        int form;
        // Ellipses match the explicit contour's area, centroid and
        // longitudinal second moment at zero wind. The reference rise
        // takes the internode out of ellipsoid coordinates before a
        // leaf grows. The observer remains free to approach any side.
        struct Outline {float span,center,width,rise;};
        static constexpr Outline contour[8]={
            {0.49454f,0.45990f,0.93739f,.79f},
            {0.45033f,0.48933f,0.92737f,.79f},
            {0.49022f,0.54920f,0.92807f,.47f},
            {0.48668f,0.44268f,0.89630f,.79f},
            {0.49454f,0.45990f,0.93739f,.83f},
            {0.49784f,0.52320f,0.69605f,.89f},
            {0.49883f,0.48292f,0.88779f,.36f},
            {0.45033f,0.48933f,0.92737f,1.57f}
        };
        struct Tissue {Vec normal{};float mass=0;};
        std::vector<Tissue> leaves;
        // Projected support of one explicit leaf or tapered stem.
        // Parameterization is in the same branch frame as the close mesh.
        struct Sheet {
            Vec p,u,v,n,cofactor;
            float uu,vv,flush,width,radius;
            Sheet(Vec p,Vec u,Vec v,Vec n,float flush,float width):
                p(p),u(u),v(v),n(n),cofactor(cross3(u,v)),
                uu(dot3(u,u)),vv(dot3(v,v)),flush(flush),width(width){
                float uv=dot3(u,v);
                float disc=(uu-vv)*(uu-vv)+4.f*uv*uv;
                float reach=.5f*(uu+vv+std::sqrt(disc));
                radius=std::sqrt(1.5f*(reach+width*width+blur));
            }
            static constexpr float blur=(.51f*stepSize)*(.51f*stepSize);
            float area(Vec delta,float r2,Vec dir)const{
                float axial=dot3(delta,dir);
                float distance=std::max(0.f,r2-axial*axial);
                if(distance>=radius*radius)return 0.f;
                float ux=dot3(u,dir),vx=dot3(v,dir);
                float radial=std::max(0.f,uu-ux*ux);
                float transverse=std::max(0.f,vv-vx*vx);
                float normal=std::abs(dot3(dir,cofactor));
                float a=dot3(cross3(u,delta),dir),b=dot3(cross3(v,delta),dir);
                float rho=blur+width*width;
                float det=normal*normal+rho*(radial+transverse+rho);
                float height=a*a+b*b+rho*distance;
                if(height>=1.5f*det)return 0.f;
                float weight=std::min(1.f,1.5f-height/det);
                if(width>0.f)normal=1.2732395f*width*std::sqrt(radial);
                return std::min(1.f,weight*normal/std::sqrt(det));
            }
        };
        std::vector<Sheet> sheets;
        void stalk(Vec a,Vec b,float width){
            sheets.emplace_back(blend(a,b,.5f),scale(diff(b,a),.5f),Vec{},Vec{0,1,0},-.887f,width);
        }
        void vein(Vec foot,Vec v,Vec rim,Vec n,float length,float width,float age){
            const auto eye=contour[form];
            auto local=[&](Vec p){return Vec{p.x,p.y/eye.rise,p.z};};
            Vec middle=step(foot,local(v),eye.center*length);
            sheets.emplace_back(middle,scale(local(v),eye.span*length),
                                scale(local(rim),eye.width*width),n,.731f*(age-.443f),0.f);
            Vec lateral=unit(cross3(n,v));
            const float longRadius=.51f*length+.49f*stepSize;
            const float shortRadius=width+.426f*stepSize;
            constexpr float depth=.698f*stepSize;
            const float radius=std::max(longRadius,shortRadius)/std::min(1.f,eye.rise);
            auto start=[&](float t){return std::max(0,int((t-radius+1.f)/stepSize));};
            auto stop=[&](float t){return std::min(side-1,int((t+radius+1.f)/stepSize)+1);};
            v=scale(v,1.f/longRadius);
            lateral=scale(lateral,1.f/shortRadius);
            Vec pole=scale(n,1.f/depth);
            float area=length*width/(2.f*longRadius*shortRadius);
            for(int z=start(middle.z);z<=stop(middle.z);z++)
                for(int y=start(middle.y);y<=stop(middle.y);y++)
                    for(int x=start(middle.x);x<=stop(middle.x);x++){
                        Vec offset={x*stepSize-1.f-middle.x,y*stepSize-1.f-middle.y,z*stepSize-1.f-middle.z};
                        offset.y*=eye.rise;
                        float a=dot3(offset,v),b=dot3(offset,lateral),c=dot3(offset,pole);
                        float support=1.f-a*a-b*b-c*c;
                        if(support<=0.f)continue;
                        auto& q=leaves[x+side*y+plane*z];
                        float w=area*support*(.671f+.519f*age);
                        q.normal=step(q.normal,n,w);
                        q.mass+=w;
                    }
        }
        // Directional opening of the tissue around each spray sample. March a
        // diffuse cone along the leader and each of the four lateral directions.
        // Light above a finite blade depends on the tissue before it, while
        // light after the blade passes through its projected area. This is
        // independent of any camera or time and runs only at atlas creation.
        std::vector<Vec> opening;
        void integrate(){
            opening.resize(count);
            auto sweep=[&](int along,int dx,int dy,bool reverse,Vec axis,Vec measure){
                float slices[2][plane];
                std::fill_n(slices[1],plane,1.f);
                for(int z=0;z<side;z++){
                    int offset=along*(reverse?side-1-z:z);
                    float* previous=slices[(z+1)&1];
                    float* output=slices[z&1];
                    for(int y=0;y<side;y++)for(int x=0;x<side;x++){
                        int k=offset+dx*x+dy*y;
                        int t=x+side*y;
                        float strip=(x>0?previous[t-1]:1.f)+(x<side-1?previous[t+1]:1.f);
                        float rise=(y>0?previous[t-side]:1.f)+(y<side-1?previous[t+side]:1.f);
                        float incoming=.5f*previous[t]+.125f*(strip+rise);
                        const auto& leaf=leaves[k];
                        float area=.241f*leaf.mass+.759f*std::abs(dot3(leaf.normal,axis));
                        float escape=incoming/(1.f+1.317f*area);
                        // Keep the angular bias of a side-facing gap. Remove
                        // the part shared by two equal and opposite apertures.
                        opening[k]=step(opening[k],measure,.73f*incoming+.27f*escape);
                        output[t]=escape;
                    }
                }
            };
            sweep(side,1,plane,true,{0,1,0},{0,.54f,0});
            for(int sign:{-1,1}){
                sweep(1,side,plane,sign>0,{1,0,0},{float(sign),.115f,0});
                sweep(plane,1,side,sign>0,{0,0,1},{0,.115f,float(sign)});
            }
        }
        explicit Orientation(int species):form(species),leaves(count){}
        void shoot(Vec base,Vec end,const ShootPlan& plan){
            const auto& habit=shape[form];
            constexpr Vec up{0,1,0};
            auto safe=[](Vec p,Vec fallback){return dot3(p,p)>1.e-7f?unit(p):fallback;};
            Vec wing=diff(end,base);
            wing.y*=contour[form].rise;
            Vec along=safe(wing,up);
            Vec side=safe(cross3(up,along),{1,0,0});
            Vec upper=cross3(along,side);
            for(int k=0;k<habit.leaves;k++){
                const LeafPlan& leaf=plan.leaves[k];
                float age=leaf.age,rake=leaf.rake,rise=leaf.rise;
                Vec v=step(step(step(along,side,rake),upper,rise),up,-habit.gravity);
                Vec across=safe(cross3(up,v),side);
                Vec rim=step(across,up,leaf.rim);
                Vec n=safe(cross3(v,rim),up);
                float a=leaf.length;
                Vec dir=safe(v,along);
                Vec edge=safe(rim,side);
                float length=1.073f*habit.length*a;
                vein(blend(base,end,leaf.node),dir,edge,n,length,length*habit.halfWidth,age);
                sheets.back().flush+=.197f*plan.age;
            }
        }
    };
    struct Brick {
        // The procedural backing exists only if a matching immutable
        // record is absent. Shared bank pages remain read-only.
        static_assert(count==bladeBank::words&&variants==bladeBank::variants);
        struct alignas(64) Slab {uint32_t words[count];};
        std::unique_ptr<Slab> memory;
        const uint32_t* values=nullptr;
        Skeleton skeleton;
        // Tapered segment used by distant crowns and meadow tillers.
        static void stem(std::vector<float>& distances,Vec start,Vec end,float r0,float r1,float flatten=0.f){
            const Vec segment=diff(end,start);
            float inv=1.f/std::max(.000001f,dot3(segment,segment));
            float w=std::max(r0,r1)+.181f;
            auto lo=[&](float a,float b){return std::max(0,int((std::min(a,b)+1.f-w)/stepSize));};
            auto hi=[&](float a,float b){return std::min(side-1,int((std::max(a,b)+1.f+w)/stepSize)+1);};
            int x0=lo(start.x,end.x),x1=hi(start.x,end.x);
            int y0=lo(start.y,end.y),y1=hi(start.y,end.y);
            // A blade crosses many rows. Reuse its abscissae and
            // initial dot products, even for the short chords near
            // the field's edge. A final full-width load may overlap
            // earlier cells, but never crosses a storage row.
            if(x0>x1)return;
            constexpr int lanes=sizeof(F)/sizeof(float);
            static_assert(side>=lanes);
            using Keep=decltype(F(0.f)>0.f);
            struct Row { F dx,bias; Keep mask; int at; };
            Row packet[(side+lanes-1)/lanes];
            int n=0;
            for(int x=x0;x<=x1;x+=lanes){
                Row& p=packet[n++];
                p.at=std::min(x,side-lanes);
                F j;
                for(int i=0;i<lanes;i++)j.v[i]=float(p.at+i);
                p.dx=j*stepSize-1.f-start.x;
                p.bias=p.dx*segment.x;
                p.mask=(j>float(x0-1))&(j<float(x1+1));
            }
            for(int z=lo(start.z,end.z);z<=hi(start.z,end.z);z++){
                float dz=z*stepSize-1.f-start.z;
                for(int y=y0;y<=y1;y++){
                    float dy=y*stepSize-1.f-start.y;
                    float extra=dy*segment.y+dz*segment.z;
                    float* row=distances.data()+side*y+plane*z;
                    for(int i=0;i<n;i++){
                        const Row& p=packet[i];
                        F t=sat((p.bias+extra)*inv);
                        F x=p.dx-t*segment.x;
                        F u=F(dy)-t*segment.y;
                        F v=F(dz)-t*segment.z;
                        F d=r0+t*(r1-r0)-sqrtF(x*x+u*u+v*v+flatten*u*u);
                        F old;
                        std::memcpy(&old.v,row+p.at,sizeof(F));
                        F next=sel((d>old)&p.mask,d,old);
                        std::memcpy(row+p.at,&next.v,sizeof(F));
                    }
                }
            }
        }
        // Parameterize the central ray as p+t*v, where p.v=0. At a
        // fixed closest approach p, all rays have the same |v|. Thus
        // quadrature over the chords in the plane normal to p gives
        // local directional opacity. Store its even Fourier terms as a
        // symmetric tensor to avoid poles and switching azimuth charts.
        struct LeafLight {
            Vec n;
            float sky,age;
        };
        struct Sample {
            Vec sum{},x{},y{},z{};
            float sky=0.f,age=0.f;
            void add(const LeafLight& q,float w){
                sky+=w*q.sky;
                age+=w*q.age;
                sum=step(sum,q.n,w);
                x=step(x,q.n,w*q.n.x);
                y=step(y,q.n,w*q.n.y);
                z=step(z,q.n,w*q.n.z);
            }
            // Approximate the second angular moment by a uniaxial
            // population plus an isotropic remainder. Opposing blades
            // reinforce the same plane. For S=m * uu' + (1-m)I/3,
            // the largest eigenvalue is (1 + 2m)/3. Store sqrt(m) u.
            Vec pole(float inv)const{
                auto apply=[&](Vec p){return Vec{dot3(x,p),dot3(y,p),dot3(z,p)};};
                if(inv>1.e3f)return {};
                Vec p=sum;
                for(int k=0;k<4;k++){
                    float l=dot3(p,p);
                    p=l>1.e-14f?scale(p,1.f/std::sqrt(l)):Vec{0,1,0};
                    if(k<3)p=apply(p);
                }
                float lambda=dot3(p,apply(p))*inv;
                float alignment=std::clamp(1.5f*lambda-.5f,0.f,.953f);
                return scale(p,std::sqrt(alignment));
            }
        };
        struct alignas(64) Aperture {uint32_t words[count];};
        std::unique_ptr<Aperture> memoryLight;
        const uint32_t* directions=nullptr;
        void reproject(int species,const Orientation& field){
            memory.reset(new Slab);
            values=memory->words;
            memoryLight.reset(new Aperture);
            auto* light=memoryLight->words;
            directions=light;
            // Each blade contributes its projected ellipse convolved
            // with a finite voxel aperture. Its smooth edge kernel
            // integrates to the same projected area as the hard contour.
            struct Gate {Vec p;float radius;};
            std::vector<Gate> gates;
            std::vector<LeafLight> leaf;
            for(const auto& item:field.sheets){
                gates.push_back({item.p,item.radius});
                auto nearest=[](float v){return std::clamp(int((v+1.f)/stepSize+.5f),0,side-1);};
                int k=nearest(item.p.x)+side*nearest(item.p.y)+plane*nearest(item.p.z);
                Vec opening=field.opening[k];
                leaf.push_back({item.n,opening.y,item.flush});
            }
            // Match the projected tissue power of the near shoot. These
            // fixed offsets were measured over both viewing hemispheres
            // and several star altitudes before pigment and weather.
            constexpr float maturity[8]={.039f,-.062f,.008f,-.081f,
                                          .083f,-.029f,.034f,.018f};
            constexpr int samples=4;
            constexpr float cosines[samples]={1.f,.7071067812f,0.f,-.7071067812f};
            constexpr float sines[samples]={0.f,.7071067812f,1.f,.7071067812f};
            auto octet=[](float d){return uint32_t(std::clamp(.5f+d*128.f,0.f,127.f));};
            auto nibble=[](float d){return uint32_t(std::clamp(8.5f+d*32.f,0.f,15.f));};
            for(int z=0;z<side;z++)for(int y=0;y<side;y++)for(int x=0;x<side;x++){
                int k=x+side*y+plane*z;
                Vec s={x*stepSize-1.f,y*stepSize-1.f,z*stepSize-1.f};
                float r2=dot3(s,s);
                Vec out=scale(s,1.f/std::sqrt(std::max(.0001f,r2)));
                Vec east=unit(cross3(out,std::abs(out.y)>.92f?Vec{1,0,0}:Vec{0,1,0}));
                Vec north=cross3(out,east);
                Sample ink{};
                float w=0.f;
                float density[samples]={1.f,1.f,1.f,1.f};
                if(r2<1.f){
                    Vec dirs[4];
                    for(int j=0;j<4;j++)dirs[j]=step(scale(east,cosines[j]),north,sines[j]);
                    // All admissible chords lie in one common plane.
                    // Exclude a blade once for all four directions.
                    for(size_t i=0;i<gates.size();i++){
                        Vec delta=diff(gates[i].p,s);
                        if(std::abs(dot3(delta,out))>=gates[i].radius)continue;
                        const float r2=dot3(delta,delta);
                        float weight=0.f;
                        for(int j=0;j<4;j++){
                            float alpha=field.sheets[i].area(delta,r2,dirs[j]);
                            weight+=alpha*density[j];
                            density[j]*=1.f-alpha;
                        }
                        if(weight<=0.f)continue;
                        float priority=1.f+.673f*gates[i].p.y;
                        weight*=priority*priority;
                        ink.add(leaf[i],weight);
                        w+=weight;
                    }
                }
                float total=0.f;
                for(auto& d:density){d=1.f-std::sqrt(d);total+=d;}
                float mean=.25f*total;
                float c=.5f*(density[0]-density[2]);
                float h=.5f*(density[1]-density[3]);
                auto term=[&](float a,float b,float z,float y){return c*(a*z-b*y)+h*(a*y+b*z);};
                float xx=mean+term(east.x,north.x,east.x,north.x);
                float yy=mean+term(east.y,north.y,east.y,north.y);
                float zz=mean+term(east.z,north.z,east.z,north.z);
                float xy=term(east.x,north.x,east.y,north.y);
                float xz=term(east.x,north.x,east.z,north.z);
                float yz=term(east.y,north.y,east.z,north.z);
                uint32_t lateral=uint32_t(std::clamp(4.5f+xz*16.f,0.f,7.f));
                memory->words[k]=octet(xx)|(octet(yy)<<7)|(octet(zz)<<14)|
                          (nibble(xy)<<21)|(nibble(yz)<<25)|(lateral<<29);
                auto component=[](float v){return uint32_t(std::clamp(v*31.f+32.5f,0.f,63.f));};
                float inv=1.f/std::max(.0001f,w);
                auto gap=uint32_t(std::clamp(ink.sky*inv*255.f+.5f,0.f,255.f));
                Vec normal=ink.pole(inv);
                float pigment=ink.age*inv*1.831f+maturity[species]*(1.f/.411f);
                light[k]=gap|(component(normal.x)<<8)|(component(normal.y)<<14)|
                         (component(normal.z)<<20)|(component(pigment)<<26);
            }
        }
        static void describe(int species,int variant,Skeleton& skeleton,Orientation& direction){
            skeleton.generate(species,variant);
            direction.sheets.reserve(1200);
            for(int i=0;i<skeleton.leaders;i++)
                direction.stalk({},skeleton.shaft[i],.022f);
            const auto& page=album(species,variant);
            for(int i=0;i<skeleton.branches;i++){
                const auto* buds=skeleton.buds+i*skeleton.links;
                direction.stalk(skeleton.collar(i),skeleton.knee(i),.0129f);
                direction.stalk(skeleton.knee(i),buds[1].p,.0086f);
                for(int j=0;j<skeleton.links-2;j++){
                    Vec start=skeleton.root(i,j),tip=buds[j+2].p;
                    direction.stalk(start,tip,.0035f);
                    direction.shoot(start,tip,page.fans[i][j+1]);
                }
            }
        }
        void build(int species,int variant){
            Orientation direction(species);
            describe(species,variant,skeleton,direction);
            // The twig zenith provides a common front-to-back order.
            // Weight the four projected chord families independently
            // by the light that reaches the next unobstructed leaf.
            std::stable_sort(direction.sheets.begin(),direction.sheets.end(),
                [](const auto& a,const auto& b){return a.p.y>b.p.y;});
            direction.integrate();
            reproject(species,direction);
        }
        void pack(const std::vector<float>& distances){
            memory.reset(new Slab);
            uint32_t* dst=memory->words;
            values=dst;
            auto byte=[](float v){return uint32_t(std::clamp(128.f+v,.0f,255.f)+.5f);};
            for(int z=0;z<side;z++)for(int y=0;y<side;y++)for(int x=0;x<side;x++){
                int k=x+side*y+plane*z;
                auto d=[&](int axis,int stride){
                    int a=axis>0?k-stride:k,b=axis+1<side?k+stride:k;
                    return (distances[a]-distances[b])*(127.f/(2.f*stepSize));
                };
                Vec g={d(x,1),d(y,side),d(z,plane)};
                uint32_t field=(byte(g.x)<<8)|(byte(g.y)<<16)|(byte(g.z)<<24);
                dst[k]=byte(distances[k]*512.f)|field;
            }
        }
    };
    // Split each spray into fixed layers in each of the three shoot
    // planes. An ellipse contributes its actual projected area. Each
    // layer is integrated before forming the transmitted complement.
    // A section belongs to the branch or crown and carries optical
    // mass, first-contact material, orientation and sky aperture.
    // These are static plant properties. Lighting is evaluated on
    // each current ray and is never retained across observers.
    template<int Pitch,int Pad,int Layers,bool upright=false>
    struct Sections {
        static constexpr int core=Pitch,border=Pad,extent=core+2*border,depth=Layers,area=extent*extent,total=area*depth;
        static constexpr float spacing=2.f/(core-3);
        float support=1.f;
        Vec margin{};
        std::vector<uint32_t> signal;
        struct Envelope {
            int stride=1,origin=0;
            float left=float(extent),right=-1.f,bottom=float(extent),top=-1.f;
            void admit(int x,int y){
                left=std::min(left,float(x-1));
                right=std::max(right,float(x+1));
                bottom=std::min(bottom,float(y-1));
                top=std::max(top,float(y+1));
            }
        };
        Envelope envelope[3][depth]{};
        struct Layer {
            Vec pole{};
            float mass=0.f,age=0.f,bark=0.f,sky=0.f;
            uint32_t encode()const{
                auto signedUnit=[](float x){return uint32_t(std::clamp(int(16.5f+15.f*x),0,31));};
                auto a=uint32_t(std::clamp(int(.5f+63.f*mass),0,63));
                auto t=uint32_t(std::clamp(int(8.5f+10.f*age),0,15));
                auto w=uint32_t(std::clamp(int(.5f+7.f*bark),0,7));
                auto v=uint32_t(std::clamp(int(.5f+15.f*sky),0,15));
                return a|(w<<6)|(t<<9)|(v<<13)|(signedUnit(pole.x)<<17)|(signedUnit(pole.y)<<22)|(signedUnit(pole.z)<<27);
            }
        };
        struct Beam {
            V pole=V(0);
            F mass=0.f,age=0.f,bark=0.f,single=0.f,sky=0.f,travel=0.f;
            F axial=0.f; // Occupied mass from the apical chart.
        };
        static inline Vec turn(Vec a,int plane){
            if(plane==1)return {a.y,a.z,a.x};
            if(plane==2)return {a.z,a.x,a.y};
            return a;
        }
        // Fit parallel sections to the grown branch, in its own local
        // frame. The least-squares tilt removes systematic shear before
        // quantising depth. The bound also keeps every active ray away
        // from the plane's grazing singularity.
        struct Course {
            static constexpr int bins=256;
            float dx=0,dy=0;
            float level[depth]{};
            unsigned char slab[bins]{};
            static int bin(float z){
                return std::clamp(int((z+2.f)*(bins*.25f)),0,bins-1);
            }
            void fit(const Orientation& network,int axis){
                double m=0,x=0,y=0,z=0,xx=0,xy=0,yy=0,xz=0,yz=0;
                struct Chip { Vec p,u,v; float weight; };
                std::vector<Chip> chips;
                chips.reserve(network.sheets.size());
                for(const auto& leaf:network.sheets){
                    Vec p=turn(leaf.p,axis),u=turn(leaf.u,axis),v=turn(leaf.v,axis);
                    float w=leaf.width>0.f?1.2732395f*leaf.width*std::sqrt(u.x*u.x+u.y*u.y)
                                          :std::abs(u.x*v.y-u.y*v.x);
                    if(w<1.e-10f)continue;
                    chips.push_back({p,u,v,w});
                    m+=w;x+=w*p.x;y+=w*p.y;z+=w*p.z;
                    auto crossMoment=[&](float a,float b,float c,float d,float e,float f){
                        return double(w)*(double(a)*b+.25*(double(c)*d+double(e)*f));
                    };
                    xx+=crossMoment(p.x,p.x,u.x,u.x,v.x,v.x);
                    xy+=crossMoment(p.x,p.y,u.x,u.y,v.x,v.y);
                    yy+=crossMoment(p.y,p.y,u.y,u.y,v.y,v.y);
                    xz+=crossMoment(p.x,p.z,u.x,u.z,v.x,v.z);
                    yz+=crossMoment(p.y,p.z,u.y,u.z,v.y,v.z);
                }
                m=std::max(m,1.e-8);
                xx+=.002*m-x*x/m; yy+=.002*m-y*y/m;
                xy-=x*y/m;xz-=x*z/m;yz-=y*z/m;
                double det=std::max(1.e-14,xx*yy-xy*xy);
                dx=float((yy*xz-xy*yz)/det);
                dy=float((xx*yz-xy*xz)/det);
                float factor=.30f/std::sqrt(std::max(.09f,dx*dx+dy*dy));
                dx*=factor;dy*=factor;
                float histogram[bins]={};
                for(auto& c:chips){
                    auto shear=[&](Vec p){return p.z-(p.x*dx+p.y*dy);};
                    float at=shear(c.p),u=shear(c.u),v=shear(c.v);
                    float shift=std::sqrt((5.f/12.f)*(u*u+v*v));
                    histogram[bin(at-shift)]+=c.weight*.3f;
                    histogram[bin(at)]+=c.weight*.4f;
                    histogram[bin(at+shift)]+=c.weight*.3f;
                }
                reduce(histogram);
            }
            void reduce(const float* histogram){
                for(int j=0;j<depth;j++)level[j]=(j+.5f)*(2.f/depth)-1.f;
                for(int pass=0;pass<=6;pass++){
                    float mass[depth]={},mean[depth]={};
                    int j=0;
                    for(int i=0;i<bins;i++){
                        float p=(i+.5f)*(4.f/bins)-2.f;
                        while(j+1<depth&&p>.5f*(level[j]+level[j+1]))j++;
                        slab[i]=static_cast<unsigned char>(j);
                        mass[j]+=histogram[i];mean[j]+=histogram[i]*p;
                    }
                    if(pass<6)for(int j=0;j<depth;j++){
                        if(mass[j]>0.f)level[j]=mean[j]/mass[j];
                    }
                }
            }
        };
        Course course[3];
        void compact(int axis,const std::vector<Layer>& density,uint32_t* out){
            // Untouched voxels have the default signed normal code.
            // Avoid unpacking and requantizing six empty components.
            const uint32_t clear=Layer{}.encode();
            for(int i=0;i<total;i++){
                if(density[i].mass==0.f){out[i]=clear;continue;}
                out[i]=density[i].encode();
                if(out[i]&63u){
                    int x=i%extent,y=i/extent%extent,j=i/area;
                    envelope[axis][j].admit(x,y);
                    float a=spacing*(std::abs(x-.5f*(extent-1))+1.f);
                    float b=spacing*(std::abs(y-.5f*(extent-1))+1.f);
                    const auto& slices=course[axis];
                    float c=std::abs(slices.level[j]+spacing*(slices.dx*(x-.5f*(extent-1))
                                             +slices.dy*(y-.5f*(extent-1))));
                    c+=spacing*(std::abs(slices.dx)+std::abs(slices.dy));
                    support=std::max(support,a*a+b*b+c*c);
                }
            }
            for(int j=0;j<depth;j++){
                auto& box=envelope[axis][j];
                if(box.right<0)continue;
                int x=int(box.left),y=int(box.bottom);
                box.stride=int(box.right)-x+1;
                box.origin=int(signal.size())-x-y*box.stride;
                for(int t=y;t<=int(box.top);t++){
                    auto* row=out+j*area+t*extent+x;
                    signal.insert(signal.end(),row,row+box.stride);
                }
            }
        }
        // Every property in a chart is premultiplied by intercepted
        // area. Interpolate over one triangle, then accumulate from the
        // near end. The uncovered fraction continues to the next layer.
        inline Beam section(V p,V q,int index,bool forward)const{
            constexpr float span=.5f*(core-3);
            F sign=sel(q.z>0.f,1.f,-1.f);
            F slope=sign*span/hi(.095f,absF(q.z));
            F dx=q.x*slope,dy=q.y*slope;
            F xx=p.x*span+.5f*(extent-1)-p.z*dx;
            F yy=p.y*span+.5f*(extent-1)-p.z*dy;
            const auto* data=signal.data();
            Beam out;
            for(int j=0;j<depth;j++){
                int layer=forward?j:depth-1-j;
                F level=course[index].level[layer];
                F x=xx+dx*level,y=yy+dy*level;
                const auto& box=envelope[index][layer];
                auto inside=(x>box.left)&(x<box.right)&(y>box.bottom)&(y<box.top);
                if(!any(inside))continue;
                // Positive integer sample coordinates within a crop
                // already satisfy the global image bounds. The index
                // of every other lane is predicated out below.
                F i=floorF(x),k=floorF(y),u=x-i,v=y-k;
                // Inactive rays contribute zero mass. Leave their
                // addresses out of the three section gathers.
#if defined(__AVX512F__)
                I id=toI(box.origin+box.stride*k+i);
                // The four corners are two pairs of neighbours. Read each
                // pair as one word instead of three separate corners.
                const I next=addi(id,ivec(box.stride));
                const unsigned rays=unsigned(inside);
                auto pairs=[&](const I& at,I& first,I& second) __attribute__((always_inline)){
                    const __m512i zero=_mm512_setzero_si512();
                    const __m512i a=_mm512_mask_i32gather_epi64(zero,__mmask8(rays),_mm512_castsi512_si256(at),data,4);
                    const __m512i b=_mm512_mask_i32gather_epi64(zero,__mmask8(rays>>8),_mm512_extracti64x4_epi64(at,1),data,4);
                    first=_mm512_permutex2var_epi32(a,_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30),b);
                    second=_mm512_permutex2var_epi32(a,_mm512_setr_epi32(1,3,5,7,9,11,13,15,17,19,21,23,25,27,29,31),b);
                };
                I upper,beside,below,lower;
                pairs(id,upper,beside);pairs(next,below,lower);
                const I middle=_mm512_mask_blend_epi32(u>v,below,beside);
#else
                // Index 0 and the next full row carry transparent padding.
                I id=toI(mask(box.origin+box.stride*k+i,inside));
                I upper=met::word(data,id);
                I middle=met::word(data,addi(id,toI(sel(u>v,1.f,float(box.stride)))));
                I lower=met::word(data,addi(id,ivec(box.stride+1)));
#endif
                F edge=hi(u,v),low=lo(u,v);
                F first=1.f-edge,mid=edge-low;
                auto channel=[&](int bit,int limit){
                    // Binary point motion is exact for every integer
                    // lane. Only the last field crosses the sign bit.
                    int shift=bit==27?0:bit;
                    auto unpack=[&](I n){
                        if(bit==27)return toF(shr(n,27));
                        return toF(n&ivec(limit<<shift));
                    };
                    F value=unpack(upper)*first+unpack(middle)*mid+unpack(lower)*low;
                    return value*(1.f/float(1u<<shift));
                };
                auto norm=[&](int bit){return channel(bit,31)-16.f;};
                F alpha=channel(0,63)*(1.f/63.f);
                if(!any(alpha>0.f))continue;
                F light=mask(1.f-out.mass,alpha>0.f);
                out.pole=out.pole+V(norm(17),norm(22),norm(27))*light;
                out.age=out.age+light*(channel(9,15)-8.f);
                out.sky=out.sky+light*channel(13,15);
                out.bark=out.bark+light*channel(6,7);
                // Exactly one intercepted layer admits the full
                // single-lamina backlight through its exposed face.
                out.single=out.single*(1.f-alpha)+light*alpha;
                out.travel=out.travel+(light*alpha)*level;
                out.mass=out.mass+light*alpha;
            }
            if constexpr(upright)out.pole=out.pole*(1.f/15.f);
            else out.pole=out.pole*(sign*(1.f/15.f));
            return out;
        }
        inline Beam side(V p,V q,int index)const{
            auto positive=q.z>0.f;
            if(!any(positive))return section(p,q,index,false);
            if(all(positive))return section(p,q,index,true);
            auto u=section(p,q,index,true),v=section(p,q,index,false);
            u.mass=sel(positive,u.mass,v.mass);
            u.pole=sel(positive,u.pole,v.pole);
            u.single=sel(positive,u.single,v.single);
            u.age=sel(positive,u.age,v.age);
            u.sky=sel(positive,u.sky,v.sky);
            u.bark=sel(positive,u.bark,v.bark);
            u.travel=sel(positive,u.travel,v.travel);
            return u;
        }
        inline Beam chord(V p,V q)const{
            F x=absF(q.x),y=absF(q.y),z=absF(q.z);
            F peak=hi(x,hi(y,z))-.189f;
            F a=hi(x-peak,0.f),b=hi(y-peak,0.f),c=hi(z-peak,0.f);
            Beam result;
            auto add=[&](V u,V v,int index,F weight){
                const auto& slices=course[index];
                u.z=u.z-(slices.dx*u.x+slices.dy*u.y);
                v.z=v.z-(slices.dx*v.x+slices.dy*v.y);
                auto r=side(u,v,index);
                V n=r.pole;
                if(index==1)n=V(r.pole.z,r.pole.x,r.pole.y);
                if(index==2)n=V(r.pole.y,r.pole.z,r.pole.x);
                F invZ=sel(v.z>0.f,1.f,-1.f)/hi(.095f,absF(v.z));
                result.travel=result.travel+((r.travel-u.z*r.mass)*invZ)*weight;
                if(index==2)result.axial=r.mass*weight;
                result.mass=result.mass+r.mass*weight;
                result.pole=result.pole+n*weight;
                result.single=result.single+r.single*weight;
                result.age=result.age+r.age*weight;
                result.sky=result.sky+r.sky*weight;
                result.bark=result.bark+r.bark*weight;
            };
            // Most packets need a single chart. Test the weights
            // before passing a pair of full ray frames to the section.
            if(any(c>0.f))add(p,q,0,c);
            if(any(a>0.f))add(V(p.y,p.z,p.x),V(q.y,q.z,q.x),1,a);
            if(any(b>0.f))add(V(p.z,p.x,p.y),V(q.z,q.x,q.y),2,b);
            F inv=1.f/hi(.003f,result.mass);
            result.travel=result.travel*inv;
            result.axial=sat(result.axial*inv);
            result.age=result.age*(.1f*inv);
            result.pole=result.pole*inv;
            result.single=sat(result.single*inv);
            result.sky=sat(result.sky*((1.f/15.f)*inv));
            result.bark=sat(result.bark*((1.f/7.f)*inv));
            result.mass=sat(result.mass/hi(.001f,a+b+c));
            return result;
        }
    };
    struct Relief:Sections<152,38,4> {
        // The intermediate projection covers the same blade network as the
        // four front-to-back sheets. Each coarse cell integrates the
        // intercepted area, not the RGB output. Pair adjacent layers
        // before restriction and average the two traversal orders.
        struct Pools:Sections<42,12,2> {
            void reduce(int axis,const Relief& source,const Relief::Layer* density){
                if(axis==0)signal.assign(extent+2,0u);
                auto& coarse=course[axis];
                const auto& fine=source.course[axis];
                coarse.dx=fine.dx;coarse.dy=fine.dy;
                constexpr int pitch=Relief::extent;
                constexpr int field=Relief::area;
                constexpr float scale=spacing/Relief::spacing;
                constexpr float areaInv=1.f/(scale*scale);
                std::vector<Layer> dst(total);
                std::vector<uint32_t> encoded(total);
                struct Range {
                    float lo;
                    int at;
                    float weight(int i)const{
                        const float x=i-lo;
                        return std::max(0.f,std::min(x+1.f,scale+0.f)-std::max(x,0.f));
                    }
                };
                auto window=[](int i){
                    const float x=scale*(i-.5f*extent)+.5f*pitch;
                    return Range{x,std::max(0,int(std::floor(x)))};
                };
                for(int l=0;l<depth;l++){
                    const auto* pair=density+field*2*l;
                    float ahead=0.f,behind=0.f;
                    for(int y=1;y<extent-1;y++){
                        const auto v=window(y);
                        for(int x=1;x<extent-1;x++){
                            const auto u=window(x);
                            auto& group=dst[l*area+y*extent+x];
                            for(int j=v.at;j<std::min(pitch,v.at+5);j++){
                                float wy=v.weight(j)*areaInv;
                                if(wy==0.f)continue;
                                for(int i=u.at;i<std::min(pitch,u.at+5);i++){
                                    float w=wy*u.weight(i);
                                    if(w==0.f)continue;
                                    const auto& a=pair[i+j*pitch];
                                    const auto& b=pair[i+j*pitch+field];
                                    if(a.mass==0.f&&b.mass==0.f)continue;
                                    float ca=1.f-.5f*b.mass,cb=1.f-.5f*a.mass;
                                    float ma=w*a.mass*ca,mb=w*b.mass*cb;
                                    ahead+=ma;behind+=mb;
                                    group.mass+=ma+mb;
                                    group.pole=step(step(group.pole,a.pole,w*ca),b.pole,w*cb);
                                    group.sky+=w*(ca*a.sky+cb*b.sky);
                                    group.bark+=w*(ca*a.bark+cb*b.bark);
                                    group.age+=w*(ca*a.age+cb*b.age);
                                }
                            }
                        }
                    }
                    float t=(ahead+behind)>0.f?behind/(ahead+behind):.5f;
                    coarse.level[l]=fine.level[2*l]+t*(fine.level[2*l+1]-fine.level[2*l]);
                }
                compact(axis,dst,encoded.data());
                if(axis==2){
                    signal.shrink_to_fit();
                    support=std::sqrt(support)+.002f;
                }
            }
        };
        Pools pools;
        Beam physical(V p,V q,F width)const{
            // A filtered cell spans .0513 local units. Keep the four
            // directional sheets through most of that footprint and
            // restrict to the paired layers over the remaining interval.
            F fine=smooth(.062f,.044f,width);
            Beam b;
            bool detailed=any(fine>0.f);
            if(detailed)b=chord(p,q);
            if(!any(fine<1.f))return b;
            auto a=pools.chord(p,q);
            if(!detailed)return {a.pole,a.mass,a.age,a.bark,a.single,a.sky,a.travel,a.axial};
            F mass=mix(a.mass,b.mass,fine);
            F covered=fine*b.mass/hi(.00001f,mass);
            b.mass=mass;
            b.axial=mix(a.axial,b.axial,covered);
            b.pole=mix(a.pole,b.pole,covered);
            b.age=mix(a.age,b.age,covered);
            b.single=mix(a.single,b.single,covered);
            b.sky=mix(a.sky,b.sky,covered);
            b.bark=mix(a.bark,b.bark,covered);
            b.travel=mix(a.travel,b.travel,covered);
            return b;
        }
        void stamp(Layer* table,const Orientation::Sheet& s,int axis,float span,int form,float aperture){
            constexpr float pitch=spacing;
            constexpr float halo=.323f*pitch;
            const bool lignified=s.width>0.f;
            const auto eye=Orientation::contour[form];
            // Reconstruct the Hermite midrib at the ellipse centroid,
            // including the elevation and local tilt of a hanging leaf.
            Vec middle=s.p, along=s.u;
            float arch=0.f,axial=0.f;
            if(!lignified){
                Vec tangent=along;
                tangent.y*=eye.rise;
                axial=std::sqrt(dot3(tangent,tangent));
                arch=3.68f*shape[form].arch;
                middle.y+=arch*eye.center*(1.f-eye.center)*axial/(eye.span*eye.rise);
                along.y+=arch*(1.f-2.f*eye.center)*axial/eye.rise;
            }
            const Vec p=turn(middle,axis),u=turn(along,axis),v=scale(turn(s.v,axis),span);
            const float rho=halo*halo+s.width*s.width;
            const float xx=u.x*u.x+v.x*v.x+rho;
            const float yy=u.y*u.y+v.y*v.y+rho;
            const float xy=u.x*u.y+v.x*v.y;
            const float b=xx*yy-xy*xy;
            const float mass=s.width>0.f?1.2732395f*s.width*std::sqrt(u.x*u.x+u.y*u.y)
                                         :std::abs(u.x*v.y-u.y*v.x);
            if(mass<=0.f)return;
            const float gain=std::min(1.f,mass/std::sqrt(b));
            const float a=yy/b,c=xx/b,d=-2.f*xy/b;
            struct Span {int lo,hi;};
            auto envelope=[&](float x,float v){
                float extentX=std::sqrt(1.5f*v);
                return Span{std::max(1,int((x+1.f-extentX)/pitch)+1+border),
                            std::min(extent-2,int((x+1.f+extentX)/pitch)+2+border)};
            };
            auto bound=[&](float x,float a,float b,float end){
                if(lignified)return envelope(x,end);
                float r=1.20f*std::abs(a)+std::abs(b)/eye.width+pitch;
                return envelope(x,(r*r)*(1.f/1.5f));
            };
            auto cols=bound(p.x,u.x,v.x,xx),rows=bound(p.y,u.y,v.y,yy);

            // Each chart looks toward increasing depth. Orient each
            // lamina to this hemisphere before adding any other leaf.
            Vec n=turn(s.n,axis);
            if(lignified){
                Vec line=scale(u,1.f/std::sqrt(dot3(u,u)));
                n=unit(step(Vec{0,0,-1},line,line.z));
            }
            if(n.z>0.f)n=scale(n,-1.f);
            const float flush=lignified?0.f:s.flush;
            const float ux=(u.x*yy-u.y*xy)/b,uy=(u.y*xx-u.x*xy)/b;
            const float vx=(v.x*yy-v.y*xy)/b,vy=(v.y*xx-v.x*xy)/b;
            const float lengthFilter=std::max(.0001f,pitch*eye.span*std::sqrt(ux*ux+uy*uy));
            const float edgeFilter=std::max(.0001f,pitch*eye.width*std::sqrt(vx*vx+vy*vy));
            // Integrate the same axial outline as the individual
            // membrane. Its margin is a single projected footprint
            // even when a broad tip occupies dozens of samples.
            auto silhouette=[&](float x,float y){
                float t=eye.center+x*eye.span;
                if(t<-.5f*lengthFilter||t>1.f+.5f*lengthFilter)return 0.f;
                float length=limit(.5f+std::min(t,1.f-t)/lengthFilter);
                float h=limit(t);
                float disk=limit(4.f*h*(1.f-h));
                float w;
                switch(form){
                    case 0:case 4:
                        w=limit(13.f*h+.134f)*limit(3.57f*(1.f-h))*(.8f+.17f*h);
                        break;
                    case 2:w=std::sqrt(disk)*(.57f+.74f*h)*.968f;break;
                    case 6:w=std::sqrt(disk)*(1.04f-.25f*h)*.968f;break;
                    case 3:w=std::sqrt(disk)*(1.32f-.83f*h)*.964f;break;
                    case 5:w=std::sqrt(disk)*(.68f+.31f*h)*.83f;break;
                    default:w=disk*(.97f+.07f*(1.f-disk)-.21f*(h-.5f));
                }
                float half=limit(w),across=y*eye.width;
                return length*limit(limit(.5f+(half+across)/edgeFilter)+limit(.5f+(half-across)/edgeFilter)-1.f);
            };
            Vec rim=s.v;
            rim.y*=eye.rise;
            if(!lignified)rim=unit(rim);
            for(int y=rows.lo;y<=rows.hi;y++){
                const float f=pitch*(y-1-border)-1.f-p.y;
                Layer* line=table+y*extent;
                for(int x=cols.lo;x<=cols.hi;x++){
                    float e=pitch*(x-1-border)-1.f-p.x;
                    float mass=limit(1.5f-(e*e*a+f*f*c+e*f*d));
                    float longitudinal=e*ux+f*uy,transverse=e*vx+f*vy;
                    float h=mass;
                    if(!lignified){
                        // Where a blade is close to edge-on its two
                        // projected coordinates are ill conditioned.
                        // Keep the moment integral in that limit.
                        float label=silhouette(longitudinal,transverse);
                        h+=(label-h)*gain*gain;
                    }
                    h*=gain;
                    if(h<=0.f)continue;
                    float a=std::clamp(longitudinal,-1.f,1.f);
                    float b=std::clamp(transverse,-1.f,1.f);
                    // The section carrying a point on a long blade can
                    // differ from the section carrying its collar.
                    float z=p.z+a*u.z+b*v.z;
                    const Course& slices=course[axis];
                    z-=slices.dx*(p.x+e)+slices.dy*(p.y+f);
                    int i=slices.slab[Course::bin(z)];
                    Layer& site=line[x+i*area];
                    float pigment=flush;
                    Vec pole=n;
                    if(!lignified){
                        Vec tangent=s.u;
                        tangent.y*=eye.rise;
                        tangent.y+=arch*(1.f-2.f*(eye.center+eye.span*a))*axial;
                        Vec sheetNormal=cross3(tangent,rim);
                        pole=dot3(sheetNormal,sheetNormal)>1.e-14f?unit(sheetNormal):s.n;
                        float roll=.19f+.28f*(eye.center+eye.span*a);
                        pole=turn(unit(step(pole,rim,roll*b)),axis);
                        if(pole.z>0.f)pole=scale(pole,-1.f);
                        float rib=std::max(0.f,1.f-7.f*std::abs(b));
                        // The veins, curled lip and younger tissue sit on the
                        // actual axial coordinate of each individual blade.
                        float lip=std::max(0.f,4.f*std::abs(b)-3.f);
                        pigment=-.043f+1.166f*flush+.237f*a+.203f*rib+.127f*lip;
                    }
                    site.mass+=(1.f-site.mass)*h;
                    site.pole=blend(site.pole,pole,h);
                    site.age+=(pigment-site.age)*h;
                    site.bark+=(float(lignified)-site.bark)*h;
                    site.sky+=(aperture-site.sky)*h;
                }
            }
        }
        void grow(int form,int variant,const Skeleton& tree){
            // Projected area of pale margins, petioles and veins in the
            // eight explicit outlines. Fit in square-root reflectance,
            // keeping zero and unit pigment exact before drying.
            constexpr Vec correction[8]={
                {.17f,-.05f,-.10f},{.098f,.004f,.046f},{.19f,-.015f,.022f},{-.055f,-.113f,.065f},
                {.22f,-.019f,-.002f},{.22f,.078f,.09f},{.16f,-.02f,.04f},{.079f,.012f,.124f}
            };
            margin=correction[form];
            Orientation network(form);
            network.sheets.reserve(1200);
            for(int i=0;i<tree.leaders;i++)
                network.stalk({},scale(tree.shaft[i],tree.lastJoint(i)),.0165f*1.073f);
            const auto& page=album(form,variant);
            for(int i=0;i<tree.branches;i++){
                const auto* buds=tree.buds+i*tree.links;
                network.stalk(tree.collar(i),tree.knee(i),.010f*1.073f);
                network.stalk(tree.knee(i),tree.root(i,tree.links-3),.0064f*1.073f);
                for(int j=0;j<tree.links-2;j++){
                    Vec a=tree.root(i,j),b=buds[j+2].p;
                    const auto& fan=page.fans[i][j+1];
                    float node=fan.leaves[shape[form].leaves-1].node;
                    network.stalk(a,blend(a,b,node),.0033f*1.073f);
                    network.shoot(a,b,fan);
                }
            }
            // The incident sky is measured at each leaf on its own
            // woody axis. Project it with the same area as the blade.
            network.integrate();
            constexpr float span[8]={1.277f,1.187f,1.263f,1.394f,1.234f,1.213f,1.173f,1.194f};
            signal.assign(extent+2,0u);
            std::vector<Layer> density(total);
            std::vector<uint32_t> encoded(total);
            for(int axis=0;axis<3;axis++){
                course[axis].fit(network,axis);
                auto* out=encoded.data();
                std::fill(density.begin(),density.end(),Layer{});
                for(auto& leaf:network.sheets){
                    auto nearest=[](float v){return std::clamp(int((v+1.f)/stepSize+.5f),0,Sprays::side-1);};
                    int k=nearest(leaf.p.x)+Sprays::side*nearest(leaf.p.y)+plane*nearest(leaf.p.z);
                    stamp(density.data(),leaf,axis,span[form],form,network.opening[k].y);
                }
                compact(axis,density,out);
                pools.reduce(axis,*this,density.data());
            }
            signal.shrink_to_fit();
            support=std::max(pools.support,std::sqrt(support)+.002f);
        }
    };
    IN_TREES static const Relief* relief(int form,int variant,const Skeleton& tree)
#ifdef PART_TREES
    {
        static std::once_flag done[variants*8];
        static std::unique_ptr<Relief> cache[variants*8];
        int slot=form*variants+variant;
        std::call_once(done[slot],[&](){
            auto table=std::make_unique<Relief>();
            table->grow(form,variant,tree);
            cache[slot]=std::move(table);
        });
        return cache[slot].get();
    }
#else
    ;
#endif

    // Divide a single optical column between its coarse crown
    // and its resolved shoots. At equal resolution each carries
    // exactly half the optical depth. Elsewhere the smaller share
    // opens linearly and the larger supplies its complement.
    // (1-share(a,u)) * (1-share(a,1-u)) == 1-a, even for a=1.
    static inline F share(F area,float fraction){
        if(fraction>=1.f)return area;
        F half=area/(1.f+sqrtF(hi(0.f,1.f-area)));
        if(fraction<=.5f)return half*(2.f*fraction);
        F small=half*(2.f*(1.f-fraction));
        return sat((area-small)/hi(.0000001f,1.f-small));
    }
    IN_TREES static const Brick* brick(int species,int index)
#ifdef PART_TREES
    {
        static Brick atlas[8*variants];
        static std::once_flag done[8*variants];
        int slot=species*variants+(index&(variants-1));
        std::call_once(done[slot],[&](){
            auto& field=atlas[slot];
            field.values=bladeBank::lookup(slot);
            field.directions=bladeBank::lookup(bladeBank::directional+slot);
            if(field.values&&field.directions)field.skeleton.generate(species,slot%variants);
            else field.build(species,slot%variants);
        });
        return atlas+slot;
    }
#else
    ;
#endif
    struct Field {
        I a,e,f,g;
        F left,midA,midB,low;
        inline F value(int shift)const{
            auto byte=[&](I n){return toF(shr(n,shift)&ivec(255));};
            return byte(a)*left+byte(e)*midA+byte(f)*midB+byte(g)*low-128.f;
        }
        inline F diag(int shift) const{
            auto byte=[&](I n){return toF(shr(n,shift)&ivec(127));};
            return byte(a)*left+byte(e)*midA+byte(f)*midB+byte(g)*low-64.f;
        }
        inline F coeff(int shift) const{
            auto byte=[&](I n){return toF(shr(n,shift)&ivec(15));};
            return byte(a)*left+byte(e)*midA+byte(f)*midB+byte(g)*low-8.f;
        }
        inline F tissue(int shift)const{
            auto byte=[&](I n){return toF(shr(n,shift)&ivec(63));};
            return (byte(a)*left+byte(e)*midA+byte(f)*midB+byte(g)*low-32.f)*(1.f/31.f);
        }
        inline V blades()const{return V(tissue(8),tissue(14),tissue(20));}
        inline F density()const{return value(0)*(1.f/512.f);}
        inline V gradient()const{return V(value(8),value(16),value(24))*(1.f/127.f);}
    };
    // Tetrahedral interpolation retains continuity with four 32-bit
    // fetches. Bounds are clamped for all lanes, including inactive rays.
    struct Cell {
        I a,e,f,g;
        F left,midA,midB,low;
        inline Field sample(const uint32_t* data)const{
            return {met::word(data,a),met::word(data,e),met::word(data,f),met::word(data,g),
                    left,midA,midB,low};
        }
    };
    static inline Cell locate(V pos){
        V p=(pos+V(1))*(.5f*(side-1));
        // Invalid lanes still participate in gathers. The second
        // operand of the SIMD maximum wins unordered comparisons.
        p=V(lo(side-1.001f,hi(p.x,0.f)),lo(side-1.001f,hi(p.y,0.f)),lo(side-1.001f,hi(p.z,0.f)));
        F x=floorF(p.x),y=floorF(p.y),z=floorF(p.z);
        F u=p.x-x,v=p.y-y,w=p.z-z;
        F high=hi(u,hi(v,w)),low=lo(u,lo(v,w)),mid=u+v+w-high-low;
        F left=1.f-high,midA=high-mid,midB=mid-low;
        F first=sel(u>v,sel(u>w,1.f,plane),sel(v>w,side,plane));
        F last=sel(u>v,sel(v>w,plane,side),sel(u>w,plane,1.f));
        // Floor and clamping leave integer coordinates. The entire
        // linear brick address fits exactly in a binary32 significand.
        static_assert(side*plane<=16777216);
        I base=toI(x+y*side+z*plane);
        constexpr int end=1+side+plane;
        return {base,addi(base,toI(first)),addi(base,toI(end-last)),addi(base,ivec(end)),
                left,midA,midB,low};
    }
    static inline Field sample(const Brick& b,V pos){
        return locate(pos).sample(b.values);
    }
};
struct SprayPose {
    Vec east,north;
    const Sprays::Brick* shape;
    float hue;
    Vec tint;
    float volume=1.f,open=1.f,beam=1.f,red=1.f;
    const Sprays::Relief* tissue=nullptr;
    float rise=1.f;
    float radial=0.f,axial=0.f;
    uint32_t shoot=0;
    uint32_t emitter=0;
    std::shared_ptr<const Mounds> mounds;      // only a clump of grass has them
    // A clump uses these moments for slope and wind. On a branch
    // the same three words carry the spread in its measured cuticle.
    Vec response{};
};
std::vector<SprayPose> sprays;
SprayPose inBranch(Vec axis,float hue,int species,uint32_t code,Vec bearing)const{
    return terminalPose(axis,hue,species,code,bearing,leafFamily);
}
static SprayPose terminalPose(Vec axis,float hue,int species,uint32_t code,Vec bearing,uint8_t leafFamily){
    // A lateral stays registered to its bough as the shoot bends.
    // The upright leader has no predecessor in the radial plane.
    Vec lateral=step(bearing,axis,-dot3(axis,bearing));
    bool terminal=dot3(lateral,lateral)<.00001f;
    Vec a=terminal?unit(cross3(std::abs(axis.y)>.96f?Vec{1,0,0}:Vec{0,1,0},axis)):unit(lateral);
    Vec b=cross3(axis,a);
    Dice die{mixBits((code&7u)^0x78981a7u)};
    float angle=terminal?die()*6.283185307f:(die()-.5f)*.827f;
    Vec east=step(scale(a,std::cos(angle)),b,std::sin(angle));
    // x is the branch, y is up. Keep the same handedness as the
    // procedural leaflet frame when taking each cross product.
    Vec north=cross3(east,axis);
    Vec pigment=crownPopulation::adapt(Arboretum::pigment(species,hue),species,leafFamily);
    return {east,north,Sprays::brick(species,int(code&7u)),hue,pigment};
}
void puff(Vec center,Vec axis,float radius,float height,float fade,float hue,int species,uint32_t code,Vec bearing,float volume,
          const ShootGap& gap){
    // Bound the *represented* spray, including leaf tips past the
    // bud field. A direction toward an occupied cell must intersect
    // this sphere, since its carrier is the line's closest point.
    Vec rel=focus.camera(center);
    // A surviving chord passes within 1.54 max axes of its centre,
    // including the pad of the projected sheets. The footprint m*t*cos
    // is the ray's forward depth times m, where m is the centre pitch.
    // The displaced shutter sample can move forward by at most 1.07
    // footprints times the aspect ratio of an oblique projection.
    float m=2.f*view.tanHalf/view.h;
    float z=dot3(view.forward,rel);
    float major=std::max(radius,height);
    float near=z-1.6f*major;
    Vec motion=view.motion();
    bool moving=dot3(motion,motion)>dot3(rel,rel)*(25.68f*m)*(25.68f*m);
    float readout=moving?1.08f*major/std::min(radius,height):0.f;
    float spread=(moving?.8619f:.9999f)*(.72f/radius+.28f/height);
    const Sprays::Relief* tissue=nullptr;
    if(near*m*spread<.1301f*(1.f+m*readout)){
        int index=int(code&7u);
        tissue=Sprays::relief(species,index,Sprays::brick(species,index)->skeleton);
    }
    const float extent=tissue?tissue->support:1.f;
    size_t before=list.size();
    addBlade(view,center,axis,radius*extent,height*extent,fade,float(sprays.size()),10+(species&3));
    if(before!=list.size()){
        auto pose=inBranch(axis,hue,species,code,bearing);
        pose.rise=Sprays::Orientation::contour[species].rise;
        pose.volume=volume;
        pose.shoot=currentShoot;
        pose.tissue=tissue;
        pose.radial=radius;
        pose.axial=height;
        const auto pigment=bladeSense::observe(species).at(hue,pose.tint);
        pose.tint=pigment.rms;
        pose.response=pigment.contrast;
        pose.open=gap.sky;
        pose.beam=gap.key;
        pose.red=gap.warm;
        pose.emitter=collector.attach();
        sprays.push_back(pose);
    }
}
template<bool moving,class Mask> inline void sampleSpray(const Blade& b,V d,F pixel,V& color,F& depth,F t,F dist,F inv,Mask possible,V centre,float zCamera=0.f)const{
    // The single stationary branch and the moving quadrature share
    // the same volume, solar exposure and world-coordinate phase.
    F span=0;
    if constexpr(!moving){
        span=sqrtF(hi(0,-dist)*inv);
        auto valid=(span>0)&(t-span>0.f)&(t-span<depth*1.e6f);
        // Leaves and sprays already laid can close a ray together.
        const auto& laid=foliage::branchLight;
        if(laid.active&&laid.filled)valid=valid&~(((laid.area>.9995f)&(t-span>laid.reach))|laid.closed(t-span));
        if(!any(valid))return;
        possible=possible&valid;
    }
    const auto& pose=sprays[int(b.seed)];
    V axis(b.axis),east(pose.east),north(pose.north);
    float radius=pose.radial>0.f?pose.radial:b.radius;
    float height=pose.axial>0.f?pose.axial:b.length;
    float r=1.f/radius,l=1.f/height;
    float pad2=b.radius*b.radius-radius*radius;
    auto local=[&](V p){return V(dot(east,p)*r,dot(axis,p)*l,dot(north,p)*r);};
    V offsetRay(0);
    V localCentre=local(centre),localDirection=local(d);
    V localShift(0);
    F actual=hi(.00001f,pixel*t);
    F delta=0,along=0,pad=0,blend=0;
    float outer=1.f,inner=0.f;
    if constexpr(moving){
        V speed(view.motion());
        V across=speed-d*dot(d,speed);
        F motion=dot(across,across);
        // Opposed samples around the mid-exposure ray. Fit the opening
        // to the physical shutter and limit the projected travel to avoid
        // evaluating outside the conservative support used by the bins.
        F span2=sq(2.76f*actual);
        // Preserve the second moment of a uniform shutter. At short
        // travel, symmetric two-point Gauss quadrature is exact for
        // cubic variation. The inner node enters continuously as the
        // speed increases, reaching the five-degree rule on long paths.
        // Select it for the whole shoot, never by neighbouring lanes.
        float z=std::max(.0001f,zCamera);
        float pixelSpeed=z*(480.f*view.tanHalf/view.h);
        float squared=dot3(view.motion(),view.motion())/std::max(1.e-12f,pixelSpeed*pixelSpeed);
        float longPath=smooth1((squared-1.f)/(2.89f-1.f));
        inner=(8.f/9.f)*longPath;
        outer=1.f-.5f*inner;
        float offset=longPath==1.f?.387298335f:1.f/std::sqrt(12.f*outer);
        V shift=across*(offset*sqrtF(span2/hi(1.e-12f,sq(F(240.f))*span2+motion)));
        delta=(-b.metric)*dot(shift,axis)*dot(d,axis)*inv;
        offsetRay=shift+d*delta;
        localShift=local(offsetRay);
        F deltaNormal=dot(offsetRay,axis);
        along=dot(centre,offsetRay)+b.metric*dot(centre,axis)*deltaNormal;
        pad=dot(offsetRay,offsetRay)+b.metric*sq(deltaNormal);
        F nearest=lo(dist,dist+pad-2.f*absF(along));
        F entry=t-sqrtF(hi(0,-nearest)*inv)-absF(delta);
        possible=possible&(nearest<0)&(entry<depth*1.e6f)&~foliage::branchLight.closed(entry);
        if(!any(possible))return;
        blend=motion/(motion+sq(actual*172.80f));
    }
    V energy(0);
    foliage::Field::Contribution transfer;
    F optical=0,lead=0;
    for(int step=0;step<(moving?3:1);step++){
        if constexpr(moving)if(step==1&&inner==0.f)continue;
        const float side=float(step-1);
        F mid=t+delta*side;
        F gap=dist+pad*(side*side)+2.f*side*along;
        if constexpr(moving)span=sqrtF(hi(0,-gap)*inv);
        F near=mid-span;
        auto visible=possible&(span>0)&(near>0.f)&(near<depth*1.e6f);
        if(!any(visible))continue;
        V p=localCentre+localShift*side;
        F width=actual;
        F filter=.112f+width*(1.f-0.32700f*blend)*(1.66f*r+.74f*l);
        // One carrier point p describes the whole ray. The atlas at
        // that point stores the chord's directional optical depth and
        // the corresponding projected leaf moments.
        V q=localDirection*(sqrtF(inv)*radius);
        F priorGap=gap+pad2;
        F priorSpan=sqrtF(hi(0.f,-priorGap)*inv);
        F widthNow=width*(1.f-.138f*blend);
        F strength=0;
        bool detailed=false;
        if(pose.tissue){
            // Carry the paired layers to one directional-brick cell
            // before blending in the fitted chord integral.
            strength=smooth(.130f,Sprays::stepSize,widthNow*(.72f*r+.28f*l));
            detailed=any(visible&(strength>0.f));
        }
        // The beam integral is available either directly through
        // sampled blades or as a quadratic fit to the chord. Only
        // footprints crossing between the two need both estimates.
        bool coarse=!detailed||any(visible&(strength<1.f));
        F sharp=0,wide=0,tau=0;
        Sprays::Relief::Beam surface;
        if(detailed){
            surface=pose.tissue->physical(p,q,widthNow*(.72f*r+.28f*l));
            sharp=surface.mass;
        }
        if(!coarse&&!any(visible&(sharp>.001f)))continue;
        if(!detailed&&!any(visible&(priorGap<0.f)))continue;
        Sprays::Cell cells;
        if(coarse){
            cells=Sprays::locate(p);
            auto M=cells.sample(pose.shape->values);
            F normalTerm=M.diag(0)*sq(q.x)+M.diag(7)*sq(q.y)+M.diag(14)*sq(q.z);
            F deltaTerm=M.coeff(21)*q.x*q.y+M.coeff(25)*q.y*q.z+
                        ((M.coeff(29)+4.f)*2.f)*q.x*q.z;
            tau=mask(sat(.5f+(normalTerm+8.f*deltaTerm)*(1.f/128.f)),priorGap<0.f);
            wide=tau*(2.f-tau);
        }
        F cover=sel(strength<1.f,mix(wide,sharp,strength),sharp);
        if(detailed)tau=sel(strength>0.f,1.f-sqrtF(hi(0.f,1.f-cover)),tau);
        F offset=-(1.f/3.f)*tau*(1.f+tau)*cover;
        visible=visible&(cover>.001f);
        if(!any(visible))continue;
        F hit=mid+priorSpan*offset/hi(.001f,cover);
        if(detailed){
            F moment=surface.travel*(sqrtF(inv)*radius);
            F optical=mid+hi(-span,lo(span,moment));
            hit=sel(strength<1.f,mix(hit,optical,strength),optical);
        }
        visible=visible&(hit<depth*1.e6f);
        if(!any(visible))continue;
        width=widthNow;
        F leaf=0,stipple=0;
        if(coarse){
            V point=centre+offsetRay*side-d*(priorSpan*.417f);
            V seed(9.71f*pose.hue,4.521f,19.36f*pose.hue);
            if(any(width<.094f))leaf=smooth(.094f,.019f,width)*noise(point*9.471f+seed);
            if(any(width<.031f))stipple=smooth(.031f,.005f,width)*noise(point*28.62f+seed);
            leaf=leaf*(1.f-strength);stipple=stipple*(1.f-strength);
        }
        F residual=.168f*leaf+.153f*stipple;
        F fringe=width*(r+l)*(.878f*blend);
        F occupied=sat(cover+residual);
        F body=sat(.5f+(cover-.497f+residual)/(.069f+filter*.817f+fringe));
        F amount=mix(occupied,body,.426f*(1.f-strength))*smooth(.001f,.109f,cover);
        F alpha=mask(Sprays::share(amount,b.fade)*pose.volume,visible);
        // Its place and its cover are known. Light it only where the
        // plants in front leave something. A card that shares its cover
        // with its own leaves waits for them, and is lit as before.
        if constexpr(!moving)if(!pose.shoot)alpha=mask(alpha,~foliage::branchLight.closed(hit));
        F grain=residual;
        if(!any(alpha>0.f))continue;
        V normal(0);
        F pigment=0,opening=0;
        if(coarse){
            auto ink=cells.sample(pose.shape->directions);
            normal=ink.blades();
            pigment=ink.tissue(26);
            opening=(ink.value(0)+128.f)*(1.f/255.f);
        }
        F twig=0.f;
        if(detailed){
            // The projected pole already faces the eye on each
            // principal section. Remove shear from the branch stretch.
            V pole=surface.pole;
            float correction=radius*pose.rise/height;
            pole.y=pole.y*correction;
            F scale=sqrtF(hi(1.f,dot(pole,pole)));
            pole=pole*(1.f/scale);
            normal=sel(strength<1.f,mix(normal,pole,strength),pole);
            pigment=sel(strength<1.f,mix(pigment,surface.age,strength),surface.age);
            opening=sel(strength<1.f,mix(opening,surface.sky,strength),surface.sky);
            twig=surface.bark*strength;
        }
        F elevation=normal.y;
        V n=east*normal.x+axis*elevation+north*normal.z;
        // Laminae and their sky apertures are in the twig frame.
        // A radial normal would point towards the observer, with
        // repeated bright circles on every branch.
        // The common receiver normalizes the light direction. This
        // damped cosine estimates only the exposed sky between tips.
        F sky=sat(.5f+.337f*dot(n,V(radialUp))/sqrtF(.036f+dot(n,n)));

        F openness=sat(.184f+.163f*sky+.317f*grain+.604f*opening+.109f*pigment);
        F scatter=sat(.246f+.194f*sky+.337f*pose.hue+.411f*pigment+.241f*leaf+.277f*stipple);
        V tissue=V(pose.tint)+V(pose.response)*(scatter-.5f);
        if(detailed){
            V pigment=foliage::saturate(tissue);
            tissue=tissue+pigment*(V(1)-pigment)*V(pose.tissue->margin)*strength;
        }
        V paint=dryLeaves(tissue,b.drought);
        F thin=strength*surface.single;
        F beam=openness;
        if(detailed){
            // The apical chart looks down several layers of laminae.
            // A lateral view mostly exposes the first sheet. Interpolate
            // their measured response by occupied area, preserving holes
            // and the independent response of bark and coarse shoots.
            F cap=surface.axial;
            F slope=openness+(1.f-openness)*(1.f-.747f*cap);
            F gap=openness*(1.f-.156f*cap);
            F visible=strength*(1.f-surface.bark);
            openness=mix(openness,gap,visible);
            beam=mix(beam,slope,visible);
            // Field::shade can see a second opening behind a single
            // blade. Its transmitted beam cannot exceed the source.
            beam=lo(beam,1.f/(1.f+thin*(1.f-openness*pose.open)));
        }
        const metropolis::LampWanted lampsFor_(alpha>0.f,8);V radiance;
        auto source=collector.lookup(pose.emitter);
        if(!detailed)radiance=foliage::flux.shade<4>(paint,n,-d,d*hit,openness*pose.open,.49f,openness*pose.beam,0.f,nullptr,0.f,nullptr,source,openness*pose.red);
        else radiance=foliage::flux.shade<6>(paint,n,-d,d*hit,openness*pose.open,.49f+.166f*strength,
                                             beam*pose.beam,thin,nullptr,twig,nullptr,source,beam*pose.red);
        if constexpr(!moving){
            if(foliage::branchLight.active){
                if(pose.shoot)foliage::branchLight.project(&shoots[pose.shoot-1],radiance,alpha,hit);
                else foliage::branchLight.emit(radiance,alpha,hit,depth);
            }
            else{
                color=foliage::flux.composite(color,radiance,alpha,hit);
                depth=sel(alpha>.48f+.52f*(1.f-smooth1((pose.volume-.91f)/.09f)),hit*1.e-6f,depth);
            }
            return;
        }
        float weight=side==0.f?inner:outer;
        energy=energy+((foliage::branchLight.active?radiance:radiance-color*color)*(alpha*weight));
        transfer.sum(foliage::flux.sample,alpha*weight);
        optical=optical+alpha*weight;
        lead=lead+hit*alpha*weight;
    }
    if constexpr(!moving)return;
    transfer.scale(1.f/hi(.000001f,optical));
    foliage::flux.sample=transfer;
    if(foliage::branchLight.active){
        F hit=lead/hi(.001f,optical);
        V mean=energy*(1.f/hi(.000001f,optical));
        if(pose.shoot)foliage::branchLight.project(&shoots[pose.shoot-1],mean,sat(optical*.5f),hit);
        else foliage::branchLight.emit(mean,sat(optical*.5f),hit,depth);
        return;
    }
    foliage::flux.mark(sat(optical*.5f),lead/hi(.001f,optical));
    V sum=color*color+energy*.5f;
    color=sel(optical>0,V(sqrtF(hi(0,sum.x)),sqrtF(hi(0,sum.y)),sqrtF(hi(0,sum.z))),color);
    depth=sel(optical>.96f+1.04f*(1.f-smooth1((pose.volume-.91f)/.09f)),(lead/hi(.001f,optical))*1.e-6f,depth);
}
template<class Mask> inline void leafy(const Blade& b,V d,F pixel,V& color,F& depth,F t,F dist,F inv,Mask possible,V centre)const{
    const auto v=view.motion();
    // Below 0.107 pixel of travel the single centre ray already
    // spans the shutter. A per-shape bound keeps tile widths identical.
    float limit=51.3600f*view.tanHalf/view.h;
    Vec p=focus.active()?step(b.center,focus.forward,b.plane):b.center;
    if(dot3(v,v)>dot3(p,p)*limit*limit)sampleSpray<true>(b,d,pixel,color,depth,t,dist,inv,possible,centre,dot3(p,view.forward));
    else sampleSpray<false>(b,d,pixel,color,depth,t,dist,inv,possible,centre);
}
