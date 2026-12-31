#pragma once
// What the weather leaves on everything people built: snow, dust, ash, moss, and the dark runs of rain on walls. Included inside peri::civcitydraw by civ-city-draw.hpp, between the city's answer and its light.
// One rule for every town of every world, no list of places. Nothing is kept in the shapes: it follows from the state of the ground at that spot (warmth, water, snow, soil: the very numbers the land beside the wall is
// drawn with) and from four facts of the surface: the way it faces, its open share of the sky, how rough it is, and whether it is metal. So a season or a new climate changes town and land together.
// A pattern goes over into its mean before it is finer than a pixel.
namespace settled {
constexpr float WARM=1.2f;        // degrees that a heated house takes from the snow on it
constexpr float SHEDS=1.35f;      // roofs are smoother than ground: snow slides off them at 55 degrees and not at 62
inline const V MOSS(.046f,.060f,.021f);
// What is the same for a whole town: is it on the ground at all, and the dust of worlds that have no soil map.
struct Place {bool grounded=false;float dust[3]{};};
inline const Place& placeOf(int number){
    struct Slot {std::once_flag once;Place it;};static std::mutex door;static std::map<int,Slot> all;Slot* mine;{std::lock_guard<std::mutex> hold(door);mine=&all[number];}
    std::call_once(mine->once,[&]{
        int body=0;double m[3],half=0;if(!civcity::placeAt(number,body,m,half)||body==1)return;      // over Aurelia there is no ground
        const double far=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]);auto f=std::make_unique<geo::Frame>();f->init(body,float(m[0]/far),float(m[1]/far),float(m[2]/far));
        const double ground=geo::planets[body][0]*1.e6+double(f->scalarHeight)*1.e6;Place& p=mine->it;p.grounded=far-ground<400.;      // ships, stations and the ring stay clean
        if(body==2){const V c=geo::uplands::dust(geo::uplands::read(*f,V(0.f),V(f->up)));p.dust[0]=c.x.v[0];p.dust[1]=c.y.v[0];p.dust[2]=c.z.v[0];}
        if(body==3){p.dust[0]=.090f;p.dust[1]=.068f;p.dust[2]=.057f;}      // the ash that otherWorld() lights walls from below with
    });
    return mine->it;
}
// The town's own metres at the eye: patterns keep to the walls also where a town moves.
struct Town {bool on=false;const Place* place=nullptr;double eye[3]{};float axes[3][3]{};
    void set(const civcity::View& v){place=&placeOf(civcity::numberOf(v));on=place->grounded;if(!on)return;const civcity::Chart c=civcity::chart(v);for(int k=0;k<3;++k){eye[k]=c.eye[k];axes[0][k]=c.east[k];axes[1][k]=c.up[k];axes[2][k]=c.north[k];}}
    V in(V p)const{const auto on=[&](int k){return p.x*axes[k][0]+p.y*axes[k][1]+p.z*axes[k][2];};return V(on(0),on(1),on(2));}
};
// Lumps `wide` metres across (a, b, c along the town's axes), -1 to 1, 0 where a pixel is wider than half of one. p: metres from the eye.
inline F lumps(const Town& t,V p,float a,float b,float c,F pixel,int salt){
    const float wide=std::min(a,std::min(b,c));const F seen=smooth(.55f*wide,.22f*wide,pixel);if(!any(seen>0.f))return F(0.f);
    const float size[3]={a,b,c};const F at[3]={p.x,p.y,p.z};I cell[3];F s[3];
    for(int k=0;k<3;++k){const double e=t.eye[k]/size[k],whole=std::floor(e);const F x=at[k]*(1.f/size[k])+float(e-whole),i=floorF(x);cell[k]=addi(toI(i),ivec(int(int64_t(whole)&0xffffff)));s[k]=ease(x-i);}
    F v[8];for(int n=0;n<8;++n){const I h=hash(addi(addi(muli(addi(cell[0],ivec(n&1)),0x2c1b3c6d),muli(addi(cell[1],ivec(n>>1&1)),0x297a2d39)),addi(muli(addi(cell[2],ivec(n>>2)),0x1b56c4e9),ivec(salt*0x3d4d51cb))));v[n]=toF(_mm512_and_si512(shr(h,8),ivec(1023)))*(2.f/1023.f)-1.f;}
    const auto side=[&](int n){return mix(mix(v[n],v[n+1],s[0]),mix(v[n+2],v[n+3],s[0]),s[1]);};
    return mix(side(0),side(4),s[2])*seen;
}
// How much lies on a surface: what falls there, less what takes it away. fall: 0 to 1, how dirty the air is. Rain washes what is open to it, wind sweeps the most open places and edges, feet keep ways bare.
// So it lies thickest on roofs in the lee, in corners and at the foot of walls.
// ray: metres from the eye. pixel: its width there. over: metres above the natural land. soil: the land's column at this spot, Pelagos only.
inline void lie(civcity::Hits& h,const Town& town,const geo::Frame& f,const geo::Intersection& at,V ray,F pixel,F over,const geo::terrestrial::Column* soil,Mask seen){
    const int body=f.id;const V face=take(h.flat);const F up=dot(face,at.up),rough=take(h.rough),metal=take(h.metal),sky=sat(hi(take(h.skySeen),take(h.sky)));
    const V day=take(h.day);const Mask can=seen&(day.x+day.y+day.z+take(h.hall)<1.e-6f)&((metal<.9f)|(rough>.1f))&(sky>.04f)&(up>-.3f)&(rough<1.2501f)&~Mask(_mm512_movepi32_mask(_mm512_castps_si512(take(h.bare).v)));if(!any(can))return;      // lamps, windows, rooms, what already is snow, and people and vehicles
    const F open=smooth(.04f,.35f,sky),bare=smooth(.55f,.97f,sky),corner=open*(1.f-bare),flat=smooth(.45f,.95f,up),roof=smooth(.25f,.6f,up),wall=sat(1.f-up*up),porous=smooth(.30f,.65f,rough)*(1.f-metal);
    const V p=town.in(ray);const F edge=sat(take(h.share));
    const F broad=lumps(town,p,3.7f,3.7f,3.7f,pixel,1),fine=lumps(town,p,.83f,.83f,.83f,pixel,2),grit=lumps(town,p,.19f,.19f,.19f,pixel,3),rag=.5f*broad+.32f*fine+.18f*grit;
    const F ways=body==2?F(0.f):flat*smooth(.9f,.3f,absF(over)),foot=wall*smooth(.75f,.0f,over-.35f*rag)*smooth(-1.f,-.3f,over);      // ways lie on the land, and without rain or wind feet only press the dust down; what feet and splashing rain throw up climbs the first half metre of a wall
    F white(0.f),dusty(0.f),moss(0.f),fall(0.f),rain(0.f),wind(1.f);V dust(0.f),snow(.88f,.90f,.92f);
    if(body==0){
        const auto& c=*soil;const F high=take(h.height)-7790.f;dust=c.soil*c.soil;snow=c.snow*c.snow;
        const Mask holds=can&(up>.4f);
        geo::snow::Ground q{at.up,at.up-face*(1.f/hi(.4f,up)),F(0.f)};q.pixel=pixel;
        if(const F left=geo::snow::spare(q,c.frost,c.temperature,high-c.elevation)-WARM+1.6f*rag+corner-3.f*ways;any(holds&((c.frost>0.f)|(left>-3.f)))){
            q.slope=q.slope*SHEDS;white=mask(geo::snow::cover(q,left),holds);
            if(landsheet::on()){const auto here=f.landSheet.at(at.dp,pixel);if(any(here.inside>0.f))white=mix(white,mask(smooth(.01f,.09f,here(landsheet::snow)*(1.f+.8f*rag)*(1.f-.8f*ways)-.01f)*smooth(.55f,.75f,up),holds),here.inside);}
            white=white*open;
        }
        const F parched=smooth(.25f,.65f,c.dry);rain=c.moisture;fall=mix(F(.45f),F(1.f),parched);      // dry land gives dust, any town gives soot
        const V turns(float(ephemeris::polar.x),float(ephemeris::polar.y),float(ephemeris::polar.z));const F north=dot(at.up,turns),lee=dot(face,turns)*signCopy(F(1.f),north)*sqrtF(sat(1.f-sq(north)));      // the side that the sun does not dry
        const F grows=smooth(.36f,.72f,rain)*(1.f-.8f*parched)*porous*smooth(-4.f,5.f,c.temperature),wet=.46f*roof*(1.f-.85f*ways)+wall*(.22f+.22f*lee)*open+.40f*foot+.22f*corner;
        moss=mask(ease(sat(3.f*grows*wet-.30f+.65f*rag*grows)),grows>.02f)*.85f*(1.f-.6f*edge);
    }else{
        dust=V(town.place->dust[0],town.place->dust[1],town.place->dust[2]);
        if(body==4){      // the wind plasters rime on the walls that face it
            const F windward=smooth(.05f,.45f,0.f-dot(face,geo::snow::wind(at.up,V(0.f),F(0.f))));
            white=open*(roof*sat(.75f+.75f*corner-.45f*bare*ways+1.1f*rag)+hi(foot*sat(.5f+rag),wall*windward*sat(.35f+1.6f*rag)));
        }
        if(body==3)fall=F(1.35f),rain=F(.20f);      // ash, and sour rain now and then
        if(body==2)wind=F(0.f),fall=F(1.f);      // no air: small impacts and feet throw the dust, nothing carries it off and nothing lifts it to a wall
    }
    if(any(fall>0.f)){
        const F washed=1.f-.45f*rain*bare*wind,swept=1.f-wind*(.15f*bare+.3f*edge),low=.7f+.8f*smooth(14.f,0.f,over),above=smooth(.10f,.45f,up);      // a film stays on every pitch of a roof that people can stand on
        const F level=sat(fall*hi(above*open*.98f*washed*swept,hi(wind*wall*open*low*.45f*(1.f-.5f*.45f*rain),foot*.95f)))*(1.f-.85f*ways);
        dusty=sat(level+(body==2?.7f:1.5f)*rag*level*(1.f-level));
    }
    if(any(rain>0.f)){      // water that leaves a ledge or a sill carries its dirt down the wall under it, in runs as wide as a hand to an arm; walls that rain reaches everywhere are only a little darker
        const F wetted=smooth(.05f,.45f,rain)*wall*porous*smooth(-.25f,.0f,up)*(open*(.25f+.75f*smooth(1.f,.75f,sky))+.3f*foot);
        if(any(mask(wetted,can)>.01f)){const F streak=.6f*lumps(town,p,.55f,7.f,.55f,pixel,4)+.4f*lumps(town,p,.16f,3.1f,.16f,pixel,5),dark=sat(mask(wetted*(.26f+.60f*(streak+.3f*broad)),can));
            for(int k=0;k<3;++k)give(h.colour[k],take(h.colour[k])*(1.f-dark*(.90f+.10f*float(k))));}
    }
    const F film=mask(dusty,can)*(1.f-white),green=mask(moss,can)*(1.f-white),lain=mask(white,can);if(!any(film+green+lain>.004f))return;
    V colour=mix(take(h.colour),dust,film);colour=mix(colour,MOSS*(1.f+.5f*fine),green);
    F left=(1.f-film)*(1.f-green),skin=mix(rough,F(.92f),1.f-left);
    if(body==4)skin=sel(lain>.02f,1.25f+.25f*lain,skin);      // light() draws the snow of Glacia itself, by this mark
    else{colour=mix(colour,snow,lain);left=left*(1.f-lain);skin=mix(skin,F(.90f),lain);}
    if(body==3){const V was=take(h.colour);for(int k=0;k<3;++k)give(h.glow[k],take(h.glow[k])*(k==0?colour.x:k==1?colour.y:colour.z)/hi(.004f,k==0?was.x:k==1?was.y:was.z));}      // there the lava's light on a wall comes as glow, already times its colour
    for(int k=0;k<3;++k)give(h.colour[k],k==0?colour.x:k==1?colour.y:colour.z);
    give(h.rough,skin);give(h.metal,metal*left);
    const V n=norm(mix(take(h.normal),face,.8f*lain+.5f*film));for(int k=0;k<3;++k)give(h.normal[k],k==0?n.x:k==1?n.y:n.z);      // what lies on top fills joints and pores
}
}
