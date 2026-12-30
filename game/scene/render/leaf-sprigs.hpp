// The last branchlet in every spray belongs to the same three-dimensional
// skeleton at all scales. The field stores its tip locations. The close
// view visits those tips to grow woody side shoots and individual leaves.
IN_GARDEN void spraysNear(Vec center,Vec axis,float radius,float height,float fade,
                float tint,int species,uint32_t code,Vec bearing,float skin,float shaft=0.f,float projected=0.f)
#ifdef PART_GARDEN
{
    if(fade<.001f||(skin>=12.8f&&projected<=.001f))return;
    auto pose=inBranch(axis,tint,species,code,bearing);
    const auto& skeleton=pose.shape->skeleton;
    Vec a=scale(pose.east,radius),b=scale(pose.north,radius),c=scale(axis,height);
    auto transform=[&](Vec p){return step(step(scale(a,p.x),b,p.z),c,p.y);};
    const auto& habit=Sprays::shape[species];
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
    pose.tint=Arboretum::tint(pose.tint,tissue[species]);
    Vec base=scale(Arboretum::tint(mature[family],pose.tint),Sprays::packing[species]);
    Vec young=scale(Arboretum::tint(flush[family],pose.tint),Sprays::packing[species]);
    const Vec low{.071f,.129f,.068f};
    float full=smooth1((12.8f-skin)/8.61f)*fade;
    float stemFade=std::max(full,fade*projected);
    if(stemFade<=.001f)return;
    const float conductor=shaft>0.f?shaft:.021f*1.073f*radius;
    const float limb=std::min(1.073f*radius,conductor*(.744f/.012f));
    Vec shafts[6];
    for(int i=0;i<skeleton.leaders;i++){
        Vec p=add(center,transform(skeleton.shaft[i]));
        shafts[i]=p;
        // Preserve the full growth vector for placement. Trim the
        // rendered shaft to the last daughter and meet its calibre.
        Vec joint=blend(center,p,skeleton.lastJoint(i));
        wood(center,joint,conductor,stemFade,tint,.012f*limb/conductor);
    }
    if(full<=.001f)return;
    float near=smooth1((7.3f-skin)/4.3f)*fade;
    // The branch field is laid out in a reference ellipsoid.
    // Reconstruct leaf frames at exactly that aspect ratio, then
    // transform the entire leaf, including its rim, into the living
    // branch frame. Root positions already use that transform.
    // Equivalent ellipses store projected area. Undo the rounded
    // cuticle margin represented by each ellipsoid when unfolding
    // its actual pair of tapered margins. These factors are intrinsic
    // to the eight leaf outlines, independent of distance and weather.
    constexpr float flange[8]={1.102f,1.161f,1.133f,1.147f,1.113f,1.151f,1.038f,1.132f};
    float size=1.073f*radius;
    float aspect=height/(radius*Sprays::Orientation::contour[species].rise);
    float restore=1.f/aspect-1.f;
    float arch=habit.arch;
    const auto& page=Sprays::album(species,int(code&(Sprays::variants-1)));
    int fingers=skeleton.links-2;
    // The full blade, its bent chord and the rim on either side are
    // supported by a ball about the midrib. Rotation at a joint keeps
    // the chord length. Flutter lies in [-1.264,1.264], so sag cannot
    // exceed 1.45 times its rest value. The frame stretches the common
    // leaf and its transverse direction by at most max(1,aspect).
    float stretch=std::max(1.f,aspect);
    float bound=size*habit.length*(stretch*(1.f+habit.halfWidth*flange[species])+1.454f*arch);
    float flank=(view.w+8.f)*view.tanHalf/view.h;
    float cap=std::sqrt(1.f+flank*flank);
    auto absent=[&](Vec p,Vec q,float reach,float scale){
        if(brush.strength>0.f)return false;
        Vec point=focus.camera(blend(p,q,.5f));
        float z=dot3(point,view.forward);
        // Keep the entire footprint at both depth extremes. Include
        // float error in the original eye-relative growth chart.
        float radius=.501f*reach+std::max(.005f*size,bound*scale)+.003f;
        radius+=.000004f*(std::abs(z)+radius);
        if(outside(point,radius))return true;
        return !columnsClipped&&std::abs(dot3(point,view.right))>z*flank+radius*cap;
    };
    for(int i=0;i<skeleton.branches;i++){
        const auto* buds=skeleton.buds+i*skeleton.links;
        Vec collar=blend(center,shafts[skeleton.hub[i]],skeleton.joint[i]);
        Vec joint=add(center,transform(skeleton.knee(i)));
        Vec rest=add(center,transform(buds[1].p));
        Vec side=unit(transform(skeleton.lateral[i]));
        Dice stem{mixBits(code+173671u*uint32_t(i+1))};
        float phase=stem()*6.283185307f;
        float variance=stem();
        Vec tip=Wind::bendTo(joint,rest,currentWind.tips(focus.camera(rest),phase,radius*.612f));
        Vec bark=scale({.298f,.213f,.131f},.58f+.48f*variance);
        Vec finalNode=blend(joint,tip,skeleton.node(fingers-1));
        float line=full*(1.f-smooth1((7.3f-skin)/4.3f));
        if(line>.001f){
            Vec across=unit(step(side,axis,.383f*(variance-.5f)));
            patch(collar,joint,across,.011f*limb,.007f*limb,scale(bark,.51f),bark,line,phase,0);
            patch(joint,finalNode,across,.007f*limb,.004f*limb,bark,bark,line,phase,0);
        }
        if(near>.001f){
            wood(collar,joint,.012f*limb,near,tint,2.f/3.f);
            wood(joint,finalNode,.008f*limb,near,tint,.6f);
        }
        for(int j=0;j<fingers;j++){
            float weight=full,tissue=full;
            Dice dice{mixBits(stem.h+uint32_t(j)*177331u)};
            Vec origin=blend(joint,tip,skeleton.node(j));
            // Transport each shoot's rest vector to the moving parent.
            // Applying the tip displacement to every daughter would make
            // lower shoots stretch as their origin follows only part of it.
            Vec beam=transform(diff(buds[2+j].p,skeleton.root(i,j)));
            float reach2=dot3(beam,beam);
            if(reach2<.0001f)continue;
            float reach=std::sqrt(reach2);
            float start=phase+j*1.173f;
            float gust=currentWind.flutter(focus.camera(origin),start);
            Vec end=Wind::bendTo(origin,add(origin,beam),scale(side,.144f*reach*gust));
            const auto& fan=page.fans[i][j+1];
            if(absent(origin,end,reach,fan.reach))continue;
            Vec along=scale(diff(end,origin),1.f/reach);
            Vec lateral=cross3(axis,along);
            lateral=dot3(lateral,lateral)>.0001f?unit(lateral):side;
            along=unit(step(along,axis,restore*dot3(along,axis)));
            Vec upper=cross3(along,lateral);
            Vec rim=unit(step(lateral,axis,.37f*(dice()-.5f)));
            float ripeness=.17f+.51f*tint+.25f*variance;
            float gain=.823f+.318f*dice();
            float fresh=(.064f+.462f*dice())*ripeness;
            Vec green=scale(blend(base,young,fresh*(1.f+.893f*fan.age)),gain);
            Vec apicalNode=blend(origin,end,fan.leaves[habit.leaves-1].node);
            patch(origin,apicalNode,rim,.0048f*limb,.0018f*limb,bark,green,weight,start,0);
            for(int k=0;k<habit.leaves;k++){
                const auto& leaf=fan.leaves[k];
                float age=leaf.age,u=leaf.node;
                float orientation=leaf.rake,rise=leaf.rise;
                float length=size*habit.length*leaf.length;
                float width=length*habit.halfWidth*flange[species];
                Vec root=blend(origin,end,u);
                float beat=currentWind.flutter(focus.camera(root),start+age*2.7f);
                Vec v=step(step(step(along,lateral,orientation),upper,rise),axis,-habit.gravity);
                v=dot3(v,v)>.0001f?unit(v):along;
                v=step(v,axis,(aspect-1.f)*dot3(axis,v));
                Vec apex=Wind::bendTo(root,step(root,v,length),scale(axis,.183f*length*beat));
                Vec out=cross3(axis,v);
                out=dot3(out,out)>.0001f?unit(out):side;
                float roll=.297f*beat+leaf.rim;
                Vec normal=unit(step(out,axis,roll*aspect));
                width*=std::sqrt((1.f+roll*roll*aspect*aspect)/(1.f+roll*roll));
                Vec tintA=blend(low,green,.538f+.241f*dice());
                Vec tintB=scale(green,.836f+.33f*dice());
                float pigment=start+age*4.73f;
                if(arch>.0003f){
                    // Sag is fixed at growth, in metres. Only the chord
                    // subdivision uses sensor pitch. Account for the
                    // whole branch chart when this is a distant leaf.
                    Vec chord=diff(apex,root);
                    float sag=arch*length*(.92f+.419f*gust);
                    Vec lift=scale(axis,sag);
                    float z=std::max(.23f,dot3(focus.camera(root),view.forward));
                    float error=focal*std::abs(sag)/z;
                    float coarse=smooth1((error-.417f)/1.07f);
                    float fine=smooth1((error-2.61f)/4.17f);
                    curvedPatch(root,apex,normal,width,width,tintA,tintB,tissue,pigment,
                                3,0,1,step(chord,lift,4.f),step(chord,lift,-4.f),coarse,fine,0.f,species+1);
                }else patch(root,apex,normal,width,width,tintA,tintB,tissue,pigment,3,0,1,{},{},species+1);
            }
        }
    }
}
#else
;
#endif
