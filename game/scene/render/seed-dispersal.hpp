#pragma once
// Included in peri::geo after the projected woodland geometry.
// Conditional canopy aperture from the actual growth cells. Each
// rank remains a centred perturbation of the recruitment integral,
// anchored in planetary coordinates. This is an expectation given
// the local seed rain, with no simulation or root-agreement effects.
namespace rootAperture {
struct Origin {
    I code;
    F x,y,z;
    // The local observer anchor is split in the same precision as
    // hydraulic contacts. Avoid rounding planet-sized coordinates.
    static Origin at(const Frame& f,V delta){
        I salt=ivec(groveSalt);
        auto phase=[&](double foot,F dp,int stride){
            constexpr double size=6.125;
            int k=int(std::floor(foot/size));
            float offset=float(foot-double(k)*size);
            F start=floorF((dp+offset)*float(1./size)-.5f);
            // The chosen cell only supplies its integer address. Evaluate
            // the sub-cell position independently so a change of chart
            // cannot move a distant stem by the rounding error of dp/size.
            salt=addi(salt,muli(addi(ivec(k),toI(start)),stride));
            return (((start+.5f)*float(size)-dp)-offset)*float(1./size);
        };
        const double* u=f.crust.xyz;
        F x=phase(u[0],delta.x,pitchX);
        F y=phase(u[1],delta.y,pitchY);
        F z=phase(u[2],delta.z,pitchZ);
        return {salt,x,y,z};
    }
};

struct Beam {
    F pitch,slant,section,leg;
    V across;
    static Beam projected(F pitch,V view,V up,F aspect){
        F cosine=dot(view,up);
        V along=view-up*cosine;
        F sine=sqrtF(hi(0.f,dot(along,along)));
        F t=sine/hi(.113f,cosine);
        return {pitch,1.f+sq(t),sqrtF(1.f+sq(t*aspect)),t,along*(1.f/hi(.000001f,sine))};
    }
};

// Project the age and width distribution along the sightline. Tall stems
// occluding a ground sample commonly originate several seed cells away.
struct Ages {
    F intercept,leader,A,B,scale,len,age;
    Ages(F vigor,F h,F slope):intercept(h),leader(slope) {
        A=.83f+.524f*vigor;B=.481f*vigor;
        F h2=94.1075f*sq(A)+66.74391667f*A*B+20.38017857f*sq(B);
        age=(58.29125f*sq(A)+55.03681818f*A*B+18.04207721f*sq(B))/h2;
        scale=1.f/sqrtF(1.03773333f*h2);
        len=1.f/(intercept+leader*age);
    }
    F rise(F year,F spread)const {
        return (3.25f+9.3f*sqrtF(year))*(A+B*cube(year))*spread*scale;
    }
    F elongation(F year)const{return (intercept+leader*year)*len;}
};
struct Kernel {
    F major,minor,density;
    Kernel()=default;
    Kernel(const Beam& b,F radius2,F alpha,float jitter,F section) {
        F blur=(2.f/3.f)*sq(b.pitch);
        F width=2.f*radius2/alpha+blur+jitter;
        F length=2.f*radius2*sq(section)/alpha+blur*b.slant+jitter;
        major=1.f/hi(.00001f,length);minor=1.f/hi(.00001f,width);
        density=lo(alpha,3.f*section*radius2*sqrtF(major*minor));
    }
    F crossing(F x,F side2)const{
        return density*sq(hi(0.f,1.f-sq(x)*major-side2*minor));
    }
};
__attribute__((noinline)) inline F cohorts(const Frame& f,V delta,V up,const Beam& b,F height,F optical,
    F chance,F radius2,F top,const Ages& ages) {
    constexpr float cell=6.125f;
    F p=sat(chance);
    F lift=height*b.leg;
    F uncertainty=1.f/hi(.00001f,.52f*p*(1.f-p));
    F conditional=1.f-optical;
    constexpr int divisions=3;
    F offsets[divisions],lengths[divisions],girth[divisions];
    Kernel means[divisions];
    F edge2=hi(0.f,sq(b.section)-1.f);
    auto section=[&](F axial){return sqrtF(1.f+edge2*sq(axial));};
    for(int k=0;k<divisions;k++){
        F age=(float(k)+.5f)*(1.f/divisions);
        girth[k]=ages.rise(age,1.01f);
        lengths[k]=ages.elongation(age);
        offsets[k]=lift*(girth[k]*lengths[k]);
        means[k]=Kernel(b,radius2*sq(girth[k]),top,(8.f/12.f)*.844f*cell*.844f*cell,section(lengths[k]));
    }
    auto taper=[&](V q){
        F span=hi(absF(q.x),hi(absF(q.y),absF(q.z)));
        return smooth(1.f,.68f,span);
    };
    F travel=lift;
    auto cells=Origin::at(f,delta+b.across*travel);
    for(int col=0;col<2;col++)for(int row=0;row<2;row++)for(int plane=0;plane<2;plane++){
        uint32_t shift=uint32_t(col)*pitchX+uint32_t(row)*pitchY+uint32_t(plane)*pitchZ;
        I state=hash(addi(cells.code,ivec(int32_t(shift))));
        auto roll=[&](){
            state=hash(addi(state,ivec(2992727)));
            return toF(shr(state,8))*(1.f/16777216.f);
        };
        V q{cells.x+float(col),cells.y+float(row),cells.z+float(plane)};
        F fade=taper(q);
        F z=dot(q,up);
        F intercept=smooth(-.5448f,.5448f,.438f-z)-smooth(-.5448f,.5448f,-.438f-z);
        F x=dot(q,b.across);
        F side2=(cell*cell)*hi(0.f,dot(q,q)-sq(x)-sq(z));
        F expected=0.f;
        for(int k=0;k<divisions;k++)
            expected=expected+means[k].crossing(x*cell+(travel-offsets[k]),side2);
        expected=expected*(intercept*(1.f/divisions));
        q.x=q.x+(roll()-.5f)*.844f;
        q.y=q.y+(roll()-.5f)*.844f;
        q.z=q.z+(roll()-.5f)*.844f;
        z=dot(q,up);
        F sample=smooth(.462f,.414f,absF(z));
        x=dot(q,b.across);
        side2=(cell*cell)*hi(0.f,dot(q,q)-sq(x)-sq(z));
        x=x*cell;
        F admit=ease(sat(.5f+(p-roll())*uncertainty));
        (void)roll();
        F year=roll();
        F rise=ages.rise(year,.78f+.46f*roll());
        F axial=ages.elongation(year);
        x=x+(travel-lift*rise*axial);
        F radius=radius2*sq(rise);
        // Preserve the established four intermediate draws before
        // spread. Location, acceptance and age already use their own ranks.
        (void)roll();(void)roll();(void)roll();
        radius=radius*(sq(.77f+.37f*roll())/.92343333333f);
        Kernel actual(b,radius,top,0.f,section(axial));
        F touched=sample*actual.crossing(x,side2);
        F depth=lo(.97f,fade*p*expected);
        conditional=conditional*(1.f-fade*touched*admit)/(1.f-depth);
    }
    return sat(1.f-conditional);
}
}

// The immutable parent stores E[RGB²] over all recruit families. Resolve
// the same 148 m and 43 m dispersal fields as the ground seeds, then keep
// the individual immigrant and form draws integrated. No new noise source.
namespace seedFront {
inline F rain(const Frame& f,V delta,double lambda,uint32_t salt){
    constexpr uint32_t step[3]={0x7ca3ab1du,0xa37e4235u,0xb5297a4du};
    F variance=1.f;
    I code=ivec(int(salt));
    auto phase=[&](int k,F d){
        const double a=f.crust.xyz[k]/lambda,cell=std::floor(a);
        F u=d*float(1./lambda)+float(a-cell);
        F base=floorF(u),t=ease(u-base);
        code=addi(code,muli(addi(ivec(int(cell)),toI(base)),int(step[k])));
        variance=variance*(1.f-2.f*t*(1.f-t));
        return t;
    };
    F x=phase(0,delta.x),y=phase(1,delta.y),z=phase(2,delta.z);
    const auto sample=[](I key){
        I h=hash(key),mask=ivec(1023);
        return toF(addi(h&mask,addi(shr(h,10)&mask,shr(h,20)&mask)))-1534.5f;
    };
    auto row=[&](I key){return sample(key)*(1.f-x)+sample(addi(key,ivec(int(step[0]))))*x;};
    auto slab=[&](I key){return row(key)*(1.f-y)+row(addi(key,ivec(int(step[1]))))*y;};
    return ((1.f-z)*slab(code)+z*slab(addi(code,ivec(int(step[2])))))*((1.f/512.f)/sqrtF(variance));
}
struct Threshold {
    F tail,core,quartic,square;
    Threshold(F pressure,F unresolved){
        F x=absF(pressure);
        F p=.5f/pow4(1.f+x*(.19662805f+x*(.11522917f+x*(.00110483f+x*.01907085f))));
        core=sel(pressure>0.f,1.f-p,p);
        tail=sel(pressure>0.f,p,1.f-p);
        // Approximate the conditional normal CDF in quantile space.
        // Mixing normalised powers of the odds preserves all endpoints,
        // monotonicity and the marginal at unresolved=1.
        quartic=sat(2.f-4.f*unresolved);
        square=sat(2.f-2.f*unresolved)-quartic;
    }
    F cutoff(F q)const{
        F a=sq(tail*q),b=sq(core*(1.f-q));
        F p=a/hi(a+b,1.e-13f);
        F r=sq(p)/hi(sq(p)+sq(1.f-p),.49f);
        return sat(q+(r-q)*quartic+(p-q)*square);
    }
};
template<bool aggregate=false,class Population>
inline V power(const Frame& f,V dp,F support,const Population& pool,const crownPopulation::Mixture& mix,
               F dry,F aspect,F slope2,bladeSense::Optics& branch,V* mean=nullptr) {
    using namespace crownPopulation;
    // The projected spread of a leaf sample and its parent tree adds
    // uncertainty. Unresolved dispersers return to the same parent pool.
    F a=.775f/sqrtF(1.f+sq(support*(1.f/80.f)));
    F b=.587f/sqrtF(1.f+sq(support*(1.f/23.f)));
    F pressure(0.f);
    if constexpr(!aggregate)pressure=a*rain(f,dp,148.,0x867fe783u)+b*rain(f,dp,43.,0x636bb641u);

    Threshold rank(pressure,sqrtF(hi(.234f*.234f,1.f-sq(a)-sq(b))));
    // The two habits in each pair share the same family affinities.
    const auto& bank=crownPopulation::survey();
    F mass[8],area=0.f,op=0,axis=0,base=0,linear=0,polar=0;
    for(int k=0;k<8;k++){
        constexpr float jitter=.955f/.92343333333f;
        const float span=(k&3)==0?.947f/(.178f*.884f):(k&3)==2?1.f/.371f:1.f/.307f;
        const F correction=k==0?mix.needles:k==4?-mix.needles:k==1?mix.forks:k==5?-mix.forks:F(0);
        F top=mix.cohort[k]*(bank.formArea[k]*bank.topOpacity[k]);
        F lateral=(mix.cohort[k]*mix.stretch+correction)*(bank.formSide[k]*span*jitter*bank.edgeOpacity[k]);
        mass[k]=sqrtF(sq(top)+sq(lateral)*slope2);
        auto& m=bladeSense::types[k];
        op=op+mass[k]*m.sky;axis=axis+mass[k]*m.pole;
        base=base+mass[k]*(m.mean*m.sky);
        linear=linear+mass[k]*(m.linear*m.sky);
        polar=polar+mass[k]*(m.square*m.sky);
        area=area+mass[k];
    }
    area=hi(area,1.e-14f);op=hi(op,1.e-14f);
    branch={op/area,axis/area,base/op,linear/op,polar/op};
    V sum(0),parent(0);
    for(int k=0;k<4;k++){
        auto p=niche(pool,k,aspect);
        F scale=1.f/p.total(),total=0.f,prev=0.f;
        for(int j=0;j<families;j++){
            total=total+p.weight[j];
            F next=j+1==families?F(1):rank.cutoff(total*scale);
            F fraction=hi(0.f,next-prev);
            if constexpr(aggregate){
                // Same marginal as crownPopulation::estimate, before
                // projected branch opacity and oblique side area.
                fraction=p.weight[j]*scale;
                parent=parent+fraction*(colonists[j].color[k].at(dry)*(mix.cohort[k]*bank.formArea[k])+
                                        colonists[j].color[k+4].at(dry)*(mix.cohort[k+4]*bank.formArea[k+4]));
            }
            sum=sum+fraction*(bladeSense::pigment[j].color[k].at(dry)*mass[k]+bladeSense::pigment[j].color[k+4].at(dry)*mass[k+4]);
            prev=next;
        }
    }
    if constexpr(aggregate)*mean=parent*(1.f/mix.area);
    return sum*(1.f/area);
}
// Calibrate the integrated parent pigment with the same leaf moments as
// the branch renderer. The ratio retains the measured district variation,
// including the plant community adjustment applied to the stored canopy.
inline void canopy(const Frame& f,const ecology::Field& g,const crownPopulation::Mixture& trees,
                   F latitude,F h,F mu,F support,F active,V& pigment,bladeSense::Optics& branch){
    const F weight=active*smooth(89.f,186.f,support);
    if(!any(weight>0.f))return;
    const F dry=ecology::drought(g);
    const auto pool=crownPopulation::lineages(243.f*g.conifer,244.f*g.deciduous+127.f*g.humid,
                         276.f*g.savanna+95.f*g.humid,ecology::reserve(g),dry,smooth(.117f,.732f,g.tree()),latitude,h);
    const F tilt=sat(1.f-sq(mu))/sq(hi(.21f,mu));
    V mapped(0.f);
    bladeSense::Optics solved;
    const V measured=power<true>(f,V(0),support,pool,trees,dry*.84f,F(0.f),tilt,solved,&mapped);
    auto channel=[&](F old,F now,F ref){
        return sel(weight>0.f,sqrtF(sat(sq(old)*mix(F(1.f),now/hi(1.e-7f,ref),weight))),old);
    };
    pigment=V(channel(pigment.x,measured.x,mapped.x),channel(pigment.y,measured.y,mapped.y),
              channel(pigment.z,measured.z,mapped.z));
    branch={mix(branch.open,solved.open,weight),mix(branch.pole,solved.pole,weight),
            mix(branch.mean,solved.mean,weight),mix(branch.linear,solved.linear,weight),
            mix(branch.square,solved.square,weight)};
}
}

// Integrate a ray through the same rooted population as the live trees.
// The vertical and stellar estimates remain tied to the soil point. Only
// the line of sight can move the occulting tree to a neighbouring patch.
namespace seedFront {
inline F visible(F area,const crownPopulation::Profile& profile,F section) {
    F extra=(profile.fill-1.f)*area;
    F gap=1.f-sat((area+extra)/(1.f+extra));
    F shape=1.f-sqrtF(sqrtF(sqrtF(gap)));
    return 1.f-gap/pow8(1.f+shape*(section-1.f));
}
inline void update(const Frame& f,const Intersection& hit,V view,V n,F h,F pitch,F support,F aperture,
                   const ecology::Field& g,const crownPopulation::Mixture& trees,
                   const crownPopulation::Profile& profile,F recruit,F area,F parent,F active,
                   F opening,F vertical,F& ocular,V& pigment,bladeSense::Optics& branch,F standRatio=1.f,F damage=0.f){
    F physical=smooth(186.f,89.f,support);
    F use=physical*active*aperture*smooth(0.f,.036f,area);
    if(!any((use>0.f)&(area>0.f)))return;
    F latitude=biosphere::latitude(n);
    F mu=sat(dot(n,view));
    V along=(view-n*mu)*(1.f/hi(.21f,mu));
    F tilt=sat(1.f-sq(mu))/sq(hi(.21f,mu));
    F section=sqrtF(1.f+sq(profile.aspect)*tilt);
    F effect=smooth(80.f,21.f,support);
    F small=smooth(21.3f,7.8f,support);
    F displacement=13.f*sqrtF(tilt);
    F offset=effect*smooth(.068f,.50f,displacement/hi(1.f,support));
    F dry=ecology::drought(g),soil=ecology::reserve(g);
    F mature=smooth(.117f,.732f,g.tree());
    V slope=hit.field.bedGradient;
    slope=slope-n*dot(slope,n);
    V dp=hit.dp;
    F conditioned=visible(vertical,profile,section);
    if(any((offset>0.f)&(use>0.f))){
        auto trace=[&](V shift){
            V sample=dp+shift;
            auto& cache=cover::pages();
            const auto* origin=f.crust.xyz;
            F cover=parent,yield=area;
            for(unsigned j=0;j<sizeof(F)/sizeof(float);j++){
                if(!(use.v[j]>0.f&&offset.v[j]>0.f))continue;
                auto uv=cover::map({origin[0]+double(sample.x.v[j]),origin[1]+double(sample.y.v[j]),origin[2]+double(sample.z.v[j])});
                if(!std::isfinite(uv.u+uv.v))continue;
                auto patch=cache.query(uv,support.v[j]);
                cover.v[j]=patch.crown[3];yield.v[j]=patch.area[2]*(1.f/255.f);
            }
            // Recruitment on a real moist terrace belongs to its transported
            // water table, which cannot be inferred from the old static map.
            F preserve=sat(recruit*2.7f);
            cover=mix(cover,parent,preserve);
            yield=mix(yield,area,preserve);
            auto clear=woodlandOpening(f,sample,support);
            auto local=terrestrial::conditioned(g,yield,cover,clear,trees.section,latitude);
            auto region=mix(cover,local,smooth(110.f,9.f,support));
            F level=h+dot(slope,shift);
            if(regrowth::active()){
                F unresolved=0.f;
                auto event=regrowth::field(f,sample,n,level,dry,recruit,hit.field.riverWet,slope,support,&unresolved);
                auto resolvedOpening=mix(F(.437f),clear,smooth(110.f,24.f,support));
                F population=regrowth::density(g,yield,resolvedOpening,level,latitude,recruit);
                auto ratio=regrowth::ratio(population,event.share,event.gap);
                region=regrowth::mixedArea(region,ratio,population,event,unresolved,support);
            }
            return visible(woodlandArea(region,hit,level),profile,section);
        };
        F split=smooth(.55f,1.35f,displacement/hi(1.f,support));
        F first=trace(along*(13.f+(8.75f-13.f)*split));
        if(any((use>0.f)&(split>0.f))){
            F second=trace(along*(13.f+(22.f-13.f)*split));
            first=mix(first,second,.43f);
        }
        conditioned=mix(conditioned,first,offset);
    }
    if(any((use>0.f)&(small>0.f))){
        auto beam=rootAperture::Beam::projected(pitch,view,n,profile.aspect);
        F alpine=ease(sat((h-8110.f)*(1.f/1580.f)+.78f*absF(latitude)-.19f));
        F vigor=sat(.683f*mature+.33f*soil-.177f*alpine-.435f*dry);
        auto form=timber::habit(soil,dry,mature,alpine,F(1));
        F width=alluvial::occupiedWidth(form.width,recruit);
        F accepted=lo(.858f,cover::recruitment(area,opening));
        F amount=ecology::canopy(g,opening);
        F probability=(accepted*standRatio)*terrestrial::shelter(n,h)*
                      smooth(1.228f,.709f,len(slope))*smooth(.15f,.0f,hit.field.riverWet)/sq(width);
        constexpr float cell=6.125f;
        F radius2=trees.section*sq(.769f+.431f*amount)*sq(width)*profile.fill*
                  float(cell*cell/(.876*cover::pi));
        F top=profile.fill*((1.136f-.5f)/.673f);
        F height=profile.height*sqrtF(radius2/top);
        rootAperture::Ages ages(vigor,form.height(F(0)),form.leader);
        F gaps=rootAperture::cohorts(f,dp,n,beam,height,conditioned,probability,radius2,top,ages);
        conditioned=mix(conditioned,gaps,small);
    }
    ocular=sel(use>0.f,sat(conditioned),ocular);
    if(any((use>0.f)&(conditioned>0.f))){
        auto pool=crownPopulation::lineages(243.f*g.conifer,244.f*g.deciduous+127.f*g.humid,
                            276.f*g.savanna+95.f*g.humid,soil,dry,mature,latitude,h);
        F wet=hit.field.riverCover*smooth(51.f,9.f,hit.field.margin);
        F aspect=(latitude-biosphere::latitude(norm(n-slope)))*sel(latitude<0.f,-1.f,1.f);
        aspect=lo(1.f,hi(-1.f,2.6f*aspect+.68f*(.84f-.72f)-.96f*wet));
        V center=dp+along*(13.f*offset);
        bladeSense::Optics solved;
        V energy=power(f,center,support,pool,trees,dry*.84f,aspect,tilt,solved);
        // The beam and the rooted stand share their climatic reserve.
        // Evaluate at the intercepted stand height rather than the foot
        // of a long oblique line of sight.
        V root=n+along*(13.f*offset*(1.f/1.e7f));
        auto patch=community::field(root,h,g,g.tree(),recruit,support);
        regrowth::injury(patch,damage);
        V gain=community::foliage(V(1.f),patch.vigor());
        if(birch::on()){
            // The same groves, seen as canopy. A wave wider than the footprint stays whole.
            F climate=biome::suitability(n,h-7790.f).birch;
            if(any(climate>.10f)){
                F a=smooth(1.1f*float(birch::wide),.25f*float(birch::wide),support),b=smooth(1.1f*float(birch::narrow),.25f*float(birch::narrow),support);
                F lost=.80f*(1.f-a)+.52f*(1.f-b);
                F part=birch::grove(climate,a*rain(f,center,birch::wide,birch::saltWide),b*rain(f,center,birch::narrow,birch::saltNarrow),lost,newland::shelter.lands.empty()?F(0.f):.50f*newland::iced(n));
                energy=mix(energy,bladeSense::pigment[birch::line].color[birch::form()].at(dry*.84f),part);
            }
        }
        energy=energy*(gain*gain);
        F transfer=physical*smooth(0.f,.036f,area);
        branch={mix(branch.open,solved.open,transfer),mix(branch.pole,solved.pole,transfer),
                mix(branch.mean,solved.mean,transfer),mix(branch.linear,solved.linear,transfer),
                mix(branch.square,solved.square,transfer)};
        pigment=sel((use>0.f)&(conditioned>0.f),terrestrial::rootPower(mix(pigment*pigment,energy,physical)),pigment);
    }
}
}
