#pragma once
#include "habitat-inlay.hpp"
#include "habitat-courses.hpp"
#include "habitat-market-way.hpp"
namespace peri::metropolis {
// Public plantings and cut civic stones use the surface chart of
// each actual shape, in metres. Filters are footprint-aware after
// secondary reflection just as for primary rays.
struct Graft {
    static inline auto leaf(const colonies::Surface& s){
        return ((s.origin>5505023.f)&(s.origin<5570560.f))|
               ((s.origin>5701631.f)&(s.origin<5767168.f))|
               ((s.origin>6291455.f)&(s.origin<6356992.f));
    }
    static inline auto marked(const colonies::Surface& s){
        return ((s.origin>5505023.f)&(s.origin<5767168.f))|
               ((s.origin>6291455.f)&(s.origin<6356992.f));
    }
    // Sample the weather at the plant, never at the observer or the
    // central tower. Water sits on a horizontal blade longer than it
    // does on an upright one. Both faces refer to the same blade.
    static inline F water(const yard::PlanetLight* sky,V at,V normal){
        if(!sky||!sky->survey||!sky->survey->site||!nimbus::water())return 0;
        const auto& site=*sky->survey->site;
        if(site.air.body!=0)return 0;
        auto deposit=nimbus::deposit(norm(site.position(at)),site.air.seconds);
        F rain=deposit.c/(2.2f+deposit.c);
        return rain*(.573f+.427f*absF(normal.y));
    }
    static inline V pigment(F age,F wet){
        // Solar declination changes over a year without oscillating
        // through a season every local day. Opposite hemispheres have
        // opposite winters. Only the deciduous cohort loses green.
        float winter=0.f;
        if(::ephemeris::enabled()){
            const auto& sun=::ephemeris::sun();
            float latitude=colonies::nursery::flex.latitude;
            winter=std::clamp(.47f*std::abs(latitude)-.846f*latitude*
                              float(sun.key.dot(::ephemeris::polar)),0.f,1.f);
        }
        age=sat(age);
        V base=mix(V(.079f,.193f,.176f),V(.176f,.346f,.218f),smooth(.087f,.511f,age));
        base=mix(base,V(.557f,.627f,.219f),smooth(.471f,.876f,age));
        F deciduous=smooth(.434f,.771f,age)*winter*winter;
        base=mix(base,V(.673f,.331f,.096f),deciduous*.852f);
        V bract=mix(V(.872f,.236f,.109f),V(.988f,.732f,.324f),smooth(.936f,1.f,age));
        return mix(base,bract,smooth(.862f,.937f,age))*(1.f-.087f*wet);
    }
    static F n(F x,F y){return Inlay::noise(x,y);}
    static F octave(F x,F y,F footprint,float inv){
        return (n(x*inv,y*inv)-.5f)*smooth(.867f,.139f,footprint*inv);
    }
    __attribute__((noinline)) static void draw(const colonies::Surface& s,F size,bool sea,
                  V& paint,F& metallic,F& rough,V& normal,F wet=0.f){
        auto active=marked(s);
        F address=hi(0.f,s.origin-5505024.f);
        F level=floorF(address*(1.f/65536.f)),seed=(address-level*65536.f)*(1.f/65536.f);
        V p=s.coordinates;
        F x=p.x+seed*3.7f,y=p.y,z=p.z+seed*2.9f;
        auto leaves=leaf(s);
        if(any(leaves)){
            // Secondary rays retain the exact normal and colour
            // sampled by the shoot. Lighting is applied by the BRDF.
            paint=sel(leaves,pigment(s.u,wet),paint);
            metallic=sel(leaves,F(0),metallic);
            rough=sel(leaves,.759f-.379f*wet,rough);
        }
        auto fibre=active&(absF(level-1.f)<.5f);
        if(any(fibre)){
            auto horizontal=s.extents.x>s.extents.y;
            F u=sel(horizontal,y+z,x-.473f*z),v=sel(horizontal,x,y+.31f*z);
            F b=octave(u,v*.213f,size,6.17f);
            F a=u+.021f*b;
            F q=octave(a,v*.113f,size,44.139f);
            F t=octave(a,v*.037f,size,211.73f);
            V tint=sel(horizontal,V(.456f,.256f,.127f),V(.297f,.213f,.164f));
            V body=tint*(.81f+.25f*seed+.43f*b+.62f*q+.28f*t);
            auto stem=fibre&(s.kind>3.5f)&(s.extents.y>hi(.043f,.331f*s.extents.x));
            if(any(stem)){
                // The angular coordinate is represented as a point on
                // the shaft, so a chart seam cannot repeat a stripe.
                // Nine low bits carry the distance along the wood axis.
                F tree=floorF(seed*128.f);
                F y=frac(seed*128.f)*8.f+p.y;
                F a=p.x/hi(.001f,s.extents.x),z=p.z/hi(.001f,s.extents.z);
                F wide=.077f+.086f*frac(tree*.37131f);
                F u=(a+.451f*z)*wide+.913f*tree;
                F v=(z-.451f*a)*wide-.371f*tree;
                F grain=octave(u+.047f*y,v+.21f*y,size,6.17f);
                F plate=octave(v-.116f*y,u+.34f*y,size,12.76f);
                F shear=.027f*grain+.008f*plate;
                F fold=octave(u+shear,v*.117f+y*.287f,size,29.3f);
                F fleck=octave(v-.31f*shear,u*.39f+y*.416f,size,18.3f);
                F lens=octave(v-.033f*y,u+.337f*y,size,59.41f);
                F hair=octave(u+.013f*fold,y*.178f+v*.63f,size*.76f,157.67f);
                F grain2=octave(v-.017f*plate,u*.343f-y*.227f,size*.73f,104.17f);
                F open=smooth(.137f,.386f,.337f*plate+.687f*fleck+.826f*fold+.279f*hair);
                F barkLine=absF(fold+.287f*fleck+.317f*lens-.11f*plate);
                F seam=smooth(.112f,.013f,barkLine)*smooth(.052f,.006f,size)*smooth(-.63f,.17f,plate);
                F varnish=frac(tree*.7181f);
                V bark=mix(V(.176f,.126f,.091f),V(.361f,.296f,.214f),varnish);
                V peel=mix(V(.392f,.326f,.229f),V(.541f,.486f,.396f),varnish);
                bark=mix(bark,peel,open*sat(.28f+.47f*varnish+.31f*plate));
                F lichen=smooth(.183f,.514f,grain+.351f*plate+.279f*lens-.047f*y);
                bark=mix(bark,V(.247f,.273f,.147f),lichen*.71f);
                F shade=hi(.301f,.954f+.374f*grain+.321f*plate+.51f*fold+.31f*lens+.419f*hair+.331f*grain2-.231f*seam);
                body=sel(stem,bark*shade,body);
                V along=unitOrZero(cross(normal,V(0,1,0)));
                F slope=.19f*fleck+.226f*fold+.227f*lens+.219f*hair+.156f*grain2+signCopy(.058f,fold)*seam;
                normal=sel(stem,unitOrZero(normal+along*slope),normal);
            }
            auto living=fibre&(frac(s.origin)>.25f);
            auto soil=living|(fibre&(s.kind>3.5f)&(s.extents.x>.221f)&(s.extents.y<.041f));
            if(any(soil)){
                // Broad moisture patches host moss between wood chips.
                // Fine aggregate stays in the bed's physical chart as
                // the viewer crosses a sill or sees it in a reflection.
                F loam=octave(x+.087f*z,z-.31f*x,size,3.8f);
                F chip=octave(x+.137f*z+.054f*loam,z*.683f-.461f*x,size,22.17f);
                F grit=octave(x-.578f*z,z+.33f*x,size,87.6f);
                F pocket=loam+.31f*q+.27f*chip;
                F damp=sat(.27f+.51f*wet+.33f*pocket);
                F flake=smooth(.109f,.392f,chip+.537f*grit-.151f*t);
                V mulch=mix(V(.149f,.111f,.072f),V(.373f,.238f,.134f),flake);
                F fern=smooth(.144f,.419f,pocket+.19f*grit+.144f*wet);
                mulch=mix(mulch,V(.185f,.234f,.099f),fern);
                F value=hi(.271f,.973f+.334f*b+.467f*q+.46f*grit-.19f*damp);
                F du=.175f*chip+.236f*grit+.107f*t;
                F dv=.157f*q-.181f*grit+.112f*loam;
                if(any(living)){
                    // A continuous low mat follows capillary supply. Moss
                    // recolonises wetted areas between woody stems first.
                    // Exposed edges retain streaks of dry pale mineral.
                    F feed=floorF(seed*8.f)*(1.f/7.f);
                    F patch=octave(x+.173f*z,z-.467f*x,size,.892f);
                    F seam=octave(x-.473f*z,z+.232f*x,size,9.43f);
                    F root=sat(.211f+.617f*feed+.241f*wet+.51f*patch+.27f*pocket);
                    F trace=sat(.68f+.27f*seam-.36f*loam+.53f*grit-.26f*chip);
                    V beds=mix(V(.531f,.431f,.183f),V(.291f,.472f,.132f),root);
                    V cover=mix(V(.166f,.302f,.089f),V(.087f,.264f,.223f),feed);
                    beds=mix(beds,cover,sat(root*.689f+.497f*patch-.314f*seam));
                    F growth=smooth(.03f,.57f,root+.217f*trace+.219f*patch);
                    // Pores in the chips are occupied by a low cover
                    // before new pairs of leaves open over the surface.
                    F open=1.f-smooth(.102f,.467f,.863f*chip-.513f*seam+.67f*grit-.284f*trace);
                    growth=growth*(.367f+.633f*open);
                    auto upper=living&(s.normal.y>.971f)&(size<.034f);
                    if(any(upper)){
                        F span=size*(.653f+.347f/hi(.089f,absF(s.incident.y)));
                        F visible=mask(smooth(.034f,.009f,span),upper);
                        // Only the low, unattenuated octaves warp the
                        // chart so the centre cannot slide during zoom.
                        F u=x*7.429f+z*2.961f+.973f*loam+.527f*patch;
                        F v=z*6.574f-x*2.947f+.827f*patch-.752f*loam;
                        F j=floorF(v);
                        u=u+frac(.754878f*j);
                        F i=floorF(u);
                        F first=yard::Finish::dice(i,j),second=yard::Finish::dice(j+367.f,i-337.f);
                        // The longest filtered tip reaches four tenths of a cell.
                        // A younger seedling can root further from centre
                        // without crossing a cell or the staggered row.
                        F scale=.603f+.397f*frac(first*9.f+second*13.f);
                        F drift=.499f-.409f*scale;
                        F ax=(u-i-.5f+(1.f-2.f*first)*drift)/scale;
                        F az=(v-j-.5f+(1.f-2.f*second)*drift)/scale;
                        F slope=2.f*frac(first*13.f+second*3.f)-1.f;
                        F turn=1.f/(1.f+slope*slope);
                        F ca=2.f*turn-1.f,sa=2.f*slope*turn;
                        F a=ax*ca+az*sa,b=az*ca-ax*sa;
                        F arc=sq((absF(a)-.168f)*6.31f)+sq(b*9.39f);
                        F sprig=sq((absF(b)-.148f)*7.42f)+sq(a*11.87f);
                        F edge=lo(1.11f,.039f+57.f*span/scale);
                        F leaf=sat(.5f+.5f*(1.f-lo(arc,sprig))/edge);
                        F juvenile=smooth(.733f,-.733f,sprig-arc);
                        F wetSpot=trace+.39f*patch+.183f*root-.271f*first-.446f*second;
                        F weight=visible*smooth(.063f,.493f,wetSpot)*leaf;
                        F tone=sat(.378f*first+.217f*juvenile+.527f*root+.337f*seam);
                        V blade=mix(V(.64f,.532f,.174f),V(.116f,.46f,.193f),tone);
                        blade=blade*(.676f+.351f*sat(lo(arc,sprig))+.199f*second);
                        beds=sel(upper,mix(beds,blade,weight),beds);
                        F roll=.252f*weight*growth;
                        // A footprint can straddle the two facing
                        // lobes. Their transverse slopes cancel in
                        // proportion to the resolved signed distance.
                        F uFold=hi(-1.f,lo(1.f,6.31f*a/edge));
                        F vFold=hi(-1.f,lo(1.f,7.42f*b/edge));
                        F l=roll*(a-.162f*uFold*(1.f-juvenile))*6.f;
                        F m=roll*(b-.146f*vFold*juvenile)*7.f;
                        du=sel(upper,du+l*ca-m*sa,du);
                        dv=sel(upper,dv+m*ca+l*sa,dv);
                    }
                    mulch=sel(living,mix(mulch,beds,growth),mulch);
                    // The carpet spreads in two dimensions. Thin strands
                    // retain the timber grain only on uncovered wood.
                    F carpet=1.071f+.381f*loam+.481f*chip+.617f*grit+
                             .347f*patch+.329f*seam-.157f*damp;
                    value=sel(living,hi(.283f,carpet),value);
                }
                body=sel(soil,mulch*value,body);
                V across=unitOrZero(cross(normal,s.chartV));
                V rise=cross(across,normal);
                normal=sel(soil,unitOrZero(normal+across*du+rise*dv),normal);
            }
            paint=sel(fibre,body,paint);
            metallic=sel(fibre,F(.024f),metallic);
            rough=sel(fibre,sel(soil,.931f-.172f*wet,sel(horizontal,F(.608f),F(.904f))),rough);
        }
        // A half-integer garden stone is the water inside its channel.
        // The channel is present in the ordinary opaque and reflection
        // BVHs. Only the moving interface normal is evaluated per hit.
        auto band=active&(level>1.5f)&(level<2.5f);
        auto stream=band&(absF(s.kind-3.f)<.5f);
        auto pool=band&(frac(s.origin)>.25f)&(sel(stream,s.normal.z,s.normal.y)>.97f);
        if(any(pool)){
            auto& flow=colonies::nursery::flex;
            F u=p.x+seed*3.1f,v=sel(stream,p.y,p.z)-seed*2.7f;
            F depth=lo(s.extents.z-absF(p.z),s.extents.x-absF(p.x));
            V along=unitOrZero(s.chartV);
            V across=unitOrZero(cross(normal,along));
            if(any(stream&pool)){
                // Profiled channels run in local Y. The wet face is
                // the long Z-facing side. Account for the slant and
                // taper of both banks before evaluating capillarity.
                F t=p.y/hi(.003f,s.extents.y);
                F slip=(floorF(frac(seed*8.f)*8192.f)*(1.f/4095.f)-1.f)*s.extents.x;
                F a=p.x-slip*t;
                F width=(s.extents.x-absF(slip))*(1.f-(.041f/.691f)*(t+1.f));
                F narrow=lo(s.extents.y-absF(p.y),width-absF(a));
                depth=sel(stream,narrow,depth);
                u=sel(stream,a+seed*3.1f,u);
                F turn=slip/hi(.003f,s.extents.y);
                along=sel(stream,unitOrZero(along-across*turn),along);
                across=unitOrZero(cross(normal,along));
            }
            F capillary=octave(u+.073f*flow.current,v-.061f*flow.wave,size,8.3f);
            F wave=octave(u-.10f*flow.wave,1.671f*v+.052f*flow.current,size,4.87f);
            F grit=octave(u,v,size,27.7f);
            // A rounded settling well has a shallow shelf at its entire
            // perimeter. Keep the water chart in metres even on a large
            // oblong basin. Rectilinear inlet channels keep their banks.
            auto round=pool&(s.kind>3.5f);
            if(any(round)){
                F a=p.x/hi(.003f,s.extents.x),b=p.z/hi(.003f,s.extents.z);
                F shallow=.5f*lo(s.extents.x,s.extents.z)*(1.f-a*a-b*b);
                depth=sel(round,shallow,depth);
            }
            F rim=smooth(.024f,.196f,depth);
            F cloud=octave(u+.13f*wave,v-.171f*capillary,size,.618f);
            F shoal=smooth(.184f,1.263f,depth+.368f*cloud);
            V bed=mix(V(.281f,.464f,.297f),V(.118f,.368f,.327f),rim);
            bed=mix(bed,V(.052f,.221f,.216f),shoal);
            bed=bed*(1.f+.273f*cloud+.172f*capillary);
            paint=sel(pool,bed*(1.f+.231f*grit+.144f*wave),paint);
            metallic=sel(pool,F(.064f),metallic);
            rough=sel(pool,.074f+.087f*(1.f-rim)+.025f*flow.load,rough);
            F slope=(.109f+.187f*flow.load)*rim;
            normal=sel(pool,unitOrZero(normal+(along*wave+across*capillary)*slope),normal);
        }
        auto carved=band&(frac(s.origin)<.25f);
        if(any(carved)){
            F u=x+.429f*z,v=y-.333f*z;
            F tone=octave(u,v*1.716f,size,.897f);
            F band=v+.227f*tone+.115f*u;
            F knot=octave(u*.37f,band,size,11.44f);
            F grit=octave(u,band,size,73.02f);
            F cut=Inlay::repeat(band,.296f,.013f,size);
            V matrix=sea?mix(V(.159f,.196f,.179f),V(.719f,.547f,.326f),seed):
                         mix(V(.191f,.179f,.167f),V(.603f,.331f,.189f),seed);
            V body=matrix*(1.f+.42f*tone+.296f*knot+.491f*grit-.27f*cut);
            paint=sel(carved,body,paint);
            metallic=sel(carved,F(.041f),metallic);
            rough=sel(carved,.816f-.081f*knot,rough);
        }
    }
};
// Public masonry follows the surveyed avenue and the true island
// edge. Distinct shores share fine bedding through their signed datum.
struct Paving {
    static inline auto marked(const colonies::Surface& s){
        return (s.origin>6029311.f)&(s.origin<6291456.f)&(s.normal.z>.967f);
    }
    __attribute__((noinline)) static void draw(const colonies::Surface& s,F footprint,
            bool coast,V& paint,F& metallic,F& rough,F& chartX,F& chartZ){
        auto use=marked(s);
        F address=mask(hi(0.f,s.origin-6029312.f),use);
        F id=mask(floorF(hi(0.f,s.skin-1.f)*(1.f/64.f)),use);
        F bank=floorF(id*(1.f/32768.f)),style=floorF(address*(1.f/32768.f));
        F phase=(address-style*32768.f)*(1.f/512.f);
        F across=(id-bank*32768.f)*(1.f/512.f);
        kerbside::MarketWay route(coast,address,style,bank,s.coordinates.x,s.coordinates.y,phase,across);
        F x=route.x,z=route.z;
        // The beam reaches these coordinates once. Relief and
        // pigment must follow the same surveyed section, even at a cut.
        chartX=sel(use,x,chartX);
        chartZ=sel(use,z,chartZ);
        F facing=hi(.031f,absF(s.incident.z));
        F w=hi(.00037f,footprint);
        F dx=w*sqrtF(1+sq(s.incident.x/facing));
        F dz=w*sqrtF(1+sq(s.incident.y/facing));
        F span=hi(dx,dz);
        F district=yard::Finish::dice(style,route.ward+1.273f);
        F ore=yard::Finish::dice(route.ward,39.17f+style);
        F pale=sat(.29f*route.demand+.624f*district-.092f);
        V local=coast?mix(V(.479f,.448f,.399f),V(.717f,.69f,.636f),pale):
                      mix(V(.304f,.273f,.256f),V(.481f,.441f,.402f),pale);
        V sand=coast?V(.732f,.671f,.557f):V(.67f,.54f,.383f);
        V slate=coast?mix(V(.328f,.383f,.387f),V(.437f,.386f,.352f),ore):
                      mix(V(.249f,.219f,.202f),V(.374f,.353f,.326f),ore);
        V base=mix(local,slate,.112f+.101f*ore);
        V color=base;
        F iron=0,wear=0,apron=0;
        // Straight courses of dressed stone, one supply per district.
        // Changes in saw size affect both the tint and recessed joint.
        Courses bond(x,z,coast,s.origin);
        F course=bond.height,block=bond.width;
        F row=bond.row,col=floorF(bond.lengthwise/block);
        F fine=smooth(1.14f,.293f,hi(dx/block,dz/course));
        F batch=yard::Finish::dice(floorF((col+ore)*.17f)+style*11.f,floorF(row*.33f)+route.ward);
        F chip=yard::Finish::dice(col+route.ward*43.f,row+style*7.f);
        // Two independent cuts sharing the footprint have the ward's
        // mean pigment at their boundary. Integrate the central sample
        // as a linear ramp between the opposing half-pixel intervals.
        F left=sat((2.f*block/dx)*absF(frac(bond.lengthwise/block+.5f)-.5f));
        F bottom=sat((2.f*course/dz)*absF(frac(z/course+.5f)-.5f));
        F interior=left*bottom;
        F tint=(chip-.5f)*fine*interior;
        F sample=(batch-.5f)*smooth(2.84f,.541f,span/course)*interior;
        // A 65-per-metre mineral octave has no residual amplitude
        // above .867 cycles in this footprint.
        F speck=0;
        if(any(use&(span<.014f)))speck=Graft::octave(x,z,span,65.f);
        F roughness=.691f+.116f*tint+.117f*sample+.063f*speck;
        // The long bedding seam is common to both courses. Staggered
        // head joints resolve to their expected area at a row cut.
        F cross=Inlay::repeat(bond.lengthwise,block,bond.gap,dx);
        F continuous=coast?.009f:.023f;
        F mortar=continuous/(course*(coast?1.96f:1.871f));
        F grout=hi(mix(mortar,cross,bottom),Inlay::repeat(z,course,continuous,dz));
        if((kerbside::streets()&2)&&any(use&(span<42.f)&(w<22.f))){
            // An avenue and the breakwater define the two long walks.
            // Their widths follow local commerce and service access.
            // The common island datum continues across each chamfer.
            auto plot=route.enabled>.5f;
            auto coastLine=route.shore<999.f;
            auto bearing=use&(s.kind<.5f);
            F dock=sel(coastLine,route.shore,s.extents.y-absF(s.coordinates.y));
            F avenue=lo(absF(route.u)-10.163f,absF(route.v)-9.163f);
            F quay=sel(coastLine,2.48f+2.41f*ore+1.351f*route.demand,F(.614f));
            F margin=2.378f+.761f*route.demand;
            F inland=sel(plot,avenue-margin,F(2000.f));
            F clear=sel(coastLine|bearing,lo(dock-quay,inland),F(2000.f));
            // A forecourt follows actual neighbouring plot lines.
            // Merge its offset with the quay before cutting the drain.
            F setback=kerbside::Courts::setback(coast,
                          sel(use&(span<42.f)&(w<22.f),route.precinct,F(-1.f)),x,z);
            F verge=setback-(1.936f+.882f*route.demand+.928f*ore);
            clear=lo(clear,verge);
            F width=hi(.00037f,span);
            // The broad loading apron uses denser aggregate than the
            // courts against the occupied buildings. Even when a wide
            // footprint has lost the joints, the two supplies retain
            // their measured extent between real plot and shore lines.
            F yard=1.f-Inlay::positive(setback-(7.16f+4.19f*route.demand),width);
            F front=1.f-Inlay::positive(inland-(6.07f+3.031f*district),width);
            F dockside=mask(1.f-Inlay::positive(dock-(8.932f+12.84f*ore),width),coastLine);
            F transport=hi(dockside,.762f*front);
            F resolve=smooth(42.f,9.f,span)*smooth(22.f,5.1f,w);
            V porphyry=coast?V(.407f,.308f,.243f):V(.373f,.287f,.236f);
            V grit=mix(slate,porphyry,district*.586f);
            V quartz=mix(sand,local,.514f);
            V apronStone=mix(base,grit,.389f+.249f*transport);
            apronStone=mix(apronStone,quartz,yard*(.756f-.313f*transport));
            F order=mask(resolve,coastLine);
            base=mix(base,apronStone,order);
            roughness=roughness+order*(.046f*transport-.067f*yard);
            // The broad grade survives the small mouldings. Beyond 5 m
            // the common band weight vanishes. Inside that footprint
            // the last strip ends before .60+2.50 m, and heel wear
            // ends at clear=4.60-1.236 m. The rounded street threshold
            // lies inside the same approach.
            color=base;
            auto unbounded=plot&(route.shore>998.5f);
            if(any(use&(span<5.f)&((clear<3.5f)|unbounded))){
                V oxide=kerbside::aggregate(coast,style,route.ward);
                F hand=1.f-Inlay::positive(clear,width);
                F bed=Inlay::stripe(clear-.194f,.388f,width);
                F border=Inlay::stripe(clear-.501f,.193f,width);
                F guide=Inlay::stripe(clear+.288f,.083f,width);
                F quayEdge=mask(1.f-Inlay::positive(dock-.683f,width),coastLine);
                F busy=1.f-smooth(1.f,4.6f,absF(clear+1.236f));
                F path=smooth(4.93f,.812f,span);
                V stone=mix(local,slate,.36f+.38f*ore);
                V tile=mix(local,oxide,.248f+.237f*district);
                V dress=mix(base,mix(stone,tile,district),hand);
                F porch=1.f-Inlay::positive(verge,width);
                V ash=mix(slate,oxide,.224f+.149f*ore);
                dress=mix(dress,mix(ash,stone,.349f),.592f*porch);
                dress=mix(dress,stone,quayEdge);
                dress=mix(dress,tile,bed);
                dress=mix(dress,sand,sat(.592f*border+.46f*guide));
                route.thresholds(dx,dz,span,oxide,sand,dress);
                color=mix(base,dress,path);
                wear=path*busy;
                apron=path*hand;
                // Keep the continuous heel of the drain on the lower side.
                // Only the slats and cover bolts repeat along its length.
                if(any(use&(span<5.f)&(absF(clear+.173f)<.193f+width))){
                    F trench=Inlay::stripe(clear+.173f,.17f,width);
                    F web=Inlay::stripe(clear+.173f,.109f,width);
                    F slot=Inlay::repeat(x-z,.119f,.043f,dx+dz);
                    F joint=Inlay::repeat(x-z,1.9f,.014f,dx+dz);
                    F cut=coast?mask(slot,coastLine|bearing):.17f*slot;
                    iron=path*trench;
                    V casting=coast?V(.351f,.353f,.326f):V(.491f,.464f,.413f);
                    // The slotted web ends at a transverse joint. Their
                    // dark fractions cannot both occupy the same surface.
                    F open=mix(1.053f-.797f*web*cut,F(.428f),joint);
                    color=mix(color,casting*open,iron);
                }
            }
        }
        // Avoid a fine seam through a continuous metal cover. At a
        // distant view only the mean mineral and drainage tint remain.
        F variation=1.f+(.196f+.073f*bond.edge)*tint+.139f*sample+.152f*speck;
        V mineral=V(1.f+.042f*sample,1.f,1.f-.064f*sample);
        F gain=variation*(1.f-.387f*grout);
        color=mix(color*mineral*gain,color,iron);
        F fade=smooth(6.f,1.f,w);
        paint=sel(use,mix(base*.982f,color,fade),paint);
        metallic=sel(use,.013f+.649f*iron,metallic);
        rough=sel(use,roughness-.116f*wear-.043f*apron-.193f*iron,rough);

    }
};
}
