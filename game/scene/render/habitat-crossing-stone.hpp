#pragma once
#include "habitat-crosswalk.hpp"
namespace peri::metropolis::kerbside {
// A coloured wearing course, fired using the local district recipe.
// The same high-contrast aggregates mark a covered court, a side
// street or the mouth of a crossing. Public markers stay in metres.
inline V aggregate(bool sea,F style,F ward){
    F tint=yard::Finish::dice(style,1.273f);
    F batch=yard::Finish::dice(ward,13.43f);
    V warm=sea?V(.629f,.247f,.128f):V(.518f,.176f,.084f);
    V cool=sea?V(.106f,.357f,.338f):V(.279f,.306f,.391f);
    return mix(warm,cool,smooth(.328f,.684f,tint))*(.84f+.31f*batch);
}
struct Crossing:Inlay {
    Approach site;
    F cut,pass,arm,corner,position,sweep,branch,gate,opening;
    V oxide;
    void locate(F section,F data,F x,F z,F B,F& end,F& along,F dx,F dz,bool sea,F disk){
        site=Approach(section,data,x,z,B,sea,disk);
        // Anchor bends to the tangent, allowing the tyre margin to
        // overlap the adjoining running pad without moving a crossing.
        F past=mask(.396f,(site.gauge>3.f)&(site.gauge<3.2f)&(disk<.5f));
        end=end-past;
        along=along-past;
        oxide=aggregate(sea,site.tone,site.ward);
        F u=site.t+site.Y*site.slope;
        F scale=1.f/sqrtF(1.f+sq(site.slope));
        F focus=absF(u)*scale;
        F across=scale*(dx+absF(site.slope)*dz);
        cut=absF(site.t)-site.reach;
        // The crossing aligns with a footpath of the actual branch.
        // Narrow arms use their single path, avenues have wider mouths.
        F band=sel(site.half>7.f,F(6.061f),sel(site.half>4.f,F(7.53f),F(2.658f)));
        F width=sel(site.half>7.f,F(1.95f),sel(site.half>4.f,F(1.62f),F(1.11f)));
        F clear=smooth(.04f,1.37f,site.reach-absF(site.t));
        F side=stripe(focus-band,width,across)*clear;
        F keeper=stripe(end-4.91f,2.307f,dx);
        auto regional=site.gauge>4.5f;
        regional=regional&(site.gauge<4.6f);
        F distance=absF(site.t)-site.half;
        // Match the flat shared apron through the mouth of a branch.
        // On perimeter streets only the landward bank receives a road.
        F radius=sel(site.half>7.f,F(4.7f),sel(site.half>4.f,F(4.56f),F(1.75f)));
        F turn=hi(0.f,1.f-absF(site.Y)/site.gauge);
        F flare=.859f*turn*(2.f-turn);
        F curve=focus-radius+(.26f-flare);
        auto land=(site.bend<.001f)|(site.Y>.0f);
        gate=mask(smooth(.32f,-.132f,curve)*clear,land);
        opening=mask(smooth(.26f,-.26f,curve)*clear*sat(2.f*site.Y),site.bend>.001f);
        // The transfer terrace has real ceramic bars. The transfer
        // arms share their warning patch, without a second painted one.
        pass=sel(regional,stripe(absF(site.t)-7.53f,1.62f,dx),hi(keeper,side));
        arm=hi(smooth(4.6f,-.2f,cut),mask(smooth(10.3f,4.2f,end),site.gauge<4.5f));
        sweep=hi(0.f,site.bend-end);
        corner=6.f-sqrtF(sq(sweep)+sq(6.f-site.Y));
        position=sel(site.bend>0.f,absF(corner),absF(site.Y));
        // Recover Concourse's two 2.01 m offsets and its semicircles.
        // Each end of the formed road is .06 m inside the lot extent.
        if(any(section>6.5f)){
            F lead=hi(0.f,8.44f-end);
            sweep=sel(section>6.5f,lead,sweep);
            position=sel(section>6.5f,sqrtF(sq(lead)+sq(z)),position);
        }
        branch=smooth(2.05f,-.31f,distance);
    }

    // One directed lane and one rolling arc on each of the eight
    // seafront edges. A wider interior avenue has two movement lanes.
    // The paint is interrupted through each real mouth of the network.
    void motor(F gauge,F z,F end,F along,F dx,F dz,F tone,F paint,
               F section,V chalk,V& bed,F& polish){
        auto quay=(gauge>3.f)&(gauge<3.2f);
        auto main=gauge>4.65f;
        // The transfer pair carries two opposing vehicles. Its clear
        // width follows the true lane centres, unlike a local alley.
        F road=sel(quay,F(2.034f),sel(gauge>4.f,sel(main,F(3.892f),F(3.97f)),F(1.421f)));
        F control=hi(smooth(11.6f,1.2f,cut),smooth(12.1f,4.1f,end));
        // Long, shallow loading pockets recede at every pedestrian
        // approach. A smooth radius removes the hard corner at a bay.
        F scale=24.f+13.f*tone+4.f*site.demand;
        F phase=(frac((along+site.ward*.43f)/scale)-.5f)*scale;
        F bay=smooth(8.82f,4.94f,absF(phase));
        F opening=sel(quay,.274f+.269f*bay,sel(gauge>4.f,.143f+.199f*bay,F(.036f)));
        F edge=road+opening-(opening+sel(quay,F(.138f),F(.17f)))*control;
        F left=position-edge;
        F v=dz+dx*(.097f+.16f*control+.17f*sat(sweep));
        if(any(section>6.5f))
            v=sel(section>6.5f,hi(.00037f,(sweep*dx+absF(z)*dz)/hi(.013f,position)),v);
        if(any(left+.083f+.5f*v>0.f)){
            F apron=positive(left,v)*(1.f-gate);
            F sett=repeat(along,.236f,.014f,dx);
            F joint=repeat(position,.164f,.012f,v);
            F gaps=hi(sett,joint)*smooth(.391f,.064f,hi(dx,v));
            F boundary=smooth(.514f,.12f,absF(left));
            V inset=mix(oxide,chalk,.084f+.132f*control);
            V pavement=mix(bed,inset,.52f+.37f*control)*(1.f-.53f*gaps);
            bed=mix(bed,pavement,apron);
            // Flush bronze channel and a broken pale edge leave the full
            // rolling path of a feeder open through an oblique bend.
            F brass=stripe(left-.118f,.066f,v);
            F curb=stripe(left+.029f,.083f,v);
            F dot=repeat(along,2.82f,.47f,dx);
            F margin=sat(1.f-.78f*pass-.42f*branch)*(1.f-gate);
            bed=mix(bed,V(.932f,.613f,.218f),brass*.75f*margin);
            bed=mix(bed,chalk,curb*(.46f+.52f*dot)*margin*paint);
            F scuff=repeat(along+.61f,1.67f,.103f,dx)*boundary;
            polish=mix(polish,.491f+.14f*gaps-.031f*scuff,apron);
        }
        if(any(main&(site.half>7.f)&(absF(site.t)<4.8f))){
            // The same square meets either principal approach at the same
            // radius. Direction-independent rings agree at equal-height
            // overlapping lanes, even if a different solid wins a ray.
            F r=sqrtF(sq(site.t)+sq(site.Y));
            F footprint=hi(.00037f,(absF(site.t)*dx+absF(site.Y)*dz)/hi(.013f,r));
            F size=sel(main,F(4.57f),sel(quay,F(2.287f),F(1.573f)));
            F court=mask(smooth(.17f,-.11f,r-size),main&(site.half>7.f));
            F q=sat(2.f*absF(site.t*site.Y)/hi(.048f,sq(r)));
            F lobe=1.f-2.f*sq(q);
            // Both through roads commission the same court from the
            // ward. The orientation-independent fourth and eighth
            // harmonics continue round any of its four approaches.
            F star=2.f*sq(lobe)-1.f;
            F low=.572f+.112f*star;
            F high=.563f-.149f*lobe+.061f*star;
            F petals=.537f+.132f*lobe+.061f*star;
            F outline=sel(tone<.389f,low,sel(tone<.726f,high,petals));
            F figure=r-size*outline;
            F wedge=smooth(.218f,-.176f,figure);
            F ring=stripe(figure,.093f,footprint);
            F inside=stripe(figure+.217f,.061f,footprint);
            F settRing=repeat(r,.176f,.012f,footprint)*smooth(.34f,.097f,footprint);
            V hub=mix(oxide*.68f,oxide*.51f+chalk*.24f,wedge)*(1.f-.426f*settRing);
            hub=mix(hub,chalk,hi(ring,inside)*.67f);
            bed=mix(bed,hub,court*(.56f+.19f*paint));
        }
        F bar=0.f;
        if(any(main))bar=mask(stripe(z,.089f,dz)*repeat(along,6.f,2.1f,dx)*
                   smooth(.3f,2.3f,cut)*smooth(6.7f,9.3f,end),main);
        if(any(quay)){
            // Directed chevrons face increasing chart x, as Fleet::at
            // does. The pair belongs to a straight, uninterrupted reach.
            F rib=absF(phase-1.09f+.89f*absF(z));
            F arrow=stripe(rib-.43f,.179f,dx+.89f*dz)*stripe(z,1.19f,dz);
            F reveal=smooth(5.1f,10.6f,end)*smooth(.92f,4.9f,cut);
            bar=hi(bar,mask(arrow*reveal*.87f,quay));
        }
        F crossing=0.f;
        if(any(pass>0.f))crossing=pass*repeat(z,.647f,.311f,dz);
        F stripes=mask(hi(bar,crossing),section<2.5f);
        bed=mix(bed,chalk,paint*stripes);
    }
    // A transfer arm spans x = +/-5.44 on the upper terrace and
    // starts at |z| = 4.475. Follow the actual 6.31 m walk and widen
    // its crossing into the waiting court. Its service edge lies on
    // the same grade as the rest of the arm.
    static __attribute__((noinline)) void landing(F data,F x,F z,F B,F dx,F dz,
            bool sea,F dusk,F weight,V& paint,F& tin,F& polish,V& emit){
        F code=floorF(data);
        F ward=hi(0.f,code-float(terminal));
        F hand=sel(data-code>.25f,F(-1),F(1));
        F u=hand*z+B,v=absF(x);
        F end=2.f*B-u;
        F through=u-(6.31f-4.475f);
        F t=yard::Finish::dice(ward,13.43f);
        V oxide=aggregate(sea,frac(ward*.125f)*8.f,ward);
        V stone=sea?V(.651f,.584f,.496f):V(.512f,.399f,.307f);
        V metal=sea?V(.853f,.514f,.137f):V(.778f,.637f,.349f);
        V tar=sea?V(.164f,.171f,.167f):V(.217f,.159f,.129f);
        F stretch=hi(dx,dz);
        F path=smooth(2.4f,.79f,absF(through));
        F threshold=smooth(3.21f,.54f,end);
        F shoulder=3.78f-.721f*path-.213f*threshold+.163f*t;
        F d=v-shoulder,span=dx+.662f*dz;
        F apron=positive(d,span);
        F band=stripe(through,1.319f,dz);
        F join=hi(apron,hi(.714f*band,.417f*threshold));
        F row=floorF(through/.246f);
        F along=x+frac(row*.5f)*.212f;
        F stoneId=yard::Finish::dice(floorF(along/.424f),row+ward);
        F joint=hi(repeat(through,.246f,.012f,dz),repeat(along,.424f,.012f,dx));
        F resolved=smooth(.74f,.067f,stretch);
        F street=yard::Finish::dice(floorF(u*.317f),floorF(x*.71f)+ward);
        F rubbed=smooth(.53f,.077f,absF(absF(through)-.431f));
        V base=tar*(.937f+.149f*street-.116f*rubbed);
        V edging=mix(oxide,stone,.172f+.366f*band);
        V blocks=edging*(.831f+.36f*stoneId*resolved)*(1.f-.651f*joint*resolved);
        V bed=mix(base,blocks,join);
        F curb=stripe(d-.063f,.078f,span);
        F rail=stripe(d+.101f,.037f,span);
        F inlet=repeat(u,.176f,.052f,dz)*stripe(d-.214f,.137f,span);
        F warning=band*stripe(v-4.847f,.431f,dx);
        F studs=repeat(through,.058f,.031f,dz)*repeat(x,.058f,.031f,dx);
        F rim=stripe(absF(through)-.826f,.105f,dz);
        F seam=hi(rail,rim*(1.f-apron));
        bed=mix(bed,V(.779f,.732f,.613f),hi(.71f*seam,.311f*threshold));
        bed=mix(bed,metal,curb*.749f);
        bed=mix(bed,V(.112f,.149f,.157f),inlet*.841f);
        bed=mix(bed,mix(metal,stone,studs),warning*.934f);
        paint=mix(paint,bed,weight);
        polish=mix(polish,.611f-.117f*rubbed+.053f*joint-.188f*curb,weight);
        tin=mix(tin,.039f+.392f*hi(curb,warning),weight);
        if(options()&4){
            F mark=repeat(u,1.263f,.148f,dz)*stripe(d+.101f,.068f,span);
            V lamp=sea?V(1.13f,.623f,.218f):V(.423f,.733f,.958f);
            emit=mix(emit,lamp*((.034f+.82f*sq(dusk))*sqrtF(mark)),weight);
        }
    }

    // The local path stays full-width. The border expands into a
    // shell of radial setts opposite each gathering place and opens
    // out at the surveyed break in the kerb.
    void path(F clear,F along,F gauge,F inner,F& outer,F& lift,F& slope){
        lift=slope=0.f;
        if(any(clear>2.65f)){
            F pitch=11.f+9.3f*yard::Finish::dice(site.ward,site.tone+11.f);
            F u=(along+site.ward*.527f)/pitch;
            F i=floorF(u),k=frac(u)-.5f;
            F roll=yard::Finish::dice(i+17.f,site.ward);
            F tide=sq(sat(1.f-4.f*sq(k)));
            F width=mask(.267f+.249f*roll,clear>2.65f);
            F wave=width*tide*(1.f-.61f*arm);
            lift=wave;
            slope=(-16.f*k*sat(1.f-4.f*sq(k)))*width*(1.f-.61f*arm)/pitch;
        }
        F promenade=sel(gauge>4.f,lo(clear-.246f,2.38f+.25f*site.demand),clear-.235f);
        outer=hi(inner+.28f,promenade+lift+.197f*arm);
    }
    void paving(F side,F clear,F dx,F dz,F span,F gauge,F inner,
                F outer,F lift,F slope,F grit,V chalk,V& bed,F& tin,F& polish){
        F approach=pass;
        F outlet=side-inner-lift;
        F vault=side-outer;
        F width=dz+dx*(.061f+absF(slope));
        F threshold=smooth(.19f,-.21f,outlet);
        F outside=positive(vault,width);
        F foil=stripe(vault+.137f,.061f,width);
        F rim=stripe(vault-.037f,.128f,width);
        F border=hi(outside,threshold);
        F accent=hi(.49f*border,.84f*rim);
        V mosaic=oxide*(.843f+.286f*grit);
        bed=mix(bed,mosaic,accent*(.851f-.451f*approach));
        bed=mix(bed,chalk,foil*.69f);
        // Finer setts continue around an entrance. Their arc centre
        // belongs to the branch, with independent hands on each bank.
        F offset=sel(site.half>7.f,F(6.061f),sel(site.half>4.f,F(7.53f),F(2.658f)));
        F u=absF(site.t)-offset;
        auto square=(site.half>7.f)&(gauge>4.65f);
        F z=sel(square,absF(site.Y)-offset,side-.081f);
        F q=sqrtF(sq(u)+sq(z));
        F dr=hi(.00037f,(absF(u)*dx+absF(z)*dz)/hi(.013f,q));
        F size=sel(square,F(2.33f),lo(3.64f,clear+.43f));
        F splash=smooth(.17f,-.084f,q-size)*smooth(1.47f,.23f,span);
        if(any(splash>0.f)){
            // Clipped octants give the joint count on each course.
            // One eighth turns into the next at the same dry joint.
            F radius=hi(.17f,q);
            F theta=lo(absF(u),absF(z))/hi(.017f,hi(absF(u),absF(z)));
            F turn=theta*(1.f+.349f*(1.f-theta));
            F course=floorF(q/.149f);
            F n=hi(1.f,floorF((course+.5f)*.689f+.5f));
            F radial=repeat(q,.149f,.009f,dr);
            F dv=hi(.00037f,(absF(u)*dz+absF(z)*dx)/radius);
            F angular=repeat(turn*n,1.f,.061f,dv*5.91f);
            F hue=yard::Finish::dice(floorF(turn*n),course+site.ward);
            F wash=smooth(.22f,.054f,hi(dv,dr));
            F ring=stripe(q-size+.319f,.128f,dr);
            F courseA=repeat(q,.596f,.149f,dr);
            V stone=mix(chalk,oxide,.29f+.487f*courseA);
            V shell=stone*(.91f+wash*(.351f*(hue-.5f)-.548f*hi(radial,angular)));
            shell=mix(shell,V(.187f,.214f,.196f),ring*.863f);
            bed=mix(bed,shell,splash);
            polish=mix(polish,.532f+.084f*radial,splash);
        }
        tin=mix(tin,F(.281f),foil);
    }
};
}
