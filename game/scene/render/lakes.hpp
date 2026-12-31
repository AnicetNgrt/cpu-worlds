#pragma once
// Lava lakes. Under some strong vents of Vesper the roof has fallen in: a pit of a few joined collapses. Where the supply reaches its floor, melt stands in it, level,
// below the lowest point of its rim. Pits belong to the vents of two bands of the ground (vents.hpp smokes from the same ones): 0.7 to 2.2 km wide on the great shields, 60 to 180 m
// on the small ones. Included inside peri::geo before Frame, which asks for them; how a pit is found needs Frame itself and stands at the end of fields.hpp.
namespace lakes {
constexpr int BANDS[2]={2,5};
struct Pit {
    double at[3];                   // its middle on the datum, metres from the centre of the world
    double level;                   // of the melt, metres over the datum radius
    float radius=0,wall=1,heat=0;   // half width of the melt; how far the walls reach outwards; 0 to 1
    float lobe[3][3];               // the joined collapses: east, north, radius
    float way[2];                   // where the crust drifts to, from the side where melt wells up to the side where it sinks
    uint32_t key=0;
};
// The pit of one cell of a band, or null. Valid until the next call.
const Pit* pit(int layer,int i,int j,int m);
// The pit that reaches this point of the datum, metres from the centre, or null. For one point at a time.
const Pit* reaching(double x,double y,double z);
// Whether a point, at any height, stands over the melt or on the walls round it: no vent, stream or loose rock of the open ground has a place there.
bool inside(double x,double y,double z);
inline bool& digging(){static thread_local bool on=false;return on;}      // the ground is asked for as it was before the pits
inline float dice(uint32_t s){s=(s^(s>>16))*0x7feb352du;s=(s^(s>>15))*0x846ca68bu;return float((s^(s>>16))>>8)*(1.f/16777216.f);}
struct Near {Pit pit;Vec to,east,north;float far;};
struct Field {
    static constexpr int MOST=32;
    Near list[MOST];int count=0;double own=0.;float clear2=0.f;      // no pit reaches a point nearer to the eye than the root of this
   
    alignas(64) float cx[MOST],cy[MOST],cz[MOST],reach[MOST];
    void add(const Pit* p,double x,double y,double z){
        if(!p)return;
        Near q;q.pit=*p;q.to={float(p->at[0]-x),float(p->at[1]-y),float(p->at[2]-z)};q.far=1.45f*p->radius+p->wall;
        const auto rank=[](const Near& a){return (a.to.x*a.to.x+a.to.y*a.to.y+a.to.z*a.to.z)/(a.far*a.far);};
        int k=MOST-1;if(count<MOST)k=count++;else if(rank(q)>=rank(list[k]))return;
        for(;k>0&&rank(q)<rank(list[k-1]);k--)list[k]=list[k-1];
        list[k]=q;
    }
    void close(){
        float least=1.e9f;for(int k=0;k<count;k++){const Vec& t=list[k].to;least=std::min(least,std::sqrt(t.x*t.x+t.y*t.y+t.z*t.z)-1.0001f*list[k].far);}clear2=least>0.f?least*least:-1.f;
        for(int k=0;k<MOST;k++){cx[k]=k<count?list[k].to.x:1.e18f;cy[k]=k<count?list[k].to.y:0.f;cz[k]=k<count?list[k].to.z:0.f;reach[k]=k<count?list[k].far:0.f;}
        for(int k=0;k<count;k++){
            Near& q=list[k];const auto* c=q.pit.at;const double s=1./std::sqrt(c[0]*c[0]+c[1]*c[1]+c[2]*c[2]),nx=c[0]*s,ny=c[1]*s,nz=c[2]*s,h=1./std::sqrt(nx*nx+nz*nz);
            q.east={float(nz*h),0.f,float(-nx*h)};q.north={float(-ny*nx*h),float(1./h),float(-ny*nz*h)};
        }
    }
    // Which pits a packet of rays can touch.
    unsigned touched(V p)const{
        if(!count||!any(dot(p,p)>clear2))return 0u;
        const auto one=[](F v){return F(_mm512_cvtss_f32(v.v));};const V o(one(p.x),one(p.y),one(p.z));const V d=p-o;
        const F spread(std::sqrt(_mm512_reduce_max_ps(dot(d,d).v)));unsigned out=0;
        for(int k=0;k<count;k+=16){const F x=F(_mm512_load_ps(cx+k))-o.x,y=F(_mm512_load_ps(cy+k))-o.y,z=F(_mm512_load_ps(cz+k))-o.z;out|=unsigned((x*x+y*y+z*z)<sq(F(_mm512_load_ps(reach+k))+spread))<<k;}
        return out&(count==32?~0u:(1u<<count)-1u);
    }
    // Metres outside the shore (less than 0 on the melt) and the direction away from it.
    static F shore(const Near& q,V d,F& east,F& north,F& ge,F& gn){
        east=dot(d,V(q.east));north=dot(d,V(q.north));const Pit& p=q.pit;
        F best(1.e9f);ge=F(0.f);gn=F(0.f);const float soft=.22f*p.radius;
        for(const auto& l:p.lobe){
            const F x=east-l[0],y=north-l[1],s=sqrtF(x*x+y*y+.01f),e=s-l[2],u=x/s,v=y/s;
            const F h=sat(.5f+.5f*(best-e)*(1.f/soft));
            best=sel(best>1.e8f,e,mix(best,e,h)-h*(1.f-h)*soft);ge=mix(ge,u,h);gn=mix(gn,v,h);
        }
        // Walls break away along two sets of upright joints, so they stand in corners and clefts; the edge of the melt follows them a little.
        const float turn=6.2831853f*dice(p.key+0x91u);const F t=best*(1.f/p.wall),part=smooth(-.05f,.0f,t)*(.16f+.84f*smooth(.0f,.35f,t))*smooth(1.25f,1.02f,t);
        if(any(part>0.f))for(int k=0;k<4;k++){
            const float a=turn+(k&1?1.15f:0.f)+.13f*k,c=std::cos(a),s=std::sin(a),wide=p.radius*(k<2?.37f:.094f),tall=p.wall*(k<2?.11f:.034f)*(k&1?.8f:1.f);
            const F u=(east*c+north*s)*(1.f/wide)+7.3f*k,i=floorF(u),r=u-i;const F own=piece(addi(toI(i),ivec(int(p.key+k*0x3d1u))));
            // One face of each block is long, the other short.
            const F top=.22f+.56f*own,rising=sel(r<top,F(1.f),F(0.f)),h=sel(r<top,r/top,(1.f-r)/(1.f-top)),amount=part*tall*(.35f+1.1f*own);
            const F g=(rising/top-(1.f-rising)/(1.f-top))*amount*(1.f/wide);
            best=best-amount*(h-.5f);ge=ge-g*c;gn=gn-g*s;
        }
        return best;
    }
    static F piece(I h){h=muli(_mm512_xor_si512(h,shr(h,16)),0x7feb352d);h=muli(_mm512_xor_si512(h,shr(h,15)),int(0x846ca68bu));return toF(shr(_mm512_xor_si512(h,shr(h,16)),8))*(1.f/16777216.f);}
    // How much of the old ground stands there: 0 on the melt, 1 over the rim. Two benches show where it stood before; between them the wall is steep, and steepest at the rim.
    static F stand(F t,F& slope){const F a=t*15.7079633f;slope=1.f-.80f*sine(a+1.57079633f);return t-.80f*sine(a)*(1.f/15.7079633f);}
    // The walls are cut through old flows that lie flat, one on the other. None is as thick as the next, and each swells and thins out sideways. Phase of the pile at a height over the melt; bend: how
    // much faster it runs there than on average. fine: the thin flows between the thick ones.
    static F pile(const Pit& p,F over,F east,F north,bool fine,F& tall,F& bend){
        const float thick=std::max(fine?1.7f:4.f,p.wall*(fine?.021f:.067f)),n=6.2831853f/thick,far=1.f/p.radius,own=6.2831853f*dice(p.key+(fine?0x51u:0x17u));
        const F u=over*n+own,s=u*.29f+2.3f*sine(east*(2.7f*far)+own)+1.9f*sine(north*(3.4f*far)+2.f*own),q=u*.117f+own;
        bend=1.f+1.5f*.29f*sine(s+1.57079633f)+2.1f*.117f*sine(q+1.57079633f);tall=F(thick)/hi(.4f,bend);return u+1.5f*sine(s)+2.1f*sine(q);
    }
    // How firm one flow of the pile is, 0 to 1: some stand out far and pale, some hardly at all.
    static F firm(const Pit& p,F a){return piece(muli(addi(toI(floorF(a*(1.f/6.2831853f))),ivec(int(p.key))),0x1f123bb5));}
    // Each flow stands out as a step. turn: what the steps do to a slope.
    static F ledge(const Pit& p,F over,F t,F east,F north,F footprint,F& turn){
        const F round=smooth(0.f,.05f,t)*smooth(1.f,.96f,t);turn=F(1.f);F out=over;
        for(int k=0;k<2;k++){
            F tall,bend;const F a=pile(p,over,east,north,k,tall,bend),own=firm(p,a),deep=round*(k?.6f*own*own:.15f+.75f*own)*smooth(.30f,.08f,footprint/tall);
            out=out-deep*sine(a)*(tall*(1.f/6.2831853f));turn=turn-deep*sine(a+1.57079633f);
        }
        return out;
    }
    // 0 on the melt and the walls, 1 on the ground outside.
    F ground(V p)const{
        F out(1.f);
        for(unsigned todo=touched(p);todo;todo&=todo-1){const Near& q=list[__builtin_ctz(todo)];const V d=p-V(q.to);if(!any(dot(d,d)<q.far*q.far))continue;F e,n,a,b;out=out*smooth(.93f,1.f,shore(q,d,e,n,a,b)*(1.f/q.pit.wall));}
        return out;
    }
    // before: height of the ground without pits at the point under the eye.
    double init(double x,double y,double z,double before){
        own=before;
        for(int k=0;k<count;k++){
            const Near& q=list[k];const V d=V(0.f)-V(q.to);if(!any(dot(d,d)<q.far*q.far))continue;
            F e,n,a,b;const F out=shore(q,d,e,n,a,b);F s;const F t=sat(out*(1.f/q.pit.wall)),w=ledge(q.pit,F(float(own-q.pit.level))*stand(t,s),t,e,n,F(0.f),s);
            alignas(64) float v[16];_mm512_store_ps(v,w.v);if(v[0]!=float(own-q.pit.level))own=q.pit.level+double(v[0]);
        }
        return own;
    }
    // Whether all these points lie on the melt of one lake, and its height.
    bool level(V p,F& z)const{
        for(unsigned todo=touched(p);todo;todo&=todo-1){
            const Near& q=list[__builtin_ctz(todo)];const V d=p-V(q.to);if(!all(dot(d,d)<q.far*q.far))continue;
            F e,n,a,b;if(all(shore(q,d,e,n,a,b)<0.f)){z=F(float(q.pit.level-own));return true;}
        }
        return false;
    }
    template<bool shading,class Kept> void join(V p,F footprint,F& layer,V& g,V& bed,Kept&& kept)const{
        for(unsigned todo=touched(p);todo;todo&=todo-1){
            const Near& q=list[__builtin_ctz(todo)];const V d=p-V(q.to);const Mask close=dot(d,d)<q.far*q.far;if(!any(close))continue;
            F e,n,a,b,s;const F out=shore(q,d,e,n,a,b),t=sat(out*(1.f/q.pit.wall)),w=sel(close,stand(t,s),F(1.f));if(!any(w<1.f))continue;
            const float level=float(q.pit.level-own);const F over=layer-level;F turn;const F high=ledge(q.pit,over*w,t,e,n,footprint,turn);
            if constexpr(shading){const V side=(V(q.east)*a+V(q.north)*b)*mask(over*s*(1.f/q.pit.wall),close&(t>0.f)&(t<1.f));turn=sel(close,turn,F(1.f));g=(g*hi(w,.9f*sat(5.f*t))+side)*turn;bed=(bed*w+side)*turn;kept(sat(6.f*t));}
            layer=sel(w<1.f,level+high,layer);
        }
    }
};
}
