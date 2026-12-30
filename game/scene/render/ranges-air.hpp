// Included inside Garden after spill-spray.hpp. The falls of land cut by ice (PERI_RANGES, kind 2): the older solver lets their brooks cling to the wall
// and counts no lip, so fallAir() in river-plume.hpp finds nothing to break. Here every steep reach sheds drops that hang and drift beside the
// water, and where the next reach is gentle the water strikes: the mist there is that of every other fall (impactSpray, spillMist).
// A terminal reach can meet its receiver before the survey node. Both
// the pressure solution and its airborne water use the active chord.
static bool wallFall(const hydro::Arc& a){
    return a.flow>=14.f&&a.dz<-6.f&&-a.dz>1.05f*(a.length/a.estuary);
}
void iceAir(const Camera& c,const Frame& f){
    if(!bySize()||!f.chart.active||f.chart.edge||f.chart.taper()<.99f||newlandEmpty())return;
    const auto& chart=f.chart;
    const float reach=8000.f*std::min(12.f,lensRange());
    const double now=c.preciseTime();
    auto seen=[&](float drop,float range){return drop*focal/std::max(1.f,range);};
    auto torn=[&](Vec p,Vec v,float wide,float thin,uint32_t seed){
        const float s=smooth1((wide*focal/std::max(1.f,std::sqrt(dot3(p,p)))-4.f)/14.f);
        if(s<.01f){droplet<true,true>(p,v,wide,thin,1.f,true);return;}
        constexpr int shreds=9;Dice toss{mixBits(seed^0x3c6ef372u)};
        const float pace=std::sqrt(dot3(v,v))+.01f;const Vec way=scale(v,1.f/pace);
        const float small=1.f-.80f*s;
        for(int k=0;k<shreds;++k){
            const float along=(toss()-.5f)*2.6f,size=small*(1.f+s*(.9f*toss()-.45f)),strong=1.f+s*(1.1f*toss()-.55f);
            Vec q=step(p,way,s*along*wide);
            for(int i=0;i<2;++i){const float x=toss()-.5f,y=toss()-.5f,z=toss()-.5f;q=add(q,scale(Vec{x,y,z},s*wide*.8f));}
            droplet<true,true>(q,add(v,scale(way,s*(1.5f+2.f*toss())*wide*size*64.f)),wide*size,std::min(.9f,thin*strong/(shreds*size*(size+(1.f-size)*.30f*s))),1.f,true);
        }
    };
    constexpr int marks=41;
    auto trace=[&](const hydro::Arc& a,Vec* at,float* level){
        a.resolve();
        const Vec from=add(diff(a.base,chart.base),diff(a.rest,chart.rest));
        constexpr int lanes=sizeof(F)/4;alignas(64) float line[marks+lanes];
        for(int i=0;i<marks;i+=lanes){
            for(int k=0;k<lanes;++k)line[i+k]=float(std::min(i+k,marks-1))/(marks-1);
            F at_;std::memcpy(&at_.v,line+i,sizeof(F));
            const auto v=hydro::sheetAt<false>(a,at_,F(0.f));
            std::memcpy(line+i,&v.water.v,sizeof(F));
        }
        for(int i=0;i<marks;++i){
            const float t=(float(i)/(marks-1))/a.estuary;
            const float s=t*(1.f-t),bend=s*((1.f-t)*a.k0-t*a.k1+4.f*s*(a.sweep+a.curve*(2.f*t-1.f)));
            Vec g=step(step(from,a.along,a.length*t),a.across,bend);
            const float water=line[i];level[i]=water;
            at[i]=step(scale(g,1.f+(water+7790.f)*1.e-7f),f.up,water-(f.altitude-7790.f)-dot3(g,f.up)-dot3(g,g)*5.e-8f);
        }
    };
    // First mark after i that lies `deep` metres under a lip: low enough to be seen again from below.
    auto below=[&](const float* level,int i,float deep){
        const float lip=level[i];int k=i;
        while(k<marks-1&&level[k]>lip-deep&&(k==i||level[k-1]-level[k]>.01f||level[k]>lip-3.f))++k;
        return k;
    };
    pagesInSight(f,reach,[&](int px,int py){
        const auto& tile=hydro::fetch({chart.face,px,py});
        if(tile.arcs.empty())return;
        const auto& first=tile.arcs.front();
        const double x=double(first.base.x)+first.rest.x,y=double(first.base.y)+first.rest.y,z=double(first.base.z)+first.rest.z,inv=1./std::sqrt(x*x+y*y+z*z);
        const double dir[3]={x*inv,y*inv,z*inv};
        if(::peri::geo::newland::within(dir)<.5f)return;
        for(const auto& a:tile.arcs){
            if(!wallFall(a)||a.level<2.f||replaced(a.base,a.rest))continue;
            Vec origin=add(diff(a.base,chart.base),diff(a.rest,chart.rest));
            Vec half=step(origin,a.along,.5f*a.length);
            half=step(half,f.up,a.level+.5f*a.dz-(f.altitude-7790.f)-dot3(half,f.up)-dot3(half,half)*5.e-8f);
            const float drop=-a.dz,size=.62f*(a.length+drop)+20.f,range=std::sqrt(dot3(half,half));
            if(range-size>reach||outside(half,size))continue;
            const float weight=smooth1((seen(drop,std::max(1.f,range-size))-5.f)/14.f)*smooth1((reach-range)/(.22f*reach));
            if(weight<.01f)continue;
            Vec at[marks];float level[marks];
            trace(a,at,level);
            const float whole=level[0]-level[marks-1];
            if(whole<5.f)continue;
            auto place=[&](float share){      // by height, not by way: the water spends its time in the air, not on the ledges
                const float h=level[0]-share*whole;int i=0;
                while(i<marks-2&&level[i+1]>h)++i;
                return blend(at[i],at[i+1],std::clamp((level[i]-h)/std::max(.01f,level[i]-level[i+1]),0.f,1.f));
            };
            Vec normal=unit(step(add(a.base,a.rest),a.along,.5f*a.length));
            const float width=2.f*(a.jet+.5f*a.dJet)*std::min(21.f,1.43f+.936f*std::sqrt(a.flow));
            const SpillAir wind=splashWind(c,normal,a.along,width+.25f*drop,.3f*drop,now);
            const float humidity=airflow::valid()?limit(airflow::sample(0,normal,now).q):.52f;
            auto pulse=brook::tributary::at(V(normal),F(a.sediment),F(a.level),f.riverTime);
            const float critical=a.section->path.critical,steady=critical*critical*critical*(1.f/9.81f);
            const float line=steady*pulse.load.v[0];
            if(!(line>1.e-5f))continue;
            const uint32_t key=mixBits(a.order^0x5e2d70b3u);
            // Drops in the air fall at 9 to 15 m/s whatever the height.
            const float pace=11.f,life=whole/pace,blown=std::sqrt(dot3(wind.flow,wind.flow));
            const int parts=std::clamp(int(whole/(.40f*width+.012f*whole+1.2f)),10,64);
            Dice label{key^0x1d4a92b7u};
            const double clock=now/double(life)+double(label());
            for(int k=0;k<parts;++k){
                const double phase=clock+double(k)/parts;
                const auto period=int64_t(std::floor(phase));
                const float u=float(phase-double(period)),fallen=u*whole;
                const Vec here=place(u);
                {const float g=std::min(48.f,.13f*fallen);if(outside(here,.8f*width+1.9f*g+11.f*blown+3.3f*(.45f*width+.6f*g+.55f*whole/parts)+4.f))continue;}
                Dice toss{mixBits(key+uint32_t(k)*uint32_t(pitchZ)+uint32_t(period)*0x9d8f35b1u)};
                const float gate=weight*smooth1(u*9.f)*smooth1((1.f-u)*4.f);
                if(gate<.004f)continue;
                // The sheet tears on the way down: the further it has fallen, the wider and the finer, and the more of it goes with the wind.
                const float grown=std::min(48.f,.13f*fallen);
                const float side=(toss()-.5f)*(.7f*width+1.3f*grown),out=.4f*width+(.3f+.9f*toss())*grown,lag=std::min(11.f,(.25f+.55f*toss())*u*life);
                Vec p=step(step(step(here,a.across,side),a.along,out),wind.flow,lag);
                Vec v=step(scale(normal,-pace),wind.flow,.5f);
                float wide=(.45f*width+.6f*grown+.55f*whole/parts)*(.75f+.6f*toss()),thin=gate*(.26f+.32f*toss())*(1.f-.45f*u)*smooth1(line*3.f+.35f);
                const float born=.45f*width+.55f*whole/parts;thin*=std::min(1.f,born*born/std::max(.01f,wide*wide));if(thin<.003f)continue;
                soften(wide,thin);
                torn(p,v,wide,thin,mixBits(key+uint32_t(k)*0x9e3779b9u+uint32_t(period)));
            }
            // A fall drops in steps: under each it strikes a level pool behind a lip of rock, which hides the pool from below. There mist rises, and the
            // water leaps over the lip to the next step, so the white never breaks off at a ledge.
            auto strike=[&](Vec pool,float fell,float share,uint32_t salt,int clouds){
                const float speed=std::sqrt(19.62f*std::min(fell,60.f)),struck=std::min(fell,140.f);
                if(outside(pool,160.f+.9f*struck+(clouds>0?.5f*clouds*(.24f*width+.03f*struck):0.f)+2.f*width+16.f*blown))return;
                impactSpray(wind,now,pool,a.along,normal,a.across,line,steady,speed,width,weight*share,.72f,key^salt,humidity);
                const float power=2.5e-4f/(1.f+line)*(.5f*line*width*speed*speed);
                for(int family=0;family<clouds;++family)
                    spillMist(wind,now,step(step(pool,a.across,(float(family)-.5f*(clouds-1))*(.24f*width+.03f*struck)),a.along,.05f*struck*float(family&1)),a.along,normal,a.across,
                              line,steady,speed,width+.12f*struck,weight*share,.72f,key^salt^(0x71c2a4e9u*uint32_t(family+1)),.17f*power,humidity);
            };
            // It is thrown outward, off the wall (a straight way would run through the rock of the ledge), further the longer the way.
            auto leap=[&](Vec pool,Vec next,uint32_t salt,float lift=1.f,float share=1.f){
                const Vec way=add(next,scale(pool,-1.f));const float far=std::sqrt(dot3(way,way));
                if(!(far>4.f&&far<160.f)||outside(step(pool,way,.5f),1.2f*far+60.f+3.f*width))return;
                const int count=std::clamp(int(far/(.42f*width+1.2f)),8,30);const float time=1.2f+far/14.f,rise=lift*(.05f*far+1.f),bow=std::clamp(.30f*far,3.f,24.f);
                Dice first{key^salt^0x3b9f07d5u};const double beat=now/double(time)+double(first());
                for(int k=0;k<count;++k){
                    const double phase=beat+double(k)/count;const auto period=int64_t(std::floor(phase));const float u=float(phase-double(period));
                    Dice toss{mixBits((key^salt)+uint32_t(k)*uint32_t(pitchZ)+uint32_t(period)*0x9d8f35b1u)};
                    const float gate=weight*share*smooth1(u*12.f)*smooth1((1.f-u)*12.f);
                    if(gate<.004f)continue;
                    const float over=(toss()-.5f)*(.8f*width+.05f*far),onward=4.f*bow*u*(1.f-u)*(.65f+.7f*toss()),lift=4.f*rise*u*(1.f-u)*(.7f+.6f*toss());
                    Vec p=step(step(step(step(pool,way,u),normal,lift),a.along,onward),a.across,over);
                    Vec v=step(step(scale(way,1.f/time),normal,4.f*rise*(1.f-2.f*u)/time),a.along,4.f*bow*(1.f-2.f*u)/time);
                    float wide=(.42f*width+.6f*far/count+.02f*far)*(.75f+.5f*toss()),thin=gate*(.40f+.25f*toss())*smooth1(line*3.f+.35f);
                    soften(wide,thin);
                    torn(p,v,wide,thin,mixBits((key^salt)+uint32_t(k)*0x9e3779b9u+uint32_t(period)));
                }
            };
            const float flat=.35f*(a.length/a.estuary)/(marks-1);
            auto stopped=[&](Vec pool,Vec lip,float fell){Vec q=diff(lip,pool);const float up=dot3(q,normal);const float way=std::sqrt(std::max(0.f,dot3(q,q)-up*up));return smooth1((way-2.f)/(4.f+.10f*std::min(fell,120.f)));};
            float top=level[0];int i=0;
            while(i<marks-1&&level[i]-level[i+1]<flat)++i;            // the pool at the head belongs to the reach before
            if(i>0&&i<marks-1){     // unless that reach lies on another page or is too gentle to be drawn here: then the leap over the lip starts from this one
                const Vec head=add(a.base,a.rest);bool known=false;
                for(const auto& b:tile.arcs)if(&b!=&a&&!b.receiving&&wallFall(b)){Vec q=diff(step(add(b.base,b.rest),b.along,b.length),head);if(dot3(q,q)<9.f){known=true;break;}}
                const int n=below(level,i,26.f);
                if(!known&&level[i]-level[n]>6.f)leap(at[std::min(n,i+1)],at[n],0x510e527fu,0.f,.12f);   // over the brink, not up from it: no puffs on the skyline
            }
            while(i<marks-1){
                while(i<marks-1&&level[i]-level[i+1]>=flat)++i;       // down the step
                const int pool=i;const float fell=top-level[pool];
                while(i<marks-1&&level[i]-level[i+1]<flat)++i;        // along the pool
                top=level[pool];
                if(fell<9.f)continue;
                if(i<marks-1){
                    const float held=stopped(at[pool],at[i],fell);
                    if(held>.02f)strike(at[pool],fell,.40f*held,0x2c1b3c6du*uint32_t(pool+1),2);
                    const int n=below(level,i,std::clamp(.35f*fell,16.f,48.f));
                    if(level[i]-level[n]>6.f)leap(at[std::max(0,pool-1)],at[n],0x6a09e667u*uint32_t(pool+1));
                    continue;
                }
                // This solved terminal plane is a real impact, even for
                // a high lake with no outgoing arc in the current page.
                if(a.receiving){strike(at[pool],fell,1.f,0u,9);continue;}
                // A mere page edge has no such impulse.
                const Vec end=step(add(a.base,a.rest),a.along,a.length);
                const hydro::Arc* next=nullptr;
                for(const auto& b:tile.arcs)if(&b!=&a&&wallFall(b)){Vec q=diff(add(b.base,b.rest),end);if(dot3(q,q)<9.f){next=&b;break;}}
                bool gentle=false;if(!next)for(const auto& b:tile.arcs)if(&b!=&a){Vec q=diff(add(b.base,b.rest),end);if(dot3(q,q)<9.f){gentle=true;break;}}
                if(gentle)strike(at[pool],fell,1.f,0u,9);
                if(next){
                    Vec to[marks];float under[marks];trace(*next,to,under);
                    int lip=0;
                    while(lip<marks-1&&under[lip]-under[lip+1]<.35f*(next->length/next->estuary)/(marks-1))++lip;
                    const float held=stopped(at[pool],to[lip],fell);
                    if(held>.02f)strike(at[pool],fell,.40f*held,0u,2);
                    const int n=below(under,lip,std::clamp(.35f*fell,16.f,48.f));
                    if(under[lip]-under[n]>6.f)leap(at[std::max(0,pool-1)],to[n],0xbb67ae85u);
                }
            }
        }
    });
}
bool newlandEmpty()const{return ::peri::geo::newland::shelter.lands.empty();}
