// Inside Garden::CivBeds. Lift the same seed columns that supplied this
// parcel before paving, then ask its present substrate about each root.
static bool native(){
    return CivicHabitat::managed();
}
static float reach(int l){
    const float own=native()&&Colony::enabled()?(l==1?27.f:l==2?62.f:range[l]):range[l],k=stretch();return k>1.f?std::min(own*k,std::max(own,outer())):own;
}
static bool survive(Seed& s,const CivicHabitat& h,int l,float survival,float ground,
                    float care,const civ::Plot& p){
    Root& r=s.site;
    if(ground<=0.f||p.soil<=0.||p.path<.1)return false;
    if(p.type==civ::Plot::lawn){
        // A cut sward retains low living rosettes, daughters and shed
        // straw. Mature tussocks and woody plants require an uncut site.
        if(l==1||l==2||l==5)return false;
        care=1.f;
    }
    if(p.type==civ::Plot::rows&&l==5)return false;
    if(p.type==civ::Plot::bank&&l==2)return false;
    if(l==2&&p.path<.45)return false;
    const auto up=civ::unit(s.at);
    const double crust[3]={up.x*civ::RADIUS[0],up.y*civ::RADIUS[0],up.z*civ::RADIUS[0]};
    const float grade=std::sqrt(dot3(r.slope,r.slope));
    const float cliff=smooth1((grade-.38f)/.92f);
    const float wet=std::max(h.marsh,float(p.water));
    const float dry=h.dry*(1.f-.8f*float(p.water));
    const float marsh=std::max(wet,.18f*h.watering);
    const float light=h.exposure*(1.f-.63f*cliff);
    const float habitat=perennial(light,dry,l);
    float zone=std::max(h.life,.93f*wet);
    // Only the planted soil has a water supply. A fitted vessel cannot
    // irrigate neighbouring wild ground, a tiled path or another deck.
    zone+=h.watering*(1.f-zone)*(1.f-dry);
    float census=h.census+(1.f-h.census)*h.watering*zone;
    float population=habitat*census;
    if(l>=3){
        const float grant=community::density(crust,r.height);
        if(l==3)population*=.391f+.609f*grant;
        else population=habitat*community::standing(census,float(h.guilds.tree()),dry,grant);
    }
    population*=ground*float(p.soil);
    if(l==2||l==5)population*=1.f-care;
    if(l==3)population*=1.f-.67f*care;
    population=limit(population);
    if(population<=0.f||(l!=5&&survival>population))return false;
    // Replace unmodified rock relief with the bed's own continuous
    // surface field. Neighbouring panels share these body-space samples.
    const float litter=float(civ::earthNoise(s.at,.62,0x990c26u))*.5f;
    const float family=float(civ::earthNoise(s.at,1.71,0x19bda5b3u))*.5f;
    const float edge=std::clamp(litter+.43f*family,-.5f,.5f);
    if(l>=3){
        const float hollow=float(civ::earthNoise(s.at,3.54,0x314901u))*.5f;
        const float reservoir=.551f+.761f*marsh-.164f*dry-.237f*cliff-.564f*hollow+.17f*litter;
        if(!cohort(r,l,survival,population,zone,edge,reservoir,family))return false;
        r.pasture=h.pasture;
    }else r.patchiness=edge;
    r.zone=zone;r.marsh=marsh;r.aridity=dry;r.pigment=h.pigment;
    return true;
}
struct Nursery {
    const civ::Bed* bed;
    CivicHabitat habitat;
    double R,centre[3]{},low[3]{},high[3]{};
    int axis=0,a=1,b=2;
    explicit Nursery(const civ::Bed& q):bed(&q),habitat(q),R(civ::RADIUS[0]){
        const auto v=civ::unit(q.middle);
        centre[0]=v.x;centre[1]=v.y;centre[2]=v.z;
        for(int k=1;k<3;++k)if(std::abs(centre[k])>std::abs(centre[axis]))axis=k;
        a=(axis+1)%3;b=(axis+2)%3;
        const auto& w=q.w;
        for(int i=0;i<w.count;++i){
            const auto o=civ::unit(w.origin+w.u*w.outline[i][0]+w.v*w.outline[i][1])*R;
            const double x[3]={o.x,o.y,o.z};
            for(int k=0;k<3;++k){
                if(!i||x[k]<low[k])low[k]=x[k];
                if(!i||x[k]>high[k])high[k]=x[k];
            }
        }
    }
};
static std::shared_ptr<const Nursery> siteOf(const civ::Bed& b){
    struct Warm {std::shared_ptr<const Nursery> n;};
    using Store=TreeRange::Cache<Warm,32,0,8>;
    const int x=int(uint32_t(b.w.part)),y=int(uint32_t(b.w.part>>32));
    return Store::bank(x,y).get(x,y,[&](const Warm& r){return r.n->bed==&b;},
        [&](Warm& r){r.n=std::make_shared<Nursery>(b);})->n;
}
struct Parcel {
    const civ::Bed* bed=nullptr;
    int row=0,col=0,layer=0;
    std::vector<Seed> seeds;
    // What this parcel weighs in the large store; given back when it goes.
    struct Weight {long long b=0;Weight()=default;Weight(const Weight&){}Weight& operator=(const Weight&){return *this;}~Weight(){if(b)total()-=b;}static std::atomic<long long>& total(){static std::atomic<long long> n{0};return n;}} weight;
    double ground=0;                   // soil its set plants stand on, square metres; 0: as the land sows
    int tried=0;bool rough=false;      // rough: only count what would grow, without asking the walls around
    static constexpr int span=12;
    static constexpr double spacing(int l){
        return l==5?1.779:l==3?.139:l==4?.674:l==0?.227:l==1?.713:1.63;
    }
    void grow(const Nursery& t,int l,int i,int j){
        bed=t.bed;layer=l;col=i;row=j;
        const auto& w=bed->w;const civ::Plan* const plan=civ::useFor(w);
        if(plan&&plan->mode==2)return;
        const double cell=spacing(l);
        // A gardener sets herbs and leafy plants closer than they come up by themselves: several from one natural spot, each with its own draw.
        const bool rows=plan&&plan->mode>0&&plan->mode<4,full=plan&&plan->mode==4,direct=plan&&plan->mode>4;
        static const bool sorted=[]{const char* q="1";return q&&*q=='1';}();      // sorting takes away about half: grow twice as many first
        // Mixed beds: 0 full, 1 dry (grasses, few herbs), 2 freshly planted (small, evenly set). Plants a square metre in the layers 0 to 5.
        const int style=full?int(civ::mix64(w.part^0x517ull)%5):0,look=style<3?0:style-2;
        static constexpr float dense[3][6]={{3.f,30.f,.3f,0.f,13.f,.35f},{13.f,12.f,.1f,0.f,6.f,.7f},{0.f,24.f,0.f,0.f,10.f,0.f}};
        const double columns=(l==0?.8125:l>=3?.9375:.625)*std::max(.5,std::abs(t.axis==0?w.normal.x:t.axis==1?w.normal.y:w.normal.z)),plot=cell*cell/columns;
        const float wanted=l==3?0.f:full?float(plot)*dense[look][l]:rows&&(l==1||l==4)?float(2.6*plot/(plan->gap*plan->step)):0.f;
        const bool wild=!plan&&w.care<=0.;      // a pit nobody tends: as it comes, no sorting
        const int copies=!plan&&sorted&&!wild&&(l==0||l==1||l==4)?2:wanted>1.f?std::min(24,int(std::ceil(wanted))):1;
        const float keep=full&&l!=3?wanted/float(copies):1.f;if(keep<=0.f)return;
        const double plane=civ::dot(w.origin,w.normal);
        if(direct&&l>=3&&(l!=3||plan->mode==6))return;      // hoed earth between the rows
        float height=1.e9f;uint32_t kin=0;                  // of the plant being set
                const auto one=[&](double u,double v,Dice dice,int copy){
                if(rows&&l!=3){
                    const double hu=std::abs(w.outline[0][0])-.09,hv=std::abs(w.outline[0][1])-.10;if(hu<.05||hv<.02||std::abs(u)>hu||std::abs(v)>hv)return;
                    const int count=std::max(1,int(2*hv/plan->gap)),row=std::min(count-1,int((v+hv)*count/(2*hv)));
                    const uint64_t k=civ::mix64(w.part^uint64_t(row+1)*0x9e3779b97f4a7c15ull);const int kind=int(k%5);
                    const int want=plan->mode==3&&row==count/2?2:kind<3?1:4;if(l!=want)return;
                    const uint64_t r2=civ::mix64(k^dice.h);v=-hv+(row+.5)*2*hv/count+.05*(double(r2&0xffff)/65536-.5);u=std::round(u/plan->step)*plan->step+.07*(double(r2>>16&0xffff)/65536-.5);
                }
                static const bool grouped=[]{const char* q="1";return q&&*q=='1';}();
                if(grouped&&l!=3&&!rows&&!wild&&!direct){
                    const double g=.74,cu=std::floor(u/g),cv=std::floor(v/g);const uint64_t k=civ::mix64(w.part^civ::mix64(uint64_t(int64_t(cu)*83492791)^uint64_t(int64_t(cv)*2971215073)));
                    const double pull=full?(look==2?0.:.15+.3*double(k>>32&0xffff)/65536):.35+.3*double(k>>32&0xffff)/65536;u+=((cu+.3+.4*double(k&0xffff)/65536)*g-u)*pull;v+=((cv+.3+.4*double(k>>16&0xffff)/65536)*g-v)*pull;
                }
                double room;
                const double edge=bed->inside(u,v,room);
                if(edge<0)return;
                if(!copy)++tried;
                if(keep<1.f&&float(dice.h>>11&0xfff)>keep*4096.f)return;
                const float survival=dice();
                const bool set=direct&&l!=3;const bool fine=l==0||l==3;
                static constexpr float rim[6]={.04f,.05f,.30f,.03f,.06f,.22f};if(set?edge<.012:(w.underpass>0?edge:room)<((rows||full)?rim[l]:wide[l]*.55f))return;
                float h,soil;
                bed->rise(u,v,h,soil);
                if(soil<(fine?.05f:.12f))return;
                Seed s{{},w.origin+w.u*u+w.v*v+w.normal*double(h),dice,dice.h};
                const auto p=civ::plot(*bed,s.at);
                if(p.soil<=0.||p.path<.1)return;
                const auto up=civ::unit(s.at);
                auto& r=s.site;
                r.up=small(w.hasGravity&&civ::dot(w.gravity,w.gravity)>1.e-6?civ::unit(w.gravity)*-1.:up);
                r.height=civ::dot(s.at,up)-t.R;
                float a0,a1,b0,b1,none;
                constexpr double e=.05;
                bed->rise(u-e,v,a0,none);bed->rise(u+e,v,a1,none);
                bed->rise(u,v-e,b0,none);bed->rise(u,v+e,b1,none);
                // A missing shoulder or the step to another slab must
                // not turn a flat root into a vertical cliff.
                if(w.hasGravity){
                    auto seat=[&](float v){return std::abs(v-h)<=.12f?v:h;};
                    a0=seat(a0);a1=seat(a1);b0=seat(b0);b1=seat(b1);
                }
                const auto n=small(civ::unit(w.normal-w.u*((a1-a0)/(2*e))-w.v*((b1-b0)/(2*e))));
                r.slope=diff(r.up,scale(n,1.f/std::max(.35f,dot3(n,r.up))));
                const float root=fine?smooth1(soil*4.f):limit(soil);
                const bool sown=(rows||full||set)&&l!=3;
                if(!survive(s,t.habitat,l,set?survival*.02f:sown?survival*.12f:survival,root,sown&&(l==2||l==5)?0.f:limit(float(w.care)),p))return;
                // PERI_CIV_BED_MIX=1: a tended bed is no even stand. Clumps of about half a metre differ in water, age and in which of the
                // place's own layers grow there; along the rim plants stay low.
                static const bool mixed=[]{const char* q="1";return q&&*q=='1';}();
                float crest=1.e9f;bool carpet=false;      // carpet: a low plant, broad as it grows in the open
                if(set){crest=height;s.kin=kin;if(kin)r.patchiness=float(kin>>8&0xff)/255.f-.5f;}      // one kind: the same place in its climate, the same draw
                else if(rows)crest=plan->mode==3&&l==2?1.7f:plan->tall;
                else if(mixed&&l!=3&&!wild){
                    const double cu=std::floor(u/.62+.35*std::sin(2.1*v)),cv=std::floor(v/.62+.35*std::sin(2.3*u));
                    const uint64_t k=civ::mix64(w.part^civ::mix64(uint64_t(int64_t(cu)*73856093)^uint64_t(int64_t(cv)*19349663)));
                    const float kind=float(k&0xffff)/65536.f,wetter=float(k>>16&0xffff)/65536.f,old=float(k>>32&0xffff)/65536.f;
                    const bool mat=kind>(full?.5f:.62f);      // more than a third of the clumps are low ground cover, ankle-high at most
                    const float own3=float(dice.h>>19&0xff)/255.f;const bool low3=l==1&&own3<.72f;const float own4=float(dice.h>>3&0xff)/255.f;      // more than half of the herbs are low cover between the others
                    if(!full&&(mat?l==2||l==5:(kind<.3f?l==1||l==2||l==4:l==0||l==5)&&(dice.h>>7&7)<5))return;
                    r.patchiness=full?std::clamp(old-.5f+.8f*(own4-.5f),-.5f,.5f):old-.5f;if((full?wetter+.6f*(own4-.5f):wetter)>.5f){const float wet=limit(float(w.water));r.marsh=std::max(r.marsh,.17f*wet);r.zone=std::max(r.zone,(.45f+.35f*old)*wet);}
                    const uint64_t own2=civ::mix64(w.part^0x71ull);const bool spill=full&&!mat&&(own2&3)==0;      // in some beds leaves hang over the kerb
                    crest=full?(low3?.15f+.13f*old:l==5?.85f+.4f*old:l==0?.26f+.24f*old:l==2?1.f+.7f*own3:.28f+.32f*own3)*(look==2?.7f:1.f):mat?.07f+.11f*old:.14f+1.25f*float(std::min(edge,.8))*(.75f+.5f*old);
                    carpet=l==1&&(full?low3:mat);
                    if(const auto* world=civ::growth().world;world&&world->hit){      // a wall on one long side only: that side is the back
                        double low[2]={1e9,1e9},high[2]={-1e9,-1e9};
                        for(int e=0;e<w.count;e++)for(int k=0;k<2;k++){low[k]=std::min(low[k],double(w.outline[e][k]));high[k]=std::max(high[k],double(w.outline[e][k]));}
                        const int k=high[1]-low[1]<=high[0]-low[0]?1:0;const double at=k?v:u,wide2=high[k]-low[k];const auto axis=k?w.v:w.u;
                        double t2;civ::D3 m;bool wall;const auto from=s.at+w.normal*.45;
                        const bool up2=world->hit(from,axis,high[k]-at+.55,t2,m,wall),down=world->hit(from,axis*-1.,at-low[k]+.55,t2,m,wall);
                        if(full&&!low3&&up2!=down&&wide2>.3)crest*=.65f+.75f*float(std::clamp((up2?at-low[k]:high[k]-at)/wide2,0.,1.));
                        else if(!full&&!mat&&up2!=down&&wide2>.3){const float back=float(std::clamp((up2?at-low[k]:high[k]-at)/wide2,0.,1.));crest=(.12f+.95f*back*std::sqrt(back))*(.8f+.4f*old);}
                    }
                }
                if(civ::rootDepth(*bed,u,v)<deep[l])return;
                civ::D3 beyond{0,0,0};float over=0.f;
                if((full||(set&&plan->mode==5))&&l<2){
                    double least=.26;
                    for(int e=0;e<w.count;e++){
                        if(w.seams>>e&1)continue;
                        const double *p=w.outline[e],*q=w.outline[(e+1)%w.count],x=q[0]-p[0],y=q[1]-p[1],length=std::sqrt(x*x+y*y);if(length<1e-6)continue;
                        const double off=(x*(v-p[1])-y*(u-p[0]))/length;if(off<least){least=off;beyond=w.u*(y/length)-w.v*(x/length);}
                    }
                    const bool trails=l==1&&float(dice.h>>19&0xff)/255.f<.72f;
                    if(least<.26&&(trails||(dice.h>>5&3)))over=float(1.-least/.26)*(trails?1.1f:.6f);
                    if(over>0.f&&!rough)if(const auto* world=civ::growth().world;world&&world->hit){double t3;civ::D3 m3;bool wall3;if(world->hit(s.at+w.normal*.32,beyond,.65,t3,m3,wall3))over=0.f;}      // a wall stands there
                    if(trails&&over>0.f)crest=std::max(crest,.20f+.16f*over);
                }
                if(carpet){
                    // Only the height is cut, no two alike. The width asks how far the leaves may reach: to the rim and a hand over it.
                    s.low=std::min(crest*(.75f+.5f*float(dice.h>>3&0xff)/255.f),float(w.headroom)*.88f);
                    crest=std::max(.12f,(float(std::min(w.underpass>0?edge:room,edge+.15))+.13f*over)/1.1f);
                    over*=.25f;
                }
                if(rough){s.most=std::min({s.most,carpet?1.e9f:float(w.headroom)*.88f,crest});seeds.push_back(s);return;}
                if(const auto air=civ::roomProbe()){
                    // Use the physical vertical of this deck. The solid
                    // clearance can be shorter than the centre's survey,
                    // especially along piers, rails and overlapping banks.
                    const float sky=air(*bed,u,v,h,l<3?2.1:double(tall[l]));
                    if(sky<tall[l]*(l>=3?1.f:.5f))return;
                    if(carpet)s.low=std::min(s.low,.88f*sky);
                    else if(l<3)s.most=std::min(s.most,.88f*sky);
                }
                if(!settle(s,l))return;
                if(l<3&&!carpet)s.most=std::min(s.most,float(w.headroom)*.88f);
                s.most=std::min(s.most,crest);
                if(over>0.f){const Vec out=small(beyond);s.lean={s.lean.x+out.x*over,s.lean.y+out.y*over,s.lean.z+out.z*over};}
                seeds.push_back(s);
                };
        if(direct&&l!=3){
            const double hu=std::abs(w.outline[0][0]),hv=std::abs(w.outline[0][1]);const bool turn=hv>hu;const double half=std::max(hu,hv),side=std::min(hu,hv);
            const auto part=[](uint64_t k,int n){return double(k>>n&0xffff)/65536;};
            const auto salt=[&](uint64_t a,uint64_t b){return civ::mix64(w.part^civ::mix64((a+1)*0x9e3779b97f4a7c15ull^civ::mix64(b+0x51ull)));};
            // One plant along the bed at s, across it at q. Each stands in exactly one parcel.
            const auto put=[&](double s,double q,uint64_t k,double most,uint32_t kind,double soil){
                const double u=turn?q:s,v=turn?s:q;const auto at=civ::unit(w.origin+w.u*u+w.v*v)*t.R;const double x[3]={at.x,at.y,at.z},wide=span*cell;
                if(int(std::floor(x[t.a]/wide))!=i||int(std::floor(x[t.b]/wide))!=j)return;
                ground+=soil;height=float(most);kin=kind|1u;one(u,v,Dice{uint32_t(k>>24)},0);
            };
            if(plan->mode==5&&l<2){
                const double step=l?.125:.17,high=std::clamp(.24+double(w.depth),.42,.45);const int n=std::max(1,int(2*half/step)),m=std::max(1,int(std::ceil((2*side-.03)/step)));
                for(int b=0;b<m;b++)for(int a=0;a<n;a++){
                    const uint64_t k=salt(uint64_t(a)*64+b,l+20);const double s=-half+(a+.5+.7*(part(k,0)-.5))*2*half/n,q=-side+(b+.5+.7*(part(k,16)-.5))*2*side/m;
                    const uint64_t group=salt(uint64_t(int64_t(std::floor((s+.12*part(k,32))/.42))+4096),31);
                    put(s,q,k,high*(.80+.20*part(group,16))*(.90+.10*part(k,32)),uint32_t(group>>32),4*half*side/(n*m));
                }
            }
            if(plan->mode==7&&l<2){
                const double step=l?.065:.030;const int n=std::max(1,int(2*half/step));
                for(int a=0;a<n;a++){
                    const uint64_t k=salt(a,l+40);const double s=-half+(a+.5+.8*(part(k,0)-.5))*2*half/n,q=(part(k,16)-.5)*1.7*side;
                    const uint64_t group=salt(uint64_t(int64_t(std::floor((s+.09*part(k,32))/.21))+4096),51);const double full2=part(group,0);
                    if(full2<.20||part(k,40)*.45>full2)continue;
                    put(s,q,k,(.075+.17*full2*(.35+.65*part(group,16)))*(.7+.5*part(k,32)),uint32_t(group>>32),4*half*side/n);
                }
            }
            if(plan->mode==6){
                // Two or three crops, one to a row, 30 to 60 cm. Neighbouring rows never carry the same one. One row is half taken in. Weeds only along the kerb.
                static constexpr double form[6][3]={{1,.44,.22},{0,.50,.065},{1,.34,.18},{1,.60,.27},{0,.36,.06},{1,.52,.24}};
                const uint64_t own=salt(7,60);const int rows2=civ::kitchenRows(side),first=int(own%6),step=1+int((own>>8)%2),kinds=rows2>2&&(own>>12&3)?3:2;
                const double gap=(2*side-.10)/rows2;const int taken=int((own>>16)%uint64_t(rows2));const double from=(own>>24&1)?1.:-1.,upTo=half*(.35*part(own,32)-.1);
                for(int b=0;b<rows2&&l<2;b++){
                    const int crop=(first+step*(b%kinds))%6;const auto& f=form[crop];if(int(f[0])!=l)continue;
                    const uint64_t row=salt(uint64_t(crop),61);
                    const int n=std::max(1,int((2*half-.16)/f[2]));
                    for(int a=0;a<n;a++){
                        const uint64_t k=salt(uint64_t(a)*64+b,62);const double s=-half+.08+(a+.5+.22*(part(k,0)-.5))*(2*half-.16)/n,q=-side+.05+(b+.5)*gap+.03*(part(k,16)-.5);
                        if(b==taken&&rows2>1&&s*from>upTo)continue;                                        // taken in up to here
                        if(salt(uint64_t(std::floor((s+half)/.6))*64+b,63)%12==0||part(k,32)<.04)continue;      // did not come up
                        put(s,q,k,f[1]*(.84+.28*part(k,40)),uint32_t(row>>16),gap*f[2]);
                    }
                }
                if(l==0)for(int e=0;e<2;e++)for(int a=0,n=int(2*half/.34);a<n;a++){
                    const uint64_t k=salt(uint64_t(a)*2+e,64);if(part(k,32)>.36)continue;
                    put(-half+(a+part(k,0))*2*half/n,(e?1:-1)*(side-.03),k,.05+.09*part(k,40),uint32_t(k>>8),.02);
                }
            }
            return;
        }
        for(int y=j*span;y<(j+1)*span;++y)
            SeedShell::visit<false>(t.axis,t.a,t.b,t.centre[t.axis],t.R,cell,
                i*span,i*span+span-1,1,y,l,0,[&](const int*,const double* dir,Dice dice,float){
                const civ::D3 radial{dir[0],dir[1],dir[2]};
                const double cosine=civ::dot(radial,w.normal);
                if(cosine<.3)return;
                const auto point=radial*(plane/cosine)-w.origin;
                const double u=civ::dot(point,w.u),v=civ::dot(point,w.v);one(u,v,dice,0);
                for(int c=1;c<copies;++c){
                    const uint64_t k=civ::mix64(uint64_t(dice.h)*0x9e3779b97f4a7c15ull^uint64_t(c));const Dice own{uint32_t(k>>32)};
                    one(u+cell*(double(k&0xffff)/65536-.5),v+cell*(double(k>>16&0xffff)/65536-.5),own,c);
                }
            });
    }
};
// Leaf area over each square metre of a bed's soil, from the seeds that really stand there: layers 0 to 5, then the herbs and shrubs
// without a raised form, which end sooner. For the mean colour of what is too far to be drawn. Large beds: their middle 12 m.
struct Canopy {
    float leaf[8]{};
    float tall=0;      // mean height of the upper ends of its leaves, metres, weighted by leaf area
    float all()const{float n=0;for(float q:leaf)n+=q;return n;}
    // How many leaves lie over each spot of the soil (one byte = 1/80), for litter and for the sky light that reaches it.
    float u0=0,v0=0,step=1;int nu=0,nv=0;std::vector<uint8_t> over;
    float above(double u,double v)const{
        if(over.empty())return 0;
        const float x=std::clamp(float(u-u0)/step,0.f,float(nu-1)-.001f),y=std::clamp(float(v-v0)/step,0.f,float(nv-1)-.001f);
        const int i=int(x),j=int(y);const float a=x-i,b=y-j;const uint8_t* p=over.data()+size_t(j)*nu+i;
        return ((p[0]*(1-a)+p[1]*a)*(1-b)+(p[nu]*(1-a)+p[nu+1]*a)*b)*(1.f/80.f);
    }
};
static float fading(int k,float d){      // share of layer k missing at this distance as it looks; the rule of shoot()
    const float own=k==6?18.f*stretch():k==7?34.f*stretch():reach(k);
    return 1.f-smooth1((own-d)/(.37f*own));
}
static Canopy countCanopy(const civ::Bed& bed){
    Canopy sum;const Nursery t(bed);const auto& w=bed.w;const auto& h=t.habitat;
    struct Spot {float u,v,r;};std::vector<Spot> spots;double low[2]={1e9,1e9},high2[2]={-1e9,-1e9};
    for(int e=0;e<w.count;e++)for(int k=0;k<2;k++){low[k]=std::min(low[k],double(w.outline[e][k]));high2[k]=std::max(high2[k],double(w.outline[e][k]));}
    const double size2=std::max(0.,high2[0]-low[0])*std::max(0.,high2[1]-low[1]);const bool whole=size2<=150.;
    const auto note=[&](const Seed& q,float r){if(whole){const auto a=q.at-w.origin;spots.push_back({float(civ::dot(a,w.u)),float(civ::dot(a,w.v)),std::max(.06f,r)});}};
    const Vec lineage=h.imported?h.donor:h.up;const double high=h.imported?double(h.donorMetres):h.elevation;
    const float cold=plantHabit::cold(lineage,high);const auto dye=heath::unpack(h.pigment);
    const double slant=std::max(.3,std::abs(t.axis==0?w.normal.x:t.axis==1?w.normal.y:w.normal.z));
    double weight=0,rise=0;
    for(int l=0;l<6;l++){
        if(l==3||w.depth<deep[l]||w.headroom<tall[l]*(l>=3?1.f:.5f))continue;
        const double span=Parcel::span*Parcel::spacing(l),pad=(l==5?4.5:1.5)*Parcel::spacing(l)+.20;
        int from[2],to[2];const int ax[2]={t.a,t.b};
        for(int k=0;k<2;k++){
            const double m=.5*(t.low[ax[k]]+t.high[ax[k]]),half=std::min(whole?1.e9:6.,.5*(t.high[ax[k]]-t.low[ax[k]]));
            from[k]=int(std::floor((m-half-pad)/span));to[k]=int(std::floor((m+half+pad)/span));
        }
        double area=0,set=0;int tried=0;
        for(int j=from[1];j<=to[1];j++)for(int i=from[0];i<=to[0];i++){
            Parcel p;p.rough=true;p.grow(t,l,i,j);tried+=p.tried;set+=p.ground;
            for(const Seed& s:p.seeds){
                if(l>=4){const float a=l==5?.62f+.5f*s.site.zone:.11f;area+=(l==5?.42:.5)*a*a;weight+=(l==5?.42:.5)*a*a;rise+=(l==5?.42:.5)*a*a*a*(l==5?.9:.6);note(s,.9f*std::min(a,s.most));continue;}
                Dice dice=s.dice;const float grown=std::min({shootSize(dice,s.site.zone,s.site.aridity,l),s.most,s.low*broadest}),size=grown*plantHabit::stature(cold,l),peak=size*std::min(1.f,s.low/grown);
                note(s,.45f*size);weight+=.35*size*size;rise+=.35*size*size*peak;
                int k=l;
                if(l>0){
                    const auto form=Colony::enabled()?Colony::choose(lineage,s.site.zone,s.site.marsh,s.site.patchiness,s.site.aridity,dye,s.kin?s.kin:dice.h,l,float(high)).habit:Colony::Trait{}.habit;
                    if(!(Colony::enabled()&&form>=Colony::cushion))k=l+5;
                }
                if(k!=l)sum.leaf[k]+=float(.35*size*size);else area+=.35*size*size;
            }
        }
        static const bool counted=std::getenv("PERI_TEST_BEDCOUNT")!=nullptr;
        if(counted){
            int stand=0;double room=0;for(int j=from[1];j<=to[1];j++)for(int i=from[0];i<=to[0];i++){Parcel p;p.rough=true;p.grow(t,l,i,j);for(const Seed& s:p.seeds){++stand;room+=std::min(s.most,9.f);}}
            const auto* use=civ::useFor(w);
            std::printf("BEDCOUNT %.2f %.2f %.2f mode %d layer %d tried %d stand %d room %.2f area %.2f care %.2f water %.2f life %.3f census %.3f dry %.3f exposure %.3f\n",w.origin.x,w.origin.y,w.origin.z,use?use->mode:0,l,tried,stand,stand?room/stand:0.,size2,double(w.care),double(w.water),double(h.life),double(h.census),double(h.dry),double(h.exposure));
        }
        const float per=set>0?float(1./set):tried>0?float(slant/(tried*Parcel::spacing(l)*Parcel::spacing(l))):0.f;
        sum.leaf[l]=float(area)*per;if(l==1||l==2)sum.leaf[l+5]*=per;
    }
    sum.tall=weight>0?float(rise/weight):0.f;
    if(!spots.empty()){
        sum.step=float(std::max(.06,std::sqrt(size2/12000.)));sum.u0=float(low[0]);sum.v0=float(low[1]);
        sum.nu=int((high2[0]-low[0])/sum.step)+2;sum.nv=int((high2[1]-low[1])/sum.step)+2;std::vector<float> f(size_t(sum.nu)*sum.nv,0.f);
        for(const Spot& q:spots)for(int j=std::max(0,int((q.v-q.r-sum.v0)/sum.step));j<=std::min(sum.nv-1,int((q.v+q.r-sum.v0)/sum.step)+1);j++)
            for(int i=std::max(0,int((q.u-q.r-sum.u0)/sum.step));i<=std::min(sum.nu-1,int((q.u+q.r-sum.u0)/sum.step)+1);i++){
                const float x=sum.u0+i*sum.step-q.u,y=sum.v0+j*sum.step-q.v,z=1.f-(x*x+y*y)/(q.r*q.r);if(z>0)f[size_t(j)*sum.nu+i]+=.9f*z;}
        sum.over.resize(f.size());for(size_t i=0;i<f.size();i++)sum.over[i]=uint8_t(std::min(255.f,f[i]*80.f));
    }
    static const bool counted=std::getenv("PERI_TEST_BEDCOUNT")!=nullptr;
    if(counted&&!sum.over.empty()){
        int all=0,under=0;for(int j=0;j<sum.nv;j++)for(int i=0;i<sum.nu;i++){double room;if(bed.inside(sum.u0+i*sum.step,sum.v0+j*sum.step,room)<0)continue;++all;under+=sum.over[size_t(j)*sum.nu+i]>24;}
        const auto* use=civ::useFor(w);
        std::printf("BEDCOVER %.2f %.2f %.2f mode %d style %d cover %.2f plants %d\n",w.origin.x,w.origin.y,w.origin.z,use?use->mode:0,int(civ::mix64(w.part^0x517ull)%5),all?double(under)/all:0.,int(spots.size()));
    }
    return sum;
}
// The same, once for each bed: it depends on the bed alone, and a bed keeps its address as long as the program runs.
static const Canopy& canopy(const civ::Bed& bed){
    struct Slot {std::once_flag once;Canopy it;};struct Shelf {std::mutex gate;std::unordered_map<const civ::Bed*,std::unique_ptr<Slot>> of;};
    static Shelf* const all=new Shelf[64];Shelf& s=all[size_t(reinterpret_cast<uintptr_t>(&bed)/sizeof(civ::Bed))&63];Slot* q;
    {std::lock_guard<std::mutex> hold(s.gate);auto& e=s.of[&bed];if(!e)e=std::make_unique<Slot>();q=e.get();}
    std::call_once(q->once,[&]{q->it=countCanopy(bed);});return q->it;
}
// A town has more bed parcels in range than the small store has places. Each picture asks for them in the same order, so the least
// used one was always the next one needed, and nearly all were grown again for every view. A parcel depends on its bed alone, never on time or camera.
struct Kept {
    static bool wide(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
    static bool counting(){static const bool on=std::getenv("PERI_CIV_PARCELCOUNT")!=nullptr;return on;}
    static long long limit(){static const long long n=[]{const char* q=std::getenv("PERI_CIV_PARCELMB");return (long long)(q?std::clamp(std::atoi(q),1,4096):64)<<20;}();return n;}
    std::atomic<long long> most{0},dropped{0};
    std::atomic<long long> asked{0},grown{0},seeds{0},bytes{0};
    ~Kept(){if(counting())std::fprintf(stderr,"PARCELS %s: asked %lld, grown %lld, seeds grown %lld, %.1f MB grown, most held %.1f MB, dropped at the limit %lld\n",wide()?"wide store":"small store",asked.load(),grown.load(),seeds.load(),bytes.load()/1048576.,most.load()/1048576.,dropped.load());}
    static Kept& tally(){static Kept k;return k;}
};
template<class Emit> static void visit(const Nursery& t,int l,civ::D3 eye,float lens,
                                       int shard,int shards,Emit emit){
    const auto& w=t.bed->w;
    if(w.depth<deep[l]||w.headroom<tall[l]*(l>=3?1.f:.5f))return;
    if(l==3&&t.bed->bound<.30)return;
    const auto q=civ::unit(eye)*t.R;
    const double xy[3]={q.x,q.y,q.z};
    const double cell=Parcel::spacing(l);
    const double pad=(l==5?4.5:1.5)*cell+.20;
    const double span=Parcel::span*cell;
    const double far=double(reach(l))/lens+.20;
    auto lo=[&](int k){return int(std::floor((std::max(t.low[k],xy[k]-far)-pad)/span));};
    auto hi=[&](int k){return int(std::floor((std::min(t.high[k],xy[k]+far)+pad)/span));};
    using Cache=TreeRange::Cache<Parcel,32,0,8>;using Wide=TreeRange::Cache<Parcel,128,0,8>;const bool wide=Kept::wide(),counting=Kept::counting();
    const int right=hi(t.a),top=hi(t.b);
    for(int j=lo(t.b);j<=top;++j)for(int i=lo(t.a);i<=right;++i){
        const uint64_t address=uint64_t(uint32_t(i))|(uint64_t(uint32_t(j))<<32);
        const uint64_t id=civ::mix64(w.part^civ::mix64(address)^uint64_t(l+1)*0x9e3779b97f4a7c15ull);
        if(shards>1&&int(id%shards)!=shard)continue;
        const int x=int(uint32_t(id)),y=int(uint32_t(id>>32));
        const auto same=[&](const Parcel& r){
            return r.bed==t.bed&&r.layer==l&&r.col==i&&r.row==j;
        };
        const auto build=[&](Parcel& r){
            r.grow(t,l,i,j);if(wide){r.seeds.shrink_to_fit();r.weight.b=(long long)(sizeof(Parcel)+16+r.seeds.capacity()*sizeof(Seed));const long long now=Parcel::Weight::total()+=r.weight.b;auto& m=Kept::tally().most;for(long long q=m.load();now>q&&!m.compare_exchange_weak(q,now););}
            if(counting){auto& k=Kept::tally();++k.grown;k.seeds+=(long long)r.seeds.size();k.bytes+=(long long)(sizeof(Parcel)+16+r.seeds.capacity()*sizeof(Seed));}
        };
        if(counting)++Kept::tally().asked;
        if(wide&&Parcel::Weight::total()>=Kept::limit()){
            auto& row=Wide::bank(x,y);
            if(!row.get(x,y,same,build,false)){
                std::lock_guard<std::mutex> hold(row.guard);int old=-1;
                for(int k=0;k<8;++k)if(row.slot[k]&&(old<0||row.age[k]<row.age[old]))old=k;
                if(old>=0){row.slot[old].reset();row.tag[old]=row.age[old]=0;++Kept::tally().dropped;}
            }
        }
        const auto batch=wide?Wide::bank(x,y).get(x,y,same,build):Cache::bank(x,y).get(x,y,same,build);
        for(const auto& seed:batch->seeds)emit(seed);
    }
}
