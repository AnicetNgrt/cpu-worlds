static constexpr float runnerRange=18.4f;
static float shortResidual(float distance){
    return 1.f-smooth1((runnerRange-distance)/(.37f*runnerRange));
}
// Beyond nine metres two neighbours merge into one blade of double width,
// beyond twenty those two again, so a far tuft is a few broad spikes.
// The foot inside a closed stand goes. Each blade has its own turn.
struct FarBlades {
    float merge,foot;
    static float turn(float amount,float order){
        return smooth1((amount*1.3f-(order-std::floor(order)))*(1.f/.3f));
    }
};
// Whether a blade rooted here can be left out. The planted bed leaves out none.
struct EveryBlade {
    static constexpr bool every=true;
    bool operator()(Vec,float)const{return false;}
};
// The straight edges behind such a test. A ball at p is beyond one of
// them when dot(n,p)+d>c*radius. The length of n is c, in the same units.
struct BladeRim {
    static constexpr int most=12;
    Vec n[most]{};
    float d[most]{-1.f,-1.f,-1.f,-1.f},c[most]{};
    int some=4;
    bool beyond(Vec p,float radius)const{
        for(int i=0;i<some;++i)if(dot3(n[i],p)+d[i]>c[i]*radius)return true;
        return false;
    }
};
template<class Exact> struct Edged {
    static constexpr bool every=false;
    BladeRim rim;
    Exact exact;
    bool operator()(Vec p,float radius)const{return exact(p,radius);}
};
template<class Exact> static Edged<Exact> edged(const BladeRim& rim,Exact exact){return {rim,exact};}
// The edges of outside(), for roots that focus.camera() still has to shift.
BladeRim viewRim(float more)const{
    BladeRim q;
    const Vec shift=focus.camera(Vec{0.f,0.f,0.f});
    const auto edge=[&](int i,Vec across,float slope,float cap){
        q.n[i]=step(across,view.forward,-slope);
        q.d[i]=dot3(q.n[i],shift)-cap*more;
        q.c[i]=cap;
    };
    edge(0,view.up,upper,topCap);
    edge(1,scale(view.up,-1.f),lower,bottomCap);
    if(columnsClipped){
        edge(2,view.right,rightLimit,rightCap);
        edge(3,scale(view.right,-1.f),leftLimit,leftCap);
    }
    return q;
}
// The edges of SunBrush::reaches().
BladeRim shadowRim()const{
    constexpr float rate=SunBrush::rate;
    BladeRim q;
    const auto edge=[&](int i,Vec across,float scaled,float gap){
        q.n[i]=scale(across,scaled);q.d[i]=gap-2.f;q.c[i]=rate;
    };
    edge(0,brush.a,-rate,float(brush.xMin)-brush.x0);
    edge(1,brush.a,rate,brush.x0-float(brush.xMax));
    edge(2,brush.b,-rate,float(brush.yMin)-brush.y0);
    edge(3,brush.b,rate,brush.y0-float(brush.yMax));
    static_assert(4+sizeof(brush.sides)/sizeof(brush.sides[0])<=BladeRim::most);
    for(int k=0;k<brush.sideCount;++k){
        const auto& s=brush.sides[k];
        q.n[q.some]=add(scale(brush.a,rate*s.x),scale(brush.b,rate*s.y));
        q.d[q.some]=s.x*brush.x0+s.y*brush.y0-s.cut;
        q.c[q.some++]=rate;
    }
    return q;
}
// The resolved ribbons and the stand's volume use one measured anatomy.
// Neither the leaf stations nor their branching depend on projection.
// Every blade has nine draws of its own, so the others stay as they are
// when one is merged into its neighbour or cannot touch this strip.
template<class Emit,class Miss=EveryBlade> static void runners(Vec center,Vec up,Vec east,Vec north,Vec soilNormal,
    Vec breeze,Vec living,Dice r,int count,float length,float bladeRadius,float footRadius,
    float startAngle,float spread,float water,float mat,float coverage,Emit emit,float snow=0.f,float simplify=0.f,FarBlades far={},Miss miss={}){
    // Two neighbours joined twice are four times as wide.
    const float stout=2.42f*bladeRadius*(far.merge>0.f?4.f:1.f)+.006f;
    if constexpr(!Miss::every)
        if(miss.rim.beyond(center,1.02f*footRadius+1.01f*length+stout))return;
    // In dry ground whole blades have cured, side by side with live ones.
    const float cure=community::cured(water);
    Vec cured=living,faded=living;
    if(cure>0.f){
        cured=blend(living,Vec{.560f,.480f,.350f},.85f);
        faded=blend(living,Vec{.36f,.39f,.23f},.85f);
    }
    // The draws of sixteen blades, then one look at where they all stand.
    alignas(64) float draw[9][16]={};
    unsigned live=0;
    for(int k=0;k<count;++k){
        const int lane=k&15;
        if(!lane){
            // Every plot of the picture that a tuft can reach asks for these numbers again: sixteen blades at a time, each from
            // the seed of the tuft and its own place in it.
            const I name=addi(ivec(k),_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15));
            const I seeds=peri::hash(addi(ivec(int(r.h)),muli(name,int(0x9e3779b1u))));
            for(int j=0;j<9;++j)
                _mm512_store_ps(draw[j],(toF(shr(peri::hash(addi(seeds,ivec(int(unsigned(j+1)*0x85ebca77u)))),8))*F(0x1p-24f)).v);
            live=0xffffu;
            if constexpr(!Miss::every){
                // The same station as below, to a hundredth of its distance
                // from the centre. Only a blade that lies beyond an edge by
                // more than twice that is dropped. The rest are asked exactly.
                const auto drawn=[&](int j){return F(_mm512_load_ps(draw[j]));};
                const F order=F(float(k))+F(_mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15));
                const F outer=(order+drawn(1))*F(1.f/float(count));
                const F phi=F(startAngle)+F(2.39996323f)*order+(drawn(0)-F(.5f))*F(.49f);
                const V outward=V(east)*peri::sine(phi+F(1.57079633f))+V(north)*peri::sine(phi);
                const V heading=outward+peri::cross(V(up),outward)*((drawn(6)-F(.5f))*F(1.08f+2.42f*mat));
                const V flat=heading-V(soilNormal)*peri::dot(heading,V(soilNormal));
                const F size=peri::dot(flat,flat);
                const F away=F(footRadius)*(outer+F(mat)*(peri::sqrtF(outer)-outer));
                const V root=V(center)+flat*(away/peri::sqrtF(size));
                const F room=F(1.01f*length)*(F(.69f)+F(.31f)*drawn(3))*(F(1.f)-F(.21f)*outer)+F(stout)+F(.02f)*away;
                unsigned gone=0;
                for(int i=0;i<miss.rim.some;++i)gone|=peri::dot(V(miss.rim.n[i]),root)+F(miss.rim.d[i])>F(miss.rim.c[i])*room;
                live=~(gone&unsigned(size>F(.1f)));
            }
        }
        if(!(live>>lane&1u))continue;
        // Phyllotaxis with individual variations, independent of draw order.
        const float phi=startAngle+2.39996323f*k+(draw[0][lane]-.5f)*.49f;
        const float outer=(k+draw[1][lane])/float(count);
        float radius=bladeRadius*(.68f+.53f*draw[2][lane]);
        const float run=length*(.69f+.31f*draw[3][lane])*(1.f-.21f*outer);
        const float bend=spread*(.27f+outer*(1.07f+.29f*mat))+.31f*draw[4][lane];
        const float drag=.57f+.49f*draw[5][lane];
        const float turn=draw[6][lane],phase=6.283185307f*turn;
        const float ripe=.20f*(draw[7][lane]-.5f);
        const float tone=.86f+.23f*draw[8][lane];
        if(far.merge>0.f&&(k&1||k+1<count)){
            const float joined=FarBlades::turn(far.merge,.618034f*(k>>1)+.159155f*startAngle);
            if(k&1&&joined>=1.f)continue;
            radius*=k&1?1.f-joined:1.f+joined;
        }
        if(far.merge>1.f&&!(k&1)&&(k&2||k+2<count)){
            const float joined=FarBlades::turn(far.merge-1.f,.618034f*(k>>2)+.159155f*startAngle+.53f);
            if(k&2&&joined>=1.f)continue;
            radius*=k&2?1.f-joined:1.f+joined;
        }
        const Vec outward=step(scale(east,std::cos(phi)),north,std::sin(phi));
        const Vec side=cross3(up,outward);
        const float station=outer+mat*(std::sqrt(outer)-outer);
        const float pitch=.028f+(.147f+.24f*mat)*outer;
        // A runner can put out leaves across its bearing. Set the
        // station in the soil plane before applying any wind load.
        const Vec heading=step(outward,side,(turn-.5f)*(1.08f+2.42f*mat));
        const Vec bedAxis=unit(step(heading,soilNormal,-dot3(heading,soilNormal)));
        Vec a=step(center,bedAxis,footRadius*station);
        // No point of a blade is farther from its root than its arc.
        if(miss(a,1.01f*run+2.f*radius+.004f))continue;
        // One blade in nine has a tip of straw.
        const float straw=7.13f*turn-std::floor(7.13f*turn)>.89f?.46f:0.f;
        const float dry=limit((1.f-water)*.71f+.33f*outer+ripe+straw);
        const float lot=41.f*turn-std::floor(41.f*turn);
        const Vec pigment0=scale(lot<cure?lot<.25f*cure?faded:cured:living,tone);
        const float cut=far.foot>0.f?FarBlades::turn(far.foot,.618034f*k+.159155f*startAngle+.37f):0.f;
        const Vec pigment1=scale(blend(pigment0,Vec{.560f,.480f,.350f},dry),1.234f);      // with the foot below the mean of community::tipAverage()
        // Advance the local tangent by equal angles. Integrate the
        // loaded directions at constant arclength, with a clamped root.
        constexpr int spans=3;
        constexpr float stepSize=1.f/spans;
        const float dc=std::cos(bend*stepSize),ds=std::sin(bend*stepSize);
        float c=std::cos(pitch),s=std::sin(pitch);
        Vec prev=step(scale(up,c),outward,s);
        Vec baseTint=scale(pigment0,.56f);       // dark feet under light tips
        float before=radius*(.54f+.21f*turn);
        const float first=radius*(1.06f-.13f*turn);
        const float second=radius*(.59f+.274f*turn);
        float low=-.006f-snow;
        // In the limit make the upper two thirds a single trapezoid.
        // With radii (base,first,second,tip), three equal spans have
        // area proportional to base + 2*first + 2*second + tip.
        // The two-span model gives base + 3*joint + 2*tip.
        // Transfer width at the one-third joint to preserve the integral.
        const float tip=radius*.012f;
        const float paired=(2.f*(first+second)-tip)*(1.f/3.f);
        const float joint=first+simplify*(paired-first);
        for(int j=1;j<=spans;++j){
            const float t=j*stepSize;
            const float old=c;
            c=c*dc-s*ds;
            s=s*dc+old*ds;
            const Vec arc=step(scale(up,c),outward,s);
            const Vec next=unit(step(arc,breeze,drag*t*(2.f-t)));
            const Vec b=step(a,unit(add(prev,next)),run*stepSize);
            const float after=j==1?joint:j==2?second:tip;
            const Vec tipTint=blend(pigment0,pigment1,t*t);
            const float start=(j-1)*stepSize;
            if(j==2&&simplify>0.f){
                // Locate the original tip before simplifying. The root,
                // tip and wind response must not shift as detail falls.
                const Vec last=step(scale(up,c*dc-s*ds),outward,s*dc+c*ds);
                const Vec tangent=unit(step(last,breeze,drag));
                const Vec end=step(b,unit(add(next,tangent)),run*stepSize);
                const Vec color=blend(pigment0,pigment1,1.f);
                if(simplify>=1.f){
                    emit(a,end,side,before,tip,baseTint,color,coverage,phase,1,
                         stepSize,2.f*stepSize,prev,tangent,rootedLeaf,true);
                }else{
                    // Bring the joint onto the final chord before it goes.
                    const Vec mid=blend(b,blend(a,end,.5f),simplify);
                    const float width=after+simplify*(.5f*(paired+tip)-after);
                    const Vec shade=blend(tipTint,blend(baseTint,color,.5f),simplify);
                    const Vec axis=blend(next,blend(prev,tangent,.5f),simplify);
                    emit(a,mid,side,before,width,baseTint,shade,coverage,phase,1,
                         stepSize,stepSize,prev,axis,rootedLeaf,true);
                    emit(mid,end,side,width,tip,shade,color,coverage,phase,1,
                         2.f*stepSize,stepSize,axis,tangent,rootedLeaf,true);
                }
                break;
            }
            if(!(snow>0.f)){
                if(j==1&&cut>0.f){
                    // Hidden behind the neighbours: the foot shortens upwards.
                    if(cut<1.f)emit(blend(a,b,cut),b,side,before+cut*(after-before),after,
                        blend(baseTint,tipTint,cut),tipTint,coverage,phase,1,
                        start+cut*stepSize,(1.f-cut)*stepSize,blend(prev,next,cut),next,rootedLeaf,true);
                }else emit(a,b,side,before,after,baseTint,tipTint,coverage,phase,1,
                      start,stepSize,prev,next,rootedLeaf,true);
            }else{
                // Both the eye and the shadow brush see just the part
                // above the pack, including a tip dipping back under it.
                const float high=dot3(diff(b,center),soilNormal)-(.006f+snow);
                if(low>0.f||high>0.f){
                    const float u=low<0.f?low/(low-high):0.f;
                    const float v=high<0.f?low/(low-high):1.f;
                    emit(blend(a,b,u),blend(a,b,v),side,before+u*(after-before),
                         before+v*(after-before),blend(baseTint,tipTint,u),blend(baseTint,tipTint,v),
                         coverage,phase,1,start+u*stepSize,(v-u)*stepSize,
                         blend(prev,next,u),blend(prev,next,v),rootedLeaf,true);
                }
                low=high;
            }
            before=after;
            a=b;
            baseTint=tipTint;
            prev=next;
        }
    }
}

// Folded litter trapped by the existing root collars. Duff surveys
// each scrap separately at arm's length. Its fine and intermediate
// representatives use the surveyed local tangent and two contacts.
void woodlandFall(const Germ& g,Vec east,Vec north,float edge,float fade,float burial){
    const Root& bed=g.site;
    const float wood=bed.understory()-bed.pastureShare();
    if(!(wood>0.f&&edge>.072f))return;
    const bool fine=g.layer==3;
    // Both layers carry the same low fragments. The surrounding
    // intermediate plants can protrude through deeper snow.
    if(!fine&&burial>0.f){
        const float parent=snowExposure(burial,4);
        if(!(parent>0.f))return;
        fade*=snowExposure(burial,3)/parent;
    }
    // The old scraps retire first. The next population takes their
    // place and transfers to the wider root grid with the short plants.
    const float remaining=fine?contactShare(g.dist)*smooth1((3.216f-contactSpan(g.dist))*.647f):
        smooth1((runnerRange-g.dist)/(.37f*runnerRange));
    fade*=1.f-remaining;
    if(fade<.001f)return;
    const float woodland=limit(wood/cover::runnerCover);
    Dice seed{mixBits(g.seed^0xdc1998ebu)};
    // One retained windfall per short collar. The larger tuft traps
    // a row of such leaves, bounded by the two physical cell sizes.
    const int count=int(woodland*(fine?1.f:.674f/.139f)+seed());
    if(!count)return;
    const Vec soil=unit(diff(bed.up,bed.slope));
    // The short collar retains the largest broad blade from its
    // original scatter. Its anchor and pigments survive the change in
    // detail, even though its contact heights use the local tangent.
    DuffFall::Scrap chosen{};
    Vec dry{};
    if(fine){
        const DuffPatch atRoot(g.dice,bed.zone,bed.marsh,bed.patchiness,bed.aridity);
        const DuffFall fall(bed.up,atRoot.patch);
        for(int i=0;i<fall.count;++i){
            const auto leaf=fall.fragment(atRoot,g.dice,i);
            if(leaf.timber||!leaf.broad||leaf.reach+.84f*leaf.span>edge)continue;
            if(leaf.span*leaf.width>chosen.span*chosen.width)chosen=leaf;
        }
        if(!(chosen.width>0.f))return;
        dry=atRoot.dried;
        east=unit(cross3(std::abs(soil.y)<.96f?Vec{0,1,0}:Vec{1,0,0},soil));
        north=cross3(soil,east);
    }
    const float wet=limit(1.09f*bed.marsh+.713f*bed.zone-.364f*bed.aridity);
    const float phase=seed()*6.283185307f;
    for(int i=0;i<count;++i){
        Dice b=chosen.dice;
        float turn=chosen.drift,age=chosen.age,span=chosen.span;
        float split=chosen.split,width=chosen.width;
        Vec center,axis;
        if(fine){
            auto radial=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
            center=step(g.base,radial(chosen.angle),chosen.reach);
            axis=radial(turn);
        }else{
            b={mixBits(seed.h^uint32_t(i+1)*0xc9d247edu)};
            turn=phase+i*2.39996323f+(b()-.5f)*1.13f;
            const Vec a=step(scale(east,std::cos(turn)),north,std::sin(turn));
            const Vec scatter=unit(step(a,soil,-dot3(a,soil)));
            const Vec across=cross3(scatter,soil);
            const float angle=(b()-.5f)*1.617f;
            axis=step(scale(across,std::cos(angle)),scatter,std::sin(angle));
            age=limit(.63f*b()+.314f*wet+.286f*(bed.patchiness+.5f));
            span=std::min(.99f*edge,(.032f+.048f*std::sqrt(b()))*(1.f-.258f*age));
            const float radius=std::min(edge-.84f*span,.104f*(.31f+.69f*b()));
            center=step(g.base,scatter,radius);
            split=b();
            width=span*(.173f+.184f*split);
        }
        const Vec side=cross3(axis,soil);
        const float rise=span*(.034f+.219f*b())*(1.f-.713f*age);
        const Vec start=step(center,axis,-.5f*span);
        const Vec end=step(center,axis,.5f*span);
        const Vec mid=step(step(center,soil,rise),side,.317f*width*(b()-.5f));
        const Vec twist=unit(step(side,axis,(b()-.5f)*(.337f+.429f*split)));
        const Vec brown=blend({.108f,.072f,.021f},{.491f,.291f,.137f},b());
        const Vec dried=fine?dry:blend({.343f,.177f,.061f},{.726f,.623f,.29f},b());
        const Vec base=blend(brown,dried,.177f);
        const Vec tip=scale(blend(base,dried,.536f*b()),1.f-.39f*age);
        const Vec flank=scale(base,.79f+.427f*b());
        const float area=fade*(.876f+.123f*b());
        // Both sides of the arch have their own incidence. Preserve
        // the raised rib, reverse-light transmission and curled margins.
        const Vec first=diff(mid,start),last=diff(end,mid);
        const Vec seam=scale(add(first,last),.5f);
        const Vec foot=step(scale(first,1.53f),seam,-.53f);
        const Vec tail=step(scale(last,1.43f),seam,-.43f);
        patch(start,mid,twist,.117f*width,width,base,flank,area,turn,1,0.f,.5f,foot,seam,17);
        patch(mid,end,twist,width,.047f*width,flank,tip,area,turn,1,.5f,.5f,seam,tail,17);
        addBlade(view,center,axis,width*1.14f+rise*.548f,span*.547f,area*.439f,split,-1);
    }
}

// Grass that casts nothing on the fine shadow map is not made with its
// tuft. Every fan of blades leaves its root, its wind and its dice here and
// is entered in the plots of the picture it can reach, like the shoots of
// the trees. Whoever draws first in a plot makes its blades.
struct Fan {
    Vec center,up,east,north,soil,breeze,living;
    Dice dice;
    int count;
    float length,blade,foot,angle,spread,water,mat,coverage,burial,simplify;
    FarBlades far;
    decltype(insideShoot) profile;
    Stand crowd;
    float stress,plane;
    uint32_t emitter;
};
std::vector<Fan> fans;
template<class Miss> void raiseFan(const Fan& q,Miss miss){
    runners(q.center,q.up,q.east,q.north,q.soil,q.breeze,q.living,q.dice,q.count,q.length,q.blade,q.foot,
            q.angle,q.spread,q.water,q.mat,q.coverage,[&](auto... args){patch(args...);},q.burial,q.simplify,q.far,miss);
}
// A fan near the eye does two things. Its shadow goes on the fine map now,
// if it can reach the map at all, without making a leaf. Its blades are
// made in the plots that are drawn. Both follow the same runners.
void growFan(Fan q,bool casts,bool hidden,float radius){
    if(body!=0||!leafColumns||(plots.empty()&&slice<=0)){
        const size_t first=leaves.size();
        raiseFan(q,EveryBlade{});
        atRoot(first,q.soil,radius);
        return;
    }
    // A blade starts on the disk of the foot and is never longer than its arc.
    const float room=q.foot+1.05f*q.length+1.5f*q.blade+.03f+q.burial;
    const Vec middle=step(q.center,q.up,.3f*q.length);
    if(casts&&brush.reaches(middle,room)){
        const bool was=brush.hidden;
        brush.hidden=true;
        // The shadow of a tuft needs its area, not each of its folds: from three metres on straight blades, from four on two
        // neighbours joined into one of double width, by the same rule as in the picture farther out.
        Fan caster=q;
        if(!(q.burial>0.f)){
            const float away=std::sqrt(dot3(q.center,q.center));
            caster.simplify=std::max(q.simplify,smooth1((away-3.f)*.5f));
            caster.far.merge=std::max(q.far.merge,smooth1((away-4.f)*(1.f/3.f)));
        }
        raiseFan(caster,edged(shadowRim(),[&](Vec root,float run){return !brush.reaches(root,run);}));
        brush.hidden=was;
    }
    if(hidden)return;
    const Bounds box=project(view,0,focus.camera(middle),room);
    const int left=std::max(band.left,box.x0-4),right=std::min(band.right,box.x1+4);
    const int top=std::max(band.first,box.y0-4),bottom=std::min(band.last,box.y1+4);
    if(left>=right||top>=bottom)return;
    const auto& p=insideShoot;
    if(!q.emitter)q.emitter=disk(p.at,q.soil,radius,p.sky,p.main,p.warm);
    const uint32_t name=uint32_t(fans.size());
    fans.push_back(q);
    for(int y=top/plotHeight;y<=(bottom-1)/plotHeight;y++)
        for(int x=left/plotWidth;x<=(right-1)/plotWidth;x++)
            enterPlot(y*plotColumns+x-plotOrigin,name,0);
}
// In the garden of one plot: the blades that can touch it, no others.
void spreadFans(const Garden& parent,const Plot& plot){
    const auto profile=insideShoot;
    const auto crowd=stand;
    // Nearest first. A tuft whose whole place lies behind seven layers of
    // nearer ones is not made. No tuft counts for more than one layer.
    static thread_local std::vector<uint64_t> order;
    order.clear();
    for(uint32_t name:plot.fans){
        const Vec& p=parent.fans[name].center;
        const float away=dot3(p,p);
        uint32_t bits;std::memcpy(&bits,&away,sizeof bits);
        order.push_back(uint64_t(bits)<<32|name);
    }
    std::sort(order.begin(),order.end());
    constexpr int cell=4,wide=plotWidth/cell,tall=plotHeight/cell;
    constexpr float closed=7.f;
    const int left=band.left/plotWidth*plotWidth,top=band.first/plotHeight*plotHeight;
    float layers[wide*tall]{},own[wide*tall]{};
    for(uint64_t key:order){
        const Fan& q=parent.fans[uint32_t(key)];
        focus.plane=q.plane;
        const float room=q.foot+1.05f*q.length+1.5f*q.blade+.03f+q.burial;
        const Bounds box=project(view,0,focus.camera(step(q.center,q.up,.3f*q.length)),room);
        const int x0=std::max(band.left,box.x0-4),x1=std::min(band.right,box.x1+4);
        const int y0=std::max(band.first,box.y0-4),y1=std::min(band.last,box.y1+4);
        if(x0>=x1||y0>=y1)continue;
        const int u0=(x0-left)/cell,u1=(x1-1-left)/cell,v0=(y0-top)/cell,v1=(y1-1-top)/cell;
        // The leaf cells of the plot, 16 by 8 pixels, where this tuft still finds an open place. Its blades go into no others: whether
        // it is made at all follows from the rectangle the plants are kept for, what a cell shows must not.
        static_assert(plotWidth==64&&plotHeight==32&&cell==4);
        unsigned bins=0;
        for(int v=v0;v<=v1;++v)for(int u=u0;u<=u1;++u)if(layers[v*wide+u]<closed)bins|=1u<<(v/2*4+u/4);
        if(!bins)continue;
        openBins=bins;
        const size_t first=leaves.size();
        insideShoot=q.profile;stand=q.crowd;stress=q.stress;
        const auto count=[&](Vec a,Vec b,Vec side,float r0,float r1){
            const Vec face=cross3(diff(b,a),side);
            for(int k=0;k<4;++k){
                const Vec p=focus.camera(blend(a,b,.125f+.25f*k));
                const float z=dot3(p,view.forward);
                if(!(z>.1f))continue;
                const float scaleUp=focal/z;
                const int x=int(std::floor(.5f*view.w+dot3(p,view.right)*scaleUp))-left;
                const int y=int(std::floor(.5f*view.h-dot3(p,view.up)*scaleUp))-top;
                if(x<0||y<0||x>=plotWidth||y>=plotHeight)continue;
                const float area=.25f*(r0+r1)*std::abs(dot3(face,p))/z*scaleUp*scaleUp;
                own[y/cell*wide+x/cell]+=area*q.coverage*(1.f/(cell*cell));
            }
        };
        runners(q.center,q.up,q.east,q.north,q.soil,q.breeze,q.living,q.dice,q.count,q.length,q.blade,q.foot,
                q.angle,q.spread,q.water,q.mat,q.coverage,
                [&](Vec a,Vec b,Vec side,float r0,float r1,auto... rest){
                    patch(a,b,side,r0,r1,rest...);
                    count(a,b,side,r0,r1);
                },q.burial,q.simplify,q.far,
                edged(viewRim(1.5f*q.blade+.02f+q.burial),
                    [&](Vec root,float run){return outside(focus.camera(root),run+1.5f*q.blade+.02f+q.burial);}));
        for(size_t j=first;j<leaves.size();j++)leaves[j].emitter=q.emitter;
        for(int v=v0;v<=v1;++v)for(int u=u0;u<=u1;++u){
            const int k=v*wide+u;
            layers[k]+=std::min(1.f,own[k]);
        }
        std::fill(std::begin(own),std::end(own),0.f);
    }
    openBins=~0u;
    insideShoot=profile;stand=crowd;
}

struct GrassPigment {
    Vec live;
    float water,yield;
    Vec mean()const{
        return community::tipAverage(live,water);
    }
};
static GrassPigment grassPigment(const Root& bed){
    const auto& p=bed.pasture;
    const float grass=limit((p.grass+.60f*p.tundra+.37f*p.scrub+p.sedges)*(1.f/193.f));
    const float patchiness=std::clamp(bed.patchiness,-1.f,1.f);
    const float water=community::shootWater(bed.aridity,bed.marsh,patchiness);
    const float yield=community::shootAge(bed.zone,water,grass,patchiness);
    const Vec tissue=community::culm<Vec>(water,yield,float(p.grass),float(p.tundra),
                                          float(p.scrub),float(p.sedges));
    const Vec living=community::sleeping(heath::unpack(bed.pigment).apply(tissue),bed.aridity);
    return {living,water,yield};
}

// Where the ground feeds a root, its stand is closed, also with a small share of grass or trees in the map. Not on steep
// rock, on ground without any share or in drought: the same limits as Root::sward().
static float closedStand(const Root& bed,float water){
    const float held=std::max(bed.understory(),bed.pastureShare()),open=1.f-smooth1(bed.understory()*3.f);
    return .90f*smooth1((water-.10f)*3.f)*smooth1(bed.zone*8.f)*smooth1(held*12.f)*
        (1.f-open*smooth1((bed.aridity-.86f)*7.f))*(1.f-smooth1((dot3(bed.slope,bed.slope)-.17f)*1.21f));
}
// Cold makes tundra short and open. Where trees or meadow grass grow, a cool summer still closes the sward.
static float chilled(const Root& bed,float cold){
    // Only grass beyond what seedbed() adds to fed ground, by its share against the cold plants.
    const auto& p=bed.pasture;
    const float meadow=smooth1((p.grass-44.f)*(1.f/52.f))*p.grass/std::max(1.f,float(p.grass+p.tundra+p.sedges));
    return limit(cold)*(1.f-.65f*std::max(meadow,smooth1(bed.understory()*8.f)));
}
// Fields of three to ten metres with a height of their own. Short tufts, tall ones and far heads ask the same field.
static float fieldHeight(const Germ& g){
    if(!(g.radius>0.))return .97f;
    return .66f+.62f*smooth1(.5f+1.7f*(heapGrid(g.dir,g.radius*(1./6.5),70207)-.5f));
}
// Heaps on top of it. Below 0 feet or a scythe have been there: lawns and the edges of ways keep their old low height.
static float heapHeight(float field,float heap,float low){
    const float wild=smooth1(1.f+heap*(1.f/.15f));
    return low+(field*(.86f+.28f*std::max(0.f,heap))-low)*wild;
}
// Fine shoots and the volumetric stand have one distribution of
// heights, colours, blade counts, widths and curvatures. In particular
// no nominal tuft size is needed when measuring a coarser bed.
struct RunnerShape {
    int count=0;
    Dice dice{};
    float length,high,bladeRadius,footRadius,startAngle,spread,parched,fill;
    Vec living;
};
static RunnerShape runnerShape(bool shortGrass,unsigned seed,float heap,float field,float residual,float room,
                               float standLife,float water,float yield,float cold,float limitRadius,float stands,Vec live){
    Dice r{mixBits(seed^0x92628771u)};
    const float establish=(.24f+.76f*yield)*(.37f+.63f*water);
    const float fill=standLife*(1.f-.52f*limit(cold));
    if(r()>room*(establish+(1.f-establish)*fill))return {};
    const float maturity=.76f+.48f*r();
    const float length=std::min(limitRadius,(shortGrass?.290f+.100f*fill:.400f+.080f*fill)*maturity*
        (.62f+.38f*yield)*(1.f-.52f*limit(cold)));
    if(length<.032f)return {};
    // Heaps rise above the gaps. The foot of a tuft keeps the width of
    // the even stand, so a gap is lower but not bare.
    const float low=(shortGrass?(.181f+.065f*fill)*(.64f+.80f*heap)/(.290f+.100f*fill):(.297f+.052f*fill)*(.80f+1.2f*heap)/(.400f+.080f*fill))*
        (.51f+.49f*yield)/(.62f+.38f*yield)*(1.f-.34f*limit(cold))/(1.f-.52f*limit(cold));
    const float high=std::min({limitRadius,shortGrass?.52f:.75f,length*stands*heapHeight(field,heap,low)*
        (shortGrass?1.f:1.f+.25f*residual)});
    const float gauge=shortGrass?.0060f:.0070f;
    const float variation=.77f+.37f*r(),hydration=.73f+.27f*water;
    const float closedRadius=(gauge+.0032f*standLife)*variation*hydration;
    const float bladeRadius=(gauge+.0032f*standLife)*variation*hydration*(.45f+.55f*stands);
    // The parent stays fixed as the camera moves. Spare
    // leaf area goes into distinct stems across the root disk.
    const int count=(shortGrass?7:5)+int(2.f*yield+2.f*r()+(shortGrass?4.f:2.f)*fill);
    // Fewer, longer and broader blades that bend over: they cover more ground than many short ones.
    const float startAngle=r()*6.283185307f, spread=.72f+.50f*r();
    // Neighbouring tufts differ in hue, heaps catch more light than gaps
    // and about every fourth tuft has begun to dry from its tips.
    const uint32_t lot=mixBits(seed^0x7a3d10c5u);
    const float hue=float(lot&1023u)*(1.f/1023.f)-.5f;
    const float parched=community::spent(float(lot>>10&1023u)*(1.f/1023.f),water);
    const float glow=.84f+.32f*std::max(0.f,heap);
    const Vec living={live.x*glow*(1.f+.34f*hue),live.y*glow*(1.f+.08f*hue),
                      live.z*glow*(1.f-.26f*hue)};
    // Productive runners place daughter shoots over a disk on the soil.
    // Keep the entire added reach on this side of a surveyed verge.
    const float roomLeft=std::max(0.f,limitRadius-high-.006f-1.21f*closedRadius);
    const float footRadius=standLife>0.f?std::min(roomLeft,(.115f+.40f*standLife)*length):.115f*length;
    return {count,r,length,high,bladeRadius,footRadius,startAngle,spread,parched,fill,living};
}
// Relative coordinates in metres. Only the plant centre is transformed by
// the moving camera. Each leaf has a fixed root and a conserved arc length.
void rootedGrass(const Germ& g,const Stock& stock,Vec up,Vec east,Vec north,Vec breeze,float limitRadius,
                 float cold,float coverage,float shadow,bool hidden,float mat,float burial,float opened,bool culled){
    // Beside this share, but not beside the whole picture: its dry stalks still throw their shadow.
    const float edge=(view.h+5.f)*view.tanHalf/view.h;
    const bool gone=culled||(hidden&&std::abs(dot3(view.up,g.base))>dot3(view.forward,g.base)*edge+1.73f*g.pad*std::sqrt(1.f+edge*edge));
    const Root& bed=g.site;
    if(!(bed.zone>0.f && coverage>.001f && limitRadius>.044f) || bed.psammo()>0.f)return;
    cold=chilled(bed,cold);
    const bool shortGrass=g.layer==3;
    const float grade2=dot3(bed.slope,bed.slope);
    const float room=1.f-smooth1((grade2-.42f)*.77f);
    if(!(room>0.f))return;
    if(!hidden&&mat>0.f&&bed.understory()>0.f)
        woodlandFall(g,east,north,limitRadius,coverage*room,burial);
    // What lies outside this strip and off its fine shadow map leaves no
    // trace here. Ask for the room of the tuft, then of each blade, before
    // it is bent, not for each of its pieces afterwards.
    const auto away=[&](Vec p,float r){
        return (hidden||outside(focus.camera(p),r))&&!(shadow>0.f&&brush.reaches(p,r));
    };
    if(away(g.base,shortGrass?.80f:1.35f))return;
    // At its far limit a tuft does not turn into a veil. It keeps full
    // colour and sinks into the clump, each tuft at its own distance.
    // Their mean follows the share that pastureStand() takes over.
    const float range=shortGrass?runnerRange:38.f;
    const float veil=smooth1((range-g.dist)/(.37f*range));
    if(!(veil>0.f))return;
    coverage=std::min(1.f,coverage/veil);
    // The tall ones thin out over a wide ring, so that no line shows.
    const float leave=shortGrass?.68f:.56f;
    const float stands=1.f-FarBlades::turn(limit((g.dist-leave*range)/((.99f-leave)*range)),
        float(mixBits(g.seed^0x51c2e9d7u)>>8)*0x1p-24f);
    if(!(stands>.04f))return;
    // The pastoral reserve records relative stand composition. Sparse
    // understory survives under an open canopy, hardy sedges in wet soil.
    const auto& leaf=stock.culm;
    const float water=leaf.water,yield=leaf.yield;
    // The cell has already passed the biome census. Shaded
    // ground is patchy because its occupied fraction is lower. The
    // live runners within an occupied patch still form a closed stool.
    const float standLife=std::max({mat,opened,closedStand(bed,water)});
    mat=standLife;      // the blades are laid out for the stand they form
    const auto plan=runnerShape(shortGrass,g.seed,g.heap,fieldHeight(g),shortResidual(g.dist),room,
                                standLife,water,yield,cold,limitRadius,stands,leaf.live);
    if(!plan.count)return;
    const auto [count,r,length,high,bladeRadius,footRadius,startAngle,spread,parched,fill,living]=plan;
    const Vec soilNormal=stock.soil;
    const Vec center=step(g.base,soilNormal,-.006f);
    // Runners, daughters beside the root and last year's stalks.
    if(away(g.base,std::max(.76f*length+1.01f*high,shortGrass?0.f:std::max(.29f+1.18f*high,.68f))+15.f*bladeRadius))return;
    // Interception over the projected crown at mean half-leaf height.
    // The high resolution primary shadow already accounts for this part.
    const float crownRadius=mat>0.f?footRadius+high*(.085f+.15f*spread):high*(.20f+.15f*spread);
    const float area=count*bladeRadius*high*1.12f/(3.14159265f*crownRadius*crownRadius);
    auto interception=[&](Vec light){
        const float h=dot3(light,up);
        const float cross=.47f*std::sqrt(std::max(0.f,1.f-h*h))+.23f;
        return coverage*(1.f-std::exp(-area*cross/std::max(.20f,h)))*smooth1(h*12.f);
    };
    const auto other=ephemeris::sun().amber;
    const float resolved=shadow*brush.light*smooth1((6.88f-g.dist/lensed)*(1.f/3.08f));
    const auto oldProfile=insideShoot;
    const auto oldStand=stand;
    const bool wasHidden=brush.hidden;
    const float oldStrength=brush.strength;
    const float height=high*.84f;
    insideShoot={g.base,up,1.f/height,interception(sun)*(1.f-resolved),
        interception(Vec{float(other.x),float(other.y),float(other.z)}),coverage*(1.f-std::exp(-.51f*area))};
    stand={area*coverage,height,g.base,up};
    const auto ownProfile=insideShoot;
    const auto ownStand=stand;
    brush.strength=shadow;
    brush.hidden=hidden;
    // Keep snow intersections, the contact brush and the finest
    // blades unchanged. The projected and real distances are distinct.
    const float simplify=shortGrass && burial<=0.f && shadow<=0.f
        ?smooth1((g.dist-8.8f)*.40f):!shortGrass && burial<=0.f && shadow<=0.f
        ?smooth1((g.dist-14.f)*.25f):0.f;
    // The foot goes only inside a closed stand, seen from the side.
    FarBlades far{};
    far.merge=limit((g.dist-9.f)*(1.f/3.5f))*limit(1.f-8.f*shadow)+limit((g.dist-20.f)*(1.f/7.f));
    if(far.merge>0.f&&mat>0.f&&burial<=0.f){
        const float wanted=(.115f+.40f*standLife)*length;
        const float steep=std::abs(dot3(g.base,soilNormal))/std::sqrt(std::max(.01f,dot3(g.base,g.base)));
        // A tall tuft shows its dark foot again once the short grass has gone.
        far.foot=std::min(1.f,far.merge)*(shortGrass?1.f:1.f-shortResidual(g.dist))*smooth1((fill-.35f)*2.5f)*smooth1((footRadius/wanted-.6f)*3.f)*
            (1.f-smooth1((steep-.35f)*3.f));
    }
    growFan({center,up,east,north,soilNormal,breeze,living,r,count,high,bladeRadius,footRadius,
            startAngle,spread,limit(water-parched),mat,coverage,burial,simplify,far,
            insideShoot,stand,stress,focus.plane,collector.attach()},shadow>0.f,hidden,crownRadius);
    // Last year's flowering stalks stand knee high over the dry sward, in
    // groups where the bed holds a little more water, never evenly.
    const float stalks=!shortGrass&&!gone&&limitRadius>.7f?
        smooth1((bed.patchiness+.04f)*7.f)*smooth1(community::cured(water)*3.f)*fill*smooth1((26.f-g.dist)/8.f):0.f;
    if(stalks>.05f){
        Dice seed{mixBits(g.seed^0x5d3b91c7u)};
        if(seed()<stalks){
            insideShoot=ownProfile;stand=ownStand;      // not those of the last daughter
            const int culms=3+int(4.f*seed());
            const float tall=(.33f+.19f*seed())*(1.f-.34f*limit(cold));
            const float bearing=6.283185307f*seed(),lean=.16f+.18f*seed();
            const Vec straw=blend({.545f,.452f,.232f},{.660f,.560f,.330f},seed());
            growFan({center,up,east,north,soilNormal,breeze,straw,Dice{mixBits(seed.h)},
                culms,tall,.0019f,.24f*tall,bearing,lean,1.f,0.f,coverage*smooth1((26.f-g.dist)/8.f),
                burial,0.f,{},insideShoot,stand,stress,focus.plane,collector.attach()},shadow>0.f,hidden,crownRadius);
        }
    }
    brush.hidden=wasHidden;
    brush.strength=oldStrength;
    stand=oldStand;
    insideShoot=oldProfile;
}

// Fit the two shorter populations to an upright stand in metres. The
// root, slope, stature and local deflection are supplied by each site.
// Place the vertical cells entirely above the soil plane.
struct GrassStand: Sprays::Brick {
    static constexpr float width=1.77f,height=.51f,burial=.217f;
    static float top(float tall){return .330f+.118f*limit(tall);}
    static constexpr int side=41,layers=8,plane=side*side,cells=plane*layers;
    static constexpr float pitch=2.f*width/(side-1),rise=.064f;
    std::vector<uint32_t> blades;
    float lift=0.f,tilt=0.f,shortArea=0.f,tallArea=0.f;
    struct Tissue {
        float low=0.f,high=0.f;
        Vec pole{};
    };
    // Both the optical density volume and the unresolved material
    // receive these very same full-resolution ribbons. No merged blades
    // enter the measurement, including when a parent is subpixel.
    template<class Sink> static void population(unsigned family,Vec living,float water,Sink add,float standLife=0.f){
        // A cell of the owning stand and both its seed pitches, in
        // physical metres. SeedShell chooses their offsets, order and
        // radial admission just as it does on the live geocentric grid.
        constexpr Vec up{0,1,0},east{1,0,0},north{0,0,1};
        const double R=planets[0][0]*1.e6;
        const double span=sowCell(5),x0=span*family;
        for(int layer=3;layer<5;layer++){
            const double pitch=sowCell(layer);
            int i0=int(std::floor(x0/pitch)),i1=int(std::floor((x0+span)/pitch));
            for(int j=0;j*pitch<span;++j){
                SeedShell::visit<false>(1,2,0,1.,R,pitch,i0,i1,1,j,layer,0,[&](const int*,const double* dir,Dice dice,float){
                    const double x=R*dir[2]-x0,z=R*dir[0];
                    if(x<0.||x>=span||z<0.||z>=span)return;
                    const Vec root={float(x-.5*span),-.006f,float(z-.5*span)};
                    const float heap=community::Grain(x,z,family).here();
                    // A unit stand. Recruitment and snow at the actual
                    // site are applied by the owner at compositing time.
                    auto shape=runnerShape(layer==3,dice.h,heap,1.f,0.f,1.f,standLife,water,1.f,0.f,
                                           std::numeric_limits<float>::max(),1.f,living);
                    if(!shape.count)return;
                    auto ribbon=[&](auto... args){add(layer!=3,args...);};
                    runners(root,up,east,north,up,{},shape.living,shape.dice,shape.count,shape.high,shape.bladeRadius,
                            shape.footRadius,shape.startAngle,shape.spread,limit(water-shape.parched),standLife,1.f,ribbon);
                });
            }
        }
    }
    void grow(unsigned family){
        std::vector<Tissue> bed(cells);
        population(family,{},1.f,[&](bool tall,Vec p,Vec q,Vec sideDir,float r0,float r1,auto...){
            // Integrate the same three spans as a foreground
            // leaf. Retain the pole in the physical soil frame.
            const Vec d=diff(q,p),raw=cross3(d,sideDir);
            const float area=std::sqrt(dot3(raw,raw));
            if(!(area>1.e-7f))return;
            const Vec pole=scale(raw,(raw.y<0.f?-1.f:1.f)/area);
            const int steps=1+int(2.f*std::sqrt(dot3(d,d))/rise);
            const float cut=1.f/steps;
            for(int j=0;j<steps;++j){
                const float t=(j+.5f)*cut;
                const Vec at=step(p,d,t);
                if(at.y<0.f)continue;
                const float x=(at.x+width)/pitch,z=(at.z+width)/pitch,y=at.y/rise;
                const int u=int(x),v=int(z),w=int(y);
                if(x<0.f||z<0.f||u>=side-1||v>=side-1||w>=layers-1)continue;
                const float left=x-u,front=z-v,top=y-w;
                const float mass=2.f*area*cut*(r0+t*(r1-r0));
                auto add=[&](Tissue& site,float weight){
                    (tall?site.high:site.low)+=weight;
                    site.pole=step(site.pole,pole,weight);
                };
                for(int k=0;k<2;++k)for(int l=0;l<2;++l){
                    auto* row=&bed[(w+k)*plane+(v+l)*side+u];
                    const float a=mass*(k?top:1.f-top)*(l?front:1.f-front);
                    add(row[0],a*(1.f-left));
                    add(row[1],a*left);
                }
            }
        });
        float shortSum=0.f,longSum=0.f;
        for(int i=0;i<cells;++i){
            const float x=(i%side)*pitch/width-1.f,z=(i/side%side)*pitch/width-1.f;
            const float y=(rise*(i/plane)-burial)/height;
            const float boundary=i<plane||i>=cells-plane?.5f:1.f;
            const float mass=boundary*limit((1.f-x*x-y*y-z*z)*(.5f/Sprays::stepSize));
            shortSum+=mass*bed[i].low;
            longSum+=mass*bed[i].high;
        }
        // Keep the measured area of both populations across changes
        // in sampling pitch. Store the two tangent moments directly
        // and fit the upright moment against height in this population.
        constexpr float cell=pitch*pitch*rise;
        // A missing child has zero area. Rescaling back to a nominal
        // area here used to undo any change to the actual blade widths.
        shortArea=shortSum;tallArea=longSum;
        const float k=1.f/cell,j=k;
        blades.resize(cells);
        values=blades.data();
        auto pack=[](float x){return uint32_t(std::clamp(x+.5f,0.f,255.f));};
        float s=0.f,t=0.f,tt=0.f,h=0.f,ht=0.f;
        for(int i=0;i<cells;++i){
            const auto& q=bed[i];
            const Vec n=scale(q.pole,1.f/std::max(1.e-12f,q.low+q.high));
            const float m=q.low*k+q.high*j,d=rise*(i/plane);
            s+=m;t+=m*d;tt+=m*d*d;h+=m*n.y;ht+=m*n.y*d;
            blades[i]=pack(12.f*k*q.low)|(pack(12.f*j*q.high)<<8)|
                      (pack(128.f+127.f*n.x)<<16)|(pack(128.f+127.f*n.z)<<24);
        }
        tilt=(ht*s-h*t)/std::max(1.e-8f,tt*s-t*t);
        lift=s>0.f?(h-t*tilt)/s:0.f;
    }
    inline Sprays::Field read(V p)const{
        // Tetrahedral interpolation over a soil-aligned grid. Clamp
        // even inactive rays before computing the four addresses.
        auto index=[](F n,int count){return lo(count-1.001f,hi(n,0.f));};
        F x=index((p.x+1.f)*(.5f*(side-1)),side);
        F z=index((p.z+1.f)*(.5f*(side-1)),side);
        F y=index((p.y*height+burial)*(1.f/rise),layers);
        F a=floorF(x),b=floorF(z),c=floorF(y);
        F u=x-a,v=z-b,w=y-c;
        F high=hi(u,hi(v,w)),low=lo(u,lo(v,w)),mid=u+v+w-high-low;
        F first=sel(u>v,sel(u>w,1.f,plane),sel(v>w,side,plane));
        F last=sel(u>v,sel(v>w,plane,side),sel(u>w,plane,1.f));
        constexpr int end=1+side+plane;
        I base=toI(a+b*side+c*plane);
        Sprays::Cell sample{base,addi(base,toI(first)),addi(base,toI(end-last)),addi(base,ivec(end)),
                            1.f-high,high-mid,mid-low,low};
        return sample.sample(values);
    }
    static constexpr unsigned families=8;
    static const GrassStand& model(unsigned seed){
        static GrassStand field[families];
        static std::once_flag done[families];
        const unsigned family=seed%families;
        std::call_once(done[family],[family]{field[family].grow(family);});
        return field[family];
    }
};
// Blade kinds 25 through 31 belong to birds and the reservoir.
static constexpr int grassStand=32;
static float snowExposure(float depth,int layer){
    const float reach=layer==3?.035f:layer==4?.09f:layer==5?.16f:layer==1?.40f:.26f;
    return smooth1(1.f-depth/reach);
}
static void standAxes(Vec soil,uint32_t seed,Vec& east,Vec& north){
    const Vec x=unit(cross3(std::abs(soil.y)<.96f?Vec{0,1,0}:Vec{1,0,0},soil));
    const float a=6.283185307f*float(mixBits(seed)>>8)*0x1p-24f;
    east=step(scale(x,std::cos(a)),cross3(soil,x),std::sin(a));
    north=cross3(soil,east);
}
// The near tufts ask swardHeap() at their roots, a clump asks it over its
// whole ground. So a heap stays where it is when the blades give way to it,
// and neighbouring clumps carry one common surface.
static std::shared_ptr<const Mounds> standMounds(const double* dir,double radius,Vec soil,uint32_t seed){
    auto field=std::make_shared<Mounds>();
    Vec east,north;
    standAxes(soil,seed,east,north);
    const double e[3]={east.x,east.y,east.z},n[3]={north.x,north.y,north.z};
    for(int k=0;k<64;++k){
        const double x=Mounds::half*((k&7)*(2./7.)-1.),z=Mounds::half*((k>>3)*(2./7.)-1.);
        double p[3];
        for(int i=0;i<3;++i)p[i]=dir[i]*radius+e[i]*x+n[i]*z;
        const double r=std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
        for(double& v:p)v/=r;
        field->at[k]=uint16_t(65535.f*limit(swardHeap(p,r))+.5f);
        // Below 0 inside a wall, so that its face lies where it is between two points.
        float space=1.f;
        civ::growth().beside(p,r,1.,[&](civ::D3,float gap,float high,float low){if(high>=-.12f)space=std::min(space,std::max(gap,low));});
        field->room[k]=uint8_t(127.5f*(std::max(-1.f,space)+1.f));
        field->left[k]=uint8_t(255.f*limit(unworn(p,r))+.5f);
    }
    return field;
}
// A table of the ground of a clump, read between its points along standAxes().
template<class T> static float groundAt(const T* field,float x,float z){
    constexpr float pace=3.5f/Mounds::half;
    const float u=std::clamp(x*pace+3.5f,0.f,6.999f),v=std::clamp(z*pace+3.5f,0.f,6.999f);
    const int i=int(u),j=int(v),k=i+8*j;
    const float a=u-i,b=v-j;
    const float low=field[k]+(float(field[k+1])-field[k])*a,high=field[k+8]+(float(field[k+9])-field[k+8])*a;
    return low+(high-low)*b;
}
// The meadow beyond its short tufts. Each clump root carries heads over its own
// square metres. Place, height and life of a head follow from the seed of the
// root alone. Their number falls with the square of the distance and their
// blades widen with it, so a pixel meets about as much grass as before.
static float headed(float distance){
    return smooth1((distance-11.6f)*(1.f/6.8f))*(1.f-smooth1((distance-92.f)*(1.f/16.f)));
}
void meadowHeads(const Germ& g,const Stock& stock,Vec up,Vec east,Vec north,Vec breeze,float limitRadius,
                 float cold,float coverage,float burial,float opened){
    const Root& bed=g.site;
    if(!(g.dist>11.6f&&g.dist<110.f&&bed.zone>0.f&&coverage>.001f)||bed.psammo()>0.f)return;
    const float grade2=dot3(bed.slope,bed.slope);
    const float room=1.f-smooth1((grade2-.42f)*.77f);
    cold=chilled(bed,cold);
    const float life=std::max({stock.mat,opened,closedStand(bed,stock.culm.water)}),fill=life*(1.f-.52f*limit(cold));
    const float snow=burial>0.f?snowExposure(burial,3):1.f;
    if(!(room*fill*snow>.01f))return;
    // The veil of the clump at its far end is not for solid blades.
    coverage=std::min(1.f,coverage/std::max(.001f,smooth1((111.f-g.dist)*(1.f/41.07f))));
    const auto& leaf=stock.culm;
    const float water=leaf.water,yield=leaf.yield;
    const Vec soil=stock.soil;
    Vec along,across;
    standAxes(soil,g.seed,along,across);
    const float grown=1.60f*(.62f+.38f*yield)*(1.f-.52f*limit(cold))*snow,field=fieldHeight(g),
        shorter=(.51f+.49f*yield)/(1.60f*(.62f+.38f*yield))*(1.f-.34f*limit(cold))/(1.f-.52f*limit(cold));
    const float gauge=(.0039f+.0033f*life)*(.73f+.27f*water)*1.95f*std::max(1.f,g.dist*(1.f/12.5f))*(1.f+.40f*smooth1((g.dist-16.f)*(1.f/14.f)));
    const float steep=std::abs(dot3(g.base,soil))/std::sqrt(std::max(.01f,dot3(g.base,g.base)));
    // One piece for a blade: its foot stands in the body of the clump.
    FarBlades far{};
    far.foot=burial>0.f?0.f:(1.f-smooth1((steep-.35f)*3.f))*smooth1((fill-.35f)*2.5f);
    const float simplify=burial>0.f?0.f:1.f;
    const auto other=ephemeris::sun().amber;
    const Vec companion{float(other.x),float(other.y),float(other.z)};
    const auto oldProfile=insideShoot;
    const auto oldStand=stand;
    // Heads of one root where the first of them stand. Seen from the side they stand one before the other; whoever looks down on
    // the meadow from a deck or a hill sees the ground between them, so there more of the same row stand.
    const float crop=46.f*(1.f+1.5f*smooth1((steep-.22f)*3.2f));
    for(int j=0;j<crop;++j){
        const float reach=12.5f*std::sqrt(crop/(j+.5f));
        if(1.2f*reach<=g.dist)break;      // and all that follow end nearer
        Dice r{mixBits(g.seed^(0x3c6ef35fu+uint32_t(j)*0x9e3779b9u))};
        const float born=11.6f+4.3f*r(),end=std::min(reach,88.f+20.f*r());
        const float stands=limit(crop-j)*smooth1((g.dist-born)*(1.f/2.5f))*(1.f-smooth1((g.dist-end)/(.2f*end)));
        const float lot=r(),place=r(),turn=6.283185307f*r(),size=.76f+.48f*r(),kind=r(),hue=r()-.5f,dried=r(),
            variation=.77f+.37f*r(),angle=6.283185307f*r(),spread=.56f+.38f*r();
        r();
        const int blades=5;
        if(!(stands>0.f)||lot>=room*fill)continue;
        const float offset=1.12f*std::sqrt(place),x=offset*std::cos(turn),z=offset*std::sin(turn);
        const float left=g.mounds?groundAt(g.mounds->left,x,z)*(1.f/255.f):1.f;
        if(lot>=room*fill*left)continue;      // feet keep a track clear
        float heap=g.mounds?groundAt(g.mounds->at,x,z)*(1.f/65535.f):g.heap;
        if(g.mounds)heap+=std::min(0.f,g.heap)*(1.f-limit(heap*10.f));      // the table ends at 0: trodden ground is below
        const bool tall=kind<.22f;
        // Each head asks for its own room. One wall two metres off took the heads from the whole clump.
        const float space=g.mounds?groundAt(g.mounds->room,x,z)*(1.f/127.5f)-1.f:limitRadius-offset;
        const float length=std::min((tall?.297f+.052f*fill:.181f+.065f*fill)*size*grown,space*(1.f/1.80f));      // at full height, so none goes while it grows
        const float high=std::min({tall?.75f:.52f,std::max(.05f,2.04f-offset-(.072f+.31f*fill)*length-1.5f*gauge),      // no tip beyond the 2.1 m of shoot()
            length*stands*heapHeight(field,heap,shorter*(.84f+(tall?.60f:.96f)*heap))*(.35f+.65f*smooth1((left-.5f)*2.5f))});      // and what stands beside it short
        if(high<.008f||length<.032f)continue;
        const Vec foot=step(step(g.base,along,x),across,z);
        // The whole head, its foot disk too: what is left out must not depend on the rectangle the plants are kept for.
        if(outside(focus.camera(foot),(.072f+.31f*fill)*length+1.05f*high+.05f+3.f*gauge))continue;
        const float clear=smooth1((g.dist-16.f)*(1.f/14.f));
        // Seen from the side a head has the green of the grass around it, only one in sixteen is dry: lighter ones were yellow specks.
        // From above, where they are the crisp part of the meadow, they keep their light.
        const float above=clear*smooth1((steep-.22f)*3.2f),plain=hue>.44f?0.f:clear-above,tint=hue*(1.f-.7f*plain);
        const float glow=(.84f+.32f*std::max(0.f,heap))*(1.f+above*(.20f+.75f*(size-.76f)))*(1.f-.08f*plain),
            parched=community::spent(dried,water)*(1.f-.85f*plain)-.6f*plain*(1.f-water);
        const Vec living={leaf.live.x*glow*(1.f+.34f*tint)*(1.f+.16f*above),leaf.live.y*glow*(1.f+.08f*tint),leaf.live.z*glow*(1.f-.26f*tint)};
        // The bed round a head is as dense as round a near tuft.
        const float area=.30f*fill*(1.f+.90f*clear),height=.84f*high;
        const auto interception=[&](Vec light){
            const float h=dot3(light,up),cross=.47f*std::sqrt(std::max(0.f,1.f-h*h))+.23f;
            return coverage*(1.f-std::exp(-area*cross/std::max(.20f,h)))*smooth1(h*12.f);
        };
        insideShoot={foot,up,1.f/height,interception(sun),interception(companion),coverage*(1.f-std::exp(-.51f*area))};
        stand={area*coverage,height,foot,up};
        growFan({step(foot,soil,-.012f),up,east,north,soil,breeze,living,Dice{mixBits(r.h)},blades,high,gauge*variation,
                (.072f+.31f*fill)*length,angle,spread,limit(water-parched),life,coverage,burial,simplify,far,
                insideShoot,stand,stress,focus.plane,collector.attach()},false,false,.64f*length+.2f*high);
    }
    insideShoot=oldProfile;
    stand=oldStand;
}
// Short dry blades and a few green seedlings in the sand round a dune tuft.
void duneRing(const Germ& g,const Stock& stock,Vec up,Vec east,Vec north,float coverage,float burial){
    if(!(coverage>.001f))return;
    Vec along,across;
    standAxes(stock.soil,g.seed,along,across);
    const Vec breeze=currentWind.grass(g.base,east,north,.63f);
    const auto oldProfile=insideShoot;
    const auto oldStand=stand;
    insideShoot={g.base,up,1.f/.08f,0.f,0.f,0.f};
    stand={.02f*coverage,.08f,g.base,up};
    Dice r{mixBits(g.seed^0x4e1d93b7u)};
    const int sprigs=12+int(8.f*r());
    for(int k=0;k<sprigs;++k){
        const float turn=6.283185307f*r(),away=.12f+.90f*std::sqrt(r()),high=(.070f+.090f*r())*(k%4?1.f:.7f),bearing=6.283185307f*r(),lean=.70f+.60f*r();
        const int blades=4+int(4.f*r());
        const Vec ink=k%4?blend({.545f,.452f,.232f},{.660f,.560f,.330f},r()):blend({.36f,.42f,.20f},{.30f,.44f,.17f},r());
        const Vec foot=step(step(g.base,along,away*std::cos(turn)),across,away*std::sin(turn));
        growFan({step(foot,stock.soil,-.005f),up,east,north,stock.soil,breeze,ink,Dice{mixBits(r.h)},blades,high,.0021f*std::max(1.f,g.dist*(1.f/6.f)),.35f*high,
                bearing,lean,1.f,0.f,coverage,burial,0.f,{},insideShoot,stand,stress,focus.plane,collector.attach()},false,false,1.2f*high);
    }
    insideShoot=oldProfile;
    stand=oldStand;
}
void pastureStand(const Germ& g,Vec bed,Vec wind,Vec pigment,float mat,float room,float fade,
                  float burial,float cold,float opened){
    // Exactly complement shoot() for each range in the same optical
    // metric. Only the projected share of this real parent survives.
    auto rest=[&](float range){return 1.f-smooth1((range-g.dist)/(.37f*range));};
    float shortShare=shortResidual(g.dist),tallShare=rest(38.f);
    // Where the ground draws the rows or the single clumps of forestFloor they are the sward, and the soft body of the clump gives
    // way. Everywhere else it stands: also on the salt of the lowest metres, and in part under trees, where they are thinner.
    if(!(burial>0.f)){
        const float metres=std::sqrt(std::max(.01f,dot3(g.base,g.base))),pixel=metres*(2.f*view.tanHalf/view.h),
            down=-dot3(g.base,g.site.up)/metres,face=std::max(.163f,-dot3(g.base,unit(bed))/metres),
            drawn=community::more(community::rows(metres,down,pixel),community::tussocks(metres,community::faced(down,pixel,face)));
        fade*=1.f-drawn*community::unsalted(float(g.site.height-7790.),g.site.marsh)*smooth1((g.site.sward()-.10f)*(1.f/.45f))*
            (1.f-.55f*limit(g.site.understory()*(1.f/cover::runnerCover)));
        if(!(fade>.001f))return;
    }
    if(burial>0.f){
        // The parent already includes its own burial. Return the two
        // lower populations to their individual exposed fractions.
        const float parent=std::max(.0001f,snowExposure(burial,5));
        shortShare*=snowExposure(burial,3)/parent;
        tallShare*=snowExposure(burial,4)/parent;
    }
    if(!(std::max(shortShare,tallShare)>.001f&&mat>.001f&&room>1.f))return;
    // Under trees the runners occupy the woodland share of the
    // soil in separate patches. Exchange footprint for packing at
    // constant projected leaf area. An open pasture keeps its spread.
    const float wood=g.site.understory();
    const float shade=wood>0.f?limit(1.f-g.site.pastureShare()/wood):0.f;
    const float patchArea=1.f-(1.f-cover::runnerCover)*shade;
    // Carry the same ratio of projected ribbon widths into the filtered
    // populations. Their clipped chords and optical centroids stay fixed.
    const auto& geometry=GrassStand::model(g.seed);
    if(!(geometry.shortArea*shortShare+geometry.tallArea*tallShare>0.f))return;
    if(opened>mat){
        const float h=geometry.shortArea*shortShare,t=geometry.tallArea*tallShare;
        const float gain=.0033f*(opened-mat);
        const float extra=h/(.0039f+.0033f*mat)+t/(.0054f+.0033f*mat);
        mat=std::min(patchArea,mat*(1.f+gain*extra/(h+t)));
    }
    // Project the area gained in tiller count and height
    // into the same short and tall extinction profiles.
    const float fill=std::max(opened,g.site.sward())*(1.f-.52f*limit(cold));
    shortShare*=(1.f+.52f*fill)*(1.f+.36f*fill)*(1.f+.68f*fill);
    tallShare*=(1.f+.38f*fill)*(1.f+.175f*fill)*(1.f+.38f*fill);
    const float r=std::min(room,GrassStand::width*std::sqrt(patchArea));
    const Vec soil=unit(bed);
    // Where real heads stand, the clump is their undergrowth: about half
    // as high as they are, measured from the soil, or it hides them. It rises to full height as the last tufts sink, each
    // clump at its own distance. Its upper edge follows the heaps and gaps
    // of the ground under it, as the heads do: pressed flat it lay between
    // them and the horizon as a row of thin dark lenses.
    const float turn=float(mixBits(g.seed^0x2f6b91adu)>>8)*0x1p-24f;
    const float low=burial>0.f?0.f:1.f-smooth1((g.dist-19.f-15.f*turn)*.1f);
    const float stature=(1.f-.34f*limit(cold))*.98f*(1.f-low*.10f)*(1.f-.80f*headed(g.dist)*limit(1.4f*fill));
    const Vec origin=step(g.base,soil,GrassStand::burial*stature);
    const auto id=list.size();
    addBlade(view,origin,soil,r,GrassStand::height*stature,fade*(mat/patchArea),float(sprays.size()),grassStand,tallShare);
    if(list.size()==id)return;
    Vec east,north;
    standAxes(soil,g.seed,east,north);
    SprayPose pose{east,north,&geometry,0.f,pigment,shortShare,tallShare};
    pose.radial=dot3(wind,east)/r;
    pose.axial=dot3(wind,north)/r;
    pose.rise=burial;
    pose.mounds=g.mounds;
    const float overSun=.27f/std::max(.30f,dot3(sun,soil)),toEast=dot3(sun,east)*overSun,toNorth=dot3(sun,north)*overSun;
    const float edge=GrassStand::top(tallShare)*stature*.56f;
    pose.response.x=toEast*edge;pose.response.y=toNorth*edge;
    pose.response.z=.35f*(dot3(wind,east)*toEast+dot3(wind,north)*toNorth);
    if(dot3(g.base,g.base)<81.f){
        // The same integrated cross sections as GrassStand::grow.
        const float mass=fade*(mat/patchArea)*(geometry.shortArea*shortShare+geometry.tallArea*tallShare)/
            (3.14159265f*GrassStand::width*GrassStand::width);
        const auto block=[&](Vec s){
            const float mu=dot3(s,soil);
            return mu>0.f?1.f-std::exp(-mass/mu):0.f;
        };
        const auto amber=ephemeris::sun().amber;
        pose.emitter=disk(g.base,soil,r,1.f-std::exp(-2.f*mass),block(sun),
                          block({float(amber.x),float(amber.y),float(amber.z)}));
    }
    sprays.push_back(pose);
}
inline void standLight(const Blade& b,V d,V& color,F& depth,F t,F dist,F inv)const{
    const SprayPose& pose=sprays[int(b.seed)];
    F span=sqrtF(hi(0.f,-dist)*inv);
    V up(b.axis),east(pose.east),north(pose.north);
    const float stature=b.length*(1.f/GrassStand::height),offset=GrassStand::burial*stature;
    F den=dot(up,d),at=dot(up,V(b.center))-offset;
    F height=dot(up,d*t)-at;
    // The stand only transports light in the open interval between
    // the snow surface, the foremost solid hit and its uppermost tips.
    F a=hi(.032f,t-span),z=lo(t+span,depth*1.e6f);
    F inverse=1.f/sel(absF(den)>.00001f,den,F(1.f));
    F plane=(at+pose.rise)*inverse;
    const float top=GrassStand::top(pose.open)*stature;
    F crown=(at+top)*inverse;
    a=sel(den>.00001f,hi(a,plane),a);
    z=sel(den<-.00001f,lo(z,plane),z);
    a=sel(den<-.00001f,hi(a,crown),a);
    z=sel(den>.00001f,lo(z,crown),z);
    auto valid=(span>0.f)&((absF(den)>.00001f)|((height>pose.rise)&(height<top)));
    F length=mask(hi(0.f,z-a),valid);
    // Nothing to gather or light where nearer blades fill the pixel.
    if(foliage::branchLight.active)length=mask(length,foliage::branchLight.openBefore(a)>.0015f);
    if(!any(length>.00001f))return;
    float r=1.f/b.radius;
    V p=d*a-V(b.center);
    V start(dot(p,east)*r,dot(p,up)*(1.f/b.length),dot(p,north)*r);
    V stepper=V(dot(d,east)*r,den*(1.f/b.length),dot(d,north)*r)*length;
    const auto& grass=static_cast<const GrassStand&>(*pose.shape);
    struct Crossing{F mass,x,z,heap,east,north;};
    const Mounds* mounds=pose.mounds.get();
    __m512i table[2]{};
    if(mounds){table[0]=_mm512_loadu_si512(mounds->at);table[1]=_mm512_loadu_si512(mounds->at+32);}
    auto sample=[&](F u,F fraction) __attribute__((always_inline)){
        V q=start+stepper*u;
        F inside=sat((1.f-dot(q,q))*(.5f/Sprays::stepSize));
        F rise=hi(0.f,q.y*b.length+offset);
        // Accumulate the same cantilever load as runners().
        F load=sat(rise*(1.f/(.153f+.147f*limit(pose.open))));
        F drift=rise*(.826f*load)*(1.f-load*(1.f/3.f));
        q.x=q.x-drift*pose.radial;
        q.z=q.z-drift*pose.axial;
        auto tap=grass.read(q);
        auto channel=[&](int bit){
            auto value=[&](I n){
                if(bit==24)return toF(shr(n,24));
                return toF(n&ivec(255<<bit));
            };
            return value(tap.a)*tap.left+value(tap.e)*tap.midA+
                   value(tap.f)*tap.midB+value(tap.g)*tap.low;
        };
        // Spikes a hand apart break the upper edge. They stay on their
        // stems, bend with them and leave the mean density as it is.
        F spike=sine(q.x*43.f+1.7f)*sine(q.z*39.f+.6f)*sat((rise-.07f)*7.f);
        // The tips of the stand rise and fall over about a metre and end
        // softly. One level top would cut the clumps into flat slices.
        // Heap and gap under this point of the stand, with their slope. One
        // lookup in a register brings two neighbours of the grid.
        F heap=.5f,east=0.f,north=0.f;
        if(mounds){
            constexpr float pace=3.5f/Mounds::half,unit16=1.f/65535.f;
            F x=lo(6.999f,hi(0.f,q.x*(b.radius*pace)+3.5f)),z=lo(6.999f,hi(0.f,q.z*(b.radius*pace)+3.5f));
            F i=floorF(x),j=floorF(z),u=x-i,v=z-j;
            I name=addi(muli(toI(i+j*8.f),0x10001),ivec(0x10000));
            I row=_mm512_permutex2var_epi16(table[0],name,table[1]);
            I next=_mm512_permutex2var_epi16(table[0],addi(name,ivec(0x80008)),table[1]);
            F a=toF(row&ivec(0xffff)),b1=toF(shr(row,16)),c1=toF(next&ivec(0xffff)),d1=toF(shr(next,16));
            F low=a+(b1-a)*u,high=c1+(d1-c1)*u;
            heap=(low+(high-low)*v)*unit16;
            east=((b1-a)+((d1-c1)-(b1-a))*v)*(unit16*pace);
            north=(high-low)*(unit16*pace);
        }
        F crest=top*(.44f+.56f*heap);
        F under=sat((crest-rise)*(4.5f/top));
        F exposed=under*(channel(0)*pose.volume+channel(8)*(pose.open*(1.f/256.f)))*(1.f+.85f*spike);
        return Crossing{hi(0.f,exposed)*fraction*inside,channel(16),channel(24),heap,east,north};
    };
    // Let the lower stratum track the denser basal growth.
    // The correction on long chords estimates unresolved gaps
    // against a 64-point integration of these same two cohorts.
    F half=.5f-den*length*(.36f+.15f*limit(pose.open));
    Crossing first=sample(.5f*half,half);
    Crossing second=sample(.5f+.5f*half,1.f-half);
    F tau=(first.mass+second.mass)*length*((1.f/12.f)+length*(.052f/12.f));
    F gap=1.f/(1.f+tau*(1.f/32.f));
    F alpha=mask((1.f-sq(pow16(gap)))*b.fade,tau>.0001f);
    if(!any(alpha>0.f))return;
    // At low extinction the visible centroid advances by tau/12
    // of the chord. At high extinction it converges to the start
    // of the first occupied stratum, including after a long gap.
    F far=second.mass/hi(.0000001f,first.mass*(1.f+tau*(1.f/3.f))+second.mass);
    F mid=3.f/(6.f+tau);
    F distance=a+length*(mid*half+far*(mid+half*(1.f-2.f*mid)));
    F rise=height+(distance-t)*den;
    // Measured against its own height, a low clump keeps the sky light of
    // a high one. It stands in a gap, but its tips are still open.
    // Its own height is that of the grass it carries: short alone, or with the tall.
    const float whole=GrassStand::top(1.f)/top;
    const F lifted=sat(rise*(5.2f*whole));
    const F overhead=(1.f-lifted)*sat(tau/(.85f+tau));
    const F open=(.57f+.43f*lifted)*(1.f-.39f*overhead);
    F x=(mix(first.x,second.x,far)-float(128<<16))*(1.f/float(127<<16));
    F zed=(mix(first.z,second.z,far)-128.f)*(1.f/127.f);
    V n=east*x+north*zed+up*sat(grass.lift+grass.tilt*rise);
    const metropolis::LampWanted lampsFor_(alpha>0.f,10);
    // Heaps catch more light than gaps, by the numbers of the near tufts,
    // and stand in the sky of the gaps. The side of a heap towards the sun is
    // the brighter one. A gust lays the blades over and turns their upper
    // faces the same way, so its front is seen to run across the meadow.
    const F heap=mix(first.heap,second.heap,far);
    const F lee=mix(first.east,second.east,far)*pose.response.x+mix(first.north,second.north,far)*pose.response.y;
    // Against the sun the light comes through the blades: the shaded side glows.
    const F through=sq(sat(dot(d,V(sun)))),turned=1.f-1.7f*through;
    const F tone=(.84f+.32f*heap)*(1.f+.10f*through)*hi(.78f,lo(1.18f,1.f-(pose.response.z+lee)*turned));
    const F airy=lo(1.f,open*(.82f+.36f*heap));
    const F collar=1.f-lifted;
    const F tips=sat((rise*whole-.13f)*6.f);
    const V albedo=V(pose.tint)*tone*V((1.f-.18f*collar)*(1.f+.09f*tips),(1.f-.18f*collar)*(1.f+.09f*tips),
                                  (1.f-.21f*collar)*(1.f+.02f*tips));
    V power=foliage::flux.shade<4,true>(albedo,n,-d,d*distance,airy,.128f,
        airy,0.f,nullptr,0.f,nullptr,nullptr,airy,soilHit(pose.emitter));
    // This is a filtered population. Its optical centroid joins the
    // sorted leaf contacts without taking ownership of a solid's depth.
    auto& layers=foliage::branchLight;
    if(layers.active){
        F pending=1.e6f;
        layers.lay(power,alpha,distance,pending,pending);
    }else color=foliage::flux.composite(color,power,alpha,distance);
}
