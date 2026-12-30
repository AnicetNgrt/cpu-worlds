#pragma once
// Each tenant is an oriented floor plan behind its real opening.
// Intersections use the incoming primary or reflected ray in that frame.
// Metres, +Z into the room, Y from the interior floor.
namespace peri::metropolis {
struct Vitrine {
    F width;
    F edge(F distance,F footprint)const{return sat(.5f+distance/hi(.001f,footprint));}
    F band(F value,F start,F end,F footprint)const{
        return hi(0.f,edge(value-start,footprint)-edge(value-end,footprint));
    }
    F course(F v,float spacing,float thickness,F footprint)const{
        F d=(frac(v/spacing+.5f)-.5f)*spacing;
        F stripe=band(d,-.5f*thickness,.5f*thickness,footprint);
        return mix(stripe,thickness/spacing,smooth(.33f*spacing,.79f*spacing,footprint));
    }
    __attribute__((noinline)) V view(const colonies::Surface& s,F id,F night)const{
        auto profile=s.kind>2.5f;
        V incoming=s.incident;
        V d=V(incoming.x,sel(profile,incoming.z,incoming.y),hi(.0127f,-sel(profile,incoming.y,incoming.z)));
        F u=hi(.13f,s.extents.x),v=hi(.14f,sel(profile,s.extents.z,s.extents.y));
        F address=hi(0.f,s.origin-4194304.f);
        F style=floorF(address*(1.f/4096.f));
        F use=floorF(address*(1.f/512.f))-8*style;
        F seed=yard::Finish::dice(style+id,41.743f);
        F dark=yard::Finish::dice(style+id,74.319f);
        auto cafe=use<.5f;
        auto produce=absF(use-1)<.5f;
        auto lab=absF(use-2)<.5f;
        auto works=(use>2.5f)&(use<4.5f);
        auto home=use>5.5f;
        auto foyer=use>4.5f;
        auto warm=cafe|produce|home;
        F duty=(address-floorF(address*(1.f/256.f))*256.f)*(1.f/255.f);
        // Closing order varies with tenant, demand and district.
        // Work shifts overlap, clinics can remain lit after dark.
        F evening=(.161f+.39f*duty+.591f*dark)+mask(.19f,works|lab)+mask(.22f,home);
        auto vacant=frac(address*.5f)<.5f;
        F closure=mask(smooth(.03f,.266f,night-evening),vacant);
        F amount=duty*.58f+(.432f+.211f*seed);
        F sill=sel(works,.655f,sel(home,.167f,.374f));
        V p(s.coordinates.x,sel(profile,s.coordinates.z,s.coordinates.y)+v+sill,F(0));
        V light=mix(V(1.233f,.839f,.407f),V(.717f,.912f,1.076f),sel(warm,.012f+.223f*seed,.61f+.328f*seed));
        F depth=lo(8.f,2.14f+u*.36f+1.5f*seed+mask(2.f,foyer));
        F height=2.f*v+sill+.429f;
        F side=u+.41f;
        F tx=(side-signCopy(1.f,d.x)*p.x)/hi(.00013f,absF(d.x));
        F ty=sel(d.y>0,height-p.y,p.y)/hi(.00013f,absF(d.y));
        F tz=depth/d.z;
        F t=hi(0,lo(tx,lo(ty,tz)));
        auto back=(tz<tx+1.e-6f)&(tz<ty+1.e-6f);
        auto wall=(tx<tz)&(tx<ty+1.e-6f);
        auto ceiling=(ty<tx)&(ty<tz)&(d.y>0);
        auto floor=(ty<tx)&(ty<tz)&(d.y<0);
        V q=p+d*t;
        F f=width*(1.f+t*.116f);
        F a=sel(wall,q.z,q.x),b=sel(wall|back,q.y,q.z);
        F corner=lo(hi(0,side-absF(q.x)),hi(0,depth-q.z));
        F adjacent=sel(back,side-absF(q.x),sel(wall,depth-q.z,corner));
        F timber=course(a,.172f,.012f,f)+course(b,.96f,.021f,f);
        F gradient=.226f+.733f*sat(q.y/height);
        F sconce=1.f/(.28f+sq(q.x+u*.331f)+sq(q.y-.765f*height));
        V red=V(.74f,.167f,.048f),ink=V(.12f,.166f,.181f);
        V liner=mix(V(.61f,.529f,.445f),V(.489f,.623f,.672f),sel(works,seed,.226f*seed));
        F ambient=(.389f+.375f*gradient+.352f*sconce)*(1.f-.58f*timber);
        V c=liner*light*ambient;
        // A service door in the back wall and a shielded call light.
        F gate=lo((.49f+.233f*seed)-absF(a-u*(.294f+.357f*dark)),2.174f-b);
        F lit=band(gate,-.056f,-.031f,f);
        F entrance=edge(gate,f);
        V rear=mix(c,ink*light,entrance)+light*(lit*1.053f);
        F insets=.31f+.349f*course(a,.127f,.031f,f)+.168f*course(a,.359f,.017f,f);
        V walnut=mix(V(.133f,.077f,.056f),V(.416f,.202f,.071f),insets);
        rear=sel(foyer,rear*mix(V(.748f),walnut*4.3f,edge(-gate,f)),rear);
        c=sel(back,rear,c);
        V floorTint=mix(V(.146f,.134f,.104f),V(.303f,.279f,.255f),seed);
        F grout=hi(course(q.z,.717f,.014f,f),course(q.x,.717f,.014f,f));
        F pool=1.f/(.96f+sq(q.x-u*.271f)+sq(q.z-depth*.582f));
        c=sel(floor,floorTint*light*((1.f-.481f*grout)*(.578f+pool)),c);
        c=c*(.48f+.52f*smooth(0.f,.366f,adjacent));
        F lum=course(q.z+.23f,1.47f,.137f,f)*edge(u-.177f-absF(q.x),f);
        c=sel(ceiling,light*(.249f+1.371f*lum),c);
        // Objects nearest the viewer are composited last. Keep the
        // physical thickness of small items as the footprint changes.
        auto panel=[&](F z,F x,F y,F w,F h,V tint){
            if(!any(h>0))return;
            F range=z/d.z,dx=absF(p.x+range*d.x-x),dy=absF(p.y+range*d.y-y);
            F r=width*(1.f+.143f*range);
            F alpha=mask(band(dx,-w*.5f,w*.5f,r)*band(dy,-h*.5f,h*.5f,r),range<t);
            c=mix(c,tint,alpha);
            t=sel(alpha>.5f,range,t);
        };
        F edgeZ=depth-.387f;
        F shelf=edgeZ/d.z;
        F x=p.x+shelf*d.x,y=p.y+shelf*d.y;
        F reach=width*(1.f+.143f*shelf);
        F current=frac(y*2.821f);
        F serial=yard::Finish::dice(floorF(x*.983f+1.327f)+id,floorF(y*2.821f));
        F stock=yard::Finish::dice(floorF(x*5.96f),floorF(y*2.821f)+id);
        F nb=course(x,.16778f,.128f,reach);
        F shelfEdge=course(y,.35448f,.028f,reach);
        F shadow=smooth(.99f,.61f,current);
        F item=edge((.848f*stock+.138f-current)*.354f,reach);
        F paper=band(current,.219f,.393f,reach/.354f)*item;
        F line=course(x-.737f,1.017f,.028f,reach);
        F color=frac(stock*1.216f+serial*.526f);
        V pigment=mix(V(.893f,.254f,.041f),V(.099f,.474f,.319f),color);
        pigment=sel(lab,mix(V(.687f,.701f,.651f),V(.951f,.938f,.842f),color),pigment);
        V book=mix(pigment,V(.899f,.841f,.689f),paper*.63f);
        V stockroom=light*(ink+book*nb*item*.843f)*(.613f+.387f*shadow);
        stockroom=mix(stockroom,liner,hi(shelfEdge,line));
        F lightbox=band(absF(y-2.114f),-.021f,.031f,reach);
        stockroom=stockroom+light*lightbox;
        F rows=mask(edge(2.218f-y,reach)*edge(y-.34f,reach)*edge(u*.213f-x,reach),
                    (shelf<t)&(use<2.5f));
        c=mix(c,mix(stockroom,light*V(.376f,.279f,.201f),smooth(.116f,.328f,reach)),rows);
        // A machining hall gets a large, recessed exchange panel. A
        // foyer has laminated veneers and a striped atrium lantern.
        F console=mask(1.f,works);
        panel(depth-.58f,-u*.183f,1.48f,u*1.336f,1.231f*console,ink);
        panel(depth-.609f,-u*.183f,1.83f,u*1.284f,.258f*console,light*V(1.13f,.417f,.119f));
        panel(depth-.631f,-u*.373f,1.334f,u*.691f,.524f*console,V(.154f,.37f,.472f));
        panel(depth-.635f,u*.157f,1.51f,.314f,.091f*console,V(.83f,.457f,.104f));
        auto orb=[&](V at,V axes,V base,F amount){
            if(!any(amount>0))return;
            V offset=(p-at)*axes;
            V ray=d*axes;
            F inv=1.f/hi(.001f,dot(ray,ray));
            F center=-dot(offset,ray)*inv;
            V nearest=offset+ray*center;
            F side=1.f-dot(nearest,nearest);
            F k=center-sqrtF(hi(0.f,side*inv));
            F filter=width*(1.f+.143f*k)*maxComp(axes);
            F alpha=mask(edge(.5f*side,filter)*amount,(k>0)&(k<t));
            if(!any(alpha>0))return;
            t=sel(alpha>.5f,k,t);
            V n=unitOrZero((offset+ray*k)*axes);
            F diffuse=sat(dot(n,V(-.476f,.749f,-.436f)));
            F spec=pow4(sat(dot(n,V(-.223f,.618f,-.753f))));
            c=mix(c,light*(base*(.427f+.67f*diffuse)+V(.371f)*spec),alpha);
        };
        // Dispatch orders, tied bundles, supply bins or display
        // instruments sit against the shaded side of the rear rack.
        F store=mask(1.f,(foyer|works)&(duty>.227f));
        if(any(store>0))for(int row=0;row<3;row++){
            F z=depth-.748f-.076f*row;
            F pitch=.52f+seed*.177f;
            F y=.48f+pitch*row;
            F fraction=frac(dark+.419f*row);
            F start=-u*(.29f+.131f*fraction);
            F span=u*(.68f+.22f*seed);
            panel(z,start,y,span,.043f*store,light*liner);
            // Boxes on the lowest rail belong only to working shops.
            // The neighboring ray may enter a dwelling or hit its jamb.
            F loaded=row?store:mask(store,works);
            if(any(loaded>0)){
                F h=.149f+.297f*fraction;
                F o=sel(works,.138f,seed*.259f);
                panel(z+.071f,start-o,y+.5f*h+.029f,span*.812f,h*loaded,light*mix(ink,red*.62f,fraction));
                panel(z+.054f,start+.224f*span-o,y+.718f*h+.029f,span*.223f,.071f*loaded,light*(.596f+duty));
            }
        }
        // The fit-out moves in address-local coordinates at the same
        // simulation time for every visitor and every secondary ray.
        // Interval-bounded shop hours and a slow return to the service
        // desk keep an operator from materialising in mid-step.
        F counterZ=.56f+.51f*seed;
        F desk=.831f+.19f*seed;
        F schedule=yard::Finish::dice(id+83.f,104.37f);
        // A live attendant already uses the foreground aisle of some
        // rooms. Exclude these and the entry portholes from this layer.
        F staff=mask(sat(1.f-closure*1.41f),vacant&(schedule<.21f+.563f*duty)&(use<5.5f));
        auto wave=[&](float period,F phase){
            double cycles=::ephemeris::time()/period;
            F x=frac(float(cycles-std::floor(cycles))+phase);
            F f=1.f-absF(2.f*x-1.f);
            return f*f*(3.f-2.f*f);
        };
        F position=wave(12.5f,dark);
        F reachLeft=wave(2.94f,seed*.768f);
        F reachRight=wave(4.32f,seed*.544f+.411f);
        F aisle=counterZ+1.031f+.217f*dark;
        F dx=u*(.136f+.46f*position-.278f*dark);
        F heightScale=.921f+.162f*schedule;
        F bend=.136f*reachLeft*reachRight+.083f*position;
        staff=mask(staff,(absF(p.x+aisle*d.x/d.z-dx)<.604f+width*4.f+.93f*absF(d.x)/d.z));
        if(any(staff>0)){
            F clothDye=yard::Finish::dice(id,211.764f);
            V uniform=sel(lab,V(.696f,.781f,.779f),
                mix(V(.041f,.163f,.177f),V(.402f,.114f,.041f),sat(1.7f*clothDye-.329f)));
            V apr=mix(V(.07f,.05f,.04f),V(.218f,.185f,.13f),schedule);
            V skin=mix(V(.198f,.072f,.035f),V(.866f,.49f,.31f),
                yard::Finish::dice(248.781f,id));
            V hair=V(.019f,.014f,.012f)+V(.261f,.083f,.028f)*sq(dark);
            F shoulder=1.374f*heightScale-bend;
            F head=shoulder+.201f*heightScale;
            F axis=aisle-.149f*bend;
            F turn=wave(5.41f,.384f+seed)-.5f;
            F left=dx+.046f*turn,right=left-.041f;
            F lead=axis-.083f-.51f*bend;
            F coatRadius=4.83f+.88f*seed;
            orb(V(dx,.647f*heightScale,aisle),V(5.64f,1.774f,7.36f),apr,staff);
            orb(V(dx,shoulder-.152f,axis),V(coatRadius,3.669f,7.164f),uniform,staff);
            orb(V(dx,shoulder-.24f,axis-.045f),V(6.357f,3.947f,6.88f),apr,staff);
            orb(V(dx,shoulder+.063f,axis-.031f),V(16.f,9.f,14.f),skin,staff);
            orb(V(left,head+.053f,lead+.031f),V(8.57f,8.52f,8.11f),hair,staff);
            orb(V(left,head,lead-.022f),V(10.27f,8.37f,9.174f),skin,staff);
            orb(V(right,head+.094f,lead-.018f),V(10.21f,19.77f,10.48f),hair,staff);
            if(any((width<.049f)&(staff>0))){
                F face=staff*(1.f-smooth(.019f,.049f,width));
                F offset=.041f*turn;
                orb(V(left+offset,head-.019f,lead-.126f),V(48.f,29.3f,45.11f),skin,face);
                for(float s:{-1.f,1.f})
                    orb(V(left+offset+.037f*s,head+.017f,lead-.119f),V(64.f,132.f,96.f),hair,face);
            }
            // Shoulder, elbow and wrist define two independently
            // articulated sleeves. Carrying and packing motions alternate.
            for(float side:{-1.f,1.f}){
                F step=side<0.f?reachLeft:reachRight;
                F raised=desk+.069f+step*.229f;
                V hand(dx+side*(.142f+.164f*step),raised,counterZ+.488f+.184f*step);
                V elbow(dx+side*(.298f+.017f*step),shoulder-.265f,axis-.107f);
                V root(dx+side*.183f,shoulder-.022f,axis);
                auto sleeve=[&](V a,V b,F radius,V color){
                    V along=b-a;
                    F size2=dot(along,along);
                    V u=unitOrZero(along);
                    V offset=p-.5f*(a+b);
                    F k=radius/hi(.001f,sqrtF(size2)*.5f+.048f);
                    auto adjust=[&](V v){return v+u*(dot(v,u)*(k-1.f));};
                    V o=adjust(offset),ray=adjust(d);
                    F denom=1.f/hi(.001f,dot(ray,ray));
                    F center=-dot(o,ray)*denom;
                    V near=o+ray*center;
                    F delta=sq(radius)-dot(near,near);
                    F hit=center-sqrtF(hi(0.f,delta*denom));
                    V n=unitOrZero(adjust(o+ray*hit));
                    F diffuse=sat(dot(n,V(-.476f,.749f,-.436f)));
                    F alpha=edge(delta/(2.f*radius),width*(1.f+.143f*hit));
                    alpha=mask(staff*alpha,(hit>0)&(hit<t));
                    c=mix(c,color*light*(.389f+.73f*diffuse),alpha);
                    t=sel(alpha>.5f,hit,t);
                };
                sleeve(root,elbow,.083f,uniform);
                sleeve(elbow,hand,.061f,uniform);
                orb(hand,V(18.97f,16.3f,13.55f),skin,staff);
            }
        }
        // Suspended ceramic pendants over the service counter. A
        // shielded opening faces down toward the tray and its contents.
        F pendant=mask(1.f,(cafe|home|produce)&(dark*1.1f+duty>.716f));
        if(any(pendant>0))for(int k=-1;k<=1;k++){
            F z=depth*(.372f+.128f*seed)+F(.13f*k*k),x=u*((.418f+.217f*dark)*k);
            F y=height-((k?.681f:.534f)+.23f*seed);
            panel(z,x,.5f*(y+height),.022f,(height-y)*pendant,ink);
            orb(V(x,y,z),V(5.5f,4.417f,5.5f),V(1.063f,.711f,.148f),pendant);
            panel(z-.126f,x,y-.154f,.211f,.069f*pendant,light*1.539f);
        }
        // Counter is a solid: trace its top, both ends and fascia.
        F top=desk;
        F u2=u*(.693f+.16f*dark);
        F iz=counterZ;
        auto slab=[&](F p,F d,F b,F e,F& enter,F& leave){
            F r=signCopy(1.f/hi(.000001f,absF(d)),d);
            F a=(b-p)*r,f=(e-p)*r;
            enter=hi(enter,lo(a,f));leave=lo(leave,hi(a,f));
        };
        F enter=iz/d.z,leave=lo(t,(iz+.603f)/d.z);
        slab(p.x,d.x,-u2,u2,enter,leave);
        slab(p.y,d.y,F(-.69f),top,enter,leave);
        F coverage=mask(edge((leave-enter)*d.z,f),enter<t+f);
        t=sel(coverage>.5f,enter,t);
        F h=p.y+d.y*enter,j=p.x+d.x*enter;
        F face=edge(h-top+.078f,f);
        // The return below the counter has its own joints, measured
        // in counter coordinates. Nothing slides with the rear wall.
        F timberGroove=course(j,.113f,.018f,f);
        F dye=yard::Finish::dice(id+7.f,floorF((j+.0565f)/.113f));
        F fade=smooth(.024f,.103f,f);
        V oak=mix(V(.141f,.082f,.048f),V(.317f,.143f,.052f),
            .28f+.47f*mix(dye,.5f,fade)-.21f*timberGroove);
        V enamel=mix(V(.093f,.122f,.162f),V(.472f,.071f,.011f),dark);
        V paneling=sel(lab,V(.613f,.687f,.704f),sel(works,enamel,oak));
        F joint=course(j,.627f,.033f,f);
        V edgeColor=mix(V(.264f,.234f,.207f),liner,seed);
        V counter=light*mix(paneling*(.723f-.406f*joint),edgeColor*.931f,face);
        F chase=band(h,top-.134f,top-.093f,f);
        c=mix(c,counter+light*(.799f*chase),coverage);
        // Baskets, scales and registers belong to the same three
        // metre bay. Their parallax is independent of the back wall.
        F goods=mask(1.f,produce|cafe);
        if(any(goods>0))for(int j=-2;j<=2;j++){
            F sx=u2*((.172f+.099f*dark)*j-.187f);
            F shade=frac(seed+.287f*j);
            F z=iz+.204f+.163f*shade;
            V tone=mix(V(.906f,.223f,.093f),V(.642f,.768f,.181f),shade);
            F group=goods*edge(duty-.903f*shade,f);
            F size=.091f+.068f*shade;
            F wp=lo(.443f,.23f*u2);
            panel(z+.016f,sx,top+.054f,wp,.112f*group,light*oak);
            for(float b:{-1.f,1.f}){
                F cx=sx+wp*.19f*b;
                F sy=hi(.058f,size*(.61f+.17f*b*seed));
                F rx=hi(.038f,.254f*wp);
                orb(V(cx,top+.053f+sy,z),V(1.f/rx,1.f/sy,10.6f+shade),tone,group);
            }
        }
        F monitor=mask(1.f,(use<4.5f)|(use>6.5f));
        panel(iz+.191f,.69f*u2,top+.091f,.081f,.224f*monitor,ink);
        panel(iz+.134f,.69f*u2,top+.264f,.403f,.276f*monitor,V(.086f,.09f,.117f));
        panel(iz+.12f,.69f*u2,top+.289f,.336f,.177f*monitor,light*V(.298f,.714f,.802f));
        // Folded shutters only on closed retail rooms.
        V gateTint=V(.122f,.117f,.084f)*(.75f+.41f*course(p.y,.119f,.036f,width));
        F high=band(p.y,height*(1.f-closure),height,f);
        c=mix(mix(c,light*(.315f+.085f*seed),smooth(.198f,.956f,f))*amount,gateTint,high);
        // This pane is the opening into a stock room behind a lit
        // workshop. Attenuate its transmitted light with night adaptation.
        // Keep saturated containers distinct and preserve hue at the
        // bright end. The caller squares this value for radiance.
        return c*((.797f-.286f*night)/(1.f+.29f*maxComp(c)));
    }
};
}
