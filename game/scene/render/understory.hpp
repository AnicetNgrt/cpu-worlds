// Two understory populations. Each organ has its own fixed world-space
// base, lateral frame and tapered edges. A gust only bends the live tips.
// A reproductive tiller shares its buried crown with the vegetative
// shoots. Each internode has a fixed length. The heavier head lags the
// blade below it as the gust passes and pulls the stalk into an arc.
void heading(Vec p,Vec up,Vec out,Vec breeze,float span,float fade,float distance,
             float phase,Dice seed,int kind,float maturity,Vec stem,Vec chaff){
    Vec side=cross3(up,out);
    float height=span*(1.021f+.364f*seed());
    float r=std::min(.0031f,(.0022f+.0026f*seed())*height);
    float lean=.03f+.281f*seed();
    float lag=currentWind.flutter(p,phase-.517f);
    Vec direction=step(up,out,lean);
    Vec basal=unit(step(direction,breeze,.167f));
    Vec top=unit(step(step(direction,out,.194f*lean),breeze,.571f));
    Vec node=step(p,basal,.493f*height);
    Vec fork=step(node,top,.507f*height);
    Vec laden=step(direction,breeze,.932f+.109f*lag);
    Vec axis=unit(step(laden,out,.227f*lean+.187f*maturity));
    float size=height*(kind==0?.263f:kind==1?.203f:kind==2?.172f:kind==3?.139f:kind==4?.239f:.173f);
    float scaleNow=focal/std::max(.23f,distance);
    float detail=smooth1((size*scaleNow-9.f)/16.f);
    float fine=smooth1((size*scaleNow-34.f)/47.f);
    Vec low=scale(stem,.471f);
    Vec core=blend(stem,chaff,.287f);
    Vec topcoat=blend(stem,chaff,.436f+.531f*maturity);
    Vec mid=blend(basal,top,.5f);
    // Opposed webs enclose the nearly round stem. Neither face turns
    // towards the camera, including below one pixel in projection.
    for(Vec n:{side,out}){
        patch(p,node,n,r,r*.79f,low,stem,fade,phase,0,0,.493f,basal,mid,15);
        patch(node,fork,n,r*.79f,r*.52f,stem,core,fade,phase,0,.493f,.507f,mid,top,15);
    }
    Vec tip=step(fork,axis,size);
    // A broad flag leaf joins the upper node and curves over, opposite
    // the weight of the ear. Its two sections meet at a common tangent.
    Vec elbow=step(step(node,top,.214f*height),out,-.087f*height);
    Vec flag=step(step(elbow,up,.016f*height),out,-.241f*height);
    flag=Wind::bendTo(elbow,flag,scale(breeze,.151f*height));
    Vec tangent=diff(flag,node);
    patch(node,elbow,side,1.63f*r,3.8f*r,stem,core,fade,phase,1,0,.46f,top,tangent,13);
    patch(elbow,flag,side,3.8f*r,.00003f,core,topcoat,fade,phase,1,.46f,.54f,tangent,diff(flag,elbow),13);

    // In a distant view the unresolved kernels contribute their area
    // to the rachis. The branch and floret axes are independent of view.
    float hidden=(1.f-detail)*size;
    float sheath=kind==0?.071f:kind==1?.049f:kind==2?.079f:kind==3?.055f:kind==4?.039f:.117f;
    float baseR=.613f*r+(kind==3?.022f:kind==5?.089f:0.f)*size+sheath*hidden;
    float endR=.041f*r+(kind==3?.013f:kind==5?.057f:0.f)*size+sheath*hidden*.46f;
    patch(fork,tip,side,baseR,endR,core,topcoat,fade,phase,1,0,1,axis,axis,16);
    if(detail<.0001f)return;
    Vec across=unit(cross3(axis,out));
    Vec radial=unit(cross3(across,axis));
    int count=kind==0?6:kind==1?7:kind==2?3:kind==3?6:kind==4?5:12;
    float spin=seed()*6.283185307f;
    Vec pale=blend(chaff,{.943f,.783f,.413f},.341f);
    for(int i=0;i<count;i++){
        float f=(i+.391f)/count;
        float angle=spin+i*2.39996323f;
        Vec ray=add(scale(radial,std::cos(angle)),scale(across,std::sin(angle)));
        Vec cross=cross3(axis,ray);
        float mark=phase+float(i);
        Vec husk=blend(topcoat,pale,.361f+.53f*seed());
        float show=fade*detail;
        if(kind==0){
            // Open panicle. Older branches arise below the upper whorl
            // and carry the heavier, drooping outer spikelets.
            Vec hinge=blend(fork,tip,.11f+.79f*f);
            float reach=(.927f-.721f*f)*(.294f+.113f*seed());
            Vec end=step(step(hinge,ray,size*reach),axis,size*(.274f-.147f*f));
            patch(hinge,end,cross,.0087f*size,.004f*size,core,topcoat,show,mark,0);
            Vec point=step(step(end,ray,.082f*size),axis,(.08f-.214f*maturity)*size);
            patch(end,point,cross,.033f*size,.0041f*size,topcoat,husk,show,mark,1,0,1,{}, {},16);
            if(fine>0.f){
                Vec next=blend(hinge,end,.68f);
                Vec other=step(step(next,cross,.078f*size),axis,.119f*size);
                patch(next,other,ray,.026f*size,.002f*size,topcoat,husk,show*fine,mark,0);
            }
        }else if(kind==1){
            // Single-edged comb with alternate offsets around the stem.
            Vec hinge=blend(fork,tip,.117f+.846f*f);
            float offset=(i&1?.053f:-.053f)*size;
            Vec end=step(step(step(hinge,radial,.146f*size),axis,-.107f*size),across,offset);
            patch(hinge,end,axis,.043f*size,.016f*size,topcoat,husk,show,mark,1,0,1,{}, {},16);
            if(fine>0.f)patch(end,step(end,radial,.094f*size),axis,.006f*size,.00002f,husk,pale,show*fine,mark,0);
        }else if(kind==2){
            // Three ascending fingers diverge from one common collar.
            Vec end=step(step(fork,axis,size*(.747f+.321f*seed())),ray,size*(.217f+.241f*f));
            patch(fork,end,cross,.041f*size,.006f*size,core,husk,show,mark,1,0,1,{}, {},16);
            if(fine>0.f)for(int j=0;j<4;j++){
                Vec a=blend(fork,end,.237f+.181f*j);
                Vec b=step(step(a,axis,.211f*size),ray,size*(j&1?.11f:-.11f));
                patch(a,b,cross,.023f*size,.00001f,husk,pale,show*fine,mark+j,0);
            }
        }else if(kind==4){
            // A fine ascending pedicel carries a hanging pair of
            // spikelets. Grains droop further as the seed fills.
            Vec hinge=blend(fork,tip,.151f+.801f*f);
            float reach=(.406f-.219f*f)*size;
            Vec elbow=step(step(hinge,ray,reach),axis,reach*.491f);
            Vec ear=step(step(elbow,ray,.231f*reach),axis,-(.154f+.129f*maturity)*size);
            Vec bead=step(ear,cross,.057f*size);
            patch(hinge,elbow,cross,.0071f*size,.0047f*size,core,husk,show,mark,0);
            patch(elbow,ear,cross,.052f*size,.018f*size,husk,topcoat,show,mark,1,0,1,{}, {},16);
            if(fine>0.f){
                patch(elbow,bead,ray,.031f*size,.007f*size,core,pale,show*fine,mark+.73f,1,0,1,{}, {},16);
                Vec barb=step(step(ear,ray,.138f*size),axis,-.127f*size);
                Vec awn=step(barb,axis,.191f*size);
                patch(ear,barb,cross,.006f*size,.0043f*size,husk,pale,show*fine,mark,0);
                patch(barb,awn,cross,.0043f*size,.00002f,pale,husk,show*fine,mark,0);
            }
        }else if(kind==5){
            // A densely branched, cylindrical panicle. The awns spring from the
            // base of each floret and stay longer than the grain.
            Vec hinge=blend(fork,tip,.071f+.814f*f);
            Vec grain=step(step(hinge,ray,(.105f-.032f*f)*size),axis,.174f*size);
            Vec beard=step(step(hinge,ray,(.197f-.071f*f)*size),axis,.247f*size);
            patch(hinge,grain,cross,.069f*size,.029f*size,core,husk,show,mark,1,0,1,{}, {},16);
            if(fine>0.f){
                patch(hinge,beard,cross,.011f*size,.00002f,husk,pale,show*fine,mark,0);
                Vec paired=step(beard,cross,.073f*size);
                patch(hinge,paired,cross,.009f*size,.00002f,core,husk,show*fine,mark+.17f,0);
            }
        }else{
            // Sedge. Compact pistillate scales ring the terminal spike.
            Vec hinge=blend(fork,tip,.093f+.751f*f);
            Vec end=step(step(hinge,ray,size*(.087f-.043f*f)),axis,.153f*size);
            patch(hinge,end,cross,.061f*size,.027f*size,core,husk,show,mark,1,0,1,{}, {},16);
        }
    }
}

IN_GARDEN void litter(Vec root,Vec up,Vec east,Vec north,Vec breeze,float zone,float fade,
            Dice dice,int layer,float distance,float marsh,float patchiness,plantHabit::Palette climate,heath::Dye<float> dye={},Pasture pasture={},Vec floor={},float cold=0.f,float room=9.f,float sward=0.f)
#ifdef PART_GARDEN
{
    constexpr float turn=2.39996323f;
    const bool tall=layer==4;
    float phase=dice()*6.283185f;
    auto radial=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
    float live=limit(.186f+.667f*zone+.331f*patchiness+.474f*marsh);
    float drought=limit(1.33f-.825f*live-.49f*dice()-.271f*patchiness);
    float stale=smooth1((drought-.371f+.221f*stress)*1.57f);
    Vec dry=blend({.51f,.321f,.133f},{.884f,.739f,.469f},dice());
    float moisture=limit(.614f*marsh+.46f*live-.379f*stress+.135f);
    Vec green=climate.herb(dye.apply(pasture.straw(blend({.259f,.429f,.109f},{.543f,.752f,.193f},dice()),moisture,live)));
    Vec mint=climate.herb(dye.apply(blend({.086f,.292f,.133f},{.216f,.437f,.203f},dice())));
    green=community::sleeping(green,stress);mint=community::sleeping(mint,stress);
    if(fieldGrass){green=scale(fieldInk.body,1.12f);mint=scale(fieldInk.body,.94f);dry=blend(fieldInk.body,fieldInk.tip,.45f);}
    Vec tip=blend(blend(green,mint,.61f*live),dry,stale);
    Vec low=blend({.061f,.081f,.024f},{.126f,.091f,.048f},stale);
    if(fieldGrass)low=scale(blend(fieldInk.body,fieldInk.tip,.2f),.80f); // no black feet in the field
    float species=dice();
    float age=.71f+.43f*dice()+.17f*patchiness;
    // The short rosette is eligible on a narrower strip than its
    // neighbours. Preserve the same growth stage and choice of fruit.
    if(!tall)age=std::min(age,room*3.91f);
    // The litter is shed from nearby vegetation. The folded, dry lamina
    // stays where it landed, including the partly buried end of the stalk.
    if(!tall&&species<windfall){
        if(laterShed){enterShed(.28f*age+.02f);return;}
        // Windfall has come to rest. A submerged collar and a second
        // contact at its far end keep the petiole on a sloping bed.
        Vec normal=dot3(floor,floor)>.0001f?unit(floor):up;
        Vec ray=radial(phase);
        Vec out=unit(step(ray,normal,-dot3(ray,normal)));
        Vec cross=cross3(out,normal);
        Vec p=step(root,normal,-.0027f);
        float length=age*(.034f+.048f*dice());
        Vec foot=step(p,out,length);
        float wet=limit(1.09f*marsh+.713f*live-.364f*stress);
        float ageL=limit(.143f+.281f*wet+.517f*dice()+.227f*patchiness);
        float lift=length*(.167f+.127f*dice())*(1.f-.597f*ageL);
        Vec mid=step(blend(p,foot,.461f),normal,.003f+lift);
        Vec rust=blend({.213f,.126f,.041f},{.672f,.274f,.043f},dice());
        Vec tone=scale(blend(dry,rust,.39f+.457f*dice()),1.f-.531f*ageL);
        float stem=.0012f+length*.013f;
        float grass=(pasture.grass+pasture.sedges)/(19.f+pasture.weight());
        if(dice()<.17f+.614f*grass){
            // Fallen sheaths still meet at the node. Two lengths of
            // split straw have independent folds but no live flutter.
            Vec side=unit(step(cross,normal,.23f*(dice()-.5f)));
            Vec other=step(step(p,cross,length*(dice()-.5f)*.73f),out,.718f*length);
            Vec knee=step(blend(p,other,.617f),normal,lift*.527f+.003f);
            float r=.051f*length;
            patch(p,mid,side,stem,r,tone,dry,fade,phase,1,0,.461f,diff(mid,p),out,13);
            patch(mid,foot,side,r,.0007f,dry,rust,fade,phase,1,.461f,.539f,out,diff(foot,mid),13);
            patch(p,knee,cross,stem,r*.81f,rust,tone,fade,phase+1.f,1,0,.617f,diff(knee,p),out,13);
            patch(knee,other,cross,r*.81f,.0003f,tone,low,fade,phase+1.f,1,.617f,.383f,out,diff(other,knee),13);
            return;
        }
        // Curled broadleaf. Its attached stem remains visible where
        // the lamina has decayed. Older outer lobes break away first.
        Vec side=unit(step(cross,normal,(dice()-.5f)*.53f));
        Vec first=blend(p,mid,.29f);
        Vec last=blend(mid,foot,.94f);
        float width=length*(.196f+.107f*dice());
        Vec top=blend(tone,dry,.351f*(1.f-ageL));
        Vec d=diff(mid,first),e=diff(last,mid);
        patch(p,mid,cross,stem,.537f*stem,low,rust,fade,phase,0);
        float folded=smooth1((focal*width/std::max(.23f,distance)-5.f)*.073f);
        Vec joint=scale(add(d,e),.5f);
        curvedPatch(first,mid,side,width,width,rust,top,fade,phase,3,0,.433f,d,joint,folded,0.f,0.f,17);
        curvedPatch(mid,last,side,width,width,top,tone,fade,phase,3,.433f,.567f,joint,e,folded,0.f,0.f,17);
        if(species<.052f&&zone>0.f){
            Vec a=step(p,cross,-length*.54f);
            Vec b=step(mid,cross,length*.59f);
            float r=.002f+.0041f*dice();
            wood(a,b,r,fade,dice());
            wood(b,step(foot,out,length*.21f),r*.47f,fade,dice());
        }
        return;
    }
    // The short rosette emerges from one buried crown. Each of its
    // old leaves bows out over the ground. Younger blades remain
    // folded around the bud, sharing its rain and wind exposure.
    if(!tall&&species<.294f) {
        if(laterShed){enterShed(.32f*age+.02f);return;}
        const int leaves=6+int(dice()*6);
        float size=age*(.053f+.051f*dice());
        Vec normal=dot3(floor,floor)>.0001f?unit(floor):up;
        Vec vertical=unit(blend(normal,up,.364f));
        Vec p=step(root,normal,-.0046f);
        auto tangent=[&](Vec n,Vec dir){return unit(step(dir,n,-dot3(n,dir)));};
        float open=limit(.392f+.421f*live-.314f*stress+.271f*marsh);
        float pitch=focal/std::max(.23f,distance);
        Vec gust=step(breeze,normal,-dot3(breeze,normal));
        for(int i=0;i<leaves;i++) {
            float rank=(i+.413f)/leaves;
            float twist=(dice()-.5f)*.97f;
            float length=size*(.43f+.74f*dice());
            float rise=.53f+.56f*dice();
            Vec lit=blend(mint,green,.096f+.46f*dice());
            float width=length*(.237f+.181f*dice());
            Vec out=tangent(normal,radial(phase+turn*i+.374f*twist));
            Vec cross=cross3(normal,out);
            Vec side=unit(step(cross,normal,twist*(.362f+.413f*rank)));
            float reach=length*(.717f+.317f*rank+.141f*open);
            float lift=length*rise*(1.119f-.314f*rank);
            Vec end=step(step(p,out,reach),normal,lift);
            end=Wind::bendTo(p,end,scale(gust,length*(.388f+.341f*rank)));
            Vec chord=diff(end,p);
            Vec bow=step(scale(normal,length*(.204f+.392f*rank)),cross,twist*length*.274f);
            float radius=pitch*width;
            float coarse=smooth1((radius-10.f)*.081f);
            float fine=smooth1((radius-37.f)*.034f);
            Vec tipColor=blend(lit,dry,.184f*rank*stale);
            float mark=phase+float(i);
            curvedPatch(p,end,side,width,width,scale(mint,.331f),tipColor,
                        fade,mark,3,0,1,add(chord,bow),diff(chord,bow),coarse,fine,0.f,24);
        }
        if(species<.238f&&stress<=1.f){      // nothing blooms on grass that sleeps
            Vec out=tangent(normal,radial(phase+.27f));
            Vec side=cross3(normal,out);
            Vec apex=step(step(p,vertical,size*1.73f),out,size*.43f);
            Vec head=Wind::bendTo(p,apex,scale(gust,size));
            Vec stem=step(blend(p,head,.524f),out,-.101f*size);
            Vec join=scale(diff(head,p),.5f);
            float r=.00143f+.0096f*size;
            patch(p,stem,side,1.37f*r,r,low,mint,fade,phase,1,0,.5f,diff(stem,p),join,15);
            patch(stem,head,side,r,.814f*r,mint,green,fade,phase,1,.5f,.5f,join,diff(head,stem),15);
            Vec axis=unit(blend(vertical,unit(diff(head,stem)),.738f));
            Vec first=tangent(axis,out),across=cross3(axis,first);
            float tint=dice();if(herbField)tint=limit(.56f+1.6f*fieldInk.part+.22f*(tint-.5f));   // one colour to a patch, a few strangers
            Vec petal=tint>.56f?Vec{1.22f,1.018f,.748f}:Vec{.733f,.716f,1.26f};
            int petals=5+int(dice()*2.f);
            Vec pollen{1.f,.473f,.031f};
            // The pollen-bearing filaments grow out of the junction of
            // the stalk and petal claws. Preserve that junction in wind.
            Vec amber{1.147f,.908f,.234f};
            float filaments=smooth1((size*pitch-22.f)*.027f);
            float folded=smooth1(size*pitch*.013f-1.071f);
            for(int j=0;j<petals;j++) {
                float a=j*(6.283185f/petals);
                Vec along=step(scale(first,std::cos(a)),across,std::sin(a));
                if(filaments>0.f){
                    Vec rail=cross3(axis,along);
                    float reach=.078f+.016f*std::sin(phase+a);
                    Vec stalk=step(step(head,axis,reach*size),along,.047f*size);
                    Vec end=step(step(stalk,axis,.024f*size),along,.007f*size);
                    patch(head,stalk,rail,.0038f*size,.0026f*size,pollen,amber,
                          fade*filaments,phase+a,1,0.f,1.f,axis,axis,16);
                    patch(stalk,end,rail,.0092f*size,.0092f*size,pollen,amber,
                          fade*filaments,phase+a,3,0.f,1.f,axis,axis,27);
                }
                float above=.061f+.16f*dice(),radius=.253f+.117f*dice();
                Vec e=step(step(head,axis,size*above),along,size*radius);
                Vec white=scale(petal,.683f+.41f*dice());
                Vec tilt=unit(step(cross3(axis,along),axis,.254f*std::sin(a+phase)));
                Vec bone=diff(e,head),bend=scale(axis,size*(.094f+.141f*open));
                float width=.117f*size;
                curvedPatch(head,e,tilt,width,width,pollen,white,fade,phase+a,3,0,1,
                            add(bone,bend),diff(bone,bend),folded,0.f,0.f,25);
            }
        }
        return;
    }
    // Tufts with a shared prevailing bend and uneven sheath lengths. Short
    // stems live within the coarse tussocks. Older ones fall and turn gold.
    float vitality=.314f+.683f*live;
    float span=age*(tall?.353f+.412f*dice():.103f+.162f*dice())*(.63f+.57f*vitality)*plantHabit::stature(cold,layer);
    span=std::min(span,room*.445f);
    const int count=tall?7+int(9.f*dice()):9+int(12.f*dice());
    float fall=.43f*dice()+.27f*stale;
    Vec lean=radial(phase);
    Vec base=step(root,up,tall?-.061f:-.023f);
    if(band.first>0||band.last<view.h||columnsClipped){
        // Two constant lengths bound every pose, including downwind
        // flex moving across a worker boundary on a steep slope.
        if(outside(base,span*(fieldGrass?2.54f:2.221f)+(tall?.081f:.041f)))return;
    }
    if(laterShed){enterShed(span*(fieldGrass?2.54f:2.221f)+.15f);return;}
    // Families disperse along the same shallow drainages as the
    // tillers. Fertile patches keep some of last year's standing
    // culms and awns after the blades themselves have senesced.
    int shoots=count;
    if(tall){
        Dice florets{mixBits(dice.h^0x55cc25d3u)};
        float total=pasture.weight()+18.36f;
        float rush=limit(1.63f*marsh+.83f*pasture.sedges/total+.237f*dye.wax);
        float dryland=limit(pasture.scrub/total+.727f*stress+.51f*dye.red);
        float prime=smooth1(.591f+.891f*patchiness+.37f*(live-.613f));
        float mature=limit(.11f+.391f*prime+.71f*stale+.34f*florets());
        if(florets()<.157f+.471f*prime+.131f*dryland){
            float draw=florets();
            int kind=florets()<rush?3:draw<.163f+.573f*dryland?1:
                     draw>.783f-.277f*limit(.5f+patchiness)?2:0;
            float form=florets()+.473f*patchiness;
            if(kind==0&&form>.637f)kind=4;
            if(kind!=3&&form<.233f-.171f*dryland)kind=5;
            Vec husk=kind==3?Vec{.487f,.207f,.091f}:kind==2?Vec{.741f,.312f,.206f}:dry;
            Vec pollen=blend(husk,dry,.661f*mature);
            Vec sheath=blend(tip,green,.227f);
            heading(base,up,lean,breeze,span,fade,distance,phase,florets,kind,mature,sheath,pollen);
            // The dominant tiller takes over the central shoots.
            shoots-=std::min(5,count-4);
        }
    }
    // Tiller buds arise in alternate ranks along a short basal axis.
    // Nearby leaves share the tilt and width of their own sheath. Outer
    // leaves mature first, arch into the litter and expose bleached straw.
    // Keep an independent seed stream for the pre-existing heading decision.
    Dice colony{mixBits(dice.h^0xd9a37f17u)};
    float density=18.36f+pasture.weight();
    float wax=limit(.53f*dye.wax+.934f*marsh+.83f*pasture.sedges/density);
    float exposed=limit(.862f*stress+.273f*stale+.267f*dye.red-.615f*wax);
    float spread=limit(.197f+.62f*colony()+.357f*exposed-.416f*wax-.156f*patchiness);
    float erect=limit(.069f+.636f*wax+.367f*live+.274f*colony()-.297f*exposed);
    float period=colony(),rank=.28f+.583f*colony();
    int fans=tall?2+int(3.71f*colony()):1+int(4.71f*colony());
    Vec straw=blend(dry,{.839f,.677f,.357f},.341f*exposed);
    Vec husk=blend(low,straw,.078f+.238f*exposed+.146f*stale);
    // The daughter tillers are offset on the soil, in staggered ranks
    // along the same rhizome. Newly established clumps keep a single bud.
    Vec bed=dot3(floor,floor)>.0001f?unit(floor):up;
    float mat=limit(.127f+.494f*live+.427f*patchiness+.314f*wax-.342f*stress);
    float collar=std::min(tall?.379f:.097f,span*(tall?.337f+.177f*mat:.173f+.341f*mat));
    // The daughter tillers are fixed in the hillside. Young rhizomes
    // creep along a shared contour, then the more exposed flags bow
    // with the wind recorded at that place.
    Vec pole{float(ephemeris::polar.x),float(ephemeris::polar.y),float(ephemeris::polar.z)};
    Vec path=cross3(up,step(pole,bed,.65f));
    float sweep=std::atan2(dot3(north,path),dot3(east,path))+.534f*std::sin(phase);
    shoots+=int((tall?9.f:6.f)*mat);
    const unsigned look=(mixBits(dice.h^0x2f6b91c5u)>>9)&3u;      // young, fountain, bent by the wind, old and laid down
    if(fieldGrass){
        if(look!=3u)shoots=int(1.45f*shoots);
        if(look==2u){
            // The wind of the years blows along the parallels.
            const Vec years=cross3(pole,up);lean=unit(step(step(years,lean,.35f),up,-dot3(years,up)));fall=1.15f+.5f*fall;
        }
    }
    struct Fan {float azimuth,reach,thickness,open;Vec base;} group[5];
    for(int k=0;k<fans;k++){
        float azimuth=(tall?sweep+.347f*(k-.5f*(fans-1)):phase+turn*k)+.41f*(colony()-.5f);
        Vec outward=radial(azimuth);
        Vec runner=unit(step(outward,bed,-dot3(bed,outward)));
        float travel=tall?(2.f*(k+.19f+.62f*colony())/fans-1.f):(.271f+.729f*colony());
        // Keep the emerging ligule just under the soil tangent. Give
        // each daughter a crown of its own along the shared rhizome.
        Vec seat=step(step(root,bed,-std::min(tall?.012f:.007f,.051f*span)),runner,collar*travel);
        group[k]={azimuth,.783f+.414f*colony(),.74f+.54f*colony(),colony(),seat};
    }
    for(int i=0;i<shoots;i++){
        const Fan& fan=group[i%fans];
        int j=i/fans;
        float old=limit((j+.15f+.73f*dice())/float((shoots+fans-1-i%fans)/fans));
        float shed=limit(.603f*old+.427f*exposed+.77f*fall-.539f*erect+.19f*(period-.5f));
        float spreadLeaf=limit(.347f*spread+.197f*fan.open+.516f*old+.183f*(dice()-.5f));
        float halfTurn=(j&1)?3.14159265f:0.f;
        if(fieldGrass){
            static constexpr float open[]={.45f,1.15f,.70f,1.35f},ripe[]={.55f,1.f,1.f,1.f};
            spreadLeaf=limit(spreadLeaf*open[look]+(look==3u?.18f:0.f));shed=limit(shed*ripe[look]+(look==3u?.34f:0.f));
        }
        Vec out=radial(fan.azimuth+halfTurn+.177f*j+rank*(dice()-.5f));
        Vec edge=cross3(out,up);
        Vec side=unit(step(edge,out,(dice()-.5f)*(.733f+spreadLeaf)));
        Vec p=fan.base;
        float length=span*fan.reach*(.784f+.463f*dice())*(.943f+.186f*(1.f-shed));
        if(fieldGrass){static constexpr float longer[]={1.10f,1.f,1.02f,.74f};length*=longer[look]*(.72f+.36f*float(mixBits(dice.h^0x6e1d37b9u)>>8)*(1.f/16777216.f));}
        float leanBase=.051f+.341f*spreadLeaf+.131f*shed+(tall?.122f*mat:0.f);
        float recoil=(fan.open-.5f)*.487f;
        Vec stemUp=tall?blend(up,bed,.45f):up;
        Vec d=unit(step(step(stemUp,out,leanBase),lean,fall*.367f));
        float droop=1.169f+.241f*erect-.781f*spreadLeaf-.831f*shed;
        Vec e=unit(step(step(scale(out,.167f+.86f*spreadLeaf),up,droop),edge,recoil));
        float hinge=.374f+.243f*dice();
        Vec m0=step(p,d,length*hinge),q0=step(m0,e,length*(1.f-hinge));
        // Acceleration acts on the exposed free half. The crown and
        // ligule cannot slide apart even when the wind reverses.
        float drag=length*(1.f-.36f*shed)*(tall?1.31f:1.f);
        Vec m=Wind::bendTo(p,m0,scale(breeze,.234f*drag));
        Vec q=add(diff(m,m0),Wind::bendTo(m0,q0,scale(breeze,.639f*drag)));
        const float blade=(tall?.005f:.0014f)+(tall?.009f:.0031f)*dice();
        const float scaleWidth=fan.thickness*(1.236f+.026f*exposed-.087f*wax+.162f*mat)*(tall?1.f+.231f*mat:1.f);
        float midrib=blade;
        if(fieldGrass)midrib*=.62f;
        if(fieldGrass&&tall)midrib*=.4f;
        midrib*=scaleWidth;
        // A furled blade can open its margins without changing the
        // curvature or subdivision budget of its supporting midrib.
        const float open=std::min(tall?.014f:.008f,blade*scaleWidth*(tall?1.f:1.55f));
        const float r=midrib+sward*std::max(0.f,open-midrib);
        Vec top=scale(blend(tip,straw,shed),.741f+.473f*dice());
        Vec middle=blend(husk,top,.572f+.143f*shed);
        Vec tangent=diff(q,p);
        // Convert displacement over both hinges to the tangent of
        // one internode. Vanishing subdivisions meet at that hinge.
        Vec joint=scale(tangent,.5f);
        Vec start=step(scale(diff(m,p),1.37f),joint,-.37f);
        Vec end=step(scale(diff(q,m),2.f),joint,-1.f);
        // A wide, curved blade can kink a few metres from the eye.
        // Split a chord as its actual sag grows visible. Collapse each
        // new midpoint onto that chord when its projected width fades.
        float scalePx=focal/std::max(.23f,distance);
        Vec sag=diff(m,blend(p,q,.5f));
        float bend=smooth1((midrib*scalePx-.81f)*.571f);
        if(bend>0.f)bend*=smooth1((scalePx*scalePx*dot3(sag,sag)-3.79f)*.047f);
        int profile=marsh>.41f||dye.wax>.51f?14:13;
        curvedPatch(p,m,side,.749f*r,r,husk,middle,fade,phase+i,1,0,.518f,start,joint,bend,0,.035f*r,profile);
        curvedPatch(m,q,side,r,.00006f,middle,top,fade,phase+i,1,.518f,.482f,joint,end,bend,0,.146f*r,profile);
    }
}
#else
;
#endif

// Coarse grass and its walkable shoots share a stand of tillers. The
// volume is an integral of those bent blades, cached without any camera,
// wind or daylight state. Blades in a fan share their initial direction.
struct Sward {
    static bool fibre(){
        static const bool enabled=[](){
            const char* v="1";
            return v&&v[0]=='1'&&v[1]==0;
        }();
        return enabled;
    }
    static constexpr int variants=32;
    static constexpr float collar=.256f;
    // Mixed stands of runners, hummock sedges, rushes and red tussocks.
    // The local hydration and wax fraction govern recruitment, while
    // individual rhizomes keep one architecture through every distance.
    struct Habit {
        float spread,lift,fall,crest,sweep,width,straw;
    };
    static constexpr Habit shape[]={
        {1.037f,.966f,1.08f,1.147f,.873f,.947f,.347f},
        {1.193f,.835f,1.317f,1.064f,1.07f,.912f,.673f},
        {.779f,1.191f,.537f,.791f,.473f,.969f,.214f},
        {.973f,1.053f,.943f,.869f,1.647f,1.179f,.796f}};
    static unsigned lineage(uint32_t seed,float wet,float vitality,float red){
        float chance=float(mixBits(seed^0x1077b1d5u)>>8)*0x1p-24f;
        float first=.061f+.578f*red;
        float next=first+(.98f-first)*(.073f+.762f*wet);
        float then=next+(1.f-next)*(.812f-.462f*limit(.5f+vitality));
        unsigned guild=chance<first?3u:chance<next?2u:chance<then?1u:0u;
        return guild*8u+(seed&7u);
    }
    struct Culm {Vec base,knee,arch,tip,across;float width,tone,phase;};
    Culm culms[4*176];
    int count=0;
    struct Crown:Sprays::Brick {
        // Distal tissue cures first. Both the resolved ribbon and the
        // four-sample field read the same plant-space colour frontier.
        float cure=0.f,packing=1.f,projected=0.f;
        template<class Real> inline Real dry(Real x,Real y,Real z,Real live)const{
            return ((x*x+z*z)*.954f-y*.519f)+(.586f-live*.517f)+cure;
        }
        static constexpr Vec straw{.707f,.503f,.214f};
        Vec age(Vec p,Vec fresh,float tone,Vec cured=straw)const{
            float dead=smooth1(dry(p.x,p.y,p.z,tone)-.491f);
            return blend(fresh,cured,.829f*dead);
        }
        // The near paint is affine in the living pigment and the
        // cured tissue. Use this same function to evaluate its basis.
        void colours(const Culm& leaf,Vec ink,float tone,bool fieldGrass,Vec (&joints)[4],Vec cured=straw)const{
            Vec light=scale(ink,.749f+.57f*leaf.tone);
            joints[0]=scale(ink,fieldGrass?.46f:.234f);
            joints[1]=scale(age(leaf.knee,light,tone,cured),fieldGrass?.62f:.458f);
            joints[2]=scale(age(leaf.arch,light,tone,cured),fieldGrass?.88f:.818f);
            joints[3]=age(leaf.tip,light,tone,cured);
        }
        // Three coefficients suffice for any pigment. Keep the first
        // height moment as well as total power. The coarse return can
        // then vary from foot to tip without changing the mean energy.
        using RGB=bladeMeasure::Return;
        struct Energy {
            RGB mean{},rise{};
            Energy operator+(const Energy& q)const{return {mean+q.mean,rise+q.rise};}
            Energy operator*(double k)const{return {mean*k,rise*k};}
        };
        struct Segment {
            RGB area{},weighted{};
            void add(double u,double height){
                const double a=1.-u;
                const RGB weights{a*a,2.*u*a,u*u};
                area=area+weights;
                weighted=weighted+weights*height;
            }
            Energy observe(Vec a,Vec b)const{
                const auto combine=[&](RGB w){
                    const auto channel=[&](double l,double h){return w.red*l*l+w.green*l*h+w.blue*h*h;};
                    const double low=channel(a.x,b.x),high=channel(a.z,b.z);
                    return RGB{low,channel(a.y,b.y)-low-high,high};
                };
                return {combine(area),combine(weighted)};
            }
        };
        struct Rays {
            std::vector<Segment> hits;
            double count=0.,height=0.,square=0.;
            explicit Rays(int n):hits(3*n){}
            void add(unsigned segment,float u,float h){
                hits[segment].add(u,h);
                count+=1.;height+=double(h);square+=double(h)*h;
            }
        };
        static constexpr int bins=32;
        Energy measured[2][bins+1]{};
        float heightMean=0.f;
        void fold(const Rays& rays,const Culm* plant,int n){
            const double count=rays.count>0.?rays.count:1.,centre=rays.height/count;
            const double dev=rays.square-rays.height*centre;
            heightMean=float(centre);
            for(unsigned field=0;field<2;++field)for(int k=0;k<=bins;++k){
                Energy total{};
                for(int i=0;i<n;++i){
                    // R, G and B carry three independent amplitudes.
                    // Their square is the affine colour basis squared.
                    Vec joints[4];
                    const float tone=float(k)/bins;
                    colours(plant[i],Vec{1.f,1.f,0.f},tone,field!=0,joints,Vec{0.f,1.f,1.f});
                    for(int j=0;j<3;j++)total=total+rays.hits[3*i+j].observe(joints[j],joints[j+1]);
                }
                const auto slope=dev>1.e-10?(total.rise+total.mean*(-centre))*(1./dev):RGB{};
                measured[field][k]={total.mean*(1./count),slope};
            }
        }
        void response(Vec ink,float tone,bool fieldGrass,Vec& mean,Vec& slope)const{
            const float p=limit(tone)*bins;
            const int k=std::min(bins-1,int(p));
            const auto* row=measured[fieldGrass];
            const Energy power=row[k]*(1.-double(p-k))+row[k+1]*double(p-k);
            const auto eval=[&](RGB q){
                const auto render=[&](double live,double dry){return float(q.red*live*live+q.green*live*dry+q.blue*dry*dry);};
                return Vec{render(ink.x,straw.x),render(ink.y,straw.y),render(ink.z,straw.z)};
            };
            mean=eval(power.mean);slope=eval(power.rise);
            const auto safe=[&](float m,float q){
                m=std::max(0.f,m);
                return std::clamp(q,-m/std::max(.00001f,1.f+collar-heightMean),m/std::max(.00001f,heightMean));
            };
            slope={safe(mean.x,slope.x),safe(mean.y,slope.y),safe(mean.z,slope.z)};
        }
        // The middle-distance light field shares the exact density
        // samples with the silhouette. Its other three bytes encode the
        // second moment of the real blades, not the gradient of the
        // envelope used to filter narrow ribbons.
        struct Fold {
            using Sample=Sprays::Brick::Sample;
            std::vector<Sample> samples{size_t(Sprays::count)};
            void band(Vec a,Vec b,Vec across,float start,float end){
                Vec tangent=diff(b,a);
                Vec n=cross3(across,tangent);
                float length=std::sqrt(dot3(n,n));
                if(length<.00001f)return;
                n=scale(n,1.f/length);
                constexpr int side=Sprays::side;
                constexpr float scaleBy=.5f*(side-1);
                int divisions=1+int(2.f*scaleBy*std::sqrt(dot3(tangent,tangent)));
                float unit=1.f/divisions;
                float gain=length*(2.f*scaleBy*scaleBy)*unit;
                for(int i=0;i<divisions;i++){
                    float t=(i+.5f)*unit;
                    Vec p=step(a,tangent,t);
                    float area=gain*(start+t*(end-start));
                    auto axial=[](float x){return ((x+1.f)*scaleBy);};
                    float X=axial(p.x),Y=axial(p.y),Z=axial(p.z);
                    // Quadratic B-spline reconstruction with integrated
                    // projected area. Three weights sum to one per axis.
                    auto weight=[](float x,float* k){
                        int center=int(x+.5f);float u=x-center;
                        k[0]=.5f*(.5f-u)*(.5f-u);
                        k[1]=.75f-u*u;
                        k[2]=.5f*(.5f+u)*(.5f+u);
                        return center-1;
                    };
                    float u[3],v[3],w[3];
                    int ix=weight(X,u),iy=weight(Y,v),iz=weight(Z,w);
                    for(int z=0;z<3;z++)for(int y=0;y<3;y++){
                        if(unsigned(y+iy)>=side||unsigned(z+iz)>=side)continue;
                        float wy=area*v[y]*w[z];
                        int j=ix+side*(iy+y+side*(iz+z));
                        for(int x=0;x<3;x++)if(unsigned(x+ix)<side)
                            samples[j+x].add({n,1.f,0.f},u[x]*wy);
                    }
                }
            }
        };
        float lower=-1.f;
        void pack(const std::vector<float>& values,const Fold& fold){
            memory.reset(new Sprays::Brick::Slab);
            uint32_t* dst=memory->words;
            this->values=dst;
            auto byte=[](float v){return uint32_t(std::clamp(128.f+v,.0f,255.f)+.5f);};
            for(int i=0;i<Sprays::count;i++){
                auto& q=fold.samples[i];
                Vec n=q.sky>.001f?q.pole(1.f/q.sky):Vec{};
                dst[i]=byte(512.f*values[i])|(byte(127.f*n.x)<<8)|
                       (byte(127.f*n.y)<<16)|(byte(127.f*n.z)<<24);
            }
            // Bound every stored density by an affine function of y.
            // Tetrahedral interpolation preserves this inequality. Near
            // the y slab edge, rounding in locate contributes < .0001.
            constexpr int side=Sprays::side;
            lower=1.f;
            for(int y=0;y<side;y++){
                unsigned peak=0;
                for(int z=0;z<side;z++)for(int x=0;x<side;x++)
                    peak=std::max(peak,this->values[x+side*(y+side*z)]&255u);
                float support=y*Sprays::stepSize-1.f;
                float sample=(float(peak)-128.f)*(1.f/512.f);
                lower=std::min(lower,support-2.317f*sample-.00087f);
            }
        }
        inline F sill(F width,F shell)const{
            return lower-2.317f*(.5f*width+shell);
        }
    };
    Crown field;
    float heading=0.f;
    // One description of the terminal strips. The actual field, its
    // measured transmitted area and the visible-ribbon path all visit
    // this description. A deleted strip has no hidden distant counterpart.
    template<class Emit> static void terminals(Vec base,Vec knee,Vec arch,Vec tip,Vec side,float width,Emit&& emit){
        // Use the shared secant at a joint, limiting its length when
        // a foreshortened internode follows a long sheath.
        auto join=[&](Vec a,Vec b,Vec c){
            Vec u=diff(b,a),v=diff(c,b);
            Vec m=scale(add(u,v),.5f);
            float small=std::min(dot3(u,u),dot3(v,v));
            float length=dot3(m,m);
            if(length>1.591f*small)m=scale(m,std::sqrt(1.591f*small/length));
            return m;
        };
        Vec first=join(base,knee,arch),last=join(knee,arch,tip);
        Vec rootTangent=step(scale(diff(knee,base),2.f),first,-1.f);
        Vec tipTangent=step(scale(diff(tip,arch),2.f),last,-1.f);
        emit(base,knee,side,.381f*width,width,0,rootTangent,first,.141f*width);
        emit(knee,arch,side,width,.692f*width,1,first,last,.066f*width);
        emit(arch,tip,side,.692f*width,.00001f,2,last,tipTangent,.035f*width);
    }
    struct Projection {
        Vec normal,east,north;
        bladeMeasure::Census visible;
        explicit Projection(Vec eye):normal(unit(eye)){
            east=unit(cross3(std::abs(normal.y)<.96f?Vec{0,1,0}:Vec{1,0,0},normal));
            north=cross3(normal,east);
            visible.start(2.);
        }
        Vec project(Vec a)const{return {dot3(east,a),dot3(normal,a),dot3(north,a)};}
        struct Witness {unsigned key=~0u;float u,h;};
        std::vector<Witness> witness;
        void emit(Vec a,Vec b,Vec side,float l,float r,unsigned key,float start,float width){
            float finish=start+width;
            if(witness.empty())witness.resize(visible.plate.samples.size());
            if(a.y<=-collar&&b.y<=-collar)return;
            if(std::min(a.y,b.y)<-collar){
                const float f=(-collar-a.y)/(b.y-a.y);
                const Vec q=blend(a,b,f);const float m=l+(r-l)*f;
                if(a.y<b.y){a=q;l=m;start+=f*width;}
                else{b=q;r=m;finish=start+f*width;}
            }
            Vec p=project(a),q=project(b);p.y+=2.f;q.y+=2.f;
            const Vec white{1.f,1.f,1.f};
            visible.plate.insert(p,q,project(side),l,r,white,white,1.,[&](unsigned cell,double u){
                witness[cell]={key,float(start+u*(finish-start)),float(collar+a.y+u*(b.y-a.y))};
            });
        }
        float close(Crown::Rays& rays){
            for(const auto& hit:witness)if(hit.key!=~0u)rays.add(hit.key,hit.u,hit.h);
            visible.finish();return float(visible.sum.area-visible.sum.total.clear);
        }
        // Integral of the same four-slab coarse aperture before
        // normalisation. Clip the chord at the real basal plane.
        float represented(const Crown& shape)const{
            constexpr int side=64;
            constexpr float pitch=2.f/side;
            F lanes;for(int i=0;i<16;++i)lanes.v[i]=i+.5f;
            F sum=0.f;
            for(int y=0;y<side;y++)for(int x=0;x<side;x+=16){
                const F u=pitch*(float(x)+lanes)-1.f,v=pitch*(y+.5f)-1.f;
                const V p=V(east)*u+V(north)*v;
                const F disc=1.f-dot(p,p),span=sqrtF(hi(0.f,disc));
                const V direction=-V(normal)*span;
                F cover=0.f,offset=0.f;
                const auto hit=[&](float phase){
                    const auto tap=Sprays::sample(shape,p+direction*phase);
                    const F alpha=sat(.5f+tap.density()/.048f);
                    const F a=alpha*(.824f-.824f*cover);
                    cover=cover+a;offset=offset+a*phase;
                };
                hit(-.657f);hit(-.316f);hit(.028f);hit(.379f);
                const F h=offset/hi(.00001f,cover);
                const F altitude=p.y+direction.y*h+collar;
                const F inside=sat(.5f+altitude/hi(.00001f,.482f*span*normal.y));
                const F surface=inside*inside*(3.f-2.f*inside);
                sum=sum+mask(sat(1.81f*cover-.329f)*surface,(disc>0.f)&(altitude>0.f));
            }
            float total=0.f;
            for(int i=0;i<16;++i)total+=sum.v[i];
            return pitch*pitch*total;
        }
    };
    void observe(){
        float seen=0.f,bulk=0.f;
        constexpr int rays=16;
        Crown::Rays hits(count);
        // Equal solid angles over the sky hemisphere. A real ground
        // occlusion is resolved before the directional reduction.
        for(int i=0;i<rays;i++){
            const float up=(i+.5f)/rays,flat=std::sqrt(1.f-up*up),a=2.39996323f*i;
            Projection measure({flat*std::cos(a),up,flat*std::sin(a)});
            for(int j=0;j<count;j++){
                const auto& q=culms[j];
                const float width=fibre()?std::clamp(q.width,.0015f,.005f):q.width;
                terminals(q.base,q.knee,q.arch,q.tip,q.across,width,[&](Vec p,Vec t,Vec side,float l,float r,int joint,Vec d0,Vec d1,float swell){
                    curvedBands(p,t,l,r,{}, {},0.f,1.f,d0,d1,1.f,1.f,swell,
                        [&](Vec a,Vec b,float left,float right,Vec,Vec,float u,float du,auto...){
                            measure.emit(a,b,side,left,right,unsigned(3*j+joint),u,du);
                        });
                });
            }
            seen+=measure.close(hits);
            bulk+=measure.represented(field);
        }
        field.projected=seen*(2.f/(3.14159265f*rays));
        field.packing=bulk>0.f?seen/bulk:0.f;
        field.fold(hits,culms,count);
    }
    void grow(int variant){
        Dice roll{mixBits(uint32_t(variant+1)*973043u)};
        const Habit& form=shape[variant>>3];
        field.cure=.571f*form.straw;
        float phi=roll()*6.283185307f;
        heading=phi;
        Crown::Fold fold;
        int groups=17+int(5.f*roll());
        // Daughters bud along a curved runner. A hummock is compact
        // and more upright, a sedge or dry stolon breaks into several
        // equivalent rooted fans. Age is correlated along the runner.
        float runner=.247f+.219f*roll();
        float skew=roll()-.5f;
        float startBend=.3f+1.251f*roll();
        float shootTurn=.84f+1.092f*roll();
        bool erect=(variant>>3)==2;
        float cluster=erect?.609f:.883f;
        float bias=.726f+.247f*roll();
        float spread=(.719f+.251f*roll())*form.spread;
        float scatter=.189f+.512f*roll();
        float sweep=(roll()-.5f)*(.33f*form.sweep);
        std::vector<float> distances(Sprays::count,-.247f);
        for(int i=0;i<groups;i++){
            float age=(i+.371f)/groups;
            float pitch=(i&1)?-1.f:1.f;
            float run=(.091f+.867f*age)*pitch;
            float turn=phi+startBend*run;
            float phase=turn+shootTurn*((i&2)?-1.f:1.f)+1.263f*(roll()-.5f);
            float length=.689f+.553f*roll()+.173f*std::cos(phi+run*5.2f);
            float reach=(.331f+.596f*age)*length*spread;
            float rise=(1.081f-.514f*age)*length*form.lift;
            float fall=age*(.103f+.294f*roll())*form.fall;
            // New leaves arise in pairs from a short rhizome. The
            // youngest are furled about a tall axis. Older sheaths
            // spread as their ligules open and load the tip.
            // Daughter stools migrate along a rhizome. Successive short
            // shoots form irregular mats between the oldest leaf sheaths.
            float bend=skew*run*run*runner+cluster*(.117f+.139f*roll())*std::sin(phase-phi);
            float offset=cluster*run*runner;
            Vec stool{offset*std::cos(phi)-bend*std::sin(phi),-collar,
                       offset*std::sin(phi)+bend*std::cos(phi)};
            int blades=3+int(roll()*2);
            for(int j=0;j<blades;j++){
                float s=(j+.45f)/blades-.5f;
                float angle=phase+s*(scatter+.49f*roll());
                Vec dir{std::cos(angle),0,std::sin(angle)};
                Vec normal{-dir.z,0,dir.x};
                Vec base=step(stool,normal,.027f*s);
                float r=reach*(.741f+.521f*roll());
                float y=rise*(.627f+.581f*roll())-collar-fall;
                y-=.119f*std::abs(s);
                Vec tip{base.x+dir.x*r+sweep,y,base.z+dir.z*r*bias};
                float mag=dot3(tip,tip);
                if(mag>.8464f)tip=scale(tip,.92f/std::sqrt(mag));
                // A stiff sheath and flexible shoulder. The oldest
                // outer blades turn their tips back toward the soil.
                float bend=.176f*(roll()-.5f);
                Vec knee=step(blend(base,tip,.271f),normal,.54f*bend);
                Vec arch=step(blend(base,tip,.633f),normal,bend);
                float crest=(.119f+.614f*fall+.071f*age)*(1.f-.53f*limit(y))*form.crest;
                knee.y+=crest*(.647f+.117f*age);
                arch.y+=crest*(.863f+.266f*age);
                float cap=dot3(arch,arch);
                if(cap>.8281f)arch=scale(arch,.91f/std::sqrt(cap));
                // A ligule subtends a narrow ribbon. Basal axes furled about
                // the youngest shoot expose less of the actual width.
                // Concentric blades unfurl at different rates. The
                // shorter blades still rolled near the bud have a narrow
                // projected width while older outer ones bear the load.
                float breadth=roll();
                float unfurl=limit(.314f+.237f*age+.173f*float(j)+.351f*breadth);
                float width=(.0131f+.0467f*breadth)*form.width*(.619f+.373f*unfurl);
                float tone=roll();
                const float rollUp=.834f*(roll()-.5f),rollOut=1.537f*(roll()-.5f);
                Vec across=unit(step(step(normal,dir,rollOut),{0,1,0},rollUp));
                // The broadest outer sheaths are a parent and an
                // emerging daughter. Both draw on the same initial
                // span. They open at the ligule and splay distally.
                auto shoot=[&](Vec base,Vec knee,Vec arch,Vec tip,Vec across,float width,float tone,float angle){
                    // Draw and integrate the same blade. Parent width
                    // still controls when a daughter shoot separates.
                    culms[count++]={base,knee,arch,tip,across,width,tone,angle};
                    terminals(base,knee,arch,tip,across,width,[&](Vec a,Vec b,Vec side,float l,float r,auto...){
                        fold.band(a,b,side,l,r);
                    });
                    // A narrow ribbon can miss neighbouring field samples.
                    // Bound the loss by opening the field at the ligule
                    // by 0.27 voxel, tapering to 0.10 at the awn. Only the
                    // optical continuity assay, not the physical ribbon,
                    // uses this reconstruction radius.
                    Sprays::Brick::stem(distances,base,knee,width*.571f+.013f,width*1.163f+.0235f);
                    Sprays::Brick::stem(distances,knee,arch,width*1.163f+.0235f,width*1.207f+.0235f);
                    Sprays::Brick::stem(distances,arch,tip,width*1.207f+.0235f,width*.293f+.009f);
                };
                unsigned seed=mixBits(uint32_t(i*13+j+1)*70163u^roll.h^0x53a9819du);
                auto append=[&](Vec knee,Vec arch,Vec tip,Vec across,float width,float tone,float angle){
                    if(!fibre()){
                        shoot(base,knee,arch,tip,across,width,tone,angle);
                        return;
                    }
                    // Neighbours share the parent's bent axis up to the
                    // ligule. The separate blades unfurl and splay by
                    // different amounts. Their seed is never camera state.
                    Dice leaf{mixBits(seed+uint32_t(count)*0x66be6c55u)};
                    float breadth=limit((width-.007f)*19.2f);
                    int n=2+int(leaf()+1.83f*breadth);
                    for(int k=0;k<n;k++){
                        float sign=(k+.17f+.66f*leaf())/n-.5f;
                        float lateral=sign*(.063f+1.814f*width);
                        float spread=lateral*(1.71f+2.18f*leaf());
                        float roll=leaf()-.5f;
                        float length=.708f+.312f*leaf();
                        float gain=leaf()-.5f;
                        Vec root=step(base,across,.146f*lateral);
                        Vec a=step(blend(root,knee,.43f+.57f*length),across,.375f*lateral);
                        Vec b=step(blend(root,arch,length),across,.47f*spread);
                        Vec c=step(blend(root,tip,length),across,spread);
                        a.y+=.031f*gain;
                        b.y+=.104f*gain;
                        c.y+=.263f*gain;
                        auto fit=[](Vec p){
                            float m=dot3(p,p);
                            return m>.8836f?scale(p,.94f/std::sqrt(m)):p;
                        };
                        Vec side=unit(step(step(across,dir,.617f*roll),{0,1,0},.746f*(leaf()-.5f)));
                        float gauge=.00213f+.00277f*(.65f*std::sqrt(breadth)+.35f*leaf());
                        shoot(root,fit(a),fit(b),fit(c),side,gauge,limit(tone+.413f*(leaf()-.5f)),angle+3.46f*roll);
                    }
                };
                Dice split{seed};
                float aged=unfurl*(.69f+.31f*age);
                float doublet=smooth1((width-.026f)*47.f)*aged;
                if(angle<0.f)normal=scale(normal,-1.f);
                if(split()<doublet*((variant>>3)==2?.48f:1.04f)){
                    float centre=.407f+.261f*split();
                    float reach=.067f+.124f*split();
                    float swing=(.118f+.307f*split())*(split()<.5f?-1.f:1.f);
                    auto fit=[](Vec point,float limit){
                        float v=dot3(point,point);
                        return v<limit*limit?point:scale(point,limit/std::sqrt(v));
                    };
                    auto child=[&](float sign,float share){
                        float sink=sign>0.f?0.f:.047f+.109f*split();
                        float far=sign*reach;
                        Vec lead=step(knee,normal,sign*width*(1.f-share)*.921f);
                        lead=step(lead,{0,1,0},.081f*sink);
                        Vec high=step(arch,normal,.601f*far);
                        high=step(high,{0,1,0},-.267f*sink);
                        Vec endpoint=step(step(tip,normal,far),{0,1,0},-sink);
                        Vec edge=unit(step(step(across,dir,swing*sign),{0,1,0},sign*(split()-.27f)*.571f));
                        float hue=limit(tone+.219f*sign*(split()-.183f));
                        append(fit(lead,.87f),fit(high,.925f),fit(endpoint,.939f),edge,
                               width*share,hue,angle+.591f*sign);
                    };
                    child(1.f,centre);
                    child(-1.f,1.f-centre);
                }else append(knee,arch,tip,across,width,tone,angle);
            }
        }
        field.pack(distances,fold);
        observe();
    }
    static const Sward& model(uint32_t seed){
        static Sward meadow[variants];
        static std::once_flag done[variants];
        int i=int(seed&(variants-1));
        std::call_once(done[i],[i]{meadow[i].grow(i);});
        return meadow[i];
    }
    static Vec pigment(float tone){
        return blend({.567f,.423f,.164f},{.216f,.384f,.103f},tone);
    }
};
    struct RootTint { Vec body{},tip{};float part=0.f,company=0.f; };
    RootTint fieldInk{};
    bool fieldGrass=false;
bool herbField=false;float herbSize=1.f; // set there for a broad plant among the grass
// The low plants and fallen leaves of one root. Their place, size and wind
// stay here. They are made in the plots that are drawn.
struct Shed {
    Vec root,up,east,north,breeze;
    float zone,fade;
    Dice dice;
    int layer;
    float distance,marsh,patchiness;
    plantHabit::Palette climate;
    heath::Dye<float> dye;
    Pasture pasture;
    Vec floor;
    float cold,room,sward,stress,plane;
    bool field,herb;
    decltype(fieldInk) ink;
    decltype(insideShoot) profile;
    decltype(stand) crowd;
    uint32_t emitter;
};
std::vector<Shed> sheds;
const Shed* laterShed=nullptr;       // set: note the plant once its reach is known, and stop there
void enterShed(float reach){
    const Bounds box=project(view,0,focus.camera(laterShed->root),reach);
    const int left=std::max(band.left,box.x0-4),right=std::min(band.right,box.x1+4);
    const int top=std::max(band.first,box.y0-4),bottom=std::min(band.last,box.y1+4);
    if(left>=right||top>=bottom)return;
    const uint32_t name=uint32_t(sheds.size());
    sheds.push_back(*laterShed);
    for(int y=top/plotHeight;y<=(bottom-1)/plotHeight;y++)
        for(int x=left/plotWidth;x<=(right-1)/plotWidth;x++)
            enterPlot(y*plotColumns+x-plotOrigin,name,1);
}
void spreadSheds(const Garden& parent,const Plot& plot){
    const auto profile=insideShoot;
    const auto crowd=stand;
    for(uint32_t name:plot.sheds){
        const Shed& q=parent.sheds[name];
        const size_t first=leaves.size();
        insideShoot=q.profile;stand=q.crowd;stress=q.stress;focus.plane=q.plane;
        fieldGrass=q.field;herbField=q.herb;fieldInk=q.ink;
        litter(q.root,q.up,q.east,q.north,q.breeze,q.zone,q.fade,q.dice,q.layer,q.distance,q.marsh,q.patchiness,
               q.climate,q.dye,q.pasture,q.floor,q.cold,q.room,q.sward);
        for(size_t j=first;j<leaves.size();j++)leaves[j].emitter=q.emitter;
    }
    fieldGrass=herbField=false;
    insideShoot=profile;stand=crowd;
}
// Its own light and dark parts stay, the hue is that of the field.
Vec among(Vec c)const{float y=.3f*c.x+.59f*c.y+.11f*c.z,own=std::max(.05f,.3f*fieldInk.body.x+.59f*fieldInk.body.y+.11f*fieldInk.body.z);
    // leaves lean to the hue of the field; petals, buds and bark keep their own
        float leaf=.68f*limit((c.y/std::max(.02f,std::max(c.x,c.z))-.98f)*7.f);
    // A dry leaf is a leaf too: straw has more red than green, but little blue. Petals are redder, bluer or white.
    const float straw=.80f*limit((c.y/std::max(.02f,c.x)-.70f)*9.f)*limit((.74f-c.z/std::max(.02f,c.y))*7.f);leaf=std::max(leaf,straw);return blend(c,scale(fieldInk.body,std::min(1.18f,.62f+.42f*y/own)),leaf);}
void tussock(Vec root,Vec up,float zone,float fade,Dice dice,float distance,float marsh,float vitality,plantHabit::Palette climate,heath::Dye<float> dye={},Pasture pasture={},float cold=0.f,Vec floor={},float room=9.f,float psammo=0.f,float sward=0.f){
    if(fade<.00001f)return;
    float tone=limit(.211f+zone*.674f+.271f*vitality+.19f*marsh+.26f*(dice()-.5f)-.342f*stress);
    float size=(.733f+.436f*zone+.24f*marsh)*(.848f+.391f*dice());
    // Root reserves spread mature crowns, while young or suppressed
    // tillers are narrow. A wet, waxy sedge rises further before bending.
    float shoot=float(mixBits(dice.h^0x26b871d1u)>>8)*(1.f/16777216.f);
    float standing=.798f+.307f*limit(.5f+vitality)+.173f*shoot;
    // Cold red sedges may be wax-poor. Select them from the wet
    // population itself, independently of their leaf gloss.
    float reed=pasture.sedges/(18.36f+pasture.weight());
    float wet=psammo>0.f?0.f:limit(marsh+.556f*dye.wax+.627f*reed);
    float r=std::min(1.131f,size*standing*(.716f+.561f*dice())*(1.193f-.348f*wet));
    // The mat advances along contours. Most foliage reclines over the
    // soil. Only the water-favoured cohort carries tall reed stems.
    float tuft=smooth1(.232f+.294f*vitality+.877f*wet+.164f*(shoot-.5f));
    float h=std::min(.893f,size*standing*(.349f+.488f*dice())*(.431f+.831f*tuft));
    r=std::min(1.27f,r*(1.146f-.214f*tuft));
    h*=plantHabit::stature(cold,5);
    r*=1.f-.124f*cold;
    if(psammo>0.f){
        h*=.28f+.72f*psammo;
        r*=.30f+.32f*psammo;
    }
    const unsigned look=(mixBits(dice.h^0x71c3a96bu)>>9)&3u;      // young, fountain, bent by the wind, old and laid down
    if(fieldGrass){
        const float u=float(mixBits(dice.h^0x4c957f2du)>>8)*(1.f/16777216.f);
        r*=.52f+.48f*u*u;h*=.70f+.40f*u;
        static constexpr float spreadOf[]={.74f,1.f,.86f,1.16f},riseOf[]={1.20f,1.f,1.04f,.70f};
        r*=spreadOf[look];h*=riseOf[look];
    }
    if(room<3.f){
        // Apply the same restriction to resolved and filtered grass.
        // Leave the root, orientation, age and inherited bend unchanged.
        float scale=std::min(1.f,room/(1.101f*r+1.12f*h));
        r*=scale;
        h*=scale;
    }
    Vec ref=unit(cross3(std::abs(up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},up));
    // The youngest shoots turn with the short grass. A taller reed
    // has a lower bending rate unless stiffened by its thicker tube.
    float stiffness=limit(.461f+.277f*wet+.164f*shoot+.217f*stress-.521f*(h-.313f));
    Vec flow=currentWind.grass(root,ref,cross3(up,ref),stiffness);
    // The compressed crown follows the same soil plane as its exposed
    // ribbons. Wind can bend a culm strongly, but a mat with short
    // sheaths cannot lift an entire rhizome off a hillside.
    Vec bed=dot3(floor,floor)>.0001f?unit(floor):up;
    float posture=std::min(1.f,h/r);
    Vec plane=blend(bed,up,.136f+.508f*posture);
    Vec axis=unit(step(plane,flow,.18f+.394f*posture));
    Vec foot=step(root,up,-.058f*h);
    Vec center=step(foot,axis,Sward::collar*h);
    // Resolve a blade according to its transverse image, even for
    // unusually narrow, wind-lifted grasses. The complementary part
    // remains in the same clump's optical field at every distance.
    float bladePitch=.034f*focal*r/std::max(.23f,distance);
    const bool fibre=Sward::fibre();
    if(fibre)bladePitch=std::clamp(.0076f*r,.0037f,.0096f)*focal/std::max(.23f,distance);
    float resolved=fibre?smooth1((bladePitch-.34f)*1.57f):smooth1((bladePitch-1.f)*.9f);
    // The projected support of the crown, not a metre range alone,
    // determines which ribbons share a filtered optical sample.
    float reduced=distance*(981.f/std::max(1.f,focal));
    float volume=fibre?1.f-resolved:1.f-resolved*(1.f-smooth1((reduced-4.81f)/10.46f));
    float off=1.f-volume;
    // At vanishing support the field already carries the mean area.
    float fineLife=fibre?smooth1((off-.216f)*2.12f):smooth1((off-.041f)*6.19f);
    // A tall crown is still 60 pixels across when the smallest
    // internodes merge. Keep exposed primary shoots in their own
    // projected shape as long as a ribbon has transverse support.
    float primary=smooth1((bladePitch-1.f)*1.f);
    float second=smooth1((bladePitch-1.2f)*1.f);
    float visible=std::max(fineLife,primary);
    // Daughter stools share one strip of soil along the contour.
    // The basal occlusion is a short ellipsoid following that strip.
    Vec pole{float(ephemeris::polar.x),float(ephemeris::polar.y),float(ephemeris::polar.z)};
    Vec leader=cross3(up,step(pole,floor,.65f));
    float yaw=std::atan2(dot3(leader,cross3(up,ref)),dot3(leader,ref));
    uint32_t pedigree=dice.h;
    float bearing=yaw+(dice()-.5f)*(.996f+1.733f*tuft);
    Vec runAxis=step(scale(ref,std::cos(bearing)),cross3(up,ref),std::sin(bearing));
    runAxis=unit(step(runAxis,bed,-dot3(bed,runAxis)));
    static const bool aperture=[](){
        const char* v="1";
        return v&&v[0]=='1'&&v[1]==0;
    }();
    int kind=aperture&&body==0&&ephemeris::enabled()&&foliage::landEnabled()?-9:-1;
    addBlade(view,root,runAxis,r*(.494f+.23f*tuft),r*1.063f,fade*(fieldGrass?.24f:.54f),tone,kind);
    auto before=list.size();
    if(volume>.001f)addBlade(view,center,axis,r,h,fade,float(sprays.size()),19);
    // Mature stools can carry one fertile culm. Its exposure is
    // independent of the width of the leaf ribbons or the worker's
    // screen partition. Seed mass follows the same local water stress.
    float yield=limit(.11f+.763f*vitality+.147f*wet-.31f*stress);
    float stalk=std::min(.966f,.346f*r+.863f*h);
    float plume=smooth1((stalk*focal/std::max(.23f,distance)-10.3f)/18.1f);
    Dice awns{mixBits(pedigree^0x79fd9021u)};
    bool fertile=plume>.0001f&&awns()<yield;
    if(before==list.size()&&visible<.00001f&&!fertile)return;
    unsigned form=Sward::lineage(pedigree,wet,vitality,dye.red);
    const auto& grass=Sward::model(form);
    int profile=(form>>3)==2u?14:13;
    // The deme follows the dominant geographic contour with local
    // divergence. Its orientation is independent of wind, eye and clock.
    Vec tangent=unit(step(ref,axis,-dot3(axis,ref)));
    float angle=bearing-grass.heading;
    Vec east=step(scale(tangent,std::cos(angle)),cross3(axis,tangent),std::sin(angle));
    Vec north=cross3(axis,east);
    Vec ink=community::sleeping(climate.herb(dye.apply(pasture.straw(Sward::pigment(tone),limit(.243f+wet-.513f*stress),tone))),stress);
    float summer=smooth1((stress-.274f)*2.381f);
    Vec thatch=blend({.583f,.426f,.197f},{.285f,.289f,.114f},limit(marsh+.674f*wet));
    ink=blend(ink,thatch,.237f*(1.f-tuft)+summer*(.19f+.359f*(.5f-vitality)));
    ink=scale(ink,.827f+.143f*tuft);
    if(fieldGrass)ink=blend(fieldInk.body,fieldInk.tip,.15f);
    if(psammo>0.f)ink=scale(thatch,.62f+.25f*psammo);
    if(before!=list.size()){
        // Projected blade area grows with both resolved width and
        // opacity. Fourteen neighbours remain per leading blade,
        // two of them resolving in the intermediate cohort.
        float principal=primary*primary+2.f*second*second;
        float exposed=off*fineLife;
        // The tips are visible through each other. Only their clear
        // area should be removed from the unresolved cohort. Fit the
        // overlap by clipping all ribbons against the same bed at
        // twelve inclinations and four physical radii.
        float rest=(1.f-exposed)*(1.f-.381f*(principal/15.f));
        float share=rest+(1.f-rest)*exposed*rest*.538f;
        SprayPose pose{east,north,&grass.field,tone,ink,share};
        pose.fieldGrass=fieldGrass;
        sprays.push_back(pose);
    }
    if(fertile){
        int kind=form>>3;
        float age=limit(.143f+.631f*(.5f-vitality)+.381f*stress+.244f*awns());
        int fruit=kind==2?3:kind==3?(age<.49f?1:4):
                  kind==0?(awns()<.61f?0:2):(wet+.629f*awns()>.613f?5:4);
        Vec chaff=blend({.496f,.277f,.107f},{.873f,.783f,.524f},awns());
        Vec bloom=blend(ink,chaff,.391f+.583f*age);
        Vec side=step(scale(ref,std::cos(angle)),cross3(up,ref),std::sin(angle));
        heading(foot,up,side,flow,stalk,fade*plume,distance,angle,awns,fruit,age,ink,bloom);
    }
    if(visible<.00001f)return;
    // Keep roots fixed. Whole-clump flex rotates the atlas and every
    // resolved blade together. The tip rotates about the second hinge.
    static constexpr float droopOf[]={.05f,.34f,.14f,.40f},leanOf[]={.10f,.16f,.62f,.30f};
    const float droop=fieldGrass?droopOf[look]:0.f,lean=fieldGrass?leanOf[look]:0.f,slim=fieldGrass?.58f+.42f*sward:1.f;
    // The wind of the years blows along the parallels; each tuft was turned a little out of it.
    Vec years=cross3(pole,up);
    years=step(years,ref,.9f*(float(mixBits(pedigree^0x3d8f12c7u)>>8)*(1.f/16777216.f)-.5f));
    years=unit(step(years,up,-dot3(years,up)));
    auto world=[&](Vec p){
        const float rise=std::max(0.f,p.y+Sward::collar),y=p.y-droop*(p.x*p.x+p.z*p.z)*std::min(1.f,1.4f*rise);
        return step(step(step(step(center,east,p.x*r),axis,y*h),north,p.z*r),years,lean*h*rise*rise);
    };
    // The projected union saturates early where two folded blades
    // overlap. Transfer the exposed outer margins more gradually.
    float fill=std::min(1.f,off*(1.271f+volume*(.236f-.501f*volume)));
    float pixels=focal*std::max(r,h)/std::max(.23f,distance);
    float coarse=smooth1((7.13f-reduced)/3.33f)*smooth1((pixels-38.f)/83.f);
    float fine=smooth1((4.19f-reduced)/2.57f)*smooth1((pixels-92.f)/137.f);
    // Resolve the basal plate in its stationary root frame. Even in
    // the wettest wind its constituent fans never skate over the soil.
    Vec acrossRoot=step(scale(ref,std::cos(angle)),cross3(up,ref),std::sin(angle));
    Vec otherRoot=cross3(up,acrossRoot);
    float plate=std::min(r,.743f*r+.257f*h);
    float run=plate/std::max(.73f,dot3(bed,up));
    int stride=fineLife>.00001f?1:second>.00001f?5:15;
    for(int i=0;i<grass.count;i+=stride){
        const auto& leaf=grass.culms[i];
        float leading=i%15==0?primary:i%5==0?second:0.f;
        float show=fade*std::max(fineLife,leading);
        if(show<.0001f)continue;
        // Intersect the lateral offset with the local soil tangent.
        // All basal starts share this plane even on a steep face.
        Vec offset=step(scale(acrossRoot,leaf.base.x),otherRoot,leaf.base.z);
        Vec start=step(step(foot,offset,plate),up,-run*dot3(bed,offset));
        Vec knee=world(leaf.knee),arch=world(leaf.arch);
        float beat=currentWind.flutter(arch,leaf.phase);
        Vec tip=Wind::bendTo(arch,world(leaf.tip),scale(flow,.084f*h*beat));
        Vec across=step(step(scale(east,leaf.across.x),north,leaf.across.z),axis,leaf.across.y);
        if(fieldGrass&&look==3u&&i%3==1)continue;      // an old tuft has lost a third of its shoots
        const float radius=fibre?std::clamp(leaf.width*r*slim,.0015f,.005f):leaf.width*r*slim;
        float width=radius*(fill+(1.f-fill)*leading);
        Vec joints[4];
        grass.field.colours(leaf,ink,tone,fieldGrass,joints);
        constexpr float u[]={0.f,.31f,.68f},span[]={.31f,.37f,.32f};
        Sward::terminals(start,knee,arch,tip,across,width,[&](Vec a,Vec b,Vec side,float l,float r,int j,Vec d0,Vec d1,float swell){
            curvedPatch(a,b,side,l,r,joints[j],joints[j+1],show,leaf.phase,1,u[j],span[j],d0,d1,
                        coarse,fine,swell,profile,fibre);
        });
    }
}
inline void thicket(const Blade& b,V d,F pixel,V& color,F& depth,F t,F dist,F inv)const{
    F span=sqrtF(hi(0.f,-dist)*inv);
    auto visible=(t-span>0.f)&(t-span<depth*1.e6f)&(span>0.f);
    if(!any(visible))return;
    const auto& pose=sprays[int(b.seed)];
    V axis(b.axis),east(pose.east),north(pose.north);
    float r=1.f/b.radius,h=1.f/b.length;
    auto chart=[&](V p){return V(dot(p,east)*r,dot(p,axis)*h,dot(p,north)*r);};
    // The packed stem distance stops at -.247. An unbounded filter
    // eventually paints even that empty exterior. Limit the feather
    // within the represented field and compensate the growth of
    // projected area when the four layers overlap in a wide pixel.
    F aperture=pixel*t*(.847f*r+.306f*h);
    F feather=aperture/sqrtF(1.f+aperture*aperture*(1.f/.09f));
    F width=.048f+feather;
    // The thin fan already leaves the sky between its blades.
    // The correction for a broad, mostly closed sheath opens a hole.
    float overlap=Sward::fibre()?.071f*(1.f-pose.volume)*(1.f-pose.volume)*(1.f-pose.volume):
        .0713f*(1.f-pose.volume)*(1.f-.731f*pose.volume);
    F shell=-overlap-(0.631f*0.481f)*feather*feather/(0.181f+feather);
    const auto& grass=static_cast<const Sward::Crown&>(*pose.shape);
    V p=chart(d*t-V(b.center)),direction=chart(d)*span;
    F highest=hi(p.y-.657f*direction.y,p.y+.379f*direction.y);
    auto broad=aperture>.391f;
    if(!any(visible&(broad|(hi(-1.f,highest)>grass.sill(width,shell)))))return;
    F cover=0.f,offset=0.f;
    auto hit=[&](const Sprays::Field& field,float phase){
        F alpha=sat(.5f+(field.density()+shell)/width);
        F a=alpha*(.824f-.824f*cover);
        cover=cover+a;offset=offset+a*phase;
        return a;
    };
    const auto a=Sprays::sample(*pose.shape,p+direction*(-.657f));
    const auto c=Sprays::sample(*pose.shape,p+direction*(-.316f));
    const auto e=Sprays::sample(*pose.shape,p+direction*.028f);
    const auto g=Sprays::sample(*pose.shape,p+direction*.379f);
    F wa=hit(a,-.657f),wc=hit(c,-.316f),we=hit(e,.028f),wg=hit(g,.379f);
    F s=offset/hi(.00001f,cover);
    F resolved=1.f;
    F measured=sat(1.81f*cover-.329f)*grass.packing;
    if(Sward::fibre()){
        // Broadening the signed field spreads the same leaf area
        // over a growing footprint. Retire the extra support.
        F spread=1.f/(1.f+2.42f*feather);
        float upright=smooth1((b.length*r-.25f)*1.4f);
        float shortStand=smooth1((.72f-b.radius)*2.6f);
        measured=measured*(spread*(.998f+.102f*upright+.179f*shortStand));
    }
    if(any(visible&broad)){
        // The unresolved profile is compact and normalised over the
        // projected unit disk. The linear term moves its centre of
        // area up the culms without changing the integral.
        F seed=grass.projected*sat(1.f-dot(p,p))*(1.f+.773f*p.y);
        F blend=smooth(.391f,1.324f,aperture);
        F core=measured*(1.f-blend);
        measured=core+seed*blend;
        // The unresolved profile is centred on the column's geometric
        // chord. Filter first moments too, including a disappearing tip.
        resolved=core/hi(.00001f,measured);
        s=s*resolved;
    }
    // The ground clips a low stool asymmetrically. Within its filtered
    // margin this shifts projected area towards the silhouette. Leave
    // empty space and the fully opaque limit fixed.
    float flat=smooth1((.857f-b.length*r)*1.473f);
    measured=measured*(1.f+(.084f+.167f*flat)*(1.f-measured));
    F distance=t+span*s;
    // The four samples represent finite slabs of the chord. At the
    // soil contact transfer only the visible share of the mean slab.
    // Its visible centroid moves onto the same shorter interval.
    F mouth=.482f*span;
    F cut=sat(.5f+(depth*1.e6f-distance)/hi(.00001f,mouth));
    F surface=cut*cut*(3.f-2.f*cut);
    s=s-.241f*(1.f-cut);
    distance=t+span*s;
    F alpha=mask(sat(measured*(b.fade*pose.volume)*surface),
                 visible&(distance<depth*1.e6f));
    // A subpixel shoot may be the only sample in this packet. Preserve
    // its measured opacity even when adjacent rays see empty ground.
    if(!any(alpha>0.f))return;
    // Decode normal components only for packets reaching this surface.
    V gradient=(a.gradient()*wa+c.gradient()*wc+e.gradient()*we+g.gradient()*wg)*resolved;
    V pos=p+direction*s;
    // Filter the projected blade directions, retaining their angular
    // spread. A clump is a loose population of the same thin sheets
    // as the close ribbons. The opaque crown treatment would absorb
    // their backlight a second time.
    // Each blade grows on a local radial and vertical scale. Carry
    // the pole by the inverse transpose and preserve its concentration.
    float growth=b.radius/b.length;
    F vertical=gradient.y*growth;
    F radial2=sq(gradient.x)+sq(gradient.z);
    F stretch=sqrtF((radial2+sq(gradient.y))/hi(.000001f,radial2+sq(vertical)));
    V n=(east*gradient.x+axis*vertical+north*gradient.z)*stretch;
    F h0=pos.y+Sward::collar;
    F radius2=pos.x*pos.x+pos.z*pos.z+h0*h0;
    // Every clump, including roots placed by other emitters, asks its
    // real terminal model for the same conditional power.
    Vec mean,slope;
    grass.response(pose.tint,pose.hue,pose.fieldGrass,mean,slope);
    const V energy=V(mean)+V(slope)*(h0-grass.heightMean);
    V paint=dryLeaves(V(sqrtF(hi(0.f,energy.x)),sqrtF(hi(0.f,energy.y)),sqrtF(hi(0.f,energy.z))),b.drought);
    if(Sward::fibre()){
        F straw=smooth(.018f,.151f,paint.x-paint.y*.97f);
        paint=mix(paint,paint*V(.975f,1.083f,1.224f),straw);
    }
    F along=sat(.531f*sat(.947f*h0)+.811f*sqrtF(hi(0.f,radius2)));
    F open=.57f+.43f*along;
    const metropolis::LampWanted lampsFor_(alpha>0.f,10);V power=foliage::flux.shade<4,true>(paint,n,-d,d*distance,open,Sward::fibre()?.071f:.41f);
    color=foliage::flux.composite(color,power,alpha,distance);
    depth=sel(alpha>.48f,distance*1.e-6f,depth);
}

// The floor below the long grass is a separate population. Roots follow
// the measured tangent, which keeps tiny root offsets level on a hillside.
// Preserve the patch seed and individual fragment sequence when
// dropping the closest leaf detail. Only duff surveys each contact.
struct DuffPatch {
    Dice dice;
    float patch,phase,lush,water;
    Vec dried;
    DuffPatch(Dice seed,float zone,float marsh,float nutrient,float stress)
        :dice{mixBits(seed.h^0x07731fdu)}{
        patch=dice();
        phase=dice()*6.283185f;
        lush=limit(.017f+.761f*zone+.41f*marsh+.27f*nutrient+.184f*patch);
        water=limit(.837f*marsh+.794f*lush-.434f*stress);
        dried=blend({.343f,.177f,.061f},{.726f,.623f,.29f},dice());
    }
};
struct DuffFall {
    struct Scrap {
        float angle,age,reach,span,drift,split,width;
        bool timber,broad;
        Dice dice;
    };
    float woody,grass,chill;
    int count;
    DuffFall(Vec normal,float patch){
        const auto stand=ecology::region(normal.x,normal.y,normal.z);
        woody=limit(float(stand.tree())+.357f*float(stand.scrub));
        grass=limit(float(stand.grass)+.753f*float(stand.sedges));
        chill=limit(float(stand.tundra));
        float drop=limit(.309f+.457f*woody+.459f*grass+.426f*patch-.394f*chill);
        count=2+int(6.7f*drop);
    }
    Scrap fragment(const DuffPatch& at,Dice seed,int i)const{
        Dice b{mixBits(seed.h^0xdc1998ebu^uint32_t(i)*0xc9d247edu)};
        float angle=at.phase+float(i)*2.39996323f+(b()-.5f)*1.13f;
        float age=limit(.63f*b()+.314f*at.water+.286f*at.patch);
        float reach=(.043f+.104f*b())*(1.f-.254f*chill);
        float span=(.039f+.087f*b())*(1.f-.258f*age);
        float drift=angle+1.57f+(b()-.5f)*1.617f;
        float choice=b();
        bool timber=choice<.147f*woody;
        bool broad=choice<.111f+.741f*woody-.063f*grass;
        if(broad)span*=.55f;
        float split=b(),width=span*(broad?.173f+.184f*split:.014f+.039f*split);
        return {angle,age,reach,span,drift,split,width,timber,broad,b};
    }
};

void duff(Vec root,Vec normal,Vec slope,Vec breeze,float zone,float fade,
          Dice seed,float dist,float marsh,float nutrient,heath::Dye<float> dye,
          const std::array<double,3>& position){
    const Vec up=unit(diff(normal,slope));
    const Vec east=unit(cross3(std::abs(up.y)<.96f?Vec{0,1,0}:Vec{1,0,0},up));
    const Vec north=cross3(up,east);
    auto radial=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
    fade*=contactShare(dist);
    if(fade<.00001f)return;
    const DuffPatch atRoot(seed,zone,marsh,nutrient,stress);
    Dice dice=atRoot.dice;
    float patch=atRoot.patch,phase=atRoot.phase,lush=atRoot.lush;
    Vec dried=atRoot.dried;
    Vec moss=dye.apply(blend({.321f,.604f,.194f},{.073f,.304f,.158f},dice()));
    Vec green=blend(dried,moss,lush);
    Vec brown=blend({.071f,.043f,.022f},{.049f,.117f,.031f},lush);
    const int count=7+int(10*dice());
    // Four leaves share a crown. Its location uses the geocentric
    // parent record and is re-seated in the ground at that point.
    // The finer geometry consumes no extra draws from the mineral seed.
    Dice branch{mixBits(seed.h^0xb379ffa5u)};
    Vec heel{},bed{},edge{},across{};
    bool rooted=false;
    float heading=0.f,closed=0.f,posture=0.f;
    float water=atRoot.water;
    auto bearing=[&](Vec shift){
        double x=position[0]+shift.x,y=position[1]+shift.y,z=position[2]+shift.z;
        const double px=x,py=y,pz=z;
        double d=std::sqrt(x*x+y*y+z*z);
        x/=d;y/=d;z/=d;
        // The address belongs to the planet, also while the eye walks.
        const LeafSeat seat=surveyed<LeafSeat>(px,py,pz,[&]{
            LeafSeat q;
            Frame pin;pin.atSite(0,x,y,z);
            if(pin.riverWet>.131f||pin.riverJet>1.f||pin.scalarHeight*1.e6<7790.16||
               pin.layers[10].origin*(1.f-pin.riverCover)>.183f)return q;
            q.radius=planets[0][0]*1.e6+pin.scalarHeight*1.e6;
            if(std::abs(q.radius-d)>.047)return q;
            Vec gradient=alluvial::support(pin,13);
            if(pin.riverCover>0.f)gradient=add(scale(gradient,1.f-pin.riverCover),pin.riverSlope);
            gradient=step(gradient,pin.up,-dot3(gradient,pin.up));
            if(dot3(gradient,gradient)>1.77f)return q;
            q.bed=unit(diff(pin.up,gradient));
            q.sound=true;
            return q;
        });
        if(!seat.sound)return false;
        const double r=seat.radius;
        bed=seat.bed;
        if(dot3(bed,up)<.36f)return false;
        heel={float(r*x-view.nearEye[0]*1.e6),float(r*y-view.nearEye[1]*1.e6),
              float(r*z-view.nearEye[2]*1.e6)};
        return true;
    };
    float projected=focal*lensed/std::max(.23f,dist);
    for(int i=0;i<count;i++){
        float radius=.031f+.078f*dice();
        float height=.029f+(.011f+.063f*lush)*dice();
        float length=.023f+.037f*dice();
        float width=.0017f+.0033f*dice();
        Vec shade=scale(green,.561f+.531f*dice());
        float wide=i%5==1?.009f+.012f*dice():0.f;
        if(i%4==0){
            float aim=phase+float(i/4)*2.39996323f+(branch()-.5f)*.739f;
            Vec dir=radial(aim);
            rooted=bearing(scale(dir,radius));
            heading=6.283185f*branch();
            posture=branch();
            closed=limit(.19f+.608f*water+.51f*(branch()-.5f));
            if(rooted){
                edge=unit(step(dir,bed,-dot3(dir,bed)));
                across=cross3(bed,edge);
                addBlade(view,heel,edge,.021f,.031f,fade*.33f,posture,-1);
            }
        }
        float turn=heading+2.39996323f*float(i%4)+.617f*(branch()-.5f);
        float age=limit((float(i%4)+.8f*branch())*.31f+.3f*(.5f-closed));
        float roll=branch()-.5f;
        float curl=branch();
        float streak=branch();
        if(!rooted)continue;
        Vec out=step(scale(edge,std::cos(turn)),across,std::sin(turn));
        Vec side=unit(step(cross3(out,bed),bed,roll*(.357f+.53f*closed)));
        Vec p=step(heel,bed,-.0017f);
        float fan=.156f+.747f*age+.237f*posture;
        float lift=height*(.516f+.421f*closed+.357f*posture-.339f*age);
        float spread=length*(.317f+.896f*fan);
        Vec elbow=step(step(p,bed,lift*(.64f+.31f*age)),out,.237f*spread);
        Vec point=step(step(p,bed,lift),out,spread);
        Vec knee=Wind::bendTo(p,elbow,scale(breeze,.061f*length));
        Vec tip=add(diff(knee,elbow),Wind::bendTo(elbow,point,scale(breeze,.263f*length)));
        Vec middle=scale(diff(tip,p),.5f);
        Vec from=step(scale(diff(knee,p),1.457f),middle,-.457f);
        Vec to=step(scale(diff(tip,knee),1.849f),middle,-.849f);
        Vec ripe=blend(shade,dried,.07f+.49f*age*(1.f-closed));
        Vec mid=blend(brown,ripe,.544f+.257f*curl);
        Vec high=scale(ripe,.758f+.539f*streak);
        float pixels=projected*(length+lift);
        float unfold=smooth1((pixels-17.f)*.037f);
        float refine=smooth1((pixels-83.f)*.0106f);
        if(wide>0.f){
            // A decaying evergreen retains its raised primary vein.
            float half=wide*(.619f+.434f*water);
            Vec starter=blend(p,knee,.273f);
            this->patch(p,knee,side,.00113f,.00069f,brown,mid,fade,turn,0);
            curvedPatch(starter,knee,side,half,half,mid,ripe,fade,turn,3,0,.382f,
                        scale(from,.727f),scale(middle,.727f),unfold,refine,0.f,17);
            curvedPatch(knee,tip,side,half,half,ripe,high,fade,turn,3,.382f,.618f,
                        middle,to,unfold,refine,0.f,17);
        }else{
            float half=width*(.63f+.437f*water+.307f*streak);
            curvedPatch(p,knee,side,.513f*half,half,brown,mid,fade,turn,1,0,.497f,
                        from,middle,unfold,refine,.047f*half,13);
            curvedPatch(knee,tip,side,half,.000057f,mid,high,fade,turn,1,.497f,.503f,
                        middle,to,unfold,refine,.071f*half,13);
        }
    }
    // Last year's sheaths and leaves collect around the standing
    // crowns. Sample the soil at both ends of each blade and under its
    // highest fold. Gaps in the skin remain visible between fragments.
    float settle=fade*smooth1((3.216f-dist)*.647f);
    if(settle>.001f&&!outside(root,.239f)){
        const DuffFall fall(normal,patch);
        const float woody=fall.woody;
        for(int i=0;i<fall.count;i++){
            const auto leaf=fall.fragment(atRoot,seed,i);
            Dice b=leaf.dice;
            float age=leaf.age,span=leaf.span,drift=leaf.drift;
            Vec scatter=scale(radial(leaf.angle),leaf.reach);
            Vec run=radial(drift);
            if(!bearing(step(scatter,run,-.5f*span)))continue;
            Vec start=step(heel,bed,-.00117f);
            Vec low=bed;
            if(!bearing(step(scatter,run,.5f*span)))continue;
            Vec end=step(heel,bed,-.00068f);
            Vec high=bed;
            if(dot3(low,high)<.551f||!bearing(scatter))continue;
            Vec chord=diff(end,start);
            float chord2=dot3(chord,chord);
            if(chord2<.00017f||chord2>2.42f*span*span)continue;
            Vec axis=scale(chord,1.f/std::sqrt(chord2));
            if(std::abs(dot3(axis,bed))>.74f)continue;
            Vec side=unit(cross3(axis,bed));
            Vec center=blend(start,end,.5f);
            float at=dot3(diff(heel,center),bed);
            if(std::abs(at)>.011f+.13f*span)continue;
            bool timber=leaf.timber,broad=leaf.broad;
            float cover=limit((1.f-.026f*age)*(.913f-.487f*water-.257f*woody));
            float split=leaf.split,width=leaf.width;
            float arch=span*(.034f+.219f*b())*(1.f-.713f*age);
            float rise=std::max(.00047f,at)+arch;
            Vec mid=step(center,bed,rise);
            mid=step(mid,side,.317f*width*(b()-.5f));
            Vec twist=unit(step(side,bed,(b()-.5f)*(.337f+.429f*split)));
            Vec brown=blend({.108f,.072f,.021f},{.491f,.291f,.137f},b());
            Vec base=blend(brown,dried,broad?.177f:cover);
            Vec tip=scale(blend(base,dried,.536f*b()),1.f-.39f*age);
            Vec flank=scale(base,.79f+.427f*b());
            float power=settle*(.876f+.123f*b());
            float detail=smooth1((span*projected-16.f)*.038f);
            float fine=smooth1((span*projected-76.f)*.013f);
            float r=.000779f+span*.0219f*split;
            if(timber){
                mid=step(center,bed,std::max(.00017f,at)+arch*.27f);
                wood(start,mid,r,power,split,.793f);
                wood(mid,end,r*.793f,power,split,.38f);
                width=2.07f*r;
            }else if(broad){
                Vec stem=blend(start,mid,.271f);
                this->patch(start,mid,side,r,.53f*r,brown,tip,power,drift,0);
                Vec first=diff(mid,stem),last=diff(end,mid);
                Vec together=scale(add(first,last),.5f);
                Vec foot=step(scale(first,1.53f),together,-.53f);
                Vec tail=step(scale(last,1.43f),together,-.43f);
                curvedPatch(stem,mid,twist,width,width,base,flank,power,drift,3,0,.417f,
                            foot,together,detail,fine,0.f,17);
                curvedPatch(mid,end,twist,width,width,flank,tip,power,drift,3,.417f,.583f,
                            together,tail,detail,fine,0.f,17);
            }else{
                Vec tangent=scale(chord,.5f);
                Vec from=step(tangent,bed,2.f*rise),to=step(tangent,bed,-2.f*rise);
                float r0=width*(.471f+.39f*split);
                float r1=width*(.071f+.796f*b());
                curvedPatch(start,mid,twist,r0,width,base,flank,power,drift,1,0,.5f,
                            from,tangent,detail,fine,.041f*width,13);
                curvedPatch(mid,end,twist,width,r1,flank,tip,power,drift,1,.5f,.5f,
                            tangent,to,detail,fine,.037f*width,13);
            }
            // Only the part actually lifted above the soil can shelter
            // its receiver. Loose straw throws a much narrower shadow.
            float shadow=power*(broad?.439f:.304f);
            addBlade(view,heel,axis,width*1.14f+rise*.548f,span*.547f,shadow,split,-1);
        }
    }
    if(patch>.786f){
        int pebbles=3+int(5.f*dice());
        float pigment=dice();
        for(int i=0;i<pebbles;i++){
            Vec out=radial(phase+i*2.39f+.39f*dice());
            Vec offset=step(scale(out,.047f+.084f*dice()),up,-.004f);
            float r=.009f+.018f*dice();
            Vec axis=unit(step(up,out,.471f*(dice()-.5f)));
            float rise=r*(.416f+.49f*dice());
            float tone=.79f*pigment+.21f*dice();
            // The sprig tangent can miss the bed even over a few
            // centimetres. Seat each flake in the pressure surface at
            // its own radial address. Exclude open water and bare cuts.
            double x=position[0]+offset.x;
            double y=position[1]+offset.y;
            double z=position[2]+offset.z;
            const double px=x,py=y,pz=z;
            double d=std::sqrt(x*x+y*y+z*z);
            x/=d;y/=d;z/=d;
            const FlakeSeat seat=surveyed<FlakeSeat>(px,py,pz,[&]{
                FlakeSeat q;
                Frame chip;
                chip.atSite(0,x,y,z);
                if(chip.riverWet>.131f||chip.riverJet>1.f)return q;
                q.head=planets[0][0]*1.e6+chip.scalarHeight*1.e6-clastDepth(chip);
                q.wet=chip.riverWet;
                q.rind=detritusAt(chip,0.f,0.f);
                q.dry=true;
                return q;
            });
            if(!seat.dry)continue;
            double shift=seat.head-d-.241*rise;
            if(std::abs(shift)>.101)continue;
            Vec point{float((d+shift)*x-view.nearEye[0]*1.e6),
                      float((d+shift)*y-view.nearEye[1]*1.e6),
                      float((d+shift)*z-view.nearEye[2]*1.e6)};
            size_t first=list.size();
            addBlade(view,point,axis,r,rise,fade,tone,marsh>.62f?16:14);
            // The rock belongs to the point, living cover and gravel to the root.
            if(list.size()>first)list[first].rind=seat.rind|
                (uint32_t(.5f+63.f*limit(zone))<<16)|(uint32_t(.5f+31.f*marsh)<<5)|
                uint32_t(.5f+31.f*std::clamp(seat.wet,0.f,1.f));
            addBlade(view,point,up,1.56f*r,1.56f*r,fade*.9f,pigment,-1);
        }
    }
    if(patch>.31f&&patch<.339f&&lush>.427f){
        int number=1+int(4*dice());
        for(int i=0;i<number;i++){
            Vec out=radial(phase+i*2.394f);
            Vec point=step(step(root,out,.016f+.072f*dice()),up,-.016f);
            float height=.061f+.067f*dice();
            Vec center=step(step(point,up,height),out,.019f*dice());
            wood(point,center,.0063f,fade,.352f);
            Vec axis=unit(step(up,out,.16f*dice()));
            float r=height*(.31f+.104f*dice());
            addBlade(view,center,axis,r,r*.49f,fade,dice(),20);
        }
    }
    if(patch<.111f){
        // Sclerotia and seed pods still carrying their dried, split husks.
        for(int i=0;i<3;i++){
            Vec out=radial(phase+i*2.41f);
            Vec point=step(step(root,out,.032f+.056f*dice()),up,-.007f);
            float r=.009f+.011f*dice();
            wood(point,step(step(point,out,r*1.35f),up,r*1.18f),r*.6f,fade,patch);
        }
    }
}
