#pragma once
// Volcanic ground from seven metres down to one centimetre: broken plates and blocks where rock lies open, runnels, slag and pebbles where ash is loose. Every size ends before a pixel loses it.
namespace clinker {
inline V near(const Frame& frame,V dp,F footprint,V ng,V n,const volcano::Rock& rock,F slope,F share,F grain,F& tone,F h=F(0.f)){
    tone=F(1.f);
    if(!any(footprint<14.f))return ng;
    const F cut=volcano::wall(rock,slope),bare=share*hi(cut,sat(1.15f-rock.ash)*(.40f+.60f*smooth(.90f,.25f,rock.age))),loose=share*sat(1.4f*rock.ash-.2f)*(1.f-cut);
    V slab(0),edge(0),chip(0),crumb(0),raft(0);
    const F aa=bare*(1.f-cut)*smooth(.80f,.40f,rock.age)*smooth(.35f,.10f,rock.ash);      // a flow that moved on under its own skin: the skin is broken into rafts and blocks, nothing of it is smooth
    const auto floe=mineral::fracture(frame,dp,footprint,9,0x5ea1c3d7u,.5f*grain,&raft);
    const auto plate=mineral::fracture(frame,dp,footprint,10,0x2c7b91e3u,.3f*grain,&slab),big=mineral::fracture(frame,dp,footprint,11,0x1d3f7a5bu,.35f*grain,&edge),small=mineral::fracture(frame,dp,footprint,12,0x77e1c043u,0.f,&chip),fine=mineral::fracture(frame,dp,footprint,13,0x35d0a96fu,0.f,&crumb);
    const auto heave=mineral::read(frame,dp,footprint,10,0x3c5512e9u),lump=mineral::read(frame,dp,footprint,11,0x64b20f3du),grit=mineral::read(frame,dp,footprint,12,0x5a11d30fu),sand=mineral::read(frame,dp,footprint,13,0x2b0c9d71u);
    // Rock breaks open only where it cooled fast or was bent: cracks come in patches, long ones die out, and rubble fills others.
    const F split=smooth(-.10f,.45f,.8f*heave.value+.4f*lump.value),torn=smooth(-.15f,.50f,.7f*lump.value-.4f*heave.value+.3f*grain);
    // Ridges pushed up across the flow carry the biggest blocks; between them lies fine clinker.
    const F push=smooth(-.25f,.45f,.75f*floe.field+.55f*rock.form+.25f*heave.value),rough=aa*(.45f+.55f*push);
    // One stone in five of the small cells lies on the ash as slag.
    const F slag=loose*smooth(.35f,.62f,small.field)*small.filter,pebble=loose*smooth(.30f,.55f,fine.field)*fine.filter;
    // Bombs and torn blocks of one to two metres lie in swarms on the ash, half sunk; between them the wind has made low waves.
    const F bomb=loose*smooth(.50f,.66f,big.field+.25f*heave.value+.12f*grit.value)*big.filter;
    ng=mineral::lean(ng,ng,slab*(.060f*split)+edge*(.035f+.070f*torn)+chip*.10f+crumb*.07f+heave.rise*.05f+grit.rise*.05f+sand.rise*.035f,bare);
    ng=mineral::lean(ng,ng,raft*(.20f*push)+slab*(.20f*push)+edge*(.17f+.10f*push)+chip*(.13f)+crumb*.06f+heave.rise*.09f+lump.rise*.08f,rough);
    ng=mineral::lean(ng,ng,heave.rise*.045f+lump.rise*.055f+grit.rise*.045f+sand.rise*.045f+edge*(.42f*bomb)+chip*(.05f*bomb+.12f*slag)+crumb*(.09f*pebble),loose);
    tone=1.f+bare*(.13f*plate.field+.17f*big.field+.16f*small.field+.12f*fine.field+.10f*sand.value-.40f*split*plate.aperture(.004f+.022f*split)-.58f*torn*big.aperture(.012f+.034f*torn)-.42f*small.aperture(.055f)-.25f*fine.aperture(.06f))
            +rough*(.12f*floe.field+.20f*plate.field+.16f*big.field+.10f*lump.value-.55f*floe.aperture(.012f+.030f*push)-.62f*plate.aperture(.020f+.045f*push)-.45f*big.aperture(.045f))
            +loose*(.09f*lump.value+.10f*grit.value+.12f*sand.value+.07f*heave.value-.15f*bomb*(1.f+.5f*small.field)-.34f*slag*(1.f-bomb)-.22f*pebble*(1.f-bomb));
    // Steeper than loose ash can lie, rock comes through it: first in patches, then over the whole face; stones that broke off lie below.
    const F crag=share*(1.f-cut)*smooth(.62f,1.02f,slope+.30f*floe.field+.22f*heave.value-.10f*rock.ash);
    if(any(crag>.01f)){
        ng=mineral::lean(ng,ng,raft*.24f+slab*.20f+edge*(.07f+.07f*torn)+chip*.05f+heave.rise*.07f,crag);
        tone=tone*(1.f+crag*(.12f*plate.field+.12f*big.field-.42f*floe.aperture(.020f)-.40f*plate.aperture(.022f)-.25f*big.aperture(.030f)));
    }
    // In a crater wall hard beds stand out as ledges and soft ones are worn back: a dark hollow under each ledge, blocks along the joints.
    if(any(cut>.01f)){
        const F y=h+11.f*mineral::read(frame,dp,footprint,8,0x6c1e52d3u).value+4.f*mineral::read(frame,dp,footprint,9,0x19d7a34fu).value+.8f*heave.value+.25f*lump.value;
        F lean_=0,hollow=0;
        const float size[3]={26.f,7.1f,1.9f},deep[3]={.95f,.90f,.70f};
        for(int k=0;k<3;k++){
            const F seen=smooth(size[k]*.10f,size[k]*.025f,footprint);if(!any(seen>0.f))continue;
            const F u=y*(1.f/size[k])+float(k)*31.f,px=footprint*(1.f/size[k]),up_=volcano::beds(u+.11f,px),down=volcano::beds(u-.11f,px),step_=(down-up_)*seen;      // softer above = 0, hard = below
            lean_=lean_+step_*deep[k];hollow=hollow+hi(0.f,step_*-1.f)*deep[k];
        }
        const V climb=n-ng*dot(ng,n);
        ng=norm(ng+climb*(cut*1.75f*lean_)-(slab*.10f+edge*(.03f+.06f*torn)+chip*.05f)*cut);
        tone=tone*(1.f-cut*sat(.62f*hollow))*(1.f+cut*(.10f*plate.field+.10f*big.field));
    }
    tone=hi(.25f,tone);
    // No dent this small turns its back on the whole sky: the lean is pressed together softly, small ones stay as they are.
    V t=ng*(1.f/hi(.15f,dot(ng,n)))-n;t=t*(1.f/sqrtF(1.f+dot(t,t)*(1.f/.55f)));
    ng=norm(mix(ng,norm(n+t),share));
    return ng;
}
}
