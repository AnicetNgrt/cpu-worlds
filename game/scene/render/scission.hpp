#pragma once
// The interval solver owns the outer envelope. This smaller relief shares
// its exact spall coordinates, so a chip on the outline continues as a
// contact on the lit face. Plane normals and the physical silhouette are
// still evaluated by the same solver as the optical shadow.
namespace scission {
struct Origin {
    V east=V(1,0,0),bedding=V(0,1,0);
    F age=.5f,phase=0,family=0,edge=1.f,cap=1.f;
};
// Chisel scars are increments of the advancing fracture front. Widths
// come from the side planes of this actual column. Growth is fast and
// closely spaced by a newly chilled surface, then approaches a common
// spacing deeper in the flow. Height and weathering vary independently
// at each increment, as do the exposed ends on successive faces.
struct Scar {V slope;F rough,parting;};
inline Scar scar(const Origin& s,V p,V up,V n,V d,F radius,F seed,F cone,F side){
    F edge=hi(.035f,s.edge);
    F pitch=edge*(.067f+.063f*s.age);
    F rise=s.cap-dot(p,up);
    F inward=hi(0.f,rise)+.074f*edge;
    F frontier=2.24f*edge;
    F depth=lo(inward,frontier);
    F root=sqrtF(frontier*depth);
    F growth=pitch*depth/root;
    // The projected differential follows the fracture's own slope,
    // including the long axis of a footprint near grazing incidence.
    V along=cross(n,up);
    F offset=dot(p,along)/edge;
    F facet=dot(n,s.east)*.327f+dot(n,cross(up,s.east))*.239f;
    F bend=(.13f+.21f*seed)*offset;
    F position=(inward-depth+2.f*root)/pitch+bend*offset+.246f*offset+facet+35.7f*seed;
    V gradient=up*(-1.f/growth)+along*((2.f*bend+.246f)/edge);
    gradient=gradient-n*dot(n,gradient);
    F width=cone*sqrtF(dot(gradient,gradient)+sq(dot(gradient,d)/hi(.066f,absF(dot(n,d)))));
    F gate=side*smooth(.52f,.116f,width);
    // The nearest arrest trace is contained in one interval. Its
    // maximum extent is strictly smaller than the random edge margin.
    F level=floorF(position);
    I id=addi(muli(toI(level),pitchX),ivec(0x429cf1ad));
    F turn=corner(id),old=corner(addi(id,ivec(-pitchX)));
    F q=position-level-.5f-.291f*turn;
    F blur=lo(.196f,sqrtF(.071f*.071f+.219f*sq(width)));
    F t=q/blur;
    F shoulder=hi(0.f,1.f-sq(t));
    F trace=gate*(.071f/blur)*smooth(-.71f,.27f,.31f*offset+corner(addi(id,ivec(0x2a713db4))));
    // A compact 0.63 mm chisel lip. Its tilt is the derivative
    // of its height after broadening to the ray aperture.
    F lip=lo(.00063f,.011f*radius*growth);
    F slope=(4.f*lip/radius)*trace*(t*shoulder)/blur;
    F rough=mix(old,turn,ease(sat(.5f+.5f*t)))*gate;
    return {gradient*slope,rough,sq(shoulder)*trace};
}

struct Parting {F cut,lip,hard;};
inline Parting joint(F level,F width,float mouth,int32_t key){
    F cell=floorF(level);
    I k=addi(muli(toI(cell),pitchX),ivec(key));
    F w=lo(.217f,sqrtF(mouth*mouth+.45f*sq(width)));
    F q=(level-cell-.5f-.269f*corner(k))/w;
    F core=hi(0.f,1.f-q*q);
    F yield=smooth(-.53f,.453f,corner(addi(k,ivec(0x2d98c781))));
    F gate=mouth/w*smooth(.32f,.082f,width)*yield;
    F hardness=mix(corner(addi(k,ivec(-pitchX))),corner(k),smooth(-1.f,1.f,q));
    return {sq(core)*gate,q*core*sq(gate),hardness*smooth(.65f,.15f,width)};
}
// A population of isolated inclusions. The rim of each clast or vesicle
// and its normal derive from the same ellipsoid. Even the widest
// resolvable projection stays inside its address, including at a seam.
struct Inclusion {F area,edge;V gradient;};
inline Inclusion clasts(V p,F width){
    V whole(floorF(p.x),floorF(p.y),floorF(p.z));
    I k=addi(addi(muli(toI(whole.x),pitchX),muli(toI(whole.y),pitchY)),muli(toI(whole.z),pitchZ));
    F a=corner(addi(k,ivec(0x74f39619)));
    F b=corner(addi(k,ivec(0x527c67e9)));
    F c=corner(addi(k,ivec(0x19bca761)));
    F size=corner(addi(k,ivec(0x5c48723c)));
    V delta=p-whole-V(.5f+.176f*a,.5f+.169f*b,.5f+.162f*c);
    V slope(delta.x*(1.18f+.143f*c),delta.y*(1.61f+.296f*a),delta.z*(1.21f+.156f*b));
    F r=.183f+.094f*size;
    F inv=1/sqrtF(.00006f+dot(slope,delta));
    F d=1/inv;
    F aperture=lo(.048f,.018f+.476f*width);
    F exposure=smooth(-.62f,.35f,size-.36f*b)*smooth(.156f,.029f,width);
    F q=sat(.5f+.5f*(r-d)/aperture);
    F edge=4.f*q*(1-q)*exposure;
    return {ease(q)*exposure,edge,slope*(inv*edge)};
}
struct Surface {
    V n;
    F sheets,chip,fleck,grain,crack,weather,lens,polish,vent;
};
__attribute__((noinline)) inline Surface survey(int world,const Origin& site,V p,V up,V n,V d,
            F radius,F seed,F cone){
    // Grain growth is referenced to the width of the parent clast. A
    // lamina instead cuts across all pieces in the same site, measured
    // vertically in metres in its inclined coordinate frame.
    V u=site.east,v=cross(up,u),axis=site.bedding;
    F incidence=hi(.096f,absF(dot(n,d)));
    F width=cone*sqrtF(1+.277f*(1.f/sq(incidence)-1));
    V s=p+V(3.71f*seed,6.11f*seed,1.31f*seed);
    F a=noise(s*3.27f);
    F b=noise(s*8.92f+V(.34f*a,.28f*a,-.43f*a));
    F panel=dot(p,axis);
    F x=dot(p,u),y=dot(p,v);
    F ring=site.phase+panel*radius;
    F first=smooth(.139f,.024f,width);
    F rock=a*smooth(.318f,.082f,width);
    F flake=b*first;
    F fine=0,grain=0;
    V feature=V(x*31.7f,y*35.2f,panel*62.1f)+V(6.7f*seed,8.52f*seed,5.12f*seed);
    if(any(width<.037f))fine=noise(feature)*smooth(.037f,.007f,width);
    if(any(width<.0085f))grain=noise(feature*4.371f)*smooth(.0085f,.0019f,width);
    F gap,erosion;
    if(world==2){
        gap=a+.19f*b+.061f;
        erosion=.112f;
    }else if(world==3){
        gap=a+.35f*b;
        erosion=.063f;
    }else{
        gap=.411f*a-.493f*b+.149f;
        erosion=.084f;
    }
    F w=sqrtF(sq(erosion)+sq(4.21f*width));
    F notch=bell(gap/w)*(erosion/w)*first;
    F top=sat(dot(n,up));
    F parting=0,clast=0,polish=0;
    F pigment=.36f+.22f*site.age+.091f*(seed-.5f)+.194f*rock+.107f*flake+.171f*fine+.196f*grain;
    V relief(0);
    auto reliefAt=[&](V normal,Parting cut,F weight){
        parting=parting+weight*cut.cut;
        pigment=pigment+weight*(.144f*cut.hard-.085f*cut.lip);
        relief=relief-normal*(1.64f*weight*cut.lip);
    };
    if(any(width<.154f)){
        if(world==2){
            F bedded=sel(absF(site.family-1.f)<.5f,F(1),F(0));
            F breccia=sel(absF(site.family-2.f)<.5f,F(1),F(0));
            // An exfoliation shell runs just below the cap. A younger
            // joint penetrates it from a corner and exposes fresh rock.
            F k=.189f+.126f*seed;
            F shell=panel+k*(x*x+y*y)-.163f*a-.043f*b;
            F pitch=4.47f+3.46f*seed;
            V radial=axis+(u*x+v*y)*(2*k);
            auto rind=joint(shell*pitch+2.7f*seed,width*pitch,.077f,0x2976149b);
            F saved=sat(.442f+.89f*b-.36f*top+.347f*fine);
            reliefAt(radial,rind,saved*first*(.97f-.751f*bedded-.377f*breccia));
            V strike=u+v*(.611f-seed)+axis*.227f;
            auto split=joint(dot(p,strike)*3.84f+.057f*flake+seed*3.91f,width*3.84f,.043f,0x3c6718b1);
            reliefAt(strike,split,first*sat(.627f+.551f*rock+.337f*top-.451f*parting));
            F interval=.343f+.291f*site.age;
            auto bed=joint(ring/interval+.074f*flake+.135f*rock,width*radius/interval,.071f,0x6bb2a79d);
            reliefAt(axis,bed,bedded*first*sat(.633f-.4f*top+.497f*rock-.284f*flake));
            clast=.51f*breccia;
            pigment=pigment+(.077f*breccia-.09f*bedded)*first+.133f*notch;
        }else if(world==3){
            F glass=sel(absF(site.family-5.f)<.5f,F(1),F(0));
            F column=sel(absF(site.family-3.f)<.5f,F(1),F(0));
            F side=first*column*smooth(.72f,.28f,absF(dot(n,up)));
            if(any(side>0.f)){
                auto chisel=scar(site,p,up,n,d,radius,seed,cone,side);
                relief=relief+chisel.slope;
                pigment=pigment+chisel.rough*.119f;
                parting=parting+chisel.parting*.284f;
            }
            F interval=.234f+.413f*site.age;
            // Episodes of thermal contraction across a cooling front.
            // Their pitch is shared by the wall and its neighboring cap.
            F level=ring/interval+.173f*flake+.306f*rock+.19f*sq(x)+.133f*seed*y;
            auto growth=joint(level,width*radius/interval,.081f,0x4b7821cf);
            F flank=1.f-.841f*top;
            F broken=smooth(-.18f,.61f,.133f-.71f*flake+.697f*rock+.281f*fine);
            reliefAt(axis,growth,flank*first*(.289f+.443f*column-.619f*side)*broken);
            F chip=dot(p,u+v*.464f)+.28f*panel;
            auto shell=joint((chip-.117f*rock+.044f*flake)*4.41f+seed,width*4.41f,.046f,0x7d13cc91);
            reliefAt(u+v*.464f+axis*.28f,shell,first*sat(.354f+.31f*top-.157f*column-.61f*flake));
            clast=.361f+.377f*glass+.381f*top;
            polish=glass*sat(.519f+.71f*rock-.246f*flake)*first;
            pigment=pigment+(-.136f*glass+.061f*growth.hard*flank*(1.f-side))*first+.134f*notch;
        }else{
            F shard=sel(absF(site.family-8.f)<.5f,F(1),F(0));
            F interval=.401f+.674f*site.age;
            auto layer=joint(ring/interval+.103f*flake+.261f*rock+.41f*x*y,width*radius/interval,.147f,0x319c8221);
            reliefAt(axis,layer,first*sat(.237f+.461f*rock-.33f*flake-.135f*top));
            pigment=pigment-.197f*shard*first;
        }
    }
    if(world!=4&&any(width<.018f)){
        F stretch=world==2?F(11.13f):F(18.63f);
        V local=V(x,y,panel)*stretch+V(seed*4.61f,seed*6.14f,seed*7.6f);
        auto pore=clasts(local,width*stretch);
        F force=sat(clast+.429f-.391f*flake);
        V tilt=u*pore.gradient.x+v*pore.gradient.y+axis*pore.gradient.z;
        if(world==2){
            relief=relief+tilt*(.391f*force);
            pigment=pigment+force*(.31f*pore.area+.079f*pore.edge);
        }else{
            relief=relief-tilt*(.683f*force);
            pigment=pigment+force*(.179f*pore.edge-.249f*pore.area);
        }
        clast=force*pore.area;
    }else clast=0;
    V face=relief+u*(.128f*fine+.169f*grain)+v*(.17f*fine-.073f*grain);
    face=face-n*dot(face,n);
    V perturbed=n+face*(1.f/sqrtF(1.f+dot(face,face)));
    perturbed=norm(perturbed-d*hi(0.f,.001f+dot(perturbed,d)));
    F crack=sat(.553f*notch+.693f*parting);
    F vent=notch*sat(1.03f-.36f*top+.213f*flake);
    return {perturbed,rock,flake,fine,grain,crack,sat(pigment),clast,polish,vent};
}
}
