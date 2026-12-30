#pragma once
// Refracted contacts with intertidal plant canopies. Included in littoral.
// The mineral lattice stays fixed in three dimensions. Project
// each sampled holdfast into the sand tangent and tilt the blade plane
// about that foot under the same harmonics as the overlying water.
struct Fronds {
    struct Grain {
        F cracks,pore,spine;
        static inline F pass(const Frame& f,int index,F aperture){
            return smooth(.85f,.18f,f.layers[index].scale*aperture);
        }
        // Bare pigment and growing tissue sample the same three
        // mechanical strata. Separate their apertures from their phase.
        inline F tint(const Frame& f,V p,F span){
            F a=froth(f,11,p,span);
            cracks=froth(f,12,p,0.f);
            pore=froth(f,13,p,0.f);
            F gate=pass(f,14,span);
            // The moving plant footprint is no smaller than span.
            spine=any(gate>0.f)?froth(f,14,p,0.f):F(0);
            return .54f*a+.45f*(cracks*pass(f,12,span))
                 +.22f*(pore*pass(f,13,span))+.13f*(spine*gate);
        }
    };
    struct Growth {
        F coverage,colour,tip,rib;
    };
    // Intersection length of a finite ribbon and the projected pixel.
    // Once the ribbon is narrower, its integral decays as width/pixel.
    static inline F band(F x,F radius,F half){
        return sat((lo(half,x+radius)-hi(0.f-half,x-radius))*(.5f/half));
    }
    // A fan bifurcates four times. Folding the distance at each shared
    // vertex preserves a single continuous stem between the forks.
    static inline Growth polyps(F x,F y,F sway,F half,F high,F form,F age){
        // The highest possible tip of a fan is .921+.173+.23² /
        // (4*.766). For a blade it is .929+.199+.351² / (4*1.11).
        // Guard those bounds plus the projected detector support.
        if(!any((y>-1.01f*high)&(y<1.17f+1.01f*high)))return {0,0,0,0};
        F t=sat(y);
        F split=.112f+.049f*age;
        F shoulder=.337f+.073f*form;
        F fork=.499f-.097f*age;
        F bend=x-sq(t)*sway+.129f*form*t*(1.f-t);
        F a=absF(bend)-(.485f+.181f*form)*hi(0,y-split);
        F b=absF(a)-(.329f+.121f*age+.107f*bend)*hi(0,y-shoulder);
        F c=absF(b)-(.227f-.112f*form)*hi(0,y-fork-.071f*bend);
        F f=absF(c)-(.181f-.095f*age)*hi(0,y-.639f-.093f*form);
        F stipe=smooth(.3f,.6f,t);
        F radius=(.046f-.029f*t)*(.974f+.18f*age);
        F joint=absF(frac(9.f*t+.41f*age+.736f*x)-.5f);
        F coral=smooth(.38f,.06f,joint)*smooth(.124f,.043f,high)*stipe;
        radius=radius*(1.f+.77f*coral);
        F strut=band(f,radius,half);
        F dome=.921f+.173f*age-.766f*sq(bend)+.23f*form*bend-.131f*joint;
        F crop=sat(.5f+.5f*y/high)*sat(.5f+.5f*(dome-y)/high);
        F family=smooth(.43f,.74f,t);
        F lip=smooth(.124f,.023f,dome-y);
        F junction=smooth(.11f,.014f,lo(absF(y-fork),absF(y-shoulder)));
        return {crop*strut,sat(.16f+.64f*t+.14f*form+.18f*junction),
                hi(lip*(.71f+.29f*family),coral),sat(1.f-absF(f)/(half+radius))};
    }
    static inline Growth grass(F x,F y,F sway,F half,F high,F form,F age){
        if(!any((y>-1.01f*high)&(y<1.17f+1.01f*high)))return {0,0,0,0};
        F t=sat(y);
        F bend=x-sq(t)*sway+.129f*form*t*(1.f-t);
        // A reeved cluster of ribbons. Outside blades bend down and
        // narrow at the tip, leaving a separate central spear.
        F spread=(.228f+.116f*form)*t+(.237f+.215f*age)*sq(t);
        bend=bend+spread*.429f*age;
        F curve=absF(bend);
        F radius=(.083f+.031f*form)*(1.f-.84f*sq(t));
        F blade=band(curve-spread,radius,half);
        F upper=band(curve-.47f*spread,.731f*radius,half);
        F lower=band(curve-1.91f*spread,.88f*radius,half);
        F spine=band(bend,.71f*radius,half);
        F dome=.929f+.199f*form+.351f*age*bend-1.11f*sq(bend);
        F axis=lo(absF(curve-spread),lo(curve,absF(curve-1.91f*spread)));
        F crop=sat(.5f+.5f*y/high)*sat(.5f+.5f*(dome-y)/high);
        F frond=blade+(1.f-blade)*lower;
        F cover=spine+(1.f-spine)*(frond+(1.f-frond)*upper);
        return {crop*cover,sat(.247f+.49f*t+.22f*age+.17f*spine),
                smooth(.18f,.05f,dome-y),sat(1.f-axis/(radius+half))};
    }
    static inline void see(const Frame& f,const Surface& s,V p,V up,V ray,
            F width,F depth,F marine,F grasses,F fans,V& patch,F& height,V incident,
            F temperature,F bars,F localBed,F mineral,const Grain* grain){
        F detail=smooth(.092f,.027f,width);
        F view=hi(.284f,-dot(ray,up));
        V sweep=footprintTravel(f,incident,up,hi(.16f,-dot(incident,up)),s.lake);
        F motion=len(sweep);
        detail=detail*smooth(.19f,.065f,motion);
        F presence=detail*marine;
        if(!any((presence>0.f)&((grasses+fans)>0.f)))return;
        const auto& cell=f.layers[12];
        const auto& start=f.grainOrigin[1];
        V a(cell.axisU),b(cell.axisV),c(cell.axisW);
        auto local=[&](V d){
            return V(dot(a,d),dot(b,d),dot(c,d))*cell.wavelengthMeters;
        };
        V tangent=ray*(1.f/view)+up;
        // Relief and waves use the reference sphere, whereas the
        // mineral lattice starts at the physical surface under the
        // eye. Lift by the tide datum before descending to the root.
        V foot=p*(1.f+7790.f/f.r)+V(f.up)*f.low-up*depth;
        V n=local(up),step=local(tangent),travel=local(sweep);
        V normal=V(seaModes[0].axis);
        // Trace the incident star from the receptor. The ray from the
        // stellar disc is narrowed at the air-water boundary by Snell's law.
        V star=key();
        F mu=sat(dot(star,up));
        V lightPath=local((up*mu-star)*(.75f/sqrtF(.4375f+.5625f*sq(mu))));
        F solar=mu/(.52f+.48f*mu);
        F flex=(.149f*sinus(phase(f,0,p))+.081f*sinus(phase(f,2,p)))/(1.f+.217f*depth);
        V moving=s.stream-up*dot(up,s.stream);
        V charge=local(moving*(1.f/sqrtF(.3f+dot(moving,moving))));
        V axis=local(normal);
        V anchorBody=V(dot(a,foot)+start.x,dot(b,foot)+start.y,dot(c,foot)+start.z);
        // Roots follow the same channel and carbonate deposits as the
        // broad material. The smaller constrained displacement lets
        // neighbouring clumps explore gaps while retaining their IDs.
        F crack=grain?grain->cracks:froth(f,12,p,0.f);
        F pocket=grain?grain->pore:froth(f,13,p,0.f);
        F bank=.047f*crack+.028f*localBed;
        V offset(.038f*localBed+.018f*pocket,bank,.029f*bars-.031f*crack);
        anchorBody=anchorBody+offset;
        const F old=height;
        F visible=detail*marine;
        F canopy=grasses+fans;
        F mat=visible*canopy;
        F brood=sat(.56f+.43f*temperature+.31f*bars-.37f*localBed);
        // Long-runners lie beneath the taller stems. Sand and gravel
        // lodged between internodes break up the surface. The two
        // fields are sampled at the bed even along a translated ray.
        F pitch=sqrtF(sq(width)+.62f*sq(motion));
        F spine=grain?grain->spine*Grain::pass(f,14,pitch):froth(f,14,p,pitch);
        F grit=froth(f,15,p,pitch);
        F crumbs=.52f*spine+.37f*grit;
        F relief=absF(pocket+.42f*spine-.23f*crack);
        F lace=smooth(.188f,.011f,relief)*smooth(.076f,.014f,pitch);
        F seam=lace*(.47f+.23f*crumbs);
        F high=smooth(.049f,.006f,pitch);
        F shade=1.f+mat*(.733f*crumbs+.126f*crack+(seam-.094f)*high);
        patch=patch*hi(.51f,shade);
        F pearl=smooth(.36f,.81f,grit+.29f*spine+.19f*crack)*high*mat;
        patch=mix(patch,V(.502f,.452f,.202f),pearl*(.062f+.193f*mineral));
        // A low mat of small rosettes supports runners in the meadow and
        // filter-feeding cups on exposed stone. The rim is evaluated in
        // the same receptor plane as its aperture, accounting for an
        // obliquely viewed mouth and the shadowed interior.
        const float repeat=7.f;
        V stand=anchorBody*repeat+V(.491f,.718f,.229f);
        V cellId(floorF(stand.x),floorF(stand.y),floorF(stand.z));
        V delta=stand-cellId-V(.5f);
        F fade=smooth(.5f,.345f,hi(absF(delta.x),hi(absF(delta.y),absF(delta.z))));
        F radius=pitch*(.5f*7.f/cell.wavelengthMeters);
        F young=mat*fade*smooth(.384f,.086f,radius);
        if(any(young>0.f)){
            I id=addi(addi(muli(toI(cellId.x),pitchX),muli(toI(cellId.y),pitchY)),
                      addi(muli(toI(cellId.z),pitchZ),ivec(int32_t(uint32_t(start.salt)*7u+0x9a43cb81u))));
            F p0=corner(id),p1=corner(addi(id,ivec(0x79149435)));
            F p2=corner(addi(id,ivec(0x08959cb3)));
            V arm=V(p0,p1,p2);
            arm=arm-n*dot(n,arm);
            F length=len(arm);
            V head=arm*(1.f/hi(.08f,length)),side=cross(n,head);
            F u=dot(delta,head)-.18f*p0,v=dot(delta,side)-.14f*p2;
            F group=smooth(.04f,.447f,brood+.39f*crack+.313f*p1-.257f*spine);
            F size=.193f+.124f*group+.031f*p2;
            V projected=head*u+side*v;
            F d=sqrtF(hi(.00001f,sq(u)+sq(v)));
            F border=hi(.014f,radius);
            F mass=young*smooth(.11f,.32f,length);
            F current=dot(projected,charge)+.584f*dot(projected,axis);
            F flank=u+.047f*pocket-.082f*crack;
            F tooth=frac(3.21f*flank+.281f*p0+.137f*spine+.037f*grit)-.5f;
            F vein=band(tooth,.073f,3.21f*border);
            F burn=smooth(.345f,.089f,radius)*(.52f+.48f*group);
            F ao=sat(1.f-sq(d/(size+border+.107f)));
            patch=patch*(1.f-.277f*mass*ao);
            if(any((fans>0.f)&(mass>0.f))){
                // A plate is lobed at its exposed side. The receding
                // edge shades its rock, the advancing lip catches light,
                // and only the mature, sheltered portions carry cups.
                F lobe=absF(u+.127f*v)-.29f*size;
                F change=spine*.084f+grit*.038f+.066f*p1-.14f*current;
                F gap=sqrtF(hi(.00001f,sq(lobe)+sq(v*(.81f+.38f*p0))))-size+change;
                F extent=sat(.5f-gap/(2.f*border));
                F lip=band(gap+.017f,.034f,border);
                F lid=smooth(.19f,.44f,p2+.542f*crack-.33f*pocket);
                F skin=smooth(.47f,.027f,gap);
                F growth=mass*skin*sat(2.94f*fans);
                F hole=sqrtF(hi(.00001f,sq(u*1.317f)+sq(v-.316f*u)));
                F cup=band(hole,.253f*size,border)*lid;
                F rim=band(hole-.289f*size,.081f*size,border)*lid;
                F facing=sat(.56f-.68f*dot(projected,lightPath)/hi(.07f,d));
                F back=(.584f+.479f*facing+.273f*crumbs);
                V shell=mix(V(.336f,.146f,.128f),V(.872f,.693f,.372f),sat(.371f+.412f*p0+.113f*brood));
                F shine=.73f+.352f*lip+.187f*vein+.184f*rim-.487f*cup;
                V pigment=shell*(shine*back);
                F enamel=sat(.39f+.32f*lip+.33f*cup+.16f*rim);
                F env=growth*extent*enamel;
                patch=mix(patch,pigment*pigment,env);
                patch=patch*(1.f+growth*burn*(.114f+.34f*(lip-.17f)+.436f*(vein-.12f)));
                height=mix(height,lo(size*(cell.wavelengthMeters/7.f)+.671f*old,depth),env);
            }
            if(any((grasses>0.f)&(mass>0.f))){
                // Rotate each succeeding pair of leaves towards the next
                // rhizome. Folding the axis joins the lanceolate blades
                // at the central sheaf. A darker rib follows their length.
                F x=absF(u)+(.31f*p0+.227f)*v-.16f*current;
                F y=absF(v+.249f*current-.047f*crumbs);
                F arc=hi(.08f,.36f+.249f*p1);
                F stem=lo(absF(x-arc*y),lo(absF(y-(.694f+.131f*p2)*x),absF(x+y*.16f)));
                F radius=.022f+.031f*sat(1.f-sq(d/(size+.081f)));
                F edge=band(stem,radius,border);
                F finish=band(d,size+(.092f+.071f*p1)*x,border);
                F light=sat(.654f+.293f*p2-dot(projected,lightPath)*1.13f-.197f*ao);
                V dye=mix(V(.102f,.136f,.063f),V(.479f,.568f,.278f),light);
                F rib=band(stem,.012f,border);
                V blades=dye*(.832f+.127f*crumbs+.366f*rib);
                F meadow=mass*sat(1.71f*grasses);
                F line=.779f*meadow*edge*finish;
                patch=patch*(1.f+meadow*burn*(.24f*(vein-.136f)+.094f));
                patch=mix(patch,blades*blades,line);
            }
        }
        auto scatter=[&](int runs,float offset,int code,bool tree){
            F density=tree?fans:grasses;
            if(!any((density>0.f)&(presence>0.f)))return;
            float period=cell.wavelengthMeters/float(runs);
            float focus=.194f*period;
            V spot=anchorBody*float(runs)-step*.194f;
            F fx=spot.x,fy=spot.y,fz=spot.z;
            F x=fx+offset,y=fy+offset,z=fz+offset;
            F i=floorF(x),j=floorF(y),k=floorF(z);
            V q(x-i-.5f,y-j-.5f,z-k-.5f);
            F edge=smooth(.4999f,.364f,hi(absF(q.x),hi(absF(q.y),absF(q.z))));
            F occupy=smooth(-.37f,.091f,(tree?.417f:.433f)+.611f*density-.23f*crack+.41f*pocket);
            F occupied=presence*edge*sat((tree?2.54f:1.79f)*density)*occupy;
            if(!any(occupied>0.f))return;
            I address=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),
                       addi(muli(toI(k),pitchZ),ivec(int32_t(uint32_t(start.salt)*uint32_t(runs)+uint32_t(code)))));
            F w=corner(address),u=corner(addi(address,ivec(0x35bb1a43)));
            F v=corner(addi(address,ivec(0x67d83c9f)));
            F form=corner(addi(address,ivec(0x35615cf7)));
            F age=corner(addi(address,ivec(0x10f22747)));
            F heightSeed=corner(addi(address,ivec(0x28272f93)));
            V h=V(u,v,w)+charge*.62f+axis*(tree?.33f:.16f);
            h=h-n*dot(h,n);
            F power=dot(h,h);
            h=h*(1.f/sqrtF(hi(.003f,power)));
            V e=cross(n,h);
            F push=dot(axis,h)*flex+.27f*dot(charge,h);
            F down=(tree?.402f:.562f)+.381f*age+push*(tree?.326f:1.178f);
            V anchor=(q-h*(.147f*form)-e*(.143f*heightSeed))*period+step*focus;
            F ah=dot(anchor,h),ae=dot(anchor,e);
            F slope=dot(step,h)+down;
            F den=hi(.039f,absF(slope));
            // Branches and blades rooted around the same stand compete
            // for space. The older plants reach above the understory.
            F size=period*(tree?.614f+.293f*heightSeed:.873f+.357f*heightSeed);
            F inv=1.f/size;
            F y0=ah*inv*sel(slope<0.f,F(-1),F(1))/den;
            F x0=ae*inv-dot(step,e)*y0;
            F sway=flex*dot(axis,e)+.18f*dot(charge,e)+.23f*form;
            F radius=hi(.001f,width)*(.51f*inv);
            F rate=dot(step,e)+2.f*sat(y0)*sway;
            F axial=dot(travel,h)*sel(slope<0.f,F(-1),F(1))/den;
            F skew=dot(travel,e)-rate*axial;
            F high=sqrtF(sq(radius/den)+sq(.51f*inv*axial));
            F half=sqrtF(sq(radius)+sq(radius*rate/den)+sq(.51f*inv*skew)+.182f*sq(high));
            auto sample=tree?polyps(x0,y0,sway,half,high,form,age)
                            :grass(x0,y0,sway,half,high,form,age);
            F contact=occupied*smooth(.003f,.029f,power);
            F live=contact*sample.coverage*smooth(.041f,.163f,absF(slope));
            // Project the shadow of this same thallus back over the
            // holdfast, including the spread of the stellar light
            // under the moving lens. The root occludes diffuse light.
            F root=sat(1.f-(sq(ah*4.38f)+sq(ae*3.94f))*sq(inv));
            F shade=.38f*root;
            if(any((contact>0.f)&(solar>0.f))){
                F oblique=dot(lightPath,h)+down;
                F breadth=hi(.104f,absF(oblique));
                F level=(ah*inv*sel(oblique<0.f,F(-1),F(1)))/breadth;
                F side=ae*inv-dot(lightPath,e)*level;
                F spread=.057f+radius+.032f*sat(level);
                auto leaf=tree?polyps(side,level,sway,spread,spread/breadth,form,age)
                              :grass(side,level,sway,spread,spread/breadth,form,age);
                shade=shade+(.76f-.62f*shade)*leaf.coverage*solar*smooth(.09f,.32f,absF(oblique));
            }
            F rib=(sample.rib-.49f)*smooth(.206f,.037f,half);
            F light=.787f+.253f*sample.colour+.095f*sample.tip+.536f*rib+.171f*spine;
            V stem=tree?V(.412f,.188f,.152f):V(.108f,.178f,.085f);
            V leaf=tree?mix(V(.542f,.219f,.125f),V(.879f,.732f,.577f),sat(.287f+.47f*v+.39f*brood))
                       :mix(V(.139f,.342f,.206f),V(.473f,.605f,.241f),sat(.52f+.42f*w-.241f*brood));
            V tissue=mix(stem,leaf,sample.colour)*light;
            tissue=tissue+V(.119f,.137f,.103f)*sample.tip;
            // Blend in power space. The bulk return already includes
            // the mean loss through foliage, so centre direct shadows.
            patch=mix(patch*(1.f+occupied*.092f-contact*shade),tissue*tissue,live);
            height=mix(height,lo(size*sat(y0)+.34f*old,depth),live);
        };
        scatter(3,.397f,0x71dc1715,false);
        scatter(2,.973f,0x45b14fc3,true);
    }
};
