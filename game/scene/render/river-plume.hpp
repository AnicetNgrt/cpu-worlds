// Included from Garden. Rock and reed anchors share the terrain cache.
// The seedbed's wet entries are mutually exclusive with dry roots. Keep
// their vectors in that storage so a dry hillside pays no extra bandwidth.
struct Rapid {
    Vec flow;
    float depth,grade,rough;
    static Rapid wet(const Root& r){return {r.slope,r.marsh,r.aridity,r.patchiness};}
    static void seed(Root& r,const Frame& site){
        if(site.riverWet<.84f||site.level<7790.16f)return;
        Vec flow=step(site.riverCourse,site.up,-dot3(site.riverCourse,site.up));
        float speed=std::sqrt(dot3(flow,flow));
        if(speed<.087f||(speed<.773f&&site.plunge<1.5f))return;
        float grade=std::clamp(-dot3(flow,site.riverSlope)/speed,0.f,.77f);
        float rough=site.layers[11].origin;
        float depth=std::max(.093f,1.93f*smooth1((.07f-site.riverMargin)/6.34f)+.14f*rough);
        float froude=speed/std::sqrt(9.81f*depth);
        // Rapid acceleration and a shallow obstacle both entrain air.
        // Steep channels can break at less than the nominal critical speed.
        float shear=speed*(grade+.018f)*(.871f+.381f*rough);
        float shoal=smooth1((froude-.63f)*.77f);
        float loss=limit(.88f*shear+.33f*shoal+.291f*shear*shoal+.121f*site.plunge);
        if(loss<.048f)return;
        r.height=site.scalarHeight*1.e6;
        r.up=site.up;r.slope=flow;
        r.marsh=depth;r.aridity=grade;r.patchiness=rough;r.shore=site.plunge;
        r.zone=2.f+loss;
    }
};
// A volume with a finite optical support. A droplet's axis tracks its
// integral path over part of a shutter, a mist packet expands with age.
struct Efflux {
    Bounds box;
    Vec center,axis,projection;
    float elongation,invRadius2,weight,light,offset;
    bool mist,cloud=false,fresh=false;
};
std::vector<Efflux> spray;
std::vector<std::vector<int>> sprayBin;
// Connected filaments fill a finite volume ahead of the mean
// contact. Each segment carries volume per launch interval. The
// width accounts for acceleration, breakup and pixel filtering.
struct Filament {
    Bounds box;
    Vec p,edge;
    float length2,projection,r,dr,weight,dWeight,light;
};
std::vector<Filament> plumes;
// The limits below were tuned in metres for the ordinary lens at 1080
// lines. Compare the size on the sensor instead, so that a longer lens
// or a finer picture keeps the same water at the same visible size.
// PERI_RIVER_FALLS=1 brings it together with the look of the falls.
static bool bySize(){static const bool v=[]{const char* q="1";return peri::screen::by("spray")||(q&&*q=='1');}();return v;}
// A dense small packet reads as a ball. Spread the same drops over a
// wider one: the cross-section stays, only the peak falls.
static void soften(float& radius,float& optical,float envelope=0.f){
    if(!bySize()||optical<=.035f)return;
    const float cap=envelope>radius?2.4f*(envelope/radius):2.4f;
    const float k=std::min(cap,std::sqrt(optical*(1.f/.035f)));
    radius*=k;optical/=k*k;
}
// Pages beyond the own neighbourhood wait until a pixel looks that far:
// a wall in front of the eye must not pay for the rivers behind it.
struct LateFalls{
    struct Reach{std::atomic<int> ready{0};float from=0.f;bool any=false;std::unique_ptr<Garden> list;} reach[3];
    std::mutex guard;Camera eye{};bool any=false;
};
std::unique_ptr<LateFalls> late;
int fallReach=-1;                 // -1 every page, 0 the own neighbourhood, 1 to 3 as far as this list goes
static bool lateOn(){static const bool v=[]{const char* q="1";return !(q&&*q=='0');}();return v&&bySize();}
void beginLate(const Camera& c){
    fallReach=lateOn()?0:-1;if(late)late->any=false;if(fallReach<0)return;
    if(!late)late=std::make_unique<LateFalls>();
    late->eye=c;for(auto& r:late->reach){r.ready.store(0,std::memory_order_relaxed);r.any=false;r.from=1.e9f;}
}
bool later(F depth)const{return late&&late->any&&any(depth*1.e6f>std::min({late->reach[0].from,late->reach[1].from,late->reach[2].from}));}
void lateBegin(const Garden& parent,int k){
    view=parent.view;body=0;band=parent.band;shard=0;shards=parent.shards;
    upperPlane=parent.upperPlane;lowerPlane=parent.lowerPlane;leftPlane=parent.leftPlane;rightPlane=parent.rightPlane;
    upper=parent.upper;lower=parent.lower;topCap=parent.topCap;bottomCap=parent.bottomCap;columnsClipped=parent.columnsClipped;
    leftLimit=parent.leftLimit;rightLimit=parent.rightLimit;leftCap=parent.leftCap;rightCap=parent.rightCap;
    lens=parent.lens;radialUp=parent.radialUp;sun=parent.sun;daylight=parent.daylight;stress=parent.stress;dormancy=parent.dormancy;
    air=parent.air;currentWind=parent.currentWind;focal=parent.focal;fallReach=k;
    clearRapids();prepareLeaves();
}
// The list for this packet: the shortest that covers its depth.
const Garden& fallsFor(F depth,const Frame* f)const{
    if(!f||!late||!late->any)return *this;
    const F metres=depth*1.e6f;int k=0;
    for(int i=0;i<3;++i)if(late->reach[i].any&&any(metres>late->reach[i].from))k=i+1;
    if(!k)return *this;
    auto& r=late->reach[k-1];
    if(!r.ready.load(std::memory_order_acquire)){
        std::lock_guard<std::mutex> hold(late->guard);
        if(!r.ready.load(std::memory_order_relaxed)){
            if(!r.list)r.list=std::make_unique<Garden>();
            auto& g=*r.list;g.lateBegin(*this,k);
            g.fallingWater(late->eye,*f);g.surveySpray(late->eye,*f,true);g.breakerSpray(late->eye.preciseTime());g.waveSpray(late->eye,*f);
            r.ready.store(1,std::memory_order_release);
        }
    }
    return *r.list;
}
// A known land has rivers of its own. Those of the planet's old map lie buried under it or hang in the air over it: they spray nothing there.
template<class Base,class Rest> static bool replaced(const Base& base,const Rest& rest){
    const double x=double(base.x)+rest.x,y=double(base.y)+rest.y,z=double(base.z)+rest.z,inv=1./std::sqrt(x*x+y*y+z*z),dir[3]={x*inv,y*inv,z*inv};
    return landplants::inside(dir)>.5f;
}
float lensRange()const{return bySize()?std::max(.25f,focal*(.55f/540.f)):1.f;}
// Visit every drainage page the lens can see, nearest or not. The
// order and the choice depend on the place, never on sampled rays.
template<class Visit> void pagesInSight(const Frame& f,float reach,Visit&& visit){
    const auto& chart=f.chart;
    const int ring=std::clamp(int(std::ceil(reach/hydro::width)),1,24);
    for(int ty=-ring;ty<=ring;++ty)for(int tx=-ring;tx<=ring;++tx){
        const float gx=tx<0?chart.x-(tx+1)*float(hydro::width):tx>0?tx*float(hydro::width)-chart.x:0.f;
        const float gy=ty<0?chart.y-(ty+1)*float(hydro::width):ty>0?ty*float(hydro::width)-chart.y:0.f;
        if(gx*gx+gy*gy>reach*reach)continue;
        if(tx||ty){
            hydro::Node middle;
            middle.locate(chart.face,(chart.i+tx)*hydro::side+hydro::side/2,(chart.j+ty)*hydro::side+hydro::side/2);
            Vec p{float(middle.x-chart.base.x-double(chart.rest.x)),float(middle.y-chart.base.y-double(chart.rest.y)),float(middle.z-chart.base.z-double(chart.rest.z))};
            if(outside(step(p,f.up,7790.f-f.altitude),5200.f))continue;
        }
        if(fallReach>=0&&fallReach<3&&(std::abs(tx)>1||std::abs(ty)>1)){
            const float gap=std::sqrt(gx*gx+gy*gy);
            const int k=gap<=12000.f?1:gap<=28000.f?2:3;
            if(k>fallReach){
                // An outlet window reaches past its own page by less than 3400 m.
                if(fallReach==0&&late){auto& r=late->reach[k-1];r.any=late->any=true;r.from=std::min(r.from,gap-3400.f);}
                continue;
            }
        }
        visit(chart.i+tx,chart.j+ty);
    }
}
void strand(Vec p,Vec q,float radius,float end,float rho,float next,float light){
    float z=dot3(view.forward,p),z1=dot3(view.forward,q);
    if(std::max(z,z1)<.01f)return;
    Vec edge=diff(q,p);
    float l2=dot3(edge,edge);
    if(l2<.00001f)return;
    float pixel=std::max(.0f,.88f*std::max(z,z1)/focal);
    float w=std::sqrt(radius*radius+pixel*pixel),v=std::sqrt(end*end+pixel*pixel);
    rho*=radius/w;next*=end/v;
    if(std::max(rho,next)<.002f)return;
    float padding=std::max(w,v)+.004f;
    if(outside(step(p,edge,.5f),padding+.5f*std::sqrt(l2)))return;
    Bounds a=project(view,0,p,padding),b=project(view,0,q,padding);
    if(z<padding||z1<padding){a.x0=0;a.y0=0;a.x1=view.w;a.y1=view.h;}
    a.x0=std::min(a.x0,b.x0);a.y0=std::min(a.y0,b.y0);
    a.x1=std::max(a.x1,b.x1);a.y1=std::max(a.y1,b.y1);
    int left=std::max(band.left,a.x0),right=std::min(band.right,a.x1);
    int first=std::max(band.first,a.y0),last=std::min(band.last,a.y1);
    if(left>=right||first>=last)return;
    int index=~int(plumes.size());
    if(plumes.empty())sprayBin.resize(leafBin.size());
    plumes.push_back({a,p,edge,l2,dot3(p,edge),w,v-w,rho,next-rho,light});
    for(int y=first/8;y<=(last-1)/8;y++)
        for(int x=left/16;x<=(right-1)/16;x++)sprayBin[leafAt(x,y)].push_back(index);
}
// The visible source of a water parcel is its directed scatter, not a
// daylight-tinted texture. Mean transfer integrates a collimated beam
// over a spherical cross section. The unresolved droplets retain
// forward scatter. Larger moving ellipsoids add a dielectric surface lobe.
// 0 is mist, 1 is a resolved drop, 2 is an aerated sheet.
template<int form> inline void splashLight(V& color,V d,V n,F alpha,
                           F distance,float scattering,float stretch,F multiple=0.f,bool fresh=false,F water=0.f)const{
    auto& field=foliage::flux;
    if(!any(alpha>0.f))return;
    constexpr bool fine=form==0||form==3;
    constexpr float g=form==3?.662f:form==0?.69f:form==1?.55f:.357f;
    float amount=std::clamp(scattering,.54f,1.08f);
    // The dispersed sheet and its mist share a droplet albedo.
    // Strand density already carries the fluctuating launch field.
    V pigment=(form>=2?V(.972f,.989f,.997f):V(.853f,.939f,.99f))*(form==2?1.f:amount);
    V rho=foliage::saturate(pigment);rho=rho*rho;
    F incidence=sat(-dot(d,n)),rim=pow4(1.f-incidence)*(1.f-incidence);
    F mirror=fine?F(0):.02040816f+.97959184f*rim;
    F opacity=form==1?(.151f+.428f*incidence)*(1.f-mirror)+mirror:F(1);
    constexpr float diffuse=.492f;
    if constexpr(form==2){
        // As in localMist, leave the unresolved forward peak on
        // the incident ray. The broad lobe mixes HG with a cosine
        // about n. Its mean projected on d includes (2/3) n.d.
        // Match 1-g of the drops while retaining Fresnel in full.
        F moment=(1.f-diffuse)*g-(diffuse*(2.f/3.f))*incidence;
        F broad=.15f/(1.f-moment);
        opacity=mirror+(1.f-mirror)*broad;
    }
    if(form==1&&fresh){
        // A ray entering a spherical water drop at theta refracts by
        // twice the difference from its internal transmission angle.
        F impact=hi(.0f,1.f-incidence*incidence);
        F inside=sqrtF(hi(.0f,1.f-.5625f*impact));
        F deviation=impact*sq(inside-.75f*incidence);
        F angular=deviation/(deviation+.082f);
        opacity=mirror+(1.f-mirror)*angular;
    }
    F spec=mirror/opacity;
    F cloud=1.f-spec;
    auto ray=[&](V axis,V power){
        F x=hi(.001f,1.f+g*g-2.f*g*dot(axis,d));
        F phase=(.25f*(1.f-g*g))/(x*sqrtF(x));
        F forward=phase;
        if constexpr(form==3){
            // Conditional on two or more collisions, the directional
            // response approaches a diffuse escape through the actual
            // envelope. The plunge pool returns a fraction of the
            // downward flux into the lower hemisphere of the plume.
            F up=sat(dot(field.normal,axis));
            // Normalize the broadened cosine over the sphere.
            // Highly aerated water returns an approximately
            // Lambertian .64 times the downward irradiance.
            F lobe=hi(.0f,dot(n,axis)+.33f)*(1.f/(1.33f*1.33f));
            F pool=.32f*(1.f-dot(n,field.normal));
            forward=mix(phase,lobe,multiple)+up*mix(F(.149f),pool,multiple);
        }
        F shine=0;
        if constexpr(!fine){
            F mu=sat(dot(axis,n));
            F w=.071f+.319f*stretch;
            V h=axis-d;
            F cosine=sat(dot(n,h)/sqrtF(hi(.00001f,dot(h,h))));
            F lobe=w/sq(1.f-(1.f-w)*sq(cosine));
            shine=mu*lobe/hi(.311f,2.f*(incidence+mu));
            if constexpr(form==2)forward=mix(phase,mu,diffuse);
        }
        return power*(rho*(forward*cloud)+V(1)*(shine*spec));
    };
    V upper=field.up,edge=field.rim;
    if(field.resolve&&foliage::localReturn&&foliage::localReturn->cover&&foliage::localReturn->cover->filled){
        // A spherical parcel sees the same obscured patch in the
        // diffuse angular average and in its rough mirror lobe.
        F cover=foliage::localReturn->closure(d*distance);
        V leaf(foliage::localReturn->leaf);
        upper=mix(upper,leaf,cover);
        edge=edge+(leaf*.5f-foliage::positive(edge-field.down*.5f))*cover;
    }
    V ambient=(upper+field.down+edge)*(1.f/3.f);
    if constexpr(form==3)
        ambient=ambient+(upper*.69f-field.down)*.20f;
    V sky=ambient*rho*cloud;
    if constexpr(!fine){
        V reflected=d+n*(2.f*incidence);
        F elevation=smooth(-.23f,.27f,dot(reflected,field.normal));
        sky=sky+mix(field.down,upper,elevation)*spec;
    }
    field.sample.main=field.primary?ray(field.sun,field.keyLight):V(0);
    field.sample.second=field.warm?ray(field.amber,field.red):V(0);
    if(field.resolve)field.resolve(field.screenMap,d*mask(distance,alpha>0.f),field.coneAngle,
                                   field.sample.main,field.sample.second);
    field.sample.sky=sky;
    if constexpr(form==2||form==3){
        // A curtain and the part of its mist facing the aerated
        // water share the same wet diffuse exchange as the nappe.
        // Settle already returns .153 of blocked sky from rock.
        // Replace only that part, retaining the same open-sky energy
        // and the full geometric shadow on both direct beams.
        const F wet=form==2?F(.71f):.71f*water;
        auto transfer=[&](F reflectance){
            F bounce=.43f/(1.f-.57f*wet*reflectance);
            return sat(wet*(bounce-.153f)*(1.f/.847f));
        };
        V received(rho.x*transfer(rho.x),rho.y*transfer(rho.y),rho.z*transfer(rho.z));
        field.sample.sky=sky-ambient*received*cloud;
    }
    V energy=field.sample.main+field.sample.second+sky;
    if(metropolis::pelagosLamps()){
        auto lamp=metropolis::lampLight(d*distance,n,-d,F(fine?.79f:.27f));
        energy=energy+rho*(lamp.front+lamp.back)*(.25f*cloud)+lamp.front*spec;
    }
    // Register the same optical centroid as foliage before the local
    // terrain and lamp shadow pass. Retain the transmitted background.
    color=field.composite(color,energy,alpha*opacity,hi(0.f,distance));
}
inline void scatterStrand(const Filament& a,int x,int y,F column,V d,F solid,V& color)const{
    if(!a.box.row(y)||!a.box.packet(x))return;
    V p(a.p),v(a.edge);
    F h=dot(d,v),z=dot(d,p);
    F span=hi(.000001f,a.length2-h*h);
    F point=(h*z-a.projection)/span;
    F s=sat(point);
    F t=z+h*s,r=a.r+s*a.dr;
    V offset=d*t-(p+v*s);
    F r2=r*r;
    F core=mask(hi(0.f,r2-dot(offset,offset)),(t>0.f)&(t<solid+r)&(column>a.box.x0)&(column<a.box.x1));
    if(!any(core>0.f))return;
    F density=core/r2;
    F viscosity=a.weight+s*a.dWeight;
    F side=sat(.5f+(solid-t)*(.53f/r));
    // Adjacent segments share a cap. Complementary weights remove
    // extra extinction at interior knots as the jet moves.
    F fade=sat(.5f+lo(point,1.f-point)*(.51f*sqrtF(span)/r));
    F alpha=sat(viscosity*density*density*side*fade);
    V outward=offset*(1.f/r)-d*sqrtF(hi(0.f,density));
    if(littoral::energySea()){
        splashLight<2>(color,d,outward,alpha,hi(0.f,t-sqrtF(core)),a.light,.418f);
        return;
    }
    F lamp=sat(.43f+.47f*dot(outward,V(sun))+.09f*density);
    F halo=pow4(sat(dot(d,V(sun))));
    F glint=pow16(sat(dot(outward,norm(V(sun)-d+V(.0001f)))));
    V scattering=V(.828f,.927f,.987f)*(a.light*(.651f+.633f*lamp+.113f*halo))
                +V(1,.947f,.811f)*(a.light*(.37f*glint+.107f*halo*halo));
    color=mix(color,scattering,alpha);
}
void clearRapids(){
    if(!spray.empty()||!plumes.empty()){
        plumes.clear();
        for(auto& bin:sprayBin)bin.clear();
        spray.clear();
    }
}
// Drops of the falls for a whole picture, shared by the strips that draw it.
struct KeptDrop{Vec p,v;float radius,optical,light;bool mist,fresh;};
struct KeptFalls{
    std::shared_mutex guard;bool full=false;Camera eye{};int list=0;float focal=0;double weather=0;float inverse=0;int face=0,i=0,j=0;float altitude=0;
    std::vector<KeptDrop> drops;bool any[3]{};float from[3]{};
};
std::vector<KeptDrop>* keeping=nullptr;
template<bool resolvedFlow=false,bool cloud=false>
void droplet(Vec p,Vec v,float radius,float optical,float light,bool mist,bool fresh=false){
    float z=dot3(view.forward,p);
    if((!cloud&&z<.041f)||optical<(cloud?.00018f:.001f))return;
    if constexpr(resolvedFlow&&cloud)if(keeping){keeping->push_back({p,v,radius,optical,light,mist,fresh});return;}
    float pixel=z/focal;
    float r2=radius*radius;
    float blur=mist?.000198f:.0000319f;
    float sample=.613f;
    if constexpr(resolvedFlow){
        // Blur the actual path relative to the moving aperture. Remove
        // motion along the sight line, which does not sweep a detector.
        Vec relative=diff(v,view.motion());
        v=step(relative,p,-dot3(relative,p)/std::max(.0001f,dot3(p,p)));
        // Convolving either compact optical kernel with a uniform line
        // adds length^2/12 to the directional second moment. For the
        // mist <x^2>=1/10. For the droplet it is 139/756.
        sample=cloud?.75f:mist?(10.f/12.f):(63.f/139.f);
        blur=sample*(1.f/(56.f*56.f));
    }
    float speed2=dot3(v,v)+1.e-9f;
    float motion2=speed2*blur;
    float width2=r2+sample*pixel*pixel;
    float length2=width2+motion2;
    float extent=std::sqrt(length2);
    if(outside(p,extent))return;
    Bounds box=project(view,0,p,extent);
    int left=std::max(band.left,box.x0),right=std::min(band.right,box.x1);
    int top=std::max(band.first,box.y0),bottom=std::min(band.last,box.y1);
    if(left>=right||top>=bottom)return;
    Vec axis=scale(v,1.f/std::sqrt(speed2));
    float elongation=motion2/length2;
    Vec projection=step(p,axis,-elongation*dot3(axis,p));
    // Preserve the emitted cross-section through blur and perspective.
    float across=limit(1.f-dot3(axis,p)*dot3(axis,p)/std::max(.0001f,dot3(p,p)));
    float weight=optical*r2/std::sqrt(width2*(width2+across*motion2));
    if(!cloud)weight*=smooth1((z-.041f)/.167f);
    if(weight<(cloud?.000165f:.00081f))return;
    int index=int(spray.size());
    if(!index)sprayBin.resize(leafBin.size());
    spray.push_back({box,p,axis,projection,elongation,1.f/width2,weight,light,1.f/extent,mist,cloud,fresh});
    // When the near plane cuts a volume the enclosing projection
    // occupies the whole sensor. Refine the broad candidate range by
    // the cone of each 16 by 8 receiver. The unit-ray derivative is
    // at most 1/focal, and the detector half diagonal is sqrt(80).
    // Enlarge the sphere by this angular spread before rejecting.
    if constexpr(cloud){
        if((right-left)*(bottom-top)>=1536 && box.order>0.f){
            float norm2=dot3(p,p);
            float stretch=9.16f/focal+.00063f;
            float hull=extent+stretch*std::sqrt(norm2);
            float bound=(norm2-hull*hull)*.999994f;
            if(bound>0.f){
                for(int j=top/8;j<=(bottom-1)/8;j++){
                    float v=(view.h*.5f-float(j*8+4))/focal;
                    Vec row=step(view.forward,view.up,v);
                    for(int i=left/16;i<=(right-1)/16;i++){
                        float u=(float(i*16+8)-view.w*.5f)/focal;
                        Vec ray=step(row,view.right,u);
                        float cosine=dot3(ray,p);
                        if(cosine>0.f && cosine*cosine>=bound*dot3(ray,ray))
                            sprayBin[leafAt(i,j)].push_back(index);
                    }
                }
                return;
            }
        }
    }
    for(int j=top/8;j<=(bottom-1)/8;j++)
        for(int i=left/16;i<=(right-1)/16;i++)sprayBin[leafAt(i,j)].push_back(index);
}
// Local mist uses a geometric disk opacity. A cubic disk occupies
// 7/8 of the area of a parabolic-squared column with equal peak.
// Separate the narrow forward peak from its broad transport lobe,
// preserving the first angular moment (1 - g) through that split.
// Use g=.85 for water drops and .662 for the retained broad lobe.
void localMist(Vec p,Vec v,float radius,float opacity){
    constexpr float fraction=.15f/.338f;
    droplet<true,true>(p,v,radius,(.875f*fraction)*opacity,1.f,true,true);
}
void cascade(const Root& site,Vec p,float distance,uint32_t key,double time,float obstacle=0.f){
    distance/=lensRange();
    const bool far=site.shore<0;
    float ram=smooth1((std::abs(site.shore)-1.6f)/12.f);
    float upper=far?84.f:37.5f;
    // The launching cell can be outside the receiving tile even when
    // turbulent packets from it drift across that tile. Test each
    // packet's transported support in droplet(), after integration.
    if(distance>=upper||(far&&distance<19.f))return;
    const auto source=Rapid::wet(site);
    const float energy=site.zone-2.f;
    float fade=far?smooth1((distance-19.f)/18.5f)*smooth1((84.f-distance)/27.f):
                   smooth1((37.5f-distance)/(12.f-4.f*ram));
    fade*=obstacle>0?obstacle:1.f;
    Vec up=site.up,across=unit(cross3(up,source.flow));
    float speed=std::sqrt(dot3(source.flow,source.flow));
    Vec heading=scale(source.flow,1.f/speed);
    Vec downstream=step(source.flow,up,-speed*source.grade*(1.f-.92f*ram));
    // A pressure cell has its own renewal clock. Mist can outlive
    // the interval between consecutive strikes.
    Dice emitter{mixBits(key^0x98b1172du)};
    float probability=.033f+.85f*std::sqrt(energy);
    if(emitter()>=probability&&obstacle<=0)return;
    double period=1.594-.501*energy+.527*emitter();
    double epoch=double(time)/period+emitter();
    uint32_t index=uint32_t(int64_t(std::floor(epoch)));
    float age=float((epoch-std::floor(epoch))*period);
    auto strike=[&](uint32_t index,float age){
        Dice dice{mixBits(key^index*0x3a35ab7bu^0x173b6d92u)};
        float gate=.67f+.52f*dice();
        float forcing=std::sqrt(energy)*gate;
        float lift=.31f+forcing*(1.71f+.171f*speed)+3.31f*ram;
        float pulse=fade*smooth1(energy*7.1f)*(.31f+.71f*forcing);
        // Each burst is launched in its own wind. Holding the short waves
        // at birth avoids moving a plume's entire past whenever the present
        // gust changes. The large-scale pressure solution remains continuous.
        Wind launch=currentWind;
        launch.a-=age*1.033f;launch.backA+=age*1.033f;
        launch.b-=age*3.376f;launch.backB+=age*3.376f;
        launch.c-=age*8.883f;launch.backC+=age*8.883f;
        launch.d-=age*2.218f;launch.backD+=age*2.218f;
        Vec wind=launch.grass(p,heading,across);
        Vec airSpeed=step(scale(wind,6.8f),currentWind.flow,.78f*currentWind.gain);
        airSpeed=step(airSpeed,up,.181f*air.flow.w);
        float light=littoral::energySea()?(.86f+.12f*dice()):daylight*(.91f-.27f*air.shade+.12f*dice());
        // Solve linear drag around the mean wind exactly over the elapsed
        // lifetime of the parcel. The gravity integral is (dt - tau) / drag.
        auto drift=[&](Vec pos,Vec velocity,float dt,float drag,float gravity,float radius,
                       float opacity,float light,bool mist){
            float w=std::exp(-drag*dt),tau=(1.f-w)/drag;
            float b=dt-tau;
            Vec center=step(step(step(pos,velocity,tau),airSpeed,b),up,-b*gravity/drag);
            Vec v=step(blend(airSpeed,velocity,w),up,-gravity*tau);
            if(mist)localMist(center,v,radius,opacity);
            else{
                // Measure relative air speed over the actual trajectory.
                // A low-viscosity drop above critical Weber number sheds
                // smaller, faster spreading fragments on its aerodynamic
                // time. Use continuous gates at onset and complete breakup.
                // Over the trajectory u(a)=u0+du*z(a), where z(a) is
                // (1-exp(-a))/(1-exp(-T)), with a uniform in [0,T].
                // E[z] = .5 + T Var[z]. Expand the variance instead of
                // subtracting singular terms at birth. T never exceeds 1.011.
                float T=dt*drag,T2=T*T;
                float variance=1.f/12.f+T2*(-1.f/720.f+T2*(1.f/30240.f+
                               T2*(-1.f/1209600.f+T2*(1.f/47900160.f))));
                Vec u=diff(velocity,airSpeed);
                Vec du=step(scale(u,w-1.f),up,-gravity*tau);
                Vec mean=step(u,du,.5f+T*variance);
                float u2=dot3(mean,mean)+variance*dot3(du,du);
                float weber=(2.f*1.2f/.072f)*u2*radius;
                float number=dt*std::sqrt(.0012f*u2)*(.5f/radius);
                float fraction=smooth1((weber-8.f)/12.f)*smooth1((number-.71f)/4.f);
                droplet<true>(center,v,radius,opacity*(1.f-fraction),light,false,true);
                if(fraction>0.f){
                    // Hold volume fixed. Diameter is inversely related
                    // to the net projected area, capped at sixfold. A
                    // drop kernel has area .63 pi R² and a mist disk .25.
                    float ratio=std::clamp(weber*(1.f/12.f),1.f,6.f);
                    float shear=1.13f*number;
                    float expansion=1.f+shear*shear;
                    float density=opacity*(2.52f*fraction*ratio)/expansion;
                    localMist(center,v,radius*std::sqrt(expansion),density);
                }
            }
        };
        float spin=dice()-.5f;
        int count=5+int(10.f*energy+13.f*ram);
        for(int i=0;i<count;i++){
            float t=age-.192f*dice();
            float shove=.57f+.49f*dice();
            float h=lift*(.51f+.552f*dice());
            float deflection=(spin+.76f*(dice()-.5f))*(.62f+forcing);
            float offset=.279f*(dice()-.5f);
            float rnd=dice();
            float radius=.0017f+.0089f*rnd*rnd+.0021f*energy+.017f*rnd*ram;
            float shine=.879f+.539f*dice();
            float life=std::min(.796f,.10f+h*(2.f/9.81f));
            if(t<=0.f||t>=life)continue;
            float alpha=pulse*smooth1(t*42.f)*smooth1((life-t)*10.71f);
            Vec velocity=step(step(scale(downstream,shove),up,h),across,deflection);
            Vec sourcePoint=step(step(p,across,offset),up,-.012f);
            drift(sourcePoint,velocity,t,1.27f-.94f*rnd,9.81f,radius,alpha*1.52f,light*shine,false);
        }
        if(energy>.104f){
            for(int i=0;i<3+int(4.f*ram);i++){
                float t=age-.172f*dice();
                float life=.511f+.259f*dice()+.094f*forcing+.352f*ram;
                float offset=.521f*(dice()-.5f);
                float lift0=lift*(.51f+.221f*dice());
                float drag=1.97f+2.01f*dice();
                if(t<=0.f||t>=life)continue;
                float w=t/life;
                Vec v=step(step(scale(downstream,.65f),up,lift0),across,spin+offset);
                float radius=(.064f+.219f*forcing+.305f*ram)*(far?1.91f:1.f)*(.51f+1.79f*w);
                float gain=smooth1((energy-.104f)*2.71f);
                float optical=(.099f+.063f*ram)*pulse*gain*smooth1(w*7.1f)*smooth1((1.f-w)*1.23f);
                drift(step(p,across,offset),v,t,drag,4.21f,radius,optical,light,true);
            }
        }
    };
    // A drop finishes by .988 s. The latest mist birth (.172 s)
    // plus its longest lifetime ends before 1.406 s. Even the shortest
    // recurrence exceeds 1.092 s, so only one predecessor can survive.
    if(age+period<.9421+.112*std::sqrt(energy)+.352*ram)
        strike(index-1,float(age+period));
    strike(index,age);
}
inline void drawRapids(int x,int y,F column,V d,F depth,V& color,F& mistMoment)const{
    const int bin=leafAt(x>>4,y>>3);
    if(sprayBin[bin].empty())return;
    F solid=depth*1.e6f;
    F optical=0,path=0,wetMass=0;V gradient(0);
    // Keep a local origin for the second light-path moment. A water
    // column centimetres across can lie hundreds of metres from the eye.
    F anchor=0,second=0;
    for(int i:sprayBin[bin]){
        if(i<0){scatterStrand(plumes[~i],x,y,column,d,solid,color);continue;}
        const auto& q=spray[i];
        if(!q.box.row(y)||!q.box.packet(x))continue;
        F t=dot(d,V(q.projection))/(1.f-sq(dot(d,V(q.axis)))*q.elongation);
        V delta=d*t-V(q.center);
        F rho=(dot(delta,delta)-sq(dot(delta,V(q.axis)))*q.elongation)*q.invRadius2;
        F inclusion=sat(.5f+(solid-t)*(.56f*q.offset));
        auto visible=(column>q.box.x0)&(column<q.box.x1)&(t>0.f);
        if(q.cloud){
            // A compact parabolic-squared density has a projected
            // profile (1-r²)^2.5. Integrate exactly to the first
            // solid, retaining both volume and the first path moment.
            // A cut through the centre returns one half of the chord.
            // A detector inside mist sees the remaining chord even
            // when the centre passes behind its near plane.
            const bool inside=q.box.order<=0.f;
            if(inside)visible=(column>q.box.x0)&(column<q.box.x1);
            F disk=mask(hi(0.f,1.f-rho),visible);
            if(!any(disk>0.f))continue;
            F stretch=hi(.00001f,1.f-sq(dot(d,V(q.axis)))*q.elongation);
            F half=sqrtF(hi(1.e-10f,disk/(stretch*q.invRadius2)));
            // The unclipped zeroth and first moments are known.
            // Use this path only when the same normalized endpoint
            // would saturate to +1 in every vector lane.
            F mass=q.weight*sq(disk)*sqrtF(disk);
            F a=mass,moment=mass*t;
            F centred=0,spread=mass*(1.f/7.f);
            if(inside||!all((solid-t)>half)){
                F z=lo(1.f,hi(-1.f,(solid-t)/half));
                F square=z*z;
                F open=sat(.5f+z*(.9375f+square*(-.625f+square*.1875f)));
                F bias=.15625f*cube(1.f-square);
                F endMoment=z*bias;
                if(inside){
                    // Subtract exactly the same antiderivatives at the
                    // eye. Bound the partial integral at roundoff.
                    F start=lo(1.f,hi(-1.f,(0.f-t)/half));
                    F u=start*start;
                    F near=sat(.5f+start*(.9375f+u*(-.625f+u*.1875f)));
                    open=hi(0.f,open-near);
                    F head=.15625f*cube(1.f-u);
                    bias=bias-head;
                    endMoment=endMoment-start*head;
                }
                a=mass*open;
                centred=mass*half*bias;
                moment=lo(a*solid,hi(.0f,a*t-centred));
                // For w(z) = 15/16 (1-z²)², integrate (1-7z²)w(z)
                // as 15/16 z(1-z²)³. The endpoint term also supplied
                // the first moment above. Bound roundoff on thin chords.
                spread=lo(a,hi(0.f,a-mass*(6.f*endMoment))*(1.f/7.f));
            }
            anchor=sel(optical>0.f,anchor,sel(a>0.f,t,anchor));
            F deltaT=t-anchor;
            second=second+hi(0.f,deltaT*(a*deltaT-(centred+centred))+sq(half)*spread);
            optical=optical+a;
            if(q.fresh)wetMass=wetMass+a;
            path=path+moment;
            V side=delta-V(q.axis)*(dot(delta,V(q.axis))*q.elongation);
            gradient=gradient+side*(a*q.offset);
            continue;
        }
        F strength=mask(sat(1.f-rho)*inclusion,visible);
        if(!any(strength>0.f))continue;
        F density=q.mist?cube(strength):strength*(1.78f-.78f*strength);
        // Surface normal of the motion-integrated ellipsoid at its
        // near optical boundary. Most of the water is transmissive.
        if(q.mist&&littoral::energySea()){
            splashLight<0>(color,d,-d,sat(q.weight*density),t,q.light,q.elongation);
            continue;
        }
        V water=V(.853f,.939f,1.f)*q.light;
        if(!q.mist){
            V axis(q.axis);
            V gradient=delta-axis*(q.elongation*dot(axis,delta));
            V along=d-axis*(q.elongation*dot(axis,d));
            F path=sqrtF(hi(.00001f,1.f-rho)/(q.invRadius2*hi(.00001f,dot(d,along))));
            V normal=gradient-along*path;
            normal=normal*(1.f/sqrtF(hi(dot(normal,normal),1.e-10f)));
            if(littoral::energySea()){
                splashLight<1>(color,d,normal,sat(q.weight*density),hi(.0f,t-path),q.light,q.elongation,0.f,q.fresh);
                continue;
            }
            F face=sat(-dot(normal,d)),fifth=sq(sq(1.f-face))*(1.f-face);
            F amount=.047f+.953f*fifth;
            F light=sat(dot(normal,V(sun)));
            F spec=pow16(sat(dot(normal,norm(V(sun)-d+V(.0001f)))));
            V sky=V(.427f,.677f,.873f)*(q.light*(.614f+.417f*light));
            V liquid=mix(color,water,.382f+.317f*light+.19f*face);
            water=mix(liquid,sky,amount)+V(1,.961f,.811f)*(q.light*(.781f*spec+.317f*fifth));
        }
        F alpha=sat(q.weight*density);
        color=mix(color,water,alpha);
    }
    if(any(optical>0.f)){
        // All packets share the same atmospheric illumination; combine
        // their optical depth before a single radiative-transfer call.
        F t=path/hi(1.e-10f,optical);
        F alpha=sat(1.f-littoral::attenuation(optical));
        // Poisson collision statistics at the measured path depth.
        // The chord's first transverse moment estimates the outward
        // normal without the lighting jumping between overlapping drops.
        F multiple=sat(1.f-optical*(1.f-alpha)/hi(1.e-7f,alpha));
        V outward=gradient-d*(.3125f*optical);
        V normal=outward*(1.f/sqrtF(hi(1.e-17f,dot(outward,outward))));
        if(littoral::energySea()){
            F variance=hi(0.f,second/hi(1.e-10f,optical)-sq(t-anchor));
            mistMoment=mix(mistMoment,variance,alpha);
            F wet=sat(wetMass/hi(1.e-10f,optical));
            splashLight<3>(color,d,normal,alpha,t,1.f,.0f,multiple,false,wet);
        }
        else color=mix(color,V(.853f,.939f,1.f)*daylight,alpha);
    }
}
std::vector<RiverAtlas::Eddy> rocks;
void breakerSpray(double time){
    for(auto& e:rocks)if(e.weight>.01f){
        float depth=e.radius*.614f;
        float power=limit(.137f+.097f*e.speed+.83f*e.grade);
        Root contact{0,e.up,scale(e.heading,e.speed),2.f+power,depth,0.f,e.grade};
        for(int i=-1;i<=1;i++){
            Vec foot=step(e.center,e.side,i*e.radius*.913f);
            Vec lip=step(foot,e.heading,-e.radius*(i?.413f:.987f));
            float dt=dot3(diff(lip,e.center),e.heading);
            lip=step(lip,e.up,-dt*e.grade);
            cascade(contact,lip,std::sqrt(dot3(lip,lip)),e.key^(uint32_t(i+1)*0x5da12171u),time,e.weight);
        }
    }
}

// Quarrying leaves bonded slabs, unlike the loose clasts on the bed.
// Root candidates are cells in the evolved lip, never screen-space
// samples. Reproject each one against the final blended river surface.
// The cache holds invariant anchors, normals and their contact depths.
struct Spur {
    uint64_t address=0;
    double x,y,z;
    Vec up,out;
    float amount=0,damp=0,plant=0,split=0;
    float seat[6]{};
};
std::vector<Spur> escarpment;
void wallGrowth(const Camera& c,const Frame& f,const hydro::Arc& arc,
                const hydro::Rapid& event,int index,Vec mid){
    const auto& lip=*event.rim;
    float width=16.f/lip.scale;
    float height=event.drop;
    if(height<1.6f)return;
    const int count=std::min(17,2+int(height*.711f));
    const int half=std::min(21,3+int(width*1.013f));
    float spacing=std::clamp(.718f*width/half,.51f,1.63f);
    if(escarpment.empty())escarpment.resize(1024);
    float reach=.72f*width+height+6.f;
    // The blocks throw shadows beyond this room. Only the edge of the whole
    // picture leaves them out; each piece is cut at this share when it is added.
    const float edge=(view.h+5.f)*view.tanHalf/view.h,cap=std::sqrt(1.f+edge*edge);
    const auto beside=[&](Vec p,float r){return std::abs(dot3(view.up,p))>dot3(view.forward,p)*edge+r*cap;};
    if(dot3(mid,mid)>(reach+117.f*lensRange())*(reach+117.f*lensRange())||beside(mid,reach))return;
    constexpr double R=planets[0][0]*1.e6;
    Vec across=arc.across;
    for(int i=-half;i<=half;i++){
        uint32_t rib=mixBits(arc.order+uint32_t(i)*pitchZ+uint32_t(index)*pitchY+0x96a07f8bu);
        Dice column{rib};
        float side=(i+.684f*(column()-.5f))*spacing;
        auto top=hydro::profileAt<false>(lip,side);
        if(top.rock<.08f&&std::abs(side)<.251f*width)continue;
        float stand=.112f+.61f*column();
        float draw=column();
        for(int k=0;k<count;k++){
            uint32_t key=mixBits(rib+uint32_t(k)*0x6a2b9f4bu);
            Dice random{key};
            if(random()>stand)continue;
            float lateral=side+(.41f*random()-.205f)*spacing;
            float y=(k+.036f+.902f*random())/count;
            float t=(event.start+(top.foot+top.flight*std::sqrt(y))/event.inv)/arc.estuary;
            if(t<=0||t>=1)continue;
            float b=t*(1.f-t);
            float bend=b*((1.f-t)*arc.k0-t*arc.k1+4.f*b*(arc.sweep+arc.curve*(2.f*t-1.f)));
            Vec move=add(scale(arc.along,t*arc.length),scale(across,bend+lateral));
            auto& site=escarpment[key&1023u];
            uint64_t address=(uint64_t(arc.order)<<32)|key;
            if(!site.address||site.address!=address){
                site.address=address;site.amount=0;
                double x=double(arc.base.x)+arc.rest.x+move.x;
                double y=double(arc.base.y)+arc.rest.y+move.y;
                double z=double(arc.base.z)+arc.rest.z+move.z;
                Frame sample;
                sample.init(0,x*1.e-6,y*1.e-6,z*1.e-6);
                if(sample.riverWet>.022f||sample.riverCover<.218f||sample.level<7790.5f)continue;
                Vec g=sample.riverSlope;
                g=step(g,sample.up,-dot3(g,sample.up));
                float slope=std::sqrt(dot3(g,g));
                if(slope<.521f)continue;
                site.up=sample.up;
                site.out=unit(step(site.up,g,-1.f));
                float stress=smooth1(.56f+.83f*sample.layers[10].origin-.37f*sample.layers[11].origin);
                float splash=smooth1((13.f-std::abs(sample.riverMargin))*.079f);
                site.amount=smooth1((slope-.521f)*1.321f)*smooth1((sample.riverCover-.218f)*2.77f);
                site.damp=splash;
                site.plant=smooth1((11163.f-sample.level)*.000683f)*
                    (.104f+.66f*splash+.17f*biomassAt(sample))*(.23f+.77f*stress);
                site.split=stress;
                for(float& contact:site.seat)contact=-1.f;
                double r=(R+sample.scalarHeight*1.e6)/std::sqrt(x*x+y*y+z*z);
                site.x=x*r;site.y=y*r;site.z=z*r;
            }
            if(site.amount<=.001f)continue;
            Vec root{float(site.x-c.nearEye[0]*1.e6),float(site.y-c.nearEye[1]*1.e6),
                     float(site.z-c.nearEye[2]*1.e6)};
            float d=std::sqrt(dot3(root,root))/lensRange();
            if(d>=90.f||beside(root,4.2f))continue;
            float fade=smooth1((90.f-d)*.036f)*site.amount;
            float radius=spacing*(.471f+1.013f*random())*(.69f+.47f*site.split);
            float h=radius*(.117f+.291f*random());
            Vec up=site.up,brow=site.out;
            Vec strike=unit(cross3(up,brow)),normal=cross3(strike,up);
            Vec bedding=unit(step(step(up,strike,(draw-.5f)*.39f),normal,.118f*random()));
            float tone=.36f+.38f*draw+.243f*random();
            Vec behind=scale(brow,-(.513f+.236f*random())*radius);
            float exposure=dot3(brow,sun);
            // Joints propagate along bedding and arrest at a change
            // of cement content. Occupation is clustered at headwalls.
            if(random()<.37f+.53f*site.split){
                int blocks=2+int(4.f*site.split);
                for(int j=0;j<blocks;j++){
                    float a=j==0?1.f:.29f+.47f*random();
                    float along=j==0?0.f:(.32f+random()*.611f)*(j&1?1.f:-1.f);
                    float above=j<2?0.f:h*(random()-.5f)*1.17f;
                    // Seat each daughter at its own signed ground contact.
                    // Measure the displacement from the immutable world
                    // anchor before converting the result to local floats.
                    auto v=step(step(step(behind,strike,along*radius),up,above),brow,(1.f-a)*radius*.52f);
                    if(site.seat[j]<0.f){
                        double x=site.x+v.x,y=site.y+v.y,z=site.z+v.z;
                        Frame child;
                        child.init(0,x*1.e-6,y*1.e-6,z*1.e-6);
                        double depth=R+child.scalarHeight*1.e6-clastDepth(child);
                        double r=std::sqrt(x*x+y*y+z*z);
                        site.seat[j]=float(std::max(0.,r-depth+.0018));
                    }
                    Vec base=step(add(root,v),up,-site.seat[j]);
                    Vec axis=unit(step(bedding,normal,(random()-.47f)*.211f));
                    float rr=radius*a,hh=h*a*(.73f+.314f*random());
                    // The strength of the bed affects extraction, never
                    // the transmission of intact rock at close range.
                    float held=smooth1((90.f-d)*.036f);
                    float fraction=std::sqrt(site.amount);
                    rr*=fraction;
                    hh*=fraction;
                    auto before=list.size();
                    addBlade(view,base,axis,rr,hh,held,tone,14);
                    if(list.size()>before)list[list.size()-1].rind=0x80000000u|uint32_t(255.f*site.damp+.5f);
                    if(exposure>.04f&&j==0)castStone(base,axis,rr,hh,tone,held,exposure);
                    if(!j&&ephemeris::enabled()&&shadeworld::companion()>0.f){
                        auto red=ephemeris::sun().amber;
                        Vec lamp={float(red.x),float(red.y),float(red.z)};
                        float cosine=dot3(brow,lamp);
                        if(cosine>.04f)castStone(base,axis,rr,hh,tone,held,cosine,lamp,true);
                    }
                }
            }
            // Sheltered cracks hold paired fronds and dripping mats.
            // A tuft stays rooted when swell, wind or camera changes.
            if(random()>site.plant*1.42f)continue;
            float size=std::clamp(radius*(.39f+.871f*random()),.183f,1.04f);
            Vec perch=step(root,brow,-.067f*size);
            Vec wind=currentWind.grass(perch,strike,normal);
            Vec tip=unit(step(step(up,normal,.69f),wind,.29f));
            Vec crown=step(perch,tip,.23f*size);
            // A volume blade refers to a pose in this worker's own
            // list. A tint here would alias the first unrelated grass
            // clump, or read an empty list in a tighter window.
            float hue=.51f+.416f*random();
            auto before=list.size();
            addBlade(view,crown,tip,.446f*size,.374f*size,fade*.91f,float(sprays.size()),19);
            if(list.size()!=before){
                Vec east=unit(step(strike,tip,-dot3(strike,tip)));
                const auto& grass=Sward::model(key);
                sprays.push_back({east,cross3(tip,east),&grass.field,hue,Sward::pigment(hue),1.f});
            }
            float detail=fade*smooth1((88.f-d)*.042f);
            if(detail<=.001f)continue;
            float start=6.28f*random();
            for(int j=0;j<7;j++){
                float angle=start+2.39996323f*j;
                Vec spread=add(scale(strike,std::cos(angle)),scale(normal,.57f+.38f*std::sin(angle)));
                Vec side=unit(cross3(up,spread));
                float length=size*(.61f+.81f*random());
                Vec middle=step(step(perch,up,.52f*length),spread,length*.34f);
                Vec end=step(step(perch,up,length*(.33f+.81f*random())),spread,.83f*length);
                middle=Wind::bendTo(perch,middle,scale(wind,length*.12f));
                end=Wind::bendTo(perch,end,scale(wind,length*.43f));
                float r=.057f*length+.0037f;
                Vec base={.041f,.091f,.016f},top=scale(Vec{.419f,.513f,.114f},.41f+.693f*random());
                Vec stem=blend(base,top,.61f);
                patch(perch,middle,side,.007f,r,base,stem,detail,angle,0,0,.49f);
                patch(middle,end,side,r,.002f,stem,top,detail,angle,0,.49f,.51f);
            }
        }
    }
}

// Integrate a positive cubic release profile over an arbitrary segment
// of eroded lip. The two support cells beyond either end of the source
// carry mass too. Gates govern visibility, never the incoming budget.
struct CrestMeasure {
    static constexpr int count=hydro::Rim::n+3;
    float q[count+3]{};
    double prefix[count+1]{};
    float guide[count+1]{};
    const float dx;
    explicit CrestMeasure(const hydro::Rim& rim):dx(1.f/rim.scale){
        rim.resolve();
        for(int i=0;i<hydro::Rim::n;++i)q[i+3]=rim.jet[i];
        for(int k=0;k<count;k++){
            // Exact whole-cell integral, in units of dx.
            double mass=(q[k]+11.*(q[k+1]+double(q[k+2]))+q[k+3])*(1./24.);
            prefix[k+1]=prefix[k]+mass;
            guide[k+1]=guide[k]+.17f+.83f*std::sqrt(float(mass));
        }
    }
    double amount(int k,double x)const{
        const float* p=q+k;
        double a=p[0]+4.*p[1]+p[2];
        double b=1.5*(p[2]-double(p[0]));
        double c=p[0]-2.*p[1]+p[2];
        double d=.25*(p[3]-double(p[0])+3.*(p[1]-double(p[2])));
        return prefix[k]+(x/6.)*(a+x*(b+x*(c+x*d)));
    }
    struct Edge {float y,cell;double volume;};
    Edge at(float address,int& k)const{
        while(k+1<count&&address>guide[k+1])++k;
        float x=std::clamp((address-guide[k])/(guide[k+1]-guide[k]),0.f,1.f);
        return {(float(k-count/2)+x)*dx,float(k)+x,amount(k,x)*dx};
    }
    float carryingWidth()const{
        // A nonuniform stream can occupy a fraction of the surveyed
        // width. Match both discharge and integral of squared unit
        // discharge with a uniform stream of width Q²/∫q² dy.
        // Use the physical cell means of the same cubic profile.
        double total=0,square=0;
        for(int i=0;i<count;i++){
            double v=prefix[i+1]-prefix[i];
            total+=v;square+=v*v;
        }
        return square>0.?float(dx*total*total/square):0.f;
    }
    struct Strip {float y,span,opening,peak;};
    Strip channel(const hydro::Rim& rim,Edge left,Edge right)const{
        // A wide column can contain a dry rib and a narrow opening.
        // Follow the exposed flux centroid and match its variance
        // with a rectangular strip. Apply the aperture once, without
        // altering the integrated discharge used to feed the column.
        double wet=0,all=0,first=0,second=0,peak=0;
        float site=0;
        for(int k=int(left.cell);k<count&&k<right.cell;k++){
            double lo=std::max(0.,double(left.cell)-k),hi=std::min(1.,double(right.cell)-k);
            if(hi<=lo)continue;
            double m=.5*(lo+hi),w=.5*(hi-lo);
            auto add=[&](double x,double weight){
                float y=float((k-count/2+x)*dx);
                auto q=hydro::profileAt<true,float,true>(rim,y);
                double volume=weight*w*q.weight;
                double amount=volume*(1.f-smooth1((q.rock+.069f)*4.42f));
                all+=volume;
                wet+=amount;
                first+=amount*y;
                second+=amount*y*y;
                if(amount>peak){peak=amount;site=y;}
            };
            // Three Gauss points integrate both moments exactly on
            // an open cubic span. Resolve partial exposure per point.
            double side=.7745966692414834*w;
            add(m-side,5.);add(m,8.);add(m+side,5.);
        }
        if(!(wet>0.))return {};
        double y=first/wet;
        double width=std::sqrt(12.*std::max(0.,second/wet-y*y));
        float span=std::min(right.y-left.y,std::max(.01f,float(width)));
        return {float(y),span,float(wet/all),site};
    }
};
struct SpillAir {Vec flow,acceleration;bool changing;};
SpillAir splashWind(const Camera& c,Vec outward,Vec along,float width,float height,double now)const{
    // The solver provides only the two active observations.
    // A pilot arriving at their common instant must recover
    // the same drop position and tangent from either interval.
    const auto& weather=atmosphere::fields[0];
    Vec wind0{},wind1{};
    if(airflow::valid()){
        Vec east=std::abs(outward.y)>.999999f?along:unit(Vec{outward.z,0.f,-outward.x});
        Vec north=cross3(outward,east);
        // Open ravines admit more of the boundary current.
        // The recirculating slot remains largely sheltered.
        float leak=width/(width+2.f*height);
        auto gust=[&](double t){
            auto w=airflow::sample(0,outward,t);
            return step(step(scale(east,w.u*leak),north,w.v*leak),outward,w.w*leak);
        };
        wind0=gust(weather.start);
        wind1=gust(weather.start+(weather.inverse>0.f?1.25/weather.inverse:0.));
    }else{
        Wind regional;
        regional.begin(c,outward,SurfaceAir{});
        wind0=wind1=scale(regional.flow,regional.gain);
    }
    // Reconstruct the air driving the trajectory from these
    // observations. The unique cubic with zero endpoint slopes
    // minimizes integrated squared acceleration of each wind
    // component without assuming a third pressure sample.
    float ftime=weather.preciseFraction(now);
    Vec rise=diff(wind1,wind0);
    Vec transportWind=ftime<=0.f?wind0:ftime>=1.f?wind1:step(wind0,rise,smooth1(ftime));
    Vec windRate=scale(rise,6.f*ftime*(1.f-ftime)*weather.inverse);
    bool changing=dot3(windRate,windRate)>0.f;
    return {transportWind,windRate,changing};
}
// The transverse envelope grows with ballistic flight time.
    // Use the survey's 25 m reference fall and bound the extra
    // support at one octave. Individual glints keep their own range.
    static float ribbonScale(float height){
        return std::sqrt(std::clamp(height*.04f,1.f,4.f));
    }
// Compare critical heads a depth to either side of the emitting
// strip. The common discharge factor cancels in the pressure ratio.
static Vec openingPressure(Vec side,float left,float right){
    float a=std::cbrt(left*left),b=std::cbrt(right*right);
    return scale(side,(a-b)/std::max(.00001f,a+b));
}
template<class Profile,class Ledge,class Station,class Along,class Label,class Tangent>
void releaseRibbon(const Profile& q,const Ledge& event,const Station& station,const Along& alongReach,
                   const Label& labelAt,const Tangent& tangent,double now,Vec top,Vec pool,Vec outward,
                   const SpillAir& wind,Dice& split,uint32_t root,uint32_t key,
                   float head,float carry,float span,float tu,float height,float duration,
                   float traverse,float length,float dpass,float lateral,Vec imbalance,bool surveyed=false){
    Vec transportWind=wind.flow,windRate=wind.acceleration;
    bool changing=wind.changing;
    Vec up=outward;
    Vec flow=tangent(q.foot,labelAt(q.foot));
    Vec axis=unit(flow),cross=unit(cross3(axis,up));
    float horizon=limit(.23f+.77f*dot3(axis,sun));
    float exposure=littoral::energySea()?(.779f+.214f*split()):
        daylight*(.63f-.237f*air.shade+.214f*split()+.204f*horizon);
    float sink=limit((height-1.f)/12.f);
    // Pressure fluctuations are advected from the lip.
    // A coarse eddy is shared by adjacent launch streams.
    // The smaller launch field modulates tearing and weirs.
    float jet=std::sqrt(dot3(flow,flow));
    // The unsupported edge of a strip expands into a neighbouring
    // opening. Pressure acceleration over one gravity-wave crossing
    // redirects the launch, preserving its horizontal kinetic energy.
    float turn=.5f*std::sqrt(9.81f*head)*dot3(imbalance,cross);
    float forward=jet/std::sqrt(std::max(1.e-10f,jet*jet+turn*turn));
    Vec depart=step(scale(axis,jet*(forward-1.f)),cross,turn*forward);
    float pressure=.83f+.34f*split();
    float thickness=std::clamp(.758f*head,.061f,.88f);
    float radius=span*(.624f+.38f*split());
    float share=.47f+.82f*split(),phase=split()-.5f;
    Vec previous{};
    float r0=0,old=0;
    // The coherent eddies sample one geodetic field. A
    // turbulent leading edge sheds smaller ligaments over
    // successive flight intervals, never all at one level.
    const float resolved=lensRange()*ribbonScale(height);
    const int parts=11+int(std::min(52.f,12.72f*duration));
    auto transport=[&](float frequency,float interval,uint32_t index,float elapsed){
        double x=(now-double(elapsed))*double(frequency);
        int64_t tick=int64_t(std::floor(x));
        float weight=smooth1(float(x-double(tick)));
        float y=lateral/interval;
        int cell=int(std::floor(y));
        float bend=smooth1(y-float(cell));
        auto moment=[&](uint32_t j){
            uint32_t origin=root+index+j*0x13857adfu;
            Dice l{mixBits(origin+uint32_t(cell)*uint32_t(pitchZ))};
            Dice r{mixBits(origin+uint32_t(cell+1)*uint32_t(pitchZ))};
            return l()*(1.f-bend)+r()*bend;
        };
        return moment(uint32_t(tick))*(1.f-weight)+moment(uint32_t(tick+1))*weight;
    };
    // When a neighbouring strip loses pressure, the free eddy
    // also spreads through the downstream face. Divide the turbulent
    // velocity by direction, preserving its squared magnitude. At
    // equal pressure the roll stays transverse.
    const float openingRatio=std::abs(dot3(imbalance,cross));
    const float transverse=1.f/std::sqrt(1.f+openingRatio*openingRatio);
    auto outwardRoll=[&](float side){return openingRatio*std::abs(side);};
    // The dispersed layer expands with the descending speed, not
    // just the horizontal launch velocity. Carry one coherent roll
    // across a hydraulic head and over a breakup time. A cubic
    // interpolation of uniform samples retains (26/35)^2 / 12.
    const float clock=std::sqrt(4.905f/length);
    const float pitch=std::max(.334f,head);
    auto roll=[&](float t){
        return (transport(clock,pitch,0x85e2a53du,t)-.5f)*(3.46410162f*35.f/26.f);
    };
    // Integrate the turbulent lateral velocity in material age.
    // Fade in over one breakup length. The position and speed
    // share the same derivative and the same release label.
    auto drift=[&](float z,float speed,float t,float* velocity){
        float released=z/(z+length);
        float angle=tu*roll(t);
        if(velocity)*velocity=angle*speed*released*(2.f-released);
        return (angle*z)*released;
    };
    for(int knot=0;knot<=parts;knot++){
        float a=float(knot)/parts,t=traverse*a;
        // The actual section has a ballistic upstream limb
        // and a quintic attachment to the receiving pool.
        // Preserve curvature through the geodesic reach.
        const float pass=q.foot+a*q.flight;
        Vec centre=alongReach(pass);
        float loss=std::max(0.f,dot3(diff(top,centre),up));
        float down=std::sqrt(19.62f*loss);
        float zeta=loss/length;
        float breakage=smooth1((zeta-.245f)*.71f);
        float azimuth=transport(1.913f,1.27f,0x596c73beu,t)-.5f;
        float gap=transport(3.894f,.632f,0xaf72233du,t)-.5f;
        float eddy=transport(1.635f,1.864f,0x64ece88cu,t);
        float pulse=transport(4.239f,.334f,0x59fc6ab1u,t);
        float cloud=transport(2.951f,.81f,0xf22769d9u,t);
        float area=jet/std::sqrt(jet*jet+down*down+.06f);
        float opening=smooth1((t-.036f)*2.65f);
        float u=.34f+std::min(2.1f,tu*jet*1.94f);
        float folds=thickness*share*(.074f+.33f*eddy+.21f*pulse);
        float vertical=folds*area*area+thickness*phase*.176f;
        Vec p=step(step(centre,up,vertical),depart,t);
        float air=limit(.61f*breakage+.31f*(1.f-area)+.37f*tu);
        float response=opening*t*u;
        float lateralShear=azimuth+.543f*gap+phase*.163f;
        float axial=.09f+.51f*eddy+.367f*pulse;
        // When the sheet breaks, pressure no longer confines the
        // spray to its downstream face. Balance the two components
        // by their RMS amplitudes before normalizing the direction.
        // Each independent cubic interpolation retains 26/35 of the
        // variance of its two uniform samples.
        constexpr float noise=(26.f/35.f)*(26.f/35.f)*(1.f/12.f);
        constexpr float mean=.09f+.5f*(.51f+.367f);
        constexpr float alongPower=mean*mean+noise*(.51f*.51f+.367f*.367f);
        constexpr float crossPower=noise*(1.f+.543f*.543f)+.163f*.163f*(1.f/12.f);
        constexpr float ratio=alongPower/crossPower;
        float spread=1.f+breakage*(ratio-1.f);
        float side2=lateralShear*lateralShear,forward2=axial*axial;
        // Only change direction. Preserve this parcel's horizontal
        // speed through breakup and keep the downstream component.
        float gain=std::sqrt((forward2+side2)/(forward2+spread*side2));
        float horizontal=response*axial*gain;
        lateralShear*=gain*std::sqrt(spread);
        float drag=air*.046f*t;
        Vec draft=scale(transportWind,.513f);
        float turnY=transverse*drift(loss,down,t,nullptr);
        float turnX=outwardRoll(turnY);
        p=step(step(step(p,axis,horizontal+folds*(1.f-area)+turnX),cross,response*lateralShear+turnY),draft,drag);
        float d=std::sqrt(dot3(p,p));
        // A resolved streamlet sheds aerosols only out of
        // the attached sheet. Larger coherent eddies carry
        // the water as density decreases with expansion.
        float sweep=(.19f+.81f*opening)*(.28f+.66f*air+.424f*cloud);
        float core=radius*(.54f+.54f*std::sqrt(area)+.61f*pulse);
        float expansion=response*(.081f+.112f*air+.056f*eddy);
        // The source radius and the spread of transverse velocities
        // are independent second moments. Keep the integrated area of
        // each strand while resolving the denser core.
        float support=core+expansion;
        float w=std::sqrt(core*core+expansion*expansion);
        float density=(.28f+1.37f*pulse*pulse+1.24f*eddy*eddy)*sweep;
        float ignition=smooth1((cloud-.067f)*1.76f);
        float total=span*density*pressure*carry*(.126f+.874f*ignition);
        // Keep even the densest core inside unit opacity. Its
        // physical radius remains independent of the receiving lens.
        w=std::max(w,support*total/(support+.61f*total));
        float plume=total*smooth1((94.f-d/resolved)*.032f);
        float amount=(support*plume)/(w*(support+.61f*plume));
        amount*=smooth1((1.f-a)*9.1f);
        if(knot>0)strand(previous,p,r0,w,old,amount,exposure);
        previous=p;r0=w;old=amount;
    }
    // An advected parent volume sheds a small population
    // of visible drops.  Its drag age starts at separation,
    // rather than at the crest. Each pulse owns material
    // for precisely one passage through this height range.
    const int groups=4+int(duration*3.1f);
    const double epoch=now/duration+split();
    const auto generation=int64_t(std::floor(epoch));
    const float cycle=float(epoch-generation);
    float rate=jet*tu,loss=smooth1(height*.0667f)*smooth1(1.43f*height/length);
    float source=carry*(.186f+.814f*loss);
    // Each parcel owns one release interval. Recover unit discharge
    // from the same critical depth as the sheet. Use the surveyed
    // turbulent work budget for ligaments stripped from its surface.
    float discharge=head*std::sqrt(9.81f*head);
    float budget=discharge*span*(duration/groups)*std::min(.013f,.74f*tu*tu);
    for(int parcel=0;parcel<groups;parcel++){
        float a=cycle+(float(parcel)+.421f*split())/groups;
        uint32_t stamp=uint32_t(generation+(a>=1.f));
        a-=a>=1.f?1.f:0.f;
        Dice toss{mixBits(key^uint32_t(parcel)*0x7d2ab1e3u^stamp*0xf82b63cfu)};
        float t=a*duration;
        float drop=height*a*a;
        float width=.08f+.783f*toss(),edge=toss()-.5f;
        float liberation=smooth1((drop/length-.036f)*1.23f);
        float power=source*liberation*smooth1((1.f-a)*13.f);
        if(power<.013f)continue;
        // Select a separation event once, in material age.
        // On the free section H=g*t^2/2. Keep the detachment
        // upstream of the pressure-matched roller. The old
        // time-proportional birth moved the source itself.
        float branch=duration*std::sqrt(length/(height+4.f*length));
        float birth=branch*(.421f+.579f*toss());
        float spent=t-birth;
        if(spent<=0.f)continue;
        float azimuth=transport(1.913f,1.27f,0x596c73beu,t)-.5f;
        float gap=transport(3.894f,.632f,0xaf72233du,t)-.5f;
        float peer=phase*.163f+azimuth+.543f*gap;
        float rms=.34f+std::min(2.1f,rate*1.94f);
        float pass=q.foot+dpass*birth;
        float sourceY=labelAt(pass);
        Vec surface=step(station(event.start+pass/event.inv,sourceY),depart,birth);
        surface=step(step(surface,cross,rms*birth*peer),axis,thickness*width+birth*rate*.73f);
        Vec v0=step(step(add(tangent(pass,sourceY),depart),up,-9.81f*birth),cross,rms*peer);
        power*=smooth1(spent*16.f);
        Vec launch=step(step(v0,axis,.52f+width*(.686f+rate)),cross,edge*(1.12f+rate));
        // Entrain air with the dense limb before applying
        // quadratic drag linearised at the separation speed.
        float shield=.871f-.35f*smooth1((4.905f*birth*birth/length-.036f)*1.23f);
        Vec ambient=blend(scale(transportWind,.513f),v0,shield);
        Vec shear=diff(launch,ambient);
        float slip=std::sqrt(.25f+dot3(shear,shear));
        float weber=.864f/(40.f+1.204f*slip*slip);
        float diameter=std::min(.012f,weber)*(.34f+.66f*toss());
        float drag=std::min(7.f,.000425f*slip/diameter);
        double travel=-std::expm1(-double(drag)*spent)/drag;
        float decay=float(1.-travel*drag);
        Vec p=step(step(step(surface,ambient,spent),shear,float(travel)),up,
                   float(-9.81*(spent-travel)/drag));
        Vec v=step(step(ambient,shear,decay),up,float(-9.81*travel));
        float slipRate=0.f;
        if(changing){
            // X = U t + (L-U) tau - g (t-tau)/d.
            // Retain both the change of incident air and
            // the change of drag with slip and Weber size.
            Vec rateOfAir=scale(windRate,.513f*(1.f-shield));
            slipRate=-dot3(shear,rateOfAir)/slip;
            v=step(v,rateOfAir,float(spent-travel));
            if(drag<7.f){
                float sensitivity=1.f;
                if(weber<.012f){
                    float q=1.204f*slip*slip;
                    sensitivity+=2.f*q/(40.f+q);
                }
                float relative=slipRate*sensitivity/slip;
                double f1=double(spent)*(1.-travel*drag)-travel;
                double f2=(f1+(spent-travel))/drag;
                v=step(step(v,shear,float(relative*f1)),up,float(9.81*relative*f2));
            }
        }
        // The shedding eddy travels with the curtain. Small drops
        // follow its entrained air and retain their relative drag.
        float lateralSpeed=0.f;
        float offset=drift(4.905f*t*t,9.81f*t,t,&lateralSpeed);
        // The roll coefficient is fixed in the release label.
        // During descent the lateral displacement and its derivative
        // have the same sign, so the velocity uses the same split.
        offset*=transverse;
        lateralSpeed*=transverse;
        p=step(step(p,cross,offset),axis,outwardRoll(offset));
        v=step(step(v,cross,lateralSpeed),axis,outwardRoll(lateralSpeed));
        float range=std::sqrt(dot3(p,p)),d=range/lensRange();
        float exposureWeight=power*smooth1((84.f-range/resolved)*.035f);
        if(exposureWeight<.01f)continue;
        float bright=exposure*(.921f+.183f*toss());
        float r0=std::clamp(.17f*span+.018f,.019f,.098f);
        // Combine the emitted radius with the independent spread of
        // detached drops. The velocity used for motion blur includes
        // the derivative of this same envelope, including wind shear.
        float spread=spent*(.067f+.18f*rate+.062f*slip);
        float broaden=std::sqrt(r0*r0+spread*spread);
        float ratio=r0/broaden;
        float density=exposureWeight*ratio*ratio;
        // The unresolved cloud and the bright outline of
        // its largest drops share a finite projected mass.
        // The birth radius of one large drop is not the projected
        // area of its atomized parcel. Split that finite discharge at
        // the local Weber size, accounting for forward scatter once.
        float atom=.5f*std::min(.0058f,.864f/(40.f+1.204f*(jet*jet+19.62f*drop)));
        // Only a parent within one source radius of either face
        // can leave the liquid column. The remainder is screened by
        // the water carrying it. Account for both exposed faces.
        float depth=discharge/std::sqrt(jet*jet+19.62f*drop+.06f);
        float released=(2.f*r0)/(2.f*r0+depth);
        float escaped=budget*exposureWeight*liberation*released;
        float area=escaped*(.75f/atom)*.118f;
        constexpr float forward=.875f*(.15f/.338f);
        float mass=density*(.28f+.47f*liberation)*forward;
        float optical=area*(3.5f/3.14159265f)/(broaden*broaden);
        // The small drops share the projected area of one turbulent
        // parent. Integrate their exposed share over the exponential
        // distribution of sub-packet concentrations.
        float exposed=optical/(1.f+optical);
        mass+=liberation*(exposed-mass);
        float radius=broaden;
        soften(radius,mass);
        localMist(p,v,radius,mass/forward);
        float glint=power*smooth1((84.f-d)*.035f);
        if(d<68.f&&glint>=.01f){
            float close=smooth1((68.f-d)*.06f);
            for(int fringe=0;fringe<3;fringe++){
                const float along=toss(),over=toss()-.5f;Vec delta=step(scale(cross,over),axis,along);
                Vec side=step(p,delta,1.65f*broaden);
                float r=diameter*(.37f+.71f*toss());
                float spreading=(spread/broaden)*(.067f+.18f*rate+.062f*(slip+spent*slipRate));
                droplet<true>(side,step(v,delta,1.65f*spreading),r,close*glint*1.39f,bright,false);
            }
        }
    }
    // The survey already consumed the outgoing allowance in
    // impactSpray. Keep this crown for small, unmapped releases.
    if(surveyed)return;
    // Impact spreads a radial crown and then a drifting
    // mist. Integrate linear drag along the short trajectory.
    float range=std::sqrt(dot3(pool,pool))/lensRange();
    if(range>97.f)return;
    float weight=carry*smooth1((94.f-range)*.031f);
    double timer=split();
    for(int k=0;k<4;k++){
        // One period is exactly the lifetime of this phase.
        // Sampling a different age scale would also change
        // the physical velocity seen by a moving aperture.
        float life=.36f+.782f*split()+.227f*sink;
        double stamp=now/double(life)+timer+.25*k;
        auto generation=int64_t(std::floor(stamp));
        float a=float(stamp-generation);
        Dice dice{mixBits(key^uint32_t(k)*0x765bece1u^uint32_t(generation)*uint32_t(pitchY))};
        float lift=(.22f+.51f*dice())*9.81f*duration;
        const float over=(dice()-.5f)*2.21f,along=1.63f*dice();
        Vec v=step(step(scale(up,lift),axis,along),cross,over);
        float dt=life*a;
        Vec wind=step(scale(transportWind,.48f),axis,.57f);
        constexpr float drag=3.12f;
        float e=std::exp(-drag*dt),tau=(1.f-e)/drag;
        Vec p=step(step(step(pool,v,tau),wind,dt-tau),up,-(dt-tau)*4.81f/drag);
        Vec u=step(blend(wind,v,e),up,-4.81f*tau);
        if(changing)u=step(u,windRate,.48f*(dt-tau));
        float alpha=weight*(.112f+.097f*sink)*smooth1(a*8.f)*smooth1((1.f-a)*1.62f);
        float size=(.33f+.317f*sink+.477f*dice())*(.411f+1.438f*a);
        localMist(p,u,size,alpha);
    }
}
#include "spill-spray.hpp"
#include "ranges-air.hpp"
// Invert the channel's cross-bank transport for a single release
// label. The distant veil, its impact and the resolved filaments all
// have to follow the same bent streamline into the pressure pool.
static float waterStrip(const hydro::Rim& rim,float pass,float lateral,float* turn=nullptr){
    float y=lateral;
    for(int iteration=0;iteration<3;++iteration){
        const auto s=hydro::deflect<true>(rim,pass,y);
        y+=(lateral-s.from)/s.area;
        if(turn&&iteration==2)*turn=s.advance/s.area;
    }
    return y;
}
// Integrate the released fraction smoothstep(.62*(H*u*u/L-.35))
// over normalized flight time. Wind starts carrying a parcel only as
// it separates. On the transition interval the argument is a*x+b*x*x
// for x in [0,1], so its cubic has an exact sixth-degree integral.
static float windTravel(float u,float start,float full,float rate){
    float t=std::max(0.f,std::min(u,full)-start);
    float a=2.f*start*t*rate,b=t*t*rate;
    float share=a*a*(1.f-.5f*a-1.2f*b)+a*b*(1.5f-b)+b*b*(.6f-(2.f/7.f)*b);
    return t*share+std::max(0.f,u-full);
}
// Mist and spray of every fall the lens can see. What counts is the
// height of the fall on the sensor. The launch, the air and the light
// are those of the surveyed rivers in spill-spray.hpp. A sheet longer
// than its breakup length strikes as separate drops: that share feeds
// the fine mist at the foot and the veil beside the falling water.
void fallAir(const Camera& c,const Frame& f){
    if(!bySize()||!f.chart.active||f.chart.edge||f.chart.taper()<.99f)return;
    const auto& chart=f.chart;
    const float reach=8000.f*std::min(12.f,lensRange());
    const double now=c.preciseTime();
    auto seen=[&](float drop,float range){return drop*focal/std::max(1.f,range);};
    pagesInSight(f,reach,[&](int px,int py){
        const auto& tile=hydro::fetch({chart.face,px,py});
        bool cutByIce=false;
        if(!tile.arcs.empty()&&!newlandEmpty()){
            const auto& first=tile.arcs.front();const double x=double(first.base.x)+first.rest.x,y=double(first.base.y)+first.rest.y,z=double(first.base.z)+first.rest.z,inv=1./std::sqrt(x*x+y*y+z*z),dir[3]={x*inv,y*inv,z*inv};
            cutByIce=::peri::geo::newland::within(dir)>=.5f;
        }
        for(const auto& a:tile.arcs){
            if(a.flow<14.f||a.level<2.f||a.dz>-1.38f)continue;
            if((cutByIce&&wallFall(a))||replaced(a.base,a.rest))continue;      // iceAir() below
            Vec origin=add(diff(a.base,chart.base),diff(a.rest,chart.rest));
            Vec half=step(origin,a.along,.5f*a.length);
            half=step(half,f.up,a.level+.5f*a.dz-(f.altitude-7790.f)-dot3(half,f.up)-dot3(half,half)*5.e-8f);
            const float size=.62f*a.length-a.dz+20.f;
            float far=std::sqrt(dot3(half,half));
            if(far-size>reach||seen(-a.dz,far-size)<3.f||outside(half,size))continue;
            a.resolve();
            auto station=[&](float at,float across,Vec* tangent=nullptr,float da=0.f,float dy=0.f){
                const auto v=tangent?hydro::sheetAt<true>(a,at,across):hydro::sheetAt<false>(a,at,across);
                float t=at/a.estuary,s=t*(1.f-t);
                float bend=s*((1.f-t)*a.k0-t*a.k1+4.f*s*(a.sweep+a.curve*(2.f*t-1.f)));
                Vec g=step(step(origin,a.along,a.length*t),a.across,bend+across);
                if(tangent){
                    // The pressure solve rounds the last part of the fall
                    // into the pool. Differentiate that same path for the
                    // shutter, including cross-bank drift and chart bend.
                    float dt=da/a.estuary,dz=dy*v.crossT-da*v.fall;
                    float slope=(1.f-2.f*t)*((1.f-t)*a.k0-t*a.k1+8.f*s*(a.sweep+a.curve*(2.f*t-1.f)))
                                +s*(8.f*s*a.curve-a.k0-a.k1);
                    Vec dg=step(scale(a.along,a.length*dt),a.across,dy+slope*dt);
                    *tangent=step(step(scale(dg,1.f+(v.water+7790.f)*1.e-7f),g,dz*1.e-7f),f.up,
                                  dz-dot3(dg,f.up)-dot3(dg,g)*1.e-7f);
                }
                return step(scale(g,1.f+(v.water+7790.f)*1.e-7f),f.up,
                            v.water-(f.altitude-7790.f)-dot3(g,f.up)-dot3(g,g)*5.e-8f);
            };
            for(int j=0;j<a.section->path.count;j++){
                const auto& event=a.section->path.ledge[j];
                if(!event.rim||event.drop<1.38f)continue;
                const auto& rim=*event.rim;
                const float width=16.f/rim.scale;
                const float centre=event.start+.5f/event.inv;
                Vec mid=station(centre,0);
                float range=std::sqrt(dot3(mid,mid));
                float weight=smooth1((seen(event.drop,range)-3.f)/9.f)*smooth1((reach-range)/(.22f*reach));
                if(weight<.01f||outside(mid,1.6f*event.drop+width+12.f))continue;
                Vec normal=unit(step(add(a.base,a.rest),a.along,centre*(a.length/a.estuary)));
                const SpillAir wind=splashWind(c,normal,a.along,width,event.drop,now);
                float humidity=airflow::valid()?limit(airflow::sample(0,normal,now).q):.52f;
                float coarse=a.sediment+a.ds*limit(event.start/a.estuary);
                auto pulse=brook::tributary::at(V(normal),F(coarse),F(hydro::sheetAt<false>(a,centre,0.f).water),f.riverTime);
                const float critical=a.section->path.critical;
                const float discharge=critical*critical*critical*(1.f/9.81f);
                const float baseFlux=discharge*pulse.load.v[0];
                CrestMeasure release(rim);
                const float total=release.guide[CrestMeasure::count];
                const uint32_t root=mixBits(a.order^0x3b91d7c5u^uint32_t(j)*uint32_t(pitchX));
                const float deep=critical*critical*(1.f/9.81f);
                const float sourceWidth=std::min(width,release.carryingWidth());
                const int columns=std::clamp(std::min(int(std::ceil(sourceWidth/(1.17f+1.23f*deep))),1+int(sourceWidth*focal/(6.f*std::max(1.f,range)))),1,14);
                int cell=0;
                auto edge=release.at(0.f,cell);
                for(int i=0;i<columns;++i){
                    auto left=edge;
                    edge=release.at(total*float(i+1)/columns,cell);
                    float span=edge.y-left.y,mass=float(edge.volume-left.volume);
                    if(span<.01f||mass<=0.f)continue;
                    auto strip=release.channel(rim,left,edge);
                    if(strip.opening<.01f)continue;
                    span=strip.span;
                    float y=strip.y,line=baseFlux*mass/span;
                    const float steady=discharge*mass/span;
                    float carry=weight*strip.opening*smooth1(line*(1.f/.006f));
                    if(carry<.01f)continue;
                    auto q=hydro::profileAt<true>(rim,y);
                    if(q.rock+.069f>=1.f/4.42f){
                        y=strip.peak;
                        q=hydro::profileAt<true>(rim,y);
                    }
                    auto place=[&](float share,Vec* tangent=nullptr){
                        const float pass=q.foot+share*q.flight;
                        float turn=0.f,across=waterStrip(rim,pass,y,tangent?&turn:nullptr);
                        return station(event.start+pass/event.inv,across,tangent,q.flight/event.inv,q.flight*turn);
                    };
                    Vec top=place(0.f),pool=place(1.f),before=place(.94f);
                    Vec run=diff(pool,before);
                    run=step(run,normal,-dot3(run,normal));
                    Vec axis=dot3(run,run)>1.e-8f?unit(run):a.along,cross=unit(cross3(axis,normal));
                    const uint32_t key=mixBits(root^uint32_t(i)*uint32_t(pitchY));
                    impactSpray(wind,now,pool,axis,normal,cross,line,steady,event.speed,span,carry,.72f,key,humidity);
                    const float breakup=5.591076f*std::pow(line,.314f);
                    const float broken=smooth1((event.drop/breakup-.35f)*.62f);
                    if(broken<=.001f)continue;
                    const float power=2.e-3f*broken/(1.f+line)*(.5f*line*span*event.speed*event.speed);
                    // Four families of packets, each a quarter of the mist and
                    // wider than its strip: no single ball stands out.
                    for(uint32_t family=0;family<4;++family)
                        spillMist(wind,now,step(step(pool,cross,(float(family)-1.5f)*(.30f*span+.03f*event.drop)),axis,.03f*event.drop*float(family&1u)),axis,normal,cross,
                                  line,steady,event.speed,span+.10f*event.drop,carry,.72f,key^(0x71c2a4e9u*(family+1u)),.25f*power,humidity);
                    // The veil: drops torn from the sheet lag behind it
                    // and drift with the air until they reach the pool.
                    const float stop=event.speed*(1.f/9.81f);
                    const int parts=std::clamp(int(2.6f*event.drop/(1.1f*span+.8f)),6,std::min(34,6+int(seen(event.drop,range)/9.f)));
                    Dice label{key^0x1d4a92b7u};
                    const float duration=1.35f*stop,ratio=event.drop/breakup;
                    const float start=std::sqrt(.35f/ratio),full=std::sqrt((.35f+1.f/.62f)/ratio);
                    const double clock=now/double(duration)+double(label());
                    for(int k=0;k<parts;++k){
                        const double phase=clock+double(k)/parts;
                        const auto period=int64_t(std::floor(phase));
                        const float u=float(phase-double(period)),down=u*u;
                        const float torn=smooth1((event.drop*down/breakup-.35f)*.62f);
                        const float gate=carry*torn*smooth1((1.f-u)*7.f);
                        // Far below the breakup length nothing of the sheet is
                        // left: rockets of drops, wider than the lip.
                        const float phaseApart=limit((event.drop*down/breakup-1.6f)*.30f);
                        const float apart=smooth1(phaseApart);
                        if(gate<.004f)continue;
                        Dice toss{mixBits(key+uint32_t(k)*uint32_t(pitchZ)+uint32_t(period)*0x9d8f35b1u)};
                        const float lag=duration*windTravel(u,start,full,.62f*ratio);
                        const float lateral=toss()-.5f,forward=.03f+.09f*toss();
                        const float side=lateral*(.35f*span+(.10f+.07f*apart)*event.drop*down),out=forward*event.drop*down;
                        Vec tangent;
                        Vec p=step(step(step(place(u,&tangent),cross,side),axis,out),wind.flow,lag);
                        float da=3.6f*ratio*u*phaseApart*(1.f-phaseApart);
                        float ds=lateral*event.drop*(2.f*u*(.10f+.07f*apart)+.07f*down*da);
                        Vec v=scale(step(step(tangent,cross,ds),axis,2.f*u*forward*event.drop),1.f/duration);
                        v=step(v,wind.flow,torn);
                        if(wind.changing)v=step(v,wind.acceleration,lag);
                        const float r=(.52f*span+.05f*event.drop*down+.8f*event.drop/parts)*(.7f+.6f*toss());
                        const float volume=line*span*(1.35f*stop/parts)*(.085f/(1.f+.4f*line))*(1.f+2.6f*apart);
                        const float area=volume*(.75f/.0013f)*.118f*(.45f-.30f*apart+(1.1f+.6f*apart)*toss());
                        float wide=r,thin=area*(3.5f/3.14159265f)/(r*r)*gate;
                        soften(wide,thin);
                        droplet<true,true>(p,v,wide,thin,1.f,true,true);
                    }
                }
            }
        }
    });
}
void keptFalls(const Camera& c,const Frame& f){
    static KeptFalls store[24];static std::atomic<unsigned> turn{0};
    const auto& weather=atmosphere::fields[0];
    auto same=[&](const KeptFalls& k){
        return k.full&&k.list==fallReach&&k.focal==focal&&k.weather==weather.start&&k.inverse==weather.inverse&&k.face==f.chart.face&&k.i==f.chart.i&&k.j==f.chart.j&&
               k.altitude==f.altitude&&std::memcmp(&k.eye,&c,sizeof(Camera))==0;
    };
    static std::mutex find;KeptFalls* mine=nullptr;std::unique_lock<std::shared_mutex> hold;
    {
        // The place is claimed under one short lock; who comes second for the same picture waits for the first at that place only.
        std::lock_guard<std::mutex> look(find);
        for(auto& k:store)if(same(k)){mine=&k;break;}
        if(!mine)for(int t=0;t<24&&!mine;++t){auto& k=store[turn.fetch_add(1)%24];if(k.guard.try_lock()){
            hold=std::unique_lock<std::shared_mutex>(k.guard,std::adopt_lock);mine=&k;k.full=true;k.eye=c;k.list=fallReach;k.focal=focal;k.weather=weather.start;k.inverse=weather.inverse;
            k.face=f.chart.face;k.i=f.chart.i;k.j=f.chart.j;k.altitude=f.altitude;}}
    }
    if(!mine){fallAir(c,f);iceAir(c,f);return;}
    if(hold.owns_lock()){
        // The whole picture's edges for this one pass, then the strip's own again.
        const GardenBand strip=band;const Vec p0=upperPlane,p1=lowerPlane,p2=leftPlane,p3=rightPlane;const float a0=upper,a1=lower,a2=topCap,a3=bottomCap;const bool cut=columnsClipped;
        band=GardenBand{0,c.h,0,c.w};columnsClipped=c.w>0;
        upper=lower=(c.h+5.f)*c.tanHalf/c.h;upperPlane=step(c.up,c.forward,-upper);lowerPlane=step(scale(c.up,-1.f),c.forward,-lower);topCap=bottomCap=std::sqrt(1.f+upper*upper);
        const float l0=leftLimit,l1=rightLimit,l2=leftCap,l3=rightCap;
        leftLimit=rightLimit=(c.w+8.f)*c.tanHalf/c.h;leftPlane=step(scale(c.right,-1.f),c.forward,-leftLimit);rightPlane=step(c.right,c.forward,-rightLimit);leftCap=rightCap=std::sqrt(1.f+leftLimit*leftLimit);
        struct Was{bool any=false,one[3]{};float from[3]{};} was;
        if(late){was.any=late->any;for(int i=0;i<3;++i){was.one[i]=late->reach[i].any;was.from[i]=late->reach[i].from;late->reach[i].any=false;late->reach[i].from=1.e9f;}}
        mine->drops.clear();keeping=&mine->drops;fallAir(c,f);iceAir(c,f);keeping=nullptr;
        for(int i=0;i<3;++i){mine->any[i]=late&&late->reach[i].any;mine->from[i]=late?late->reach[i].from:1.e9f;}
        if(late){late->any=was.any;for(int i=0;i<3;++i){late->reach[i].any=was.one[i];late->reach[i].from=was.from[i];}}
        band=strip;upperPlane=p0;lowerPlane=p1;leftPlane=p2;rightPlane=p3;upper=a0;lower=a1;topCap=a2;bottomCap=a3;columnsClipped=cut;leftLimit=l0;rightLimit=l1;leftCap=l2;rightCap=l3;
        hold.unlock();
    }
    std::shared_lock<std::shared_mutex> read(mine->guard);      // the strips read side by side
    // Another picture may have taken the place while this strip waited for it.
    if(!same(*mine)){read.unlock();fallAir(c,f);iceAir(c,f);return;}
    if(fallReach==0&&late)for(int i=0;i<3;++i)if(mine->any[i]){auto& r=late->reach[i];r.any=late->any=true;r.from=std::min(r.from,mine->from[i]);}
    for(const auto& d:mine->drops)droplet<true,true>(d.p,d.v,d.radius,d.optical,d.light,d.mist,d.fresh);
}
IN_GARDEN void fallingWater(const Camera& c,const Frame& f)
#ifdef PART_GARDEN
{
    keptFalls(c,f);
    const float lens=lensRange();
    const float reach=2.f*lens;
    if(!f.chart.active||f.clearance>97.f+98.f*reach||f.chart.empty>96.f*reach||f.chart.taper()<.99f)return;
    const auto& chart=f.chart;
    const auto& tile=hydro::fetch({chart.face,chart.i,chart.j});
    const double now=c.preciseTime();
    for(const auto& a:tile.arcs){
        if(a.flow<26.f||a.level<2.f)continue;
        const float rim0=21.f+98.f*reach;
        if(a.x0>chart.x+rim0||a.y0>chart.y+rim0||a.x1<chart.x-rim0||a.y1<chart.y-rim0)continue;
        if(replaced(a.base,a.rest))continue;
        a.resolve();
        if(a.section->path.count==0)continue;
        Vec origin=add(diff(a.base,chart.base),diff(a.rest,chart.rest));
        auto station=[&](float at,float across){
            const auto v=hydro::sheetAt<false>(a,at,across);
            float t=at/a.estuary,s=t*(1.f-t);
            float bend=s*((1.f-t)*a.k0-t*a.k1+4.f*s*(a.sweep+a.curve*(2.f*t-1.f)));
            Vec g=step(step(origin,a.along,a.length*t),a.across,bend+across);
            // Convert the metric spherical chart to a local 3D point.
            return step(scale(g,1.f+(v.water+7790.f)*1.e-7f),f.up,
                        v.water-(f.altitude-7790.f)-dot3(g,f.up)-dot3(g,g)*5.e-8f);
        };
        for(int j=0;j<a.section->path.count;j++){
            const auto& event=a.section->path.ledge[j];
            if(!event.rim||event.drop<1.38f)continue;
            const auto& rim=*event.rim;
            const float width=16.f/rim.scale;
            Vec mid=station(event.start+.5f/event.inv,0);
            float bound=event.drop+width+(a.length/a.estuary)/event.inv+10.f;
            float support=98.f*lens*ribbonScale(event.drop)+bound;
            if(dot3(mid,mid)>support*support||outside(mid,bound))continue;
            if(fallReach<1&&dot3(mid,mid)<=(98.f*lens+bound)*(98.f*lens+bound))wallGrowth(c,f,a,event,j,mid);
            // The crest feeds continuous mass. Partition it by a
            // discharge-weighted arc length rather than spawning a row
            // of equal tubes. A fixed sequence of material parcels
            // owns the lip even when the viewer reverses or crops it.
            // The same storm response used at the contacted sheet
            // advects into the measured aperture at the control.
            // The generating site is fixed by the chart. Even a small
            // parallax-dependent error in the fall duration would shift
            // the particle renewal clock by many cycles at late epochs.
            const float centre=event.start+.5f/event.inv;
            Vec outward=unit(step(add(a.base,a.rest),a.along,centre*(a.length/a.estuary)));
            float grade=hydro::sheetAt<false>(a,centre,0.f).water;
            const SpillAir gust=splashWind(c,outward,a.along,width,event.drop,now);
            float coarse=a.sediment+a.ds*limit(event.start/a.estuary);
            auto pulse=brook::tributary::at(V(outward),F(coarse),F(grade),f.riverTime);
            const float critical=a.section->path.critical;
            // The hydraulic section supplies launch speed, head and
            // mechanical breakup length. Actual rain adds dispersed
            // water area without moving that surveyed launch surface.
            const float baseFlux=critical*critical*critical*(1.f/9.81f);
            const float loading=pulse.load.v[0];
            const float stillDepth=critical*critical*(1.f/9.81f);
            const float stepWidth=.13f+.084f*std::sqrt(stillDepth);
            CrestMeasure release(rim);
            int cell=0;
            uint32_t root=mixBits(a.order^0xa25637fbu^uint32_t(j)*uint32_t(pitchX));
            float address=0.f;
            const float total=release.guide[CrestMeasure::count];
            auto edge=release.at(address,cell);
            for(unsigned i=0;address<total;i++){
                uint32_t key=mixBits(root^i*uint32_t(pitchY));
                Dice split{key};
                float interval=stepWidth*rim.scale*(.29f+1.42f*split());
                address=std::min(total,address+interval);
                auto left=edge;
                edge=release.at(address,cell);
                float span=edge.y-left.y;
                float mass=float(edge.volume-left.volume);
                if(span<.001f||mass<=0.f)continue;
                float lateral=left.y+span*(.33f+.34f*split());
                auto q=hydro::profileAt<true>(rim,lateral);
                float carry=1.f-smooth1((q.rock+.069f)*4.42f);
                if(carry<.01f)continue;
                float specific=baseFlux*(mass/span);
                carry*=smooth1(specific*(1.f/.006f))*loading;
                if(specific<1.e-6f)continue;
                float head=std::cbrt(specific*specific*(1.f/9.81f));
                float tu=.01968693f*std::pow(specific,.43f);
                float length=5.591076f*std::pow(specific,.314f);
                // The bank solver provides y(Y), the release label of
                // the water now crossing Y. Its positive bounded
                // Jacobian allows a compact inverse along this parcel's
                // own trajectory, without neighboring visibility state.
                auto labelAt=[&](float pass){return waterStrip(rim,pass,lateral);};
                auto alongReach=[&](float pass){
                    return station(event.start+pass/event.inv,labelAt(pass));
                };
                Vec top=alongReach(q.foot);
                Vec pool=alongReach(q.foot+q.flight);
                float height=event.drop;
                float duration=event.speed*(1.f/9.81f);
                const float traverse=duration*rim.clock;
                const float dpass=q.flight/traverse;
                auto tangent=[&](float pass,float y){
                    // Differentiate the chart centre and the solved
                    // transverse trajectory of this exact release.
                    float t=(event.start+pass/event.inv)/a.estuary;
                    float p=t*(1.f-t);
                    float sweep=a.sweep+a.curve*(2.f*t-1.f);
                    float slope=(1.f-2.f*t)*((1.f-t)*a.k0-t*a.k1+8.f*p*sweep)
                                  +p*(8.f*p*a.curve-a.k0-a.k1);
                    float dt=dpass/(event.inv*a.estuary);
                    auto z=hydro::deflect<true>(rim,pass,y);
                    return step(scale(a.along,a.length*dt),a.across,slope*dt+dpass*z.advance/z.area);
                };
                auto exposed=[&](float at){
                    auto r=hydro::profileAt<true,float,true>(rim,at);
                    return r.weight*(1.f-smooth1((r.rock+.069f)*4.42f));
                };
                Vec imbalance=openingPressure(a.across,exposed(lateral-head),exposed(lateral+head));
                releaseRibbon(q,event,station,alongReach,labelAt,tangent,now,top,pool,outward,
                              gust,split,root,key,head,carry,span,tu,height,duration,traverse,length,dpass,lateral,imbalance,bySize());
            }
        }
    }
}
#else
;
#endif
