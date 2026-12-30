namespace littoral {
#include "resuspension.hpp"
#include "bay-head.hpp"
struct LakeIncident {
    struct Axis { V sun,amber; } source;
    const Incident& field;
};
// Conditional attenuation over the physical shore aperture. The
// height density on [-1,1] is 3(1-z²)/4. On the wet interval [x,1]
// write z=x+(1-x)u. Its conditional density is a convex mixture of
// 2(1-u) and 6u(1-u), with the latter exact in fully wet pixels.
// The two Laplace transforms use a shared, positive denominator.
struct WetAperture {
    F length,base,weight;
    void fit(F x,F elevation,F spread){
        length=spread*(1.f-x);
        base=spread*hi(0.f,-1.f-elevation);
        weight=(1.5f*(1.f+x))/(2.f+x);
    }
    F path(F extinction)const{
        F beta=lo(1.e6f,length*extinction);
        // Algebraic tails 2(b-1)/b² and 6(b-2)/b³. Preserve both
        // small-depth derivatives and unit transmission at b=0.
        F D=1.f+beta*(.699073092f+beta*(.230818853f+beta*(.0468465005f+
                 beta*(.00625335188f+beta*.000530851715f))));
        F A=1.f+beta*(.365739758f+beta*(.0811624107f+beta*(.0114450003f+beta*.00106170343f)));
        F B=1.f+beta*(.199073092f+beta*(.0311498907f+beta*.00318511029f));
        F tail=mix(B,A,weight)/D;
        F t=lo(64.f,base*extinction)*.0625f;
        F v=1.f/(1.f+t*(1.f+t*(.5f+t*(.166666667f+t*.0416666667f))));
        return tail*sq(sq(sq(sq(v))));
    }
};
struct LakeColumn:brook::Column {
    WetAperture aperture;
    V grade,loam=V(0),countryRock=V(0);
    F rock,cover,live,coherence=0;
    F sigma=0,scatter=0,bank=0,still=0,wetRock=0;
    V texture(V albedo,F stone,F pigment)const{
        V quartz=mix(V(.076f,.098f,.104f),V(.204f,.181f,.147f),sat(.41f+.53f*pigment));
        V substrate=mix(albedo,quartz,rock*(1.f-stone)*.79f);
        V organics=V(.053f,.073f,.048f)*(.87f+.22f*sat(.5f+bed));
        V sorted=mix(substrate,organics,cover*(1.f-.81f*stone));
        F armor=stone+(1.f-stone)*rock;
        F gain=hi(.4f,1.f+(pigment-bed)*.281f+.18f*bed);
        V joined=mix(loam,countryRock,armor)*gain;
        return mix(sorted,joined,coherence);
    }
    V transfer(const LakeIncident& light,V n,F kd,F cosine,V froth,F air,
               const Frame& frame,V origin,V ray,V wave,V flow,F speed,F deposit,
               F pixel,F waveResponse)const{
        // Spectral bands centred at 650, 550 and 465 nm. A gauge in
        // mg/L is numerically g/m^3. CDOM absorption at 440 nm falls
        // exponentially with a 0.015 / nm spectral slope.
        F b=load*(.00134f+.00364f*mineral);
        F silt=load*(1.34f-.83f*mineral);
        V a=V(.336f,.057f,.014f)+V(.023f,.019f,.061f)*algae
           +V(.00087f,.0033f,.0086f)*silt+V(.04285f,.19205f,.68729f)*dissolved;
        V back=V(.00034f,.00083f,.00179f)+V(.0036f,.0047f,.0043f)*algae
              +V(.89f,1.f,1.12f)*b;
        V loss=a+back;
        V u{back.x/loss.x,back.y/loss.y,back.z/loss.z};
        auto irradiance=[](V e){return .213f*e.x+.715f*e.y+.072f*e.z;};
        auto path=[](F cosine){return 1.f/sqrtF(.4375f+.5625f*sq(sat(cosine)));};
        F second=dot(light.source.amber,n);
        F day=irradiance(light.field.primary)*sat(kd);
        F amber=irradiance(light.field.secondary)*sat(second);
        F fill=irradiance(light.field.sky+light.field.artificial)+.000001f;
        // The cosine average of the refracted diffuse ray path over a
        // hemisphere is 2 / (1 + sqrt(1 - 0.75^2)).
        F incoming=(day*path(kd)+amber*path(second)+fill*1.203776f)/(day+amber+fill);
        F outgoing=path(cosine);
        V volume=light.field.white*light.field.white;
        V bottom=light.field.bottom*light.field.bottom;
        V albedo(0.f);
        {
            // The broad bed is the unresolved parent material. The
            // thinner resolved branch replaces its normal and colour
            // using a refracted geodetic position on the submerged bed.
            F tint=sat(.38f+bed*.57f+.38f*deposit-.13f*mineral);
            brook::alluvium::Sorting sorted(speed,deposit);
            tint=sat(.56f*sorted.tone+.44f*tint);
            V parent=mix(V(.076f,.093f,.097f),V(.361f,.297f,.185f),tint);
            parent=mix(parent,V(.141f,.152f,.149f),.08f+.09f*sorted.exposure);
            parent=texture(parent,F(0),bed);
            albedo=parent;
            F projected=pixel/hi(.19f,cosine);
            F refraction=.75f*sqrtF(sat(1.f-sq(cosine)))/sqrtF(.4375f+.5625f*sq(cosine));
            F variance=sq(sigma*refraction)+sq(depth)*(.000005f+.105f*scatter);
            F scale=sqrtF(sq(projected)+12.f*variance);
            if(any((scale<7.5f)&(depth<15.f)&(share>0.f))){
                F ct=sqrtF(.4375f+.5625f*sq(cosine));
                V rayIn=ray*.75f-wave*(ct-.75f*cosine);
                V p=origin+(rayIn-n*dot(rayIn,n))*(depth/hi(.38f,-dot(rayIn,n)+dot(grade,rayIn)*.68f));
                V direction=flow*(1.f/hi(.1f,len(flow)));
                brook::alluvium::Floor floor(frame,p,n,scale,bank,speed,deposit,direction,sorted);
                floor.support=floor.support*smooth(15.f,9.f,depth)*smooth(7.5f,5.f,scale)*sat(share*2.f);
                F sand=sat(tint+.78f*(floor.sand-sorted.tone));
                F vein=sat(.51f+.49f*floor.tone);
                V substrate=mix(V(.076f,.093f,.097f),V(.361f,.297f,.185f),sand);
                V slate=mix(V(.082f,.094f,.108f),V(.181f,.172f,.135f),mineral);
                V cobble=mix(slate,V(.323f,.335f,.338f),sq(vein));
                V grit=texture(mix(substrate,cobble,floor.stone),floor.stone,2.f*sand-1.f);
                albedo=mix(parent,grit*floor.occ,floor.support);
                V lit=light.field.sky+light.field.artificial;
                auto caustic=[&](V k,V incident){
                    F strength=floor.support*smooth(.157f,.031f,scale)*smooth(4.f,.82f,depth)
                               *smooth(0.f,.22f,dot(k,n));
                    F boost=0;
                    if(any((strength>0.f)&(incident.y>0.f)))
                        boost=littoral::caustic(frame,p,n,k,depth,scale)*strength*live;
                    // Irradiance across a horizontal patch is continuous
                    // across the interface except for Fresnel return.
                    // A sloping clast sees the refracted source direction.
                    F ci=sat(dot(k,n)),ct=sqrtF(.4375f+.5625f*sq(ci));
                    V refracted=k*.75f+n*(ct-.75f*ci);
                    F rs=(.75f*ci-ct)/(.75f*ci+ct),rp=(ci-.75f*ct)/(ci+.75f*ct);
                    F pass=(1.f-.5f*(sq(rs)+sq(rp)))*(ci/ct);
                    return incident*(sat(dot(refracted,norm(floor.normal-grade)))*pass*(1.f+boost));
                };
                lit=lit+caustic(light.source.sun,light.field.primary)
                       +caustic(light.source.amber,light.field.secondary);
                V broad=bottom;
                bottom=mix(broad,lit,floor.support*(.47f+.53f*wetRock));
            }
        }
        // Lee shallow-water closure. Scatter within the suspended
        // column and light returned from the floor traverse different
        // diffuse return paths. Apply interface escape to their sum.
        auto band=[&](F loss,F u,F volume,F bottom,F albedo){
            F waterPath=incoming+1.03f*sqrtF(1.f+2.4f*u)*outgoing;
            F floorPath=incoming+1.04f*sqrtF(1.f+5.4f*u)*outgoing;
            F scatter=(.084f+.17f*u)*u*(1.f-aperture.path(loss*waterPath));
            F transmit=aperture.path(loss*floorPath)*albedo;
            F surface=1.f-1.7f*(scatter+transmit*.318309886f);
            return (1.633628f*scatter*volume+.52f*transmit*bottom)/hi(.41f,surface);
        };
        V radiance(band(loss.x,u.x,volume.x,bottom.x,albedo.x),band(loss.y,u.y,volume.y,bottom.y,albedo.y),
                   band(loss.z,u.z,volume.z,bottom.z,albedo.z));
        if(submerged::view.active){
            auto& layer=submerged::view.still;
            layer.begin(light,n,ray,wave,cosine,grade,depth,share,loss,u,volume,incoming,outgoing,radiance);
            layer.pass=1.f-sq(air);
        }
        return mix(radiance,froth*froth,sq(air));
    }
};
inline V lakePath(const Frame& f,const Intersection& hit,V d,V n,V wave,V slope,F depth,F angle,F pixel,V entry,F pigment,
             const Incident& illuminant,const climate::Air& air,F height,F wet,F exposure,F relief,F variance,F period){
    const auto& g=hit.field;
    LakeIncident light{{key(),sunlight()},illuminant};
    LakeColumn col;
    col.share=wet;
    col.depth=depth;
    col.grade=slope;
    F bottom=sat(.47f+.44f*g.sediment+.26f*g.grain);
    V longGrade=g.bedGradient-n*dot(n,g.bedGradient);
    V local=g.normal-n*dot(n,g.normal);
    V geology=mix(longGrade,local,F(.53f));
    F incline=sat(dot(geology,geology));
    // The projected substrate has density (3/4)(1-z²) on [-1,1].
    // Conditional moments in wet fraction t=(z-x)/(1-x) stay finite
    // even as the exposed volume vanishes at x = 1.
    F x=hi(-1.f,lo(1.f,exposure));
    F first=(3.f+x)/((2.f+x)*4.f),second=(4.f+x)/((2.f+x)*10.f);
    col.aperture.fit(x,exposure,relief);
    col.sigma=relief*(1.f-x)*sqrtF(hi(0.f,second-first*first));
    col.scatter=variance;
    col.depth=depth=relief*((1.f-x)*first+hi(0.f,-1.f-exposure));
    // Oscillation-driven suspension follows the settling interval.
    // Its source is the resting depth and orbital wave energy.
    F column=(f.low+g.lake)-g.raw;
    // At a hydraulic tie the surface is stationary lake water. A
    // moving channel below it still displaces the reservoir floor.
    // Use the same collapsed bed as the parabolic half-space receiver.
    F delta=g.bed-(f.low+g.lake);
    F storage=hi(0.f,g.immersed)/hi(.0001f,g.trunk);
    F settled=1.f-freeSurface(delta,storage,g.trunk,g.stream);
    column=column+settled*sat(g.trunk)*hi(0.f,storage-delta-column);
    F action=sqrtF(sq(relief*.4472136f)+sq(.25f*height));
    F reach=sqrtF(sq(column)+sq(1.44f*action));
    F submergence=smooth(-1.73205f,1.73205f,column/hi(.001f,action));
    col.still=hi(0.f,column)+.5f*(reach-absF(column));
    col.bank=hi(.25f,col.still);
    col.wetRock=smooth(-.32f,.22f,column);
    F deposit=sat(.21f+.46f*air.sediment+.31f*bottom+.31f*sat(g.sedimentLoad*(1.f/64))-.37f*incline);
    F abrasion=sat(.15f+.71f*incline+.67f*g.rock+.21f*(1.f-bottom));
    F canopy=air.temperature*air.rain;
    F adjustment=smooth(.008f,.16f,height);
    stillWater::Suspension plume;
    plume.resolve(height,period,col.still,deposit,abrasion);
    plume.load=plume.load*submergence;
    F residence=smooth(7.f,.56f,depth);
    F parent=1.2f+6.6f*sq(deposit)+2.64f*sq(canopy);
    F gauge=hi(0.f,g.suspension)/hi(.0001f,g.trunk);
    F flow=sat(g.trunk)*smooth(96.f,43.f,pixel);
    // The survey stores a transported mass flux through the entire
    // lake. Only the part not yet submerged reaches the surface.
    // Continue that mass off the last moving gauge as an intrusion
    // whose density supplies its own transition to an underflow.
    F moving=smooth(.0081f,.1225f,dot(g.stream,g.stream));
    F surface=flow*(1.f-settled*(1.f-moving));
    F support=pixel/hi(.57f,angle);
    F gas=0.f;
    F incoming=stillWater::Bay::mixIn(f.chart,hit.dp,g.lake,support,wet,col.still,f.riverTime,&gas,wave-n,variance);
    F background=hi(incoming,mix(parent,hi(parent,gauge),surface));
    col.load=background+(plume.load);
    col.mineral=sat(.85f-.28f*air.temperature-.36f*canopy+.08f*bottom+.34f*deposit);
    col.algae=sat((.14f+air.temperature*.56f)*(.84f+.23f*deposit)+.14f*bottom-.26f*plume.moved);
    col.dissolved=.053f+.341f*sq(canopy)+.094f*deposit;
    col.bed=.64f*g.sediment+.39f*g.grain;
    col.rock=abrasion;
    // The local sediment fraction and the buried core sample the
    // same physical layer used on the exposed side of this contour.
    F anchor=smooth(16.f,2.f,col.still);
    if(any((anchor>0.f)&(wet>0.f))){
        auto habitat=ecology::region(n);
        auto rock=province::district7302(n);
        auto initial=terrestrial::sample<true>(n,air,habitat,rock);
        F young=smooth(.058f,.442f,rock.relief);
        F weather=sat(.271f+.347f*air.sediment+.184f*air.convergence+.217f*young);
        V quartz=mix(V(.631f,.473f,.311f),V(.914f,.833f,.677f),weather);
        F sorted=sat(.17f+.61f*deposit-.24f*incline);
        F cover=smooth(.77f,.07f,initial.moisture);
        F fines=sorted*sat(.24f+.43f*cover+.27f*plume.moved);
        F veins=hi(.443f,.974f+.131f*g.grain+.136f*g.fine);
        V soil=initial.soil*veins;
        V stone=initial.bedrock*hi(.51f,.94f+.36f*g.sediment);
        col.loam=mix(soil*soil,quartz*quartz,fines);
        col.countryRock=stone*stone;
        col.coherence=anchor;
    }
    col.cover=sat(.056f+.49f*canopy+.35f*deposit)*(1.f-.71f*abrasion);
    col.live=adjustment*residence;
    // Geological sorting uses the fixed slope and exposed mineral record.
    // A passing wave stirs silt but must not teleport shoreline boulders.
    F armor=.19f+2.36f*abrasion;
    V downhill=geology*(-1.f/hi(.08f,len(geology)));
    // A dilute column of rising air contributes diffuse light
    // under the moving face while retaining its Fresnel reflection.
    F tau=gas/sqrtF(.4375f+.5625f*sq(sat(angle)));
    F fraction=tau/(1.f+tau);
    V scatter=any(gas>0.f)?illuminant.transfer(wave)*V(.795f,.891f,.924f):V(0);
    V power=col.transfer(light,n,dot(n,key()),angle,scatter,sqrtF(fraction),f,entry,d,wave,downhill,armor,deposit,pixel,F(0));
    return root(power);
}
}
