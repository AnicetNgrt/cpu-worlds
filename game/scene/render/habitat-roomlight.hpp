#pragma once
#include <array>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cmath>

namespace peri::metropolis::suite {
// A lease is an instanced, open-front room. The five wall faces and
// furniture receive light from finite luminous surfaces. Geometry and
// diffuse transport belong to the lease template, not to an observer.
// The window coordinates map the same template into its facade bay.
struct XYZ {
    float x=0,y=0,z=0;
    float operator[](int i)const{return i==0?x:i==1?y:z;}
    XYZ operator+(XYZ b)const{return {x+b.x,y+b.y,z+b.z};}
    XYZ operator-(XYZ b)const{return {x-b.x,y-b.y,z-b.z};}
    XYZ operator*(float f)const{return {x*f,y*f,z*f};}
    XYZ operator*(XYZ f)const{return {x*f.x,y*f.y,z*f.z};}
    float dp(XYZ b)const{return x*b.x+y*b.y+z*b.z;}
};
struct Studio {
    static constexpr float width=5.1f,height=3.76f,depth=4.2f;
    static constexpr XYZ dir(int axis,float k){
        return {axis==0?k:0.f,axis==1?k:0.f,axis==2?k:0.f};
    }
    struct Tile {int start=0,nx=0,ny=0;};
    struct Solid {
        XYZ A,B,base;
        unsigned material;
        std::array<Tile,6> tile{};
    };
    struct Source {unsigned id,face;XYZ flux;};
    struct Sample {XYZ power,clear;};
    struct Site { XYZ p,albedo;unsigned id,face; };
    std::vector<Solid> forms;
    std::vector<Source> lights;
    std::vector<Sample> atlas;
    static constexpr int lanes=sizeof(F)/4;
    struct alignas(64) Span {F left,right,bottom,top,at,delta;};
    std::vector<Span> spans;
    void partition(){
        spans.resize((forms.size()+lanes-1)/lanes);
        for(unsigned j=0;j<spans.size()*lanes;j++){
            auto& box=forms[std::min(j,unsigned(forms.size()-1))];
            auto& out=spans[j/lanes];int k=j%lanes;
            out.left.v[k]=box.A.x-.00029f;out.right.v[k]=box.B.x+.00029f;
            out.bottom.v[k]=box.A.y-.00029f;out.top.v[k]=box.B.y+.00029f;
            out.at.v[k]=(box.A.z+box.B.z)*.5f;
            out.delta.v[k]=(box.B.z-box.A.z)*.5f;
        }
    }
    static inline float maximum(F v){
#ifdef __AVX512F__
        return _mm512_reduce_max_ps(v.v);
#else
        __m128 q=_mm_max_ps(_mm512_extractf128_ps(v.v,1),_mm512_castps256_ps128(v.v));
        q=_mm_max_ps(q,_mm_movehl_ps(q,q));
        return _mm_cvtss_f32(_mm_max_ss(q,_mm_shuffle_ps(q,q,0x55)));
#endif
    }
    static inline unsigned bits(decltype(F(0)<F(1)) test){
#ifdef __AVX512F__
        return test;
#else
        return _mm512_movemask_ps(test.v);
#endif
    }
    static constexpr unsigned oak=1,textile=2,stone=3,metal=4,plant=5,sign=6,emit=7;
    // Inward faces of the shell are shared across the individual fit-outs.
    void layout(unsigned use){
        const XYZ linen{.795f,.771f,.68f},frost{.647f,.883f,.936f};
        const XYZ plaster{.671f,.623f,.576f},concrete{.47f,.49f,.495f};
        const XYZ wood{.494f,.316f,.192f},hide{.472f,.229f,.109f};
        const XYZ black{.091f,.123f,.136f},copper{.637f,.371f,.173f};
        const XYZ bottle{.177f,.324f,.179f},blue{.125f,.343f,.439f};
        auto piece=[&](float x,float y,float z,float dx,float dy,float dz,XYZ base,unsigned material){
            XYZ c{x,y,z},h{dx*.5f,dy*.5f,dz*.5f};
            forms.push_back({c-h,c+h,base,material});
        };
        auto light=[&](float x,float y,float z,float dx,float dy,float dz,unsigned face,XYZ flux){
            piece(x,y,z,dx,dy,dz,linen,emit);
            lights.push_back({unsigned(forms.size()-1),face,flux});
        };
        // Negative/positive x, y, z faces have the codes 0..5.
        piece(-.06f,height*.5f,depth*.5f,.12f,height,depth,use==3?concrete:plaster,stone);
        piece(width+.06f,height*.5f,depth*.5f,.12f,height,depth,use==1?hide:plaster,stone);
        piece(width*.5f,-.06f,depth*.5f,width,.12f,depth,use==1?wood:concrete,use==1?oak:stone);
        piece(width*.5f,height+.06f,depth*.5f,width,.12f,depth,linen,stone);
        piece(width*.5f,height*.5f,depth+.06f,width,height,.12f,use==3?black:plaster,use==3?metal:stone);
        // All luminaires have a physical housing and an active aperture.
        // Radiance is relative to a diffuse reference white in full sun.
        float ceiling=use==1?2.731f:3.328f;
        float center=use==1?2.981f:2.55f;
        for(float u:{-.62f,.62f})
            piece(center+u,(height+ceiling)*.5f,2.14f,.02f,height-ceiling,.023f,black,metal);
        piece(center,ceiling,2.14f,1.671f,.131f,.409f,black,metal);
        light(center,ceiling-.072f,2.14f,1.573f,.018f,.341f,2,{8.73f,8.52f,8.27f});
        piece(2.55f,3.54f,3.34f,4.417f,.132f,.173f,wood,oak);
        light(2.55f,3.468f,3.34f,4.298f,.027f,.139f,2,{5.32f,5.04f,4.87f});
        // Shallow steps at skirting, structural returns and service moulding.
        for(float x:{.041f,width-.041f}){
            piece(x,.117f,depth*.5f,.082f,.234f,depth,wood,oak);
            piece(x,3.513f,depth*.5f,.082f,.161f,depth,black,metal);
        }
        piece(2.55f,.111f,4.15f,width,.222f,.1f,wood,oak);
        // Sliding door leaf, deep jambs, transom and a quiet light above.
        float entry=use==1?.881f:4.304f;
        piece(entry,1.3f,4.14f,1.213f,2.6f,.104f,black,metal);
        piece(entry,1.239f,4.064f,1.061f,2.478f,.07f,use==3?blue:wood,oak);
        piece(entry+.379f,.969f,4.006f,.046f,.529f,.081f,copper,metal);
        light(entry,2.687f,4.128f,.296f,.092f,.064f,4,{.612f,1.871f,.78f});
        auto rack=[&](float x,float base,int n,float w){
            piece(x,base+.231f*n,3.903f,w,.462f*n,.446f,black,metal);
            for(int j=0;j<n;j++){
                float h=base+.462f*j;
                piece(x,h+.033f,3.674f,w+.046f,.066f,.211f,wood,oak);
                const XYZ color[4]={linen,blue,hide,bottle};
                int count=2+int(w*.993f);
                for(int f=0;f<count;f++){
                    float a=base+.462f*j+.074f;
                    float h=.123f+.067f*float((f*19+j*13+use*31)%4);
                    float b=w/count;
                    piece(x+b*(f+.5f-.5f*count),a+h*.5f,3.677f,b*.819f,h,.139f,color[(f+3*j)%4],sign);
                }
            }
        };
        auto desk=[&](float x,float y,float z,float width,XYZ c){
            piece(x,y,z,width,.092f,.867f,c,oak);
            for(float q:{-.441f,.441f})
                piece(x+q*width,y*.5f,z,.092f,y-.089f,.619f,black,metal);
        };
        auto chair=[&](float x,float z,XYZ color){
            piece(x,.239f,z,.112f,.478f,.131f,black,metal);
            piece(x,.051f,z,.49f,.057f,.474f,black,metal);
            piece(x,.491f,z,.557f,.147f,.579f,color,textile);
            piece(x,.821f,z-.247f,.535f,.581f,.12f,color,textile);
        };
        auto console=[&](float x,float y,float z){
            piece(x,y+.17f,z,.073f,.265f,.074f,black,metal);
            piece(x,y+.439f,z,.724f,.437f,.081f,black,metal);
            light(x,y+.44f,z-.044f,.658f,.351f,.006f,4,{.141f,.364f,.614f});
        };
        auto planter=[&](float x,float z){
            piece(x,.294f,z,.59f,.588f,.591f,linen,stone);
            piece(x,.593f,z,.629f,.088f,.631f,concrete,stone);
            for(int j=0;j<3;j++)
                piece(x+.177f*(j-1),.909f+.19f*(j==1),z+.08f*(j-1),.199f,
                     .619f+.38f*(j==1),.278f,j==2?bottle:XYZ{.322f,.447f,.184f},plant);
        };
        if(use==0){
            desk(2.123f,.743f,1.821f,2.587f,wood);
            console(1.48f,.764f,1.956f);
            chair(1.59f,1.046f,blue);
            chair(2.769f,2.529f,blue);
            rack(.851f,0,6,1.28f);
            piece(2.539f,1.796f,4.123f,1.868f,1.017f,.108f,frost,sign);
            piece(2.539f,1.257f,4.037f,1.499f,.046f,.217f,black,metal);
            planter(4.541f,.638f);
        }else if(use==1){
            desk(2.708f,.411f,1.232f,1.856f,wood);
            piece(3.127f,.22f,2.64f,2.731f,.44f,1.116f,blue,textile);
            piece(3.127f,.756f,3.081f,2.731f,.789f,.269f,blue,textile);
            for(float x:{2.292f,3.116f,3.94f}){
                piece(x,.529f,2.49f,.776f,.211f,.763f,linen,textile);
                piece(x,.849f,2.837f,.691f,.398f,.207f,hide,textile);
            }
            piece(3.177f,2.124f,4.132f,1.596f,.946f,.118f,wood,oak);
            piece(3.177f,2.124f,4.061f,1.484f,.855f,.038f,bottle,sign);
            piece(1.162f,.871f,1.173f,.047f,1.739f,.048f,black,metal);
            light(1.162f,1.74f,1.173f,.541f,.292f,.467f,4,{1.264f,.928f,.639f});
            planter(4.583f,1.384f);
        }else if(use==2){
            rack(1.968f,.024f,6,3.16f);
            desk(1.641f,1.012f,2.091f,2.571f,hide);
            piece(1.641f,.54f,2.06f,2.531f,.933f,.71f,wood,oak);
            console(2.344f,1.036f,2.128f);
            for(int j=0;j<3;j++)piece(.744f+.357f*j,1.19f,1.837f,.255f,.316f,.18f,j?blue:bottle,sign);
            planter(.668f,.663f);planter(4.562f,2.492f);
        }else{
            for(float x:{.858f,2.34f}){
                piece(x,1.32f,3.046f,1.315f,2.64f,.898f,concrete,metal);
                piece(x,1.397f,2.57f,1.049f,2.149f,.107f,black,metal);
                for(int j=0;j<4;j++){
                    float h=.532f+j*.521f;
                    piece(x,h,2.469f,.847f,.331f,.131f,blue,sign);
                    light(x-.246f,h,2.39f,.212f,.061f,.037f,4,{1.618f,.918f,.142f});
                }
            }
            desk(3.11f,1.016f,1.423f,2.073f,wood);
            console(3.34f,1.027f,1.441f);
        }
    }
    static inline XYZ direction(unsigned face){return dir(face>>1,face&1?1.f:-1.f);}
    static inline XYZ point(const Solid& s,unsigned face,float x,float y){
        int axis=face>>1,u=(axis+1)%3,v=(axis+2)%3;
        return s.A+(s.B-s.A)*(dir(axis,float(face&1))+dir(u,x)+dir(v,y));
    }
    // Segment endpoints share a face coordinate with the receiving surface.
    // Skip the owner in each direction so the surface cannot shade itself.
    struct Link {float t;int id,face;};
    Link cast(XYZ p,XYZ d,unsigned skip,int source=-1)const{
        auto inv=[](float f){return 1.f/std::copysign(std::max(std::abs(f),1.e-12f),f);};
        XYZ q{inv(d.x),inv(d.y),inv(d.z)};
        float limit=source>=0?.9999f:1.e4f;
        int target=-1,face=-1;
        for(int i=0;i<int(forms.size());i++)if(i!=int(skip)&&i!=source){
            const auto& b=forms[i];
            XYZ lo=(b.A-p)*q,hi=(b.B-p)*q;
            float x=std::min(lo.x,hi.x),y=std::min(lo.y,hi.y),z=std::min(lo.z,hi.z);
            float a=std::max(x,std::max(y,z));
            float c=std::min(std::max(lo.x,hi.x),std::min(std::max(lo.y,hi.y),std::max(lo.z,hi.z)));
            if(a>0&&a<limit&&c>a){
                if(source>=0)return {a,i,0};
                target=i;limit=a;
                int axis=x>y&&x>z?0:y>z?1:2;
                face=2*axis+(d[axis]<0);
            }
        }
        return {limit,target,face};
    }
    // Address a diffuse atlas in material coordinates. Adjacent texels
    // of unrelated geometry never filter into one another.
    template<bool linear=true> Sample fetch(const std::vector<Sample>& A,unsigned id,unsigned f,XYZ p)const{
        const auto& s=forms[id];const Tile& t=s.tile[f];
        if(!t.nx)return {};
        int u=((f>>1)+1)%3,v=((f>>1)+2)%3;
        float x=std::clamp((p[u]-s.A[u])/(s.B[u]-s.A[u])*t.nx-.5f,0.f,float(t.nx-1));
        float y=std::clamp((p[v]-s.A[v])/(s.B[v]-s.A[v])*t.ny-.5f,0.f,float(t.ny-1));
        if constexpr(!linear)return A[t.start+int(x+.5f)+int(y+.5f)*t.nx];
        int i=int(x),j=int(y),ox=i+1<t.nx,oy=j+1<t.ny?t.nx:0;
        auto at=A.data()+t.start+i+j*t.nx;
        auto mix=[](Sample a,Sample b,float u){
            return Sample{a.power*(1-u)+b.power*u,a.clear*(1-u)+b.clear*u};
        };
        return mix(mix(at[0],at[ox],x-i),mix(at[oy],at[ox+oy],x-i),y-j);
    }
    void bake(){
        std::vector<Site> grid;
        const unsigned sides[5]={1,0,3,2,4};
        for(unsigned i=0;i<forms.size();i++){
            auto& box=forms[i];
            if(box.material==emit)continue;
            XYZ size=box.B-box.A;
            for(unsigned f=0;f<6;f++){
                if(i<5&&f!=sides[i])continue;
                int u=((f>>1)+1)%3,v=((f>>1)+2)%3;
                float scale=i<5?2.8f:1.75f;
                int w=1+int(scale*size[u]),h=1+int(scale*size[v]);
                box.tile[f]={int(grid.size()),w,h};
                for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                    auto q=point(box,f,(x+.5f)/w,(y+.5f)/h);
                    grid.push_back({q,box.base*box.base,i,f});
                }
            }
        }
        // Area sources and a sampled, open-front diffuse boundary.
        // Store unit responses for two independent illumination states.
        // Neither the sun phase nor the occupancy is baked into the cache.
        struct Path {int id=-1,face=0;XYZ p;};
        constexpr int rays=16;
        std::vector<std::array<Path,rays>> hops(grid.size());
        atlas.resize(grid.size());
        for(unsigned i=0;i<grid.size();i++){
            auto& q=grid[i];XYZ normal=direction(q.face);
            XYZ power{};
            for(auto& lamp:lights){
                auto& s=forms[lamp.id];XYZ N=direction(lamp.face);
                int u=((lamp.face>>1)+1)%3,v=((lamp.face>>1)+2)%3;
                XYZ dl=s.B-s.A;
                int a=1+int(dl[u]*3.2f),b=1+int(dl[v]*3.2f);
                float factor=dl[u]*dl[v]*(.318309886f/(a*b));
                if(factor<.00036f)continue;
                float flux=0;
                for(int y=0;y<b;y++)for(int x=0;x<a;x++){
                    XYZ d=point(s,lamp.face,(x+.5f)/a,(y+.5f)/b)-q.p;
                    float c=d.dp(normal),z=-N.dp(d);
                    if(c<=0||z<=0)continue;
                    float d2=d.dp(d)+factor;
                    if(cast(q.p,d,q.id,int(lamp.id)).id<0)flux+=c*z/(d2*d2);
                }
                power=power+lamp.flux*(factor*std::min(flux,1.f/factor));
            }
            int u=((q.face>>1)+1)%3,v=((q.face>>1)+2)%3;
            float escape=0.f;
            for(int j=0;j<rays;j++){
                float angle=j*2.39996323f+float(i%19)*.31415927f;
                float r=(j+.5f)*(1.f/rays);
                XYZ d=normal*std::sqrt(1.f-r)+dir(u,std::sqrt(r)*std::cos(angle))+dir(v,std::sqrt(r)*std::sin(angle));
                auto hit=cast(q.p,d,q.id);
                if(hit.id>=0)hops[i][j]={hit.id,hit.face,q.p+d*hit.t};
                else if(d.z<0)escape+=1.f/rays;
            }
            atlas[i]={power*q.albedo,q.albedo*escape};
        }
        auto direct=atlas,last=direct;
        for(int order=0;order<3;order++){
            for(unsigned i=0;i<grid.size();i++){
                XYZ a,b;
                for(auto& path:hops[i])if(path.id>=0){
                    auto other=fetch<false>(last,unsigned(path.id),unsigned(path.face),path.p);
                    a=a+other.power;
                    b=b+other.clear;
                }
                auto gain=grid[i].albedo*(1.f/rays);
                atlas[i]={direct[i].power+gain*a,direct[i].clear+gain*b};
            }
            if(order<2)last=atlas;
        }
    }
    explicit Studio(unsigned use){layout(use);partition();bake();}
    static const Studio& acquire(int i){
        switch(i){
            case 0:{static const Studio one(0);return one;}
            case 1:{static const Studio one(1);return one;}
            case 2:{static const Studio one(2);return one;}
            default:{static const Studio one(3);return one;}
        }
    }
    struct Coat {
        V wall=V(0),glow=V(0);
    };
    void sample(F x,F y,F a,F b,F c,F seed,F focus,F footprint,Coat& sample)const{
        auto inverse=[](F d){return sel(d<0,F(-1),F(1))/hi(.00001f,absF(d));};
        F ix=inverse(a),iy=inverse(b),iz=inverse(c);
        F nearest=100000.f,which=-1.f,side=4.f;
        // All active rays enter on z=0. Project their envelope against
        // eight or sixteen objects at a time, then intersect only surviving
        // objects. Keep the original order for coincident faces.
        auto envelope=[&](F p){return F(maximum(sel(focus>.0001f,p,F(-1.e15f))));};
        auto west=envelope(-x),east=envelope(x),base=envelope(-y),peak=envelope(y);
        auto sx=a*iz,sy=b*iz;
        auto w=envelope(-sx),e=envelope(sx),h=envelope(-sy),j=envelope(sy);
        unsigned begin=0;
        for(const auto& block:spans){
            auto test=[](F p,F d,const Span& r){return p+d*r.at+absF(d)*r.delta;};
            unsigned pending=bits((test(west,w,block)>-block.right)&(test(east,e,block)>block.left)
                                 &(test(base,h,block)>-block.top)&(test(peak,j,block)>block.bottom));
            while(pending){
            unsigned id=begin+__builtin_ctz(pending);
            if(id>=forms.size())break;
            pending&=pending-1;
            const auto& q=forms[id];
            F ax=(q.A.x-x)*ix,bx=(q.B.x-x)*ix;
            F ay=(q.A.y-y)*iy,by=(q.B.y-y)*iy;
            F az=q.A.z*iz,bz=q.B.z*iz;
            F xx=lo(ax,bx),yy=lo(ay,by),first=hi(xx,hi(yy,az));
            F last=lo(hi(ax,bx),lo(hi(ay,by),bz));
            auto live=(first<nearest)&(first>-.00001f)&(last>first);
            if(any(live)){
                nearest=sel(live,first,nearest);
                which=sel(live,F(float(id)),which);
                F face=sel(xx>hi(yy,az),sel(a>0,F(0),F(1)),
                           sel(yy>az,sel(b>0,F(2),F(3)),F(4)));
                side=sel(live,face,side);
            }
            }
            begin+=lanes;
        }
        // Only a single lookup per active ray, including glass hits in
        // mirrors. Radiance is stored linearly, independent of room use.
        F px=x+nearest*a,py=y+nearest*b,pz=nearest*c;
        F material=0,u=0,v=0;
        V night(0),day(0),tint(0);
        for(int i=0;i<int(sizeof(F)/4);i++){
            if(focus.v[i]<=.0001f||which.v[i]<0)continue;
            unsigned q=unsigned(which.v[i]),f=unsigned(side.v[i]);
            XYZ p{px.v[i],py.v[i],pz.v[i]};
            auto st=fetch(atlas,q,f,p);
            auto& box=forms[q];
            if(box.material==emit){
                for(auto& lamp:lights)if(lamp.id==q&&lamp.face!=2)
                    st.power=lamp.flux*(lamp.face==f?1.f:.012f);
            }
            auto assign=[&](V& v,XYZ a){v.x.v[i]=a.x;v.y.v[i]=a.y;v.z.v[i]=a.z;};
            assign(night,st.power);assign(day,st.clear);assign(tint,box.base);
            material.v[i]=float(box.material);
            u.v[i]=p[((f>>1)+1)%3];v.v[i]=p[((f>>1)+2)%3];
        }
        auto is=[&](unsigned m){return absF(material-float(m))<.5f;};

        auto rule=[&](F value,float pitch,float width){
            F d=absF(frac(value*(1.f/pitch)+.5f)-.5f)*pitch;
            F w=hi(.0001f,footprint);
            return mix(sat(.5f+(.5f*width-d)/w)*lo(1.f,width/w),width/pitch,smooth(.4f*pitch,pitch,w));
        };
        F clear=smooth(.12f,.011f,footprint);
        F joins=hi(rule(u,.568f,.009f),rule(v,.782f,.008f));
        F woodgrain=.17f*sine(u*61.f+2.f*sine(3.f*v))+.081f*sine(93.f*u-4.f*v);
        F tone=sel(is(oak),1.f+clear*woodgrain-.611f*rule(u,.181f,.007f),F(1));
        tone=sel(is(stone),1.f-.413f*joins,tone);
        tone=sel(is(textile),1.f-.31f*rule(v,.164f,.012f),tone);
        tone=sel(is(sign),1.f-.341f*rule(v,.137f,.048f)-.3f*rule(u,.252f,.011f),tone);
        // Fittings preserve their emitted radiance. A material palette
        // affects only reflected flux.
        V dye=mix(V(.728f,.861f,1.079f),V(1.101f,.829f,.689f),seed);
        V pigment=sel(is(emit),V(1),dye*hi(.09f,tone));
        V power=night*pigment;
        // A thin fixture crossing a sample is an area integral rather
        // than a point event. Project both ends of each emitting surface
        // back onto the entry plane, preserving its angular area.
        if(any((focus>.0001f)&(b>.000001f))){
            F step=hi(.00013f,footprint);
            auto area=[&](F low,F up,F at){
                return sat((lo(up,at+step*.5f)-hi(low,at-step*.5f))/step);
            };
            for(auto& lamp:lights)if(lamp.face==2){
                auto& q=forms[lamp.id];
                F low=q.A.y-b*iz*q.B.z,up=q.A.y-b*iz*q.A.z;
                F fraction=area(low,up,y);
                if(!any(fraction>.00001f))continue;
                F d=lo(q.B.z*iz,hi(q.A.z*iz,(q.A.y-y)*iy));
                F u=x+a*d;
                F portion=mask(fraction*area(q.A.x,q.B.x,u),
                             (b>0)&((d<nearest+step*1.41f)|(absF(which-float(lamp.id))<.5f)));
                V flux(lamp.flux.x,lamp.flux.y,lamp.flux.z);
                power=mix(power,flux,portion);
            }
        }
        V sky=(day*1.734f+tint*tint*.046f)*pigment;
        auto root=[](V q){return V(sqrtF(hi(0.f,q.x)),sqrtF(hi(0.f,q.y)),sqrtF(hi(0.f,q.z)));};
        auto active=focus>.0001f;
        sample.wall=sel(active,root(sky),sample.wall);
        sample.glow=sel(active,root(power),sample.glow);
    }
    static Coat trace(F which,F x,F y,F breadth,F ceiling,F du,F dv,F dz,F seed,F jitter,F filter,F footprint){
        F sx=width/hi(.01f,breadth),sy=height/hi(.01f,ceiling);
        F a=du*sx,b=dv*sy,c=dz*depth/(2.91f+1.6f*seed);
        x=x*sx;y=y*sy;
        auto reverse=seed>.5f;
        x=sel(reverse,width-x,x);
        a=sel(reverse,-a,a);
        Coat result;
        for(int i=0;i<4;i++){
            F active=mask(filter,absF(which-float(i))<.5f);
            if(any(active>.0001f))
                acquire(i).sample(x,y,a,b,c,seed,active,footprint,result);
        }
        return result;
    }
    static constexpr float drive=2.721f;
    // The full room tracer retires long before a complete room fits in a
    // pixel. In between, integrate the actual luminous rectangles across
    // the ray cone, retaining the silhouettes of the doors and worktops.
    // The arguments are in the same canonical room as trace() above.
    struct Opening {F u=0,v=0,weight=0;};
    __attribute__((noinline)) static F projection(const Opening& o,F px,F py,F side,F tilt,
                                                  F home,F lease,F bounce,F direct){
        F u=o.u*width,v=o.v*height;
        px=hi(.077f,px);py=hi(.077f,py);
        auto cover=[](F x,F span,F pixel){
            return sat(lo(span,.5f*(span+pixel)-absF(x))/pixel);
        };
        auto front=[&](F x,F y,F z,F w,F h){
            return cover(u+side*z-x,w,px)*cover(v+tilt*z-y,h,py);
        };
        F ceiling=mix(3.328f,2.731f,home);
        F center=mix(2.55f,2.981f,home);
        F slope=hi(0.f,tilt);
        // A ray to the underside reaches it at z=(ceiling-v)/tilt.
        // Retain the x/z shear through the visible depth of the emitter.
        auto down=[&](F x,F y,F z,F w,F d){
            F k=hi(.00001f,slope);
            F a=hi(z-.5f*d,(y-v-.5f*py)/k);
            F b=lo(z+.5f*d,(y-v+.5f*py)/k);
            F span=hi(0.f,b-a);
            F edge=px+.5f*absF(side)*span;
            return cover(u+.5f*(a+b)*side-x,w,edge)*sat(span*slope/py);
        };
        F key=down(center,ceiling-.081f,2.14f,1.573f,.341f);
        F wash=down(2.55f,3.4545f,3.34f,4.298f,.139f);
        // Normalize to the projected fractional area of the two sources.
        // A wall that clips a lamp really does hide its share of the flux.
        constexpr float area=(8.52f*1.573f*.341f+5.04f*4.298f*.139f)/(width*height);
        F beam=direct*(8.52f*key+5.04f*wash)/hi(.00001f,slope*area);
        F entry=front(mix(4.304f,.881f,home),1.3f,4.088f,1.213f,2.6f);
        F sofa=front(3.127f,.613f,2.91f,2.731f,1.074f);
        F desk=front(2.123f,.596f,1.821f,2.587f,.61f);
        F furniture=sel(lease>1.5f,front(1.641f,.54f,2.06f,2.531f,.933f),mix(desk,sofa,home));
        F light=front(1.162f,1.74f,.9395f,.541f,.292f)*home;
        F reveal=hi(0.f,lo(u,width-u));
        F edge=lo(reveal,lo(v,height-v));
        F frame=ease(sat((edge+.11f)/(.44f+.19f*hi(px,py))));
        F y=v+tilt*depth;
        F wall=cover(u+side*depth-width*.5f,width,px)*cover(y-height*.5f,height,py);
        F ambient=(.792f+.523f*wall+.263f*smooth(.28f,2.86f,v))*(.41f+.682f*frame);
        ambient=ambient*(1-.74f*entry)*(1-.653f*furniture);
        return bounce*ambient+beam+.961f*light;
    }
    // Aggregate irradiance for unresolved rooms. The fitted floor and
    // wall response is from the transfer cache. Direct fixture power is
    // projected area, clipped to the actual room opening.
    static inline F exposure(F side,F tilt,F widthAt,F heightAt,F z,F lease,const Opening& view,
                             F pixelX,F pixelY,F seed){
        F x=absF(side)*width/hi(.01f,widthAt)*(z/depth);
        F y=tilt*height/hi(.01f,heightAt)*(z/depth);
        F slope=hi(0.f,y);
        F low=smooth(.03f,.25f,slope);
        F home=mask(1.f,absF(lease-1.f)<.5f);
        F diffuse=mix(.024f,.017f,smooth(0.f,.67f,absF(y)));
        diffuse=mix(diffuse,.014f,smooth(.522f,2.4f,x));
        F pendant=.239f*smooth(1.63f,.741f,x)
            *smooth(1.731f,1.367f,slope+home*.316f);
        F wash=.157f*smooth(1.547f,.153f,x)*smooth(1.13f,.949f,slope);
        F lobe=lo(.319f,slope*(pendant+wash)*low);
        F radiance=diffuse+lobe;
        if(any(view.weight>0)){
            auto reverse=seed>.5f;
            Opening o{sel(reverse,1-view.u,view.u),view.v,view.weight};
            F dx=sel(reverse,-signCopy(x,side),signCopy(x,side));
            F detail=projection(o,pixelX*(width/3.f),pixelY*height,dx,y,home,lease,diffuse,lobe);
            radiance=mix(radiance,detail,view.weight);
        }
        return (drive*drive)*radiance;
    }
    static bool enabled(){
        static const bool result=[]{
            const char* p="1";
            return !p||*p!='0';
        }();
        return result;
    }
};
}
