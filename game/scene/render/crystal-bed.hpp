#pragma once
// Embedded in peri::geo::strata. Work in a crystal's own normalised
// coordinates so the same fractures meet the bed from every eye.
namespace crystal {
inline F blendInterval(F lo,F hi,F x){
    F t=sat((x-lo)/(hi-lo));
    return t*t*(3.f-2.f*t);
}
inline F mantle(const glaciology::Sheet& cell){
    return sat(.264f+.698f*cell.snow/(2.41f+cell.snow)+.21f*cell.drift/(.11f+cell.drift));
}
// PERI_ICE_CHIPS=0: bare is 1 where the picture shows the planet's own ground, 0 where we have built. Set for one packet, just before the blocks are drawn.
struct Built {static inline thread_local F bare;static inline thread_local bool known=false;static bool on(){static const bool q=[]{const char* t="1";return t&&*t=='0';}();return q;}};
struct Apron {
    F seal=0,powder=0,broken=0,etch=0,rise=0;
    V shoulder=V(0),shards=V(0);
    bool sampled=false;
    V up,wind;
    F snowMass=.65f;
    inline void climate(const Frame& frame,V site){
        // Ground does not depend on which piece first reached this
        // packet. Preserve every site's own coordinates in mixed lanes.
        auto nearby=dot(site,site)<sq(.74f*frame.eye);
        up=norm(V(frame.up)+sel(nearby,site,V(0))*(1.f/frame.eye));
        // Rotate the measured horizontal gust onto this sheet. At a pole
        // or in still air the leeward bias disappears continuously.
        V eastward=cross(V(0,1,0),up);
        eastward=eastward*(1.f/sqrtF(hi(.000001f,dot(eastward,eastward))));
        auto flow=airflow::sample(4,up,frame.now);
        wind=(eastward*flow.u+cross(up,eastward)*flow.v)*
               (1.f/sqrtF(.61f+sq(flow.u)+sq(flow.v)));
        if(glaciology::valid())snowMass=mantle(glaciology::sample(up,frame.now));
        sampled=true;
    }
    inline F activity()const{return hi(rise,hi(hi(seal,powder),hi(etch,broken)));}
    inline F advance(V d,F range)const{
        // Resolve the small snow relief along the actual ray. A shallow
        // footprint and a near sensing origin limit the plane projection.
        F angle=-dot(up,d);
        F crossing=rise*smooth(.031f,.213f,angle)/hi(.153f,angle);
        return lo(hi(0.f,range-.091f),crossing);
    }
    inline void receive(const Block& b,const Frame& frame,V site,F width){
        V dp=site-V(b.centre);
        F reach=b.extent*.994f;
        F square=dot(dp,dp);
        auto active=(square<sq(reach))&(width<(.37f*b.scale));
        if(!any(active))return;
        V p=sel(active,dp*(1.f/b.scale),V(0));
        F cone=width*(1.f/b.scale);
        F first=-5,second=-5;
        V face(b.up);
        for(const auto& plane:b.planes){
            V n(plane.axis);
            F d=dot(p,n)-plane.extent;
            face=sel(d>first,n,face);
            second=hi(second,lo(first,d));first=hi(first,d);
        }
        active=active&(first<.89f)&(first>-.22f);
        if(!any(active))return;
        F reachFade=blendInterval(sq(reach),sq(.805f*reach),square);
        F taper=blendInterval(.89f,.617f,first)*blendInterval(-.22f,-.044f,first);
        F influence=mask(taper*reachFade*b.opacity*blendInterval(.37f,.119f,cone),active);
        if(!any(influence>0.f))return;
        if(!sampled)climate(frame,site);
        F seed=b.seed;
        V q=p+V(5.36f*seed,13.21f*seed,2.54f*seed);
        F fleck=noise(q*4.831f);
        F grain=noise(q*16.52f)*blendInterval(.084f,.018f,cone);
        F shell=first+b.spall(p);
        F cornerGap=hi(0.f,second+.035f);
        F gap=sqrtF(sq(hi(0.f,shell))+.59f*sq(cornerGap));
        F joint=blendInterval(.225f,.014f,first-second);
        F lee=sat(.5f+.5f*dot(face,wind));
        F widthAt=(.354f+.367f*lee+.173f*joint+.292f*fleck+.233f*grain)
                   *(.671f+.604f*snowMass);
        F ramp=gap/hi(.087f,widthAt);
        F blur=hi(.014f,.82f*cone);
        F rim=blendInterval(-.223f,.103f+blur,ramp)*blendInterval(1.46f+blur,.463f,ramp);
        F dirt=blendInterval(.31f+blur,.017f,gap);
        F rough=sat(.587f+.195f*snowMass+.31f*lee+.461f*fleck+.41f*grain);
        F windrow=influence*rim*rough;
        // The small piled collar and its light receiver are the same
        // physical return. Its top follows the footprint, with fractured
        // corners retaining loose material under the lee edge.
        F load=sat(.29f+.71f*snowMass);
        F gather=influence*load*sat(.42f*rim+.841f*dirt)*sat(.217f+.82f*rough+.27f*grain);
        rise=hi(rise,lo(.137f,.079f*b.scale)*gather);
        F relief=(2.31f*ramp-.376f)*blendInterval(1.26f,.331f,ramp)+.76f*grain;
        V wall=face-up*dot(face,up);
        V normal=norm(up+wall*relief);
        // Keep the diffuse material contrast after sunset. Only the
        // visible primary contributes directional relief and occlusion.
        F zenith=dot(up,key());
        F direct=smooth(-.11f,.087f,zenith);
        F sun=sat(.46f+direct*dot(normal,key())-(.682f*direct)*zenith);
        V hue=mix(V(.416f,.526f,.623f),V(2.01f,2.11f,2.21f),sun);
        hue=hue*(1.027f+.148f*grain+.112f*fleck);
        shoulder=sel(windrow>powder,hue,shoulder);
        powder=hi(powder,windrow);
        F cave=blendInterval(.115f+blur,.007f,gap);
        seal=hi(seal,influence*(.42f*dirt+.49f*cave+.089f*joint*dirt));
        F pressure=blendInterval(.76f,.092f,gap)*sat(.56f+.43f*grain+.36f*fleck);
        F split=absF(first-second-.031f-.064f*fleck-.023f*grain);
        F stress=blendInterval(.026f+blur,.004f,split)*(.021f/(blur+.012f));
        etch=hi(etch,influence*pressure*sat(.79f*joint+.89f*stress));

        // A scatter of small angular chips. Keep their support inside a
        // jittered bed cell. Integrate their rim over the pixel cone.
        F field=influence*blendInterval(.91f,.437f,gap)*blendInterval(.089f,.014f,cone);
        if(!any(field>0))return;
        V east(b.east),north(b.north);
        F x=dot(p,east),y=dot(p,north);
        F sx=dot(key(),east),sy=dot(key(),north);
        F elevation=sat(zenith);
        const float radius=b.scale;
        auto scatter=[&](F a,F b,F dx,F dy,float size,F taper){
            F i=floorF(a),j=floorF(b);
            I code=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),toI(seed*173911.f));
            F rx=corner(code),ry=corner(addi(code,ivec(pitchZ)));
            F h=corner(addi(code,ivec(531711))),t=corner(addi(code,ivec(442103)));
            F u=a-i-.5f-.139f*rx,v=b-j-.5f-.146f*ry;
            F spin=.931f*h+.631f*rx+.418f*ry;
            F cosine=1.f/sqrtF(1+sq(spin)),sine=spin*cosine;
            F ax=cosine*u+sine*v,ay=cosine*v-sine*u;
            F mx=(cosine*dx+sine*dy)*(1.f/size),my=(cosine*dy-sine*dx)*(1.f/size);
            F scale=.218f+.078f*t;
            F feather=hi(.009f,cone*(.589f*size));
            auto block=[&](F ex,F ey){
                F sides=hi(absF(ex),absF(ey)*1.32f);
                F d=hi(sides,hi(.72f*ex+.89f*ey,.71f*ey-1.11f*ex));
                return blendInterval(scale+feather,scale-feather,d);
            };
            F cut=block(ax,ay);
            F step=(.089f+.036f*rx)*(1/(.64f+elevation));
            F cell=hi(absF(a-i-.5f),absF(b-j-.5f));
            F extent=blendInterval(.5f,.421f,cell);
            F strength=field*extent*blendInterval(-.412f,.031f,h+.44f*fleck)*taper;
            F shadow=block(ax+mx*step,ay+my*step);
            etch=hi(etch,strength*shadow*(.91f-.69f*cut)*direct);
            F facet=blendInterval(-feather,feather,ax*.81f-ay+.033f*ry);
            F tilt=blendInterval(.027f-feather,.027f+feather,ay+.647f*ax-.047f*rx);
            F flank=sat(.49f+(.92f*direct)*(mx*(facet-.5f)+my*(tilt-facet)));
            F pigment=sat(.544f+.669f*rx+.247f*ry);
            F alpha=strength*cut;
            rise=hi(rise,std::min(.059f,.113f*radius/size)*alpha);
            V chip=mix(V(.231f,.371f,.459f),V(2.07f,2.24f,2.26f),pigment)*(.47f+.971f*flank+.18f*grain);
            shards=sel(alpha>broken,chip,shards);
            broken=hi(alpha,broken);
        };
        scatter(2.167f*x+.447f*y+2.6f*seed,2.671f*y-.794f*x+3.1f*seed,
                2.167f*sx+.447f*sy,2.671f*sy-.794f*sx,2.721f,1.f);
        scatter(6.411f*x+8.412f*y+8.2f*seed,8.339f*x-6.121f*y-3.1f*seed,
                6.411f*sx+8.412f*sy,8.339f*sx-6.121f*sy,10.4f,blendInterval(.043f,.009f,cone));
    }
    inline V light(V background)const{
        V energy=iceflow::linear(background);
        F value=energy.x*.358f+energy.y*.512f+energy.z*.13f;
        V tint=energy*(V(1)-V(.382f,.287f,.214f)*seal);
        V snow=mix(energy,shoulder*(V(value,value,value)*.57f+energy*.43f),.88f);
        V surface=mix(tint,snow,powder);
        surface=surface*(1.f-.57f*etch);
        V rubble=shards*(V(value,value,value)*.64f+energy*.36f);
        return sel(activity()>0.f,iceflow::display(mix(surface,rubble,broken)),background);
    }
};
}
