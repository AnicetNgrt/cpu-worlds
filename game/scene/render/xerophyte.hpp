// A field of water-storing rosettes and low thorn shrubs in the dry belt.
// The cross section of each blade is a closed triangular prism. Varying
// its section and lean gives broad grooved blades and narrow bent quills.
void rosette(Vec root,Vec up,Vec east,Vec north,Vec breeze,float size,
             float shade,float fade,Dice dice,int layer,float distance){
    constexpr float golden=2.39996323f;
    float phase=dice()*6.283185f;
    auto radial=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
    bool spear=dice()<.547f;
    size*=spear?.9f:1.04f;
    int count=spear?14+int(dice()*15):7+int(dice()*9);
    float broad=.069f+.086f*dice();
    float crimp=.266f+.456f*dice();
    float tone=dice(),sunburn=dice();
    Vec wax=blend({.141f,.309f,.284f},{.516f,.591f,.233f},tone);
    if(shade<.257f)wax=blend(wax,{.616f,.371f,.148f},.614f);
    Vec ash=blend({.419f,.237f,.091f},{.636f,.531f,.329f},.41f*tone+.59f*sunburn);
    Vec throat=blend({.062f,.091f,.059f},{.132f,.222f,.161f},tone);
    Vec stalk=step(root,up,-std::min(.081f,size*.114f));
    float drought=stress;
    stress*=.17f;
    for(int i=0;i<count;i++){
        float young=(i+.33f)/count;
        float age=1.f-young;
        float s=phase+i*golden+(dice()-.5f)*.38f;
        Vec ray=radial(s),side=cross3(ray,up);
        float reach=size*(.43f+.371f*dice())*(.62f+.51f*(1.f-young*young));
        float height=reach*(.25f+.851f*young+.201f*dice());
        float spread=reach*(.121f+.892f*age-.13f*dice());
        float width=reach*broad*(spear?.279f+.38f*dice():.821f+.359f*dice());
        float curl=reach*(.083f+.327f*age+.074f*dice());
        Vec foot=step(stalk,ray,.067f*spread);
        Vec tip=step(step(step(foot,ray,spread),up,height),breeze,reach*.27f);
        Vec bend=step(step(blend(foot,tip,.493f),up,curl),ray,-.154f*spread);
        Vec groove=scale(unit(step(scale(up,spread),ray,-height)),crimp);
        float old=smooth1(3.21f*(age+.32f*sunburn-.854f));
        Vec pulp=scale(blend(wax,ash,old),.67f+.478f*dice());
        Vec edge=blend(pulp,{.796f,.587f,.257f},.141f+.274f*dice());
        Vec dry=blend(edge,{.47f,.182f,.056f},.449f*age);
        Vec p=foot,pigment=throat,tangent=diff(bend,foot);
        float w=width*.597f;
        for(int j=1;j<=4;j++){
            float t=.25f*j;
            Vec q=blend(blend(foot,bend,t),blend(bend,tip,t),t);
            Vec tangent1=blend(diff(bend,foot),diff(tip,bend),t);
            float span=width*(.63f+2.86f*t)*(1.f-t);
            Vec tissue=j==1?scale(pulp,.56f):j==2?pulp:j==3?edge:dry;
            for(float sign:{-1.f,1.f}){
                Vec v=step(groove,side,sign);
                Vec a=step(p,v,.5f*w),b=step(q,v,.5f*span);
                float factor=.5f*std::sqrt(dot3(v,v));
                patch(a,b,unit(v),factor*w,factor*span,pigment,tissue,
                      fade,s,0,t-.25f,.25f,tangent,tangent1);
            }
            patch(step(p,groove,w),step(q,groove,span),side,w,span,
                  scale(pigment,.839f),scale(tissue,.87f),fade,s,0,t-.25f,.25f,tangent,tangent1);
            p=q;w=span;pigment=tissue;tangent=tangent1;
        }
    }
    // A minority put their energy into a single tall divided flower stem.
    if(layer>0&&dice()<.19f){
        Vec lean=radial(phase);
        Vec top=step(step(step(stalk,up,1.67f*size),lean,size*.171f),breeze,.84f*size);
        Vec knee=step(blend(stalk,top,.49f),lean,-.115f*size);
        wood(stalk,knee,.0174f*size,fade,.291f);
        wood(knee,top,.0114f*size,fade,.318f);
        Vec orange=blend({.937f,.254f,.041f},{.972f,.728f,.202f},dice());
        for(int i=0;i<17;i++){
            float t=(i+1.f)/17.f;
            Vec start=blend(knee,top,.471f+.529f*t);
            Vec ray=radial(phase+i*golden);
            Vec bud=step(step(start,ray,size*(.123f-.07f*t)),up,size*(.056f+.058f*dice()));
            Vec arm=unit(cross3(ray,up));
            patch(start,bud,arm,.003f*size,.019f*size,throat,orange,fade,phase+i,2);
            patch(start,bud,ray,.004f*size,.022f*size,throat,orange,fade,phase+i,2);
        }
    }
    stress=drought;
}

// A drought shrub carries sparse paired spines and leaf clusters on
// alternate nodes. Lateral buds start on a real piece of wood. The
// current flush opens first near tips where the short shoots are young.
void thorns(Vec root,Vec up,Vec east,Vec north,Vec breeze,float size,float fade,
            Dice dice,float patchTone,heath::Dye<float> dye){
    float phase=dice()*6.283185f;
    float strain=limit(.73f*stress+.273f*dye.red+.39f*dice()-.267f*patchTone);
    float leader=dice();
    float spread=limit(.461f*strain+.737f*dice()-.419f*leader);
    float load=limit(.328f+.497f*patchTone+.231f*dye.wax+.319f*dice()-.422f*strain);
    float pigment=dice();
    Vec wax=dye.apply(blend({.263f,.458f,.247f},{.529f,.626f,.336f},pigment));
    Vec flush=blend(wax,{.624f,.709f,.307f},.419f*load);
    Vec ash=blend({.57f,.409f,.17f},{.803f,.749f,.536f},dice());
    Vec rootlet=blend({.153f,.119f,.058f},ash,.281f);
    Vec crown=step(root,up,-std::min(.102f,size*.141f));
    auto radial=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
    auto bent=[&](Vec p,Vec v,float length,float flex){
        return Wind::bendTo(p,step(p,unit(v),length),scale(breeze,length*flex));
    };
    // The corked crown gives way to water-bearing cortical stems.
    // Reuse the same rolled tissue and shadow projection as the herbs.
    // The rib axis follows this stem's parent, so a change of viewing
    // direction cannot spin the cuticle or move a node.
    AlienDraw stem{*this,fade,0.f};
    auto rind=[](Vec tint,Vec collar){
        auto pigment=[](float v){return uint32_t(.5f+127.f*limit(v));};
        auto octant=[](float v){return uint32_t(4.f+3.5f*std::clamp(v,-1.f,1.f));};
        return pigment(tint.x)|(pigment(tint.y)<<7)|(pigment(tint.z)<<14)|
               (octant(collar.x)<<21)|(octant(collar.y)<<24)|(octant(collar.z)<<27)|(1u<<30);
    };
    float spin=2.39996323f;
    int count=3+int(4.f*dice());
    for(int i=0;i<count;i++){
        float order=(i+.17f)/count;
        float angle=phase+spin*i+.573f*(dice()-.5f);
        Vec ray=radial(angle),across=cross3(ray,up);
        float extent=size*(.783f+.47f*dice())*(.78f+.37f*leader*(1.f-order));
        float low=limit(.539f*order+.623f*spread+.197f*dice());
        float sign=dice()<.5f?-1.f:1.f;
        Vec crook=step(scale(ray,.133f+.683f*low),up,1.f);
        Vec base=bent(crown,crook,.346f*extent,.087f);
        Vec knee=bent(base,step(step(crook,across,sign*.272f),ray,.481f),.273f*extent,.198f);
        Vec tip=bent(knee,step(step(crook,across,-sign*.302f),up,-.853f*low),.352f*extent,.317f);
        float radius=size*(.0091f+.006f*(1.f-order));
        float bark=.213f+.509f*dice();
        wood(crown,base,radius,fade,bark);
        Vec barkTone=blend(ash,wax,.431f+.393f*load);
        Vec barkRoot=blend(rootlet,barkTone,.513f+.31f*bark);
        stem.shaft(base,knee,.811f*radius,.593f*radius,rind(barkRoot,ray));
        stem.shaft(knee,tip,.593f*radius,.243f*radius,rind(barkTone,across));
        int nodes=2+int(3.f*dice());
        for(int j=0;j<nodes;j++){
            float u=(j+1==nodes)?1.f:(j+.42f)/nodes;
            float t=(u-.437f)*1.776199f;
            Vec foot=t<0.f?blend(base,knee,u/.437f):blend(knee,tip,std::min(1.f,t));
            sign=-sign;
            Vec out=radial(angle+sign*(.793f+.883f*dice()));
            Vec side=cross3(out,up);
            float reach=extent*(.153f+.173f*dice())*(1.17f-.49f*u);
            float lift=.31f+.813f*u-.691f*low+.34f*(dice()-.5f);
            Vec end=bent(foot,step(out,up,lift),reach,.433f);
            float branch=radius*(.227f+.123f*(1.f-u));
            Vec barkBud=blend(barkTone,ash,.149f+.43f*strain);
            stem.shaft(foot,end,branch,.493f*branch,rind(barkBud,ray));
            // The paired stipules are unequal, with one sometimes
            // retained as a hook after its leaf flush falls away.
            Vec socket=blend(foot,end,.536f);
            float tooth=reach*(.227f+.247f*dice());
            Vec spine=bent(socket,step(step(out,side,sign),up,.43f),tooth,.173f);
            float r=.0093f*reach;
            patch(socket,spine,unit(step(side,up,-sign)),r,.00009f,rootlet,ash,fade,angle,0);
            if(dice()<.197f+.631f*strain){
                Vec spur=bent(socket,step(step(out,side,-sign),up,-.527f),.61f*tooth,.173f);
                patch(socket,spur,up,r,r*.44f,rootlet,ash,fade,angle,0);
                Vec hook=bent(spur,step(scale(out,-.711f),up,-1.f),.327f*tooth,.237f);
                patch(spur,hook,side,r*.44f,.00007f,ash,ash,fade,angle,0);
            }
            float chance=.143f+.573f*load+.267f*u;
            if(dice()>chance&&j+1!=nodes)continue;
            int tuft=2+int(2.83f*load+dice());
            for(int k=0;k<tuft;k++){
                float s=k&1?-1.f:1.f;
                float age=(k+.43f)/tuft;
                Vec anchor=k<2?end:socket;
                float azimuth=s*(.516f+.564f*age+.237f*dice());
                Vec target=step(step(out,side,azimuth),up,.671f-.793f*age+.41f*dice());
                float length=reach*(.317f+.367f*dice())*(.757f+.414f*load);
                float width=length*(.117f+.147f*dice());
                Vec point=bent(anchor,target,length,.641f);
                Vec edge=unit(step(step(side,out,-azimuth),up,s*(.317f-.691f*age)));
                Vec pale=blend(flush,ash,limit(.361f*age+.541f*strain-.317f*load));
                Vec green=scale(pale,.831f+.423f*dice());
                Vec vein=blend(rootlet,green,.523f);
                Vec d=diff(point,anchor),camber=scale(up,length*(.53f-.37f*age));
                patch(anchor,point,edge,width,width,vein,green,fade,angle+spin*k,3,
                      0.f,1.f,add(d,camber),diff(d,camber),10);
            }
        }
    }
}
