// The root of a submerged stone is the channel floor. At the
// unresolved shoreline a partial water sample retains its dry share.
static float clastDepth(const Frame& site){
    float occupied=smooth1((site.riverWet-.12f)*2.f);
    return std::max(-site.bedOffset,occupied*site.riverDepth);
}
void clastWake(Vec center,Vec axis,float radius,float height,float tone,Vec up,
               Vec current,float speed,float grade,float wet,float plane,
               float fade,float distance,uint32_t salt){
    if(speed<=.19f||wet<=.23f||radius<.056f||distance>=54.f)return;
    Vec forward=scale(current,1.f/speed),side=cross3(up,forward),offset{};
    float chord=StoneCone::waterline(axis,radius,height,tone,up,forward,side,plane,offset);
    float weight=fade*wet*smooth1((chord-.08f)*4.5f)*smooth1((54.f-distance)*.125f);
    if(weight>0.f)rocks.push_back({add(center,offset),forward,side,up,chord,speed,grade,weight,salt});
}
// Gravel lodges in the lee of coherent channel bends, below the
// stage as well as on emerged banks. A patch follows the drainage
// coordinates. Individual roots and stones resolve their own bed.
struct BarSeed {
    double x,y,z;
    uint32_t key;
    float radius,tone;
    bool living;
};
struct BarRoot {
    double x=0,y=0,z=0;
    double stage=0.;
    Vec up{},axis{},flow{};
    float speed=0,grade=0,column=0,edge=0,wet=0;
    uint32_t pigment=0;
    float patchiness=0;
    bool sound=false;
    void measure(const BarSeed& p){
        x=p.x;y=p.y;z=p.z;sound=false;
        Frame f;
        f.init(0,x,y,z);
        stage=f.scalarHeight*1.e6;
        if(stage<7790.18||f.riverCover<.14f||f.riverJet>.47f||f.plunge>.83f)return;
        if(dunes::enabled()&&f.desert.q&&f.desert.over>.25f)return;
        edge=f.riverEdge;
        if(edge< -4.f||edge>1.92f)return;
        up=f.up;
        Vec slope=step(f.riverSlope,up,-dot3(up,f.riverSlope));
        float steep=dot3(slope,slope);
        if(steep>1.15f)return;
        axis=unit(step(up,slope,-.73f));
        flow=step(f.riverCourse,up,-dot3(up,f.riverCourse));
        speed=std::sqrt(dot3(flow,flow));
        grade=limit(-dot3(slope,flow)/std::max(.03f,speed));
        wet=f.riverWet;
        column=clastDepth(f);
        if(column>1.06f||column>.03f&&!(f.riverDepth>0.f))return;
        // Use the same wetland dye and world phase as neighbouring
        // seedbed plants, independent of the observing camera.
        if(p.living){
            pigment=0;
            if(cover::active.heath()){
                ecology::Pools<double> guilds{};
                biomassAt(f,&guilds);
                pigment=heath::pack(guilds,biosphere::latitude(up));
            }
            patchiness=f.layers[11].origin+.43f*f.layers[10].origin;
        }else{
            float mobile=smooth1(.56f*speed);
            pigment=detritusAt(f,biomassAt(f),.57f+.43f*mobile)|
                    uint32_t(.5f+31.f*std::clamp(wet,0.f,1.f));
        }
        sound=true;
    }
};
std::vector<BarSeed> bars;
std::vector<BarRoot> strands;
void channelBars(const Camera& c,const Frame& frame){
    const auto& g=frame.chart;
    if(!g.active||g.empty>106.f||frame.clearance>145.f)return;
    const double ex=c.nearEye[0]*1.e6,ey=c.nearEye[1]*1.e6,ez=c.nearEye[2]*1.e6;
    float gain=smooth1((145.f-frame.clearance)/33.f)*smooth1((106.f-g.empty)/14.f);
    bars.clear();
    // Complete this traversal before touching any new chart. Frame::init
    // can move onto a different face and replace the thread's hot page.
    const auto& tile=hydro::fetch({g.face,g.i,g.j});
    for(uint16_t j:tile.wide.at(g.x,g.y)){
        const auto& a=tile.arcs[j];
        if(a.flow+std::max(0.f,a.df)<18.f)continue;
        Vec p={(g.base.x-a.base.x)+(g.rest.x-a.rest.x),
               (g.base.y-a.base.y)+(g.rest.y-a.rest.y),
               (g.base.z-a.base.z)+(g.rest.z-a.rest.z)};
        float along=dot3(p,a.along),side=dot3(p,a.across),span=a.length/a.estuary;
        if(along< -102.f||along>span+102.f||std::abs(side)>161.f)continue;
        a.resolve();
        const auto& path=a.section->path;
        int n=std::max(1,int(span/5.75f+.5f));
        uint32_t code=mixBits(a.order^0x56a59c3fu);
        for(int i=0;i<n;++i){
            uint32_t seed=mixBits(code+uint32_t(i)*0xd6e8feb9u);
            if((int(seed)&(shards-1))!=shard)continue;
            Dice dice{seed};
            float v=(float(i)+.079f+.842f*dice())/n;
            float x=v*span;
            if(std::abs(x-along)>98.f)continue;
            float t=x*a.inv, q=a.flow+t*a.df;
            if(q<(a.established?18.f:21.f))continue;
            float s=t*(1.f-t);
            float bow=s*((1.f-t)*a.k0-t*a.k1+4.f*s*(a.sweep+a.curve*(2.f*t-1.f)));
            auto stage=hydro::releaseAt<false>(a,v,0.f);
            float mouth=path.lowerPool>0.f?1.f-smooth1((1.f-v)*path.lowerPool):0.f;
            float breadth=.57f+.86f*limit(.5f+.413f*stage.release-.445f*stage.neck+.37f*mouth);
            float flood=std::min(21.f,1.43f+.936f*std::sqrt(q))*(a.jet+t*a.dJet)*breadth;
            float mobile=smooth1((q-21.f)*.125f);
            float width=.38f+mobile*(flood-.38f);
            float sign=dice()<.5f+.3f*bow/(std::abs(bow)+width)?-1.f:1.f;
            float y=bow+sign*(width-.91f+1.33f*dice());
            float d=side-y;
            if((x-along)*(x-along)+d*d>98.f*98.f)continue;
            // Pockets range from an isolated resistant boulder to a
            // graded train of half-buried stones with emergent rushes.
            float coarse=dice(),critical=.0155f*path.critical*path.critical;
            float size=std::min(.34f,.129f+.58f*critical)+.49f*coarse*coarse;
            float tone=dice(),reed=dice();
            int clasts=3+int(7.f*dice()),stems=reed>.31f?3+int(7.f*dice()):0;
            for(int k=0;k<clasts+stems;k++){
                bool living=k>=clasts;
                float age=living?dice():float(k)/clasts;
                float alongShift=(age-.39f)*size*6.7f+(dice()-.5f)*.65f;
                float across=(dice()-.5f)*(living?1.31f:1.72f)+(living?.46f:age-.62f);
                Vec dp=add(scale(a.along,x+alongShift),scale(a.across,y+sign*across));
                double u=(double(a.base.x)+a.rest.x)+dp.x;
                double b=(double(a.base.y)+a.rest.y)+dp.y;
                double z=(double(a.base.z)+a.rest.z)+dp.z;
                double h=1./std::sqrt(u*u+b*b+z*z);
                float r=living?.49f+.69f*reed+.48f*dice():size*(1.f-.83f*age)*(.69f+.56f*dice());
                float pigment=.66f*tone+.34f*dice();
                bars.push_back({u*h,b*h,z*h,mixBits(seed+uint32_t(k)*0x9e3779b9u),r,pigment,living});
            }
        }
    }
    if(bars.empty())return;
    if(strands.empty())strands.resize(1024);
    float dry=stress;
    for(const auto& item:bars){
        auto& root=strands[item.key&1023u];
        if(root.x!=item.x||root.y!=item.y||root.z!=item.z)root.measure(item);
        if(!root.sound)continue;
        double r=1.e7+root.stage;
        Vec surface{float(item.x*r-ex),float(item.y*r-ey),float(item.z*r-ez)};
        float dist=std::sqrt(dot3(surface,surface));
        if(dist>=92.f)continue;
        float fade=gain*smooth1((92.f-dist)/36.f);
        Vec base=step(surface,root.up,-root.column);
        Dice dice{item.key};
        if(item.living){
            if(root.speed>1.17f||root.column>.215f||root.edge< -1.3f||
               root.edge>1.74f||std::abs(biosphere::latitude(root.up))>.872f||root.stage>11060.)continue;
            if(outside(base,3.f*item.radius+.23f))continue;
            Vec east=unit(cross3(std::abs(root.up.y)<.96f?Vec{0,1,0}:Vec{1,0,0},root.up));
            Vec north=cross3(root.up,east);
            float size=item.radius*(1.f-.54f*root.column);
            Vec breeze=step(currentWind.grass(base,east,north),root.flow,.33f*root.column);
            stress=.072f*dormancy;
            addBlade(view,base,root.up,.4f*size,.4f*size,.52f*fade,item.tone,-1);
            sprout(base,root.up,east,north,breeze,size,item.tone,fade,dice,2,dist,1.f,0.f,
                   heath::unpack(root.pigment),root.up,root.patchiness,true);
        }else{
            float radius=item.radius;
            float height=radius*(.37f+.53f*dice());
            if(root.column>height+.85f*radius||2.f*radius<.0155f*root.speed*root.speed)continue;
            // Flat stones overlie each other with their leading face
            // against the incident current. Scatter grows as it slows.
            Vec bank=unit(cross3(std::abs(root.up.y)<.96f?Vec{0,1,0}:Vec{1,0,0},root.up));
            Vec along=root.speed>.05f?scale(root.flow,1.f/root.speed):bank;
            Vec side=cross3(root.up,along);
            float strength=root.speed/(.64f+root.speed);
            float tilt=.26f*strength+(.86f-.46f*strength)*(dice()-.5f);
            Vec axis=unit(step(step(root.axis,along,tilt),side,.67f*(dice()-.5f)));
            float support=(.04f+.28f*dice())*height;
            Vec center=step(base,axis,support);
            float direct=dot3(axis,sun);
            stress=dry;
            immerse(center,axis,radius,height,item.tone,fade,root.column,root.wet,dist,
                    root.pigment|0x80000000u);
            size_t first=list.size();
            addBlade(view,center,axis,radius,height,fade,item.tone,16);
            if(list.size()>first)list[first].rind=root.pigment;
            addBlade(view,base,root.up,radius*1.35f,radius*1.35f,fade,item.tone,-1);
            if(direct>-.11f)castStone(center,axis,radius,height,item.tone,fade,direct);
            clastWake(center,axis,radius,height,item.tone,root.up,root.flow,root.speed,root.grade,
                      root.wet,root.column-support*dot3(axis,root.up),fade,dist,item.key);
        }
    }
    stress=dry;
}
