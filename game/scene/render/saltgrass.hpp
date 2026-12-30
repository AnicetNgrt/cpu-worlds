// Salt-tolerant coastal grasses and drift ribbons. Roots are fixed to
// the same world data as the wash. Each living shoot has independent
// bend stiffness and old, collapsed blades remain against the ground.
template<class Arch> void saltGrass(Vec root,Vec up,Vec east,Vec north,Vec breeze,
                float size,float zone,float shore,int layer,Dice dice,float distance,float fade,const Arch& arch){
    const float turn=2.39996323f;
    float phase=dice()*6.283185f;
    auto radial=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
    if(shore<0){
        // Stranded kelp, rooted below the damp grains and following a
        // narrow drag mark. Fold the last part back toward the sand.
        Vec edge=radial(phase);
        Vec across=cross3(edge,up);
        Vec wet=blend({.147f,.069f,.027f},{.258f,.313f,.084f},dice());
        float spread=.416f+1.414f*dice();
        int n=3+int(5*dice());
        for(int i=0;i<n;++i){
            float curl=(dice()-.5f)*spread;
            Vec v=unit(step(edge,across,curl));
            Vec side=unit(step(cross3(v,up),up,(dice()-.5f)*1.12f));
            float length=size*(.481f+.514f*dice());
            Vec p=step(step(root,v,.043f*size*dice()),up,-.0052f);
            const float kneeUp=length*(.119f+.094f*dice()),kneeOver=length*(dice()-.5f)*.41f;
            Vec knee=step(step(step(p,v,length*.39f),across,kneeOver),up,kneeUp);
            Vec end=step(step(p,v,length),up,length*(.026f+.094f*dice()));
            float width=length*(.074f+.079f*dice());
            Vec pale=blend(wet,{.681f,.378f,.121f},.47f*dice());
            arch(p,knee,end,side,width,scale(wet,.43f),pale,1);
        }
        return;
    }
    bool pale=dice()<.263f+.189f*shore;
    Vec dry=blend({.631f,.413f,.221f},{.879f,.751f,.452f},dice());
    Vec live=blend({.304f,.386f,.129f},{.473f,.617f,.307f},zone);
    Vec down=blend({.112f,.063f,.032f},{.072f,.127f,.043f},zone);
    Vec mid=blend(live,dry,pale?.536f:.134f);
    Vec direction=radial(phase);
    Vec drift=step(scale(breeze,1.39f),direction,.151f+.308f*dice());
    float shape=.531f+.472f*dice();
    int blades=layer==1?18+int(9*dice()):23+int(12*dice());
    for(int i=0;i<blades;++i){
        Vec along=radial(phase+turn*i+.374f*dice());
        Vec side=unit(step(cross3(along,up),up,(dice()-.5f)*.516f));
        float vigor=dice();
        float length=size*(.387f+.756f*dice());
        float age=.66f*(1.f-vigor)+.32f*dice();
        float open=length*(.151f+.571f*age);
        float upright=length*(1.12f-age*.771f);
        Vec p=step(step(root,up,-.056f*size),along,(.036f+.091f*age)*size);
        Vec rest=step(step(p,up,.683f*upright+.186f*open),along,.33f*open);
        Vec aim=step(step(p,up,upright*(.782f+.26f*shape)),along,open);
        Vec wind=scale(drift,length*(1.13f-.464f*age));
        Vec knee=Wind::bendTo(p,rest,scale(wind,.197f));
        Vec end=Wind::bendTo(p,aim,scale(wind,.931f+.524f*dice()));
        Vec tint=blend(mid,dry,smooth1((age-.332f)*1.767f));
        float width=(.006f+.0081f*dice())*(.379f+.773f*size);
        arch(p,knee,end,side,width,down,scale(tint,.792f+.431f*dice()),0);
    }
    // A nodding panicle hangs from the compliant upper part of a reed.
    int n=int((.779f+dice())*(layer==1?1.823f:2.746f));
    for(int i=0;i<n;++i){
        Vec along=radial(phase+turn*i+.62f*dice());
        float length=size*(.824f+.478f*dice());
        Vec p=step(root,up,-.021f*size);
        Vec wind=scale(drift,.802f*length);
        Vec knee=Wind::bendTo(p,step(step(p,up,length*.601f),along,.093f*length),scale(wind,.26f));
        Vec tip=Wind::bendTo(p,step(step(p,up,length),along,.26f*length),scale(wind,.843f));
        Vec v=unit(diff(tip,knee)),side=unit(cross3(along,up));
        float width=.0043f+.0038f*dice();
        Vec tangent=diff(tip,p);
        patch(p,knee,side,width,width*.674f,down,mid,fade,phase,0,
              0.f,.594f,diff(knee,p),tangent);
        patch(knee,tip,side,width*.674f,width*.463f,mid,dry,fade,phase,0,
              .594f,.406f,tangent,diff(tip,knee));
        float plume=(.119f+.173f*dice())*length;
        Vec bend=step(step(tip,v,.557f*plume),up,-.072f*plume);
        Vec end=step(step(tip,v,plume),up,-.237f*plume);
        Vec straw=blend(dry,{.98f,.84f,.593f},.331f+.282f*dice());
        arch(tip,bend,end,side,.061f*plume,mid,straw,2);
        arch(tip,bend,end,unit(cross3(v,side)),.051f*plume,mid,dry,2);
        float detail=fade*smooth1((14.f-distance)*.143f);
        if(detail>0.f){
            // A separate RNG stream makes the next stalk independent
            // of the camera's choice of husk detail.
            Dice seeds{mixBits(dice.h^0xa70116abu)};
            int husks=8+int(5*seeds());
            Vec out=unit(cross3(v,side));
            for(int j=0;j<husks;j++){
                float level=(.24f+j)/husks;
                Vec base=blend(blend(tip,bend,level),blend(bend,end,level),level);
                float theta=turn*j+.81f*seeds();
                Vec radial=add(scale(side,std::cos(theta)),scale(out,std::sin(theta)));
                Vec start=step(base,radial,.017f*plume);
                float reach=plume*(.177f+.193f*seeds())*(1-.417f*level);
                Vec node=step(step(start,v,reach),radial,reach*(.187f+.399f*seeds()));
                Vec hull=unit(cross3(v,radial));
                Vec pale=scale(straw,.894f+.361f*seeds());
                patch(start,node,hull,.041f*plume,.003f*plume,dry,pale,detail,phase,2);
            }
        }
    }
}
