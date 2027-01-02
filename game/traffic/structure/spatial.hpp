#pragma once
// Include inside namespace civ after Forest. A long street needs an index
// over placed shapes. Repeated groups share their own exact local trees.
// The wide part of the index stores bounds and original paths, no materials.
#ifdef __AVX2__
#if defined(__clang__)
#pragma clang attribute push(__attribute__((target("avx512f,avx512bw,avx512vl,avx512dq"))),apply_to=function)
#elif defined(__GNUC__)
#pragma GCC push_options
#pragma GCC target("avx512f,avx512bw,avx512vl,avx512dq")
#endif
// A world-space index for the placed solids. The silhouettes, normals, texture coordinates
// and material IDs still come from meet() in the original solid’s coordinate system.
struct Spatial {
    struct Ray { P o,d; double from,far; unsigned key; int part; };
    struct alignas(64) Wide16{
        float origin[3],step[3];unsigned count;alignas(16) uint8_t side[6][16];int child[16];
    };
    // Keep the first levels in floats. A byte step at the city scale spans
    // many windows. Only the smaller lower branches use compressed bounds.
    struct alignas(64) Upper {
        float side[6][16];int child[16];unsigned count;
    };
    static constexpr int upperTag=1<<28;
    std::vector<Upper> upper;
    struct Transform {
        P t,u,v,w;
        P line(P p)const{return u*p.x+v*p.y+w*p.z;}
        Transform child(const Copy& e)const{
            return {t+line(e.at),line(e.u)*e.sx,line(e.v)*e.sy,line(e.w)*e.sz};
        }
    };
    struct Path {int parent,which,index;};
    struct Object {int path,solid;}; // -1 visits this part, -2 retries from the root
    template<class T,class=void> struct Crew:std::false_type {};
    template<class T> struct Crew<T,std::void_t<decltype(T::crew)>>:std::true_type {};
    // A named part keeps its drawing key through reordering. Older models
    // use zero-based solid indices and one-based copy indices.
    template<class Item> static auto label(const Item& item,unsigned,int)->decltype(item.name){return item.name;}
    template<class Item> static unsigned label(const Item&,unsigned id,long){return id;}
    struct Bounds {
        float a[3]{1e30f,1e30f,1e30f},b[3]{-1e30f,-1e30f,-1e30f};
        void take(const Bounds& q){
            for(int k=0;k<3;++k){a[k]=std::min(q.a[k],a[k]);b[k]=std::max(q.b[k],b[k]);}
        }
        float size()const{
            float x=b[0]-a[0],y=b[1]-a[1],z=b[2]-a[2];return x*y+y*z+z*x;
        }
    };
    struct Arm {
        int begin=0,end=0;
        Bounds box;
        int n()const{return end-begin;}
    };
    struct Outline{Bounds box;Object id;};
    std::vector<Path> paths;
    std::vector<Object> refs;
    std::vector<Wide16> nodes;
    std::vector<Outline> tmp; // only during construction
    int base,entry=-1;
    bool relative=false,valid=true;
    // One million references bounds the temporary sort as well as the
    // resident index. A forest that exceeds it keeps its existing traversal.
    static constexpr size_t maxItems=1u<<20;
    static constexpr int moduleLimit=4096;
    std::vector<int> weight;
    // Saturated counts need no expansion of a deeply repeated building.
    int count(const Forest& f,int id,int level){
        if(level>31||id<0||size_t(id)>=f.part.size()){valid=false;return 0;}
        auto& n=weight[size_t(id)];
        if(n>=0)return n;
        const auto& q=f.part[size_t(id)];
        n=int(std::min<size_t>(q.solid.size(),moduleLimit+1));
        for(auto& c:q.copy){
            if(n>moduleLimit)break;
            n+=count(f,c.part,level+1);
        }
        n=std::min(n,moduleLimit+1);
        return n;
    }
    void insert(int path,int index,P t,P u,P v,P w){
        if(!valid||tmp.size()>=maxItems){valid=false;return;}
        const auto ax=[](P q){return P{std::abs(q.x),std::abs(q.y),std::abs(q.z)};};
        const P h=ax(u)+ax(v)+ax(w);
        const P lo=t-h,hi=t+h;
        // Round out, independent of the direction from which the ray arrives. Include
        // the accumulated rounding of the transformed basis and the float conversion.
        const double eps=.003+3.e-7*std::max({std::abs(t.x)+h.x,std::abs(t.y)+h.y,std::abs(t.z)+h.z});
        Bounds box{{float(lo.x-eps),float(lo.y-eps),float(lo.z-eps)},{float(hi.x+eps),float(hi.y+eps),float(hi.z+eps)}};
        tmp.push_back({box,{path,index}});
    }
    // meet() projects onto the axes with dot products. The forward
    // transform used to split bounds is its inverse only for orthonormal
    // frames. Rounded or skewed frames must keep the original leaf tests.
    static bool rigid(P u,P v,P w){
        constexpr double e=1e-10;
        return std::abs(u.dot(u)-1)<e&&std::abs(v.dot(v)-1)<e&&std::abs(w.dot(w)-1)<e&&
               std::abs(u.dot(v))<e&&std::abs(v.dot(w))<e&&std::abs(w.dot(u))<e;
    }
    // A placed box can refer back to its original part. Limit the
    // inverse to well-conditioned frames. Leave everything else intact.
    static bool canOpen(const Part& q,int level){
        for(const auto& c:q.copy)if(!rigid(c.u,c.v,c.w))return false;
        for(const auto& s:q.solid)if(!rigid(s.u,s.v,s.w)){
            if(!level||s.kind!=Box)return false;
            if(s.u.dot(s.u)>2||s.v.dot(s.v)>2||s.w.dot(s.w)>2)return false;
            if(!(std::abs(s.u.dot(s.v.cross(s.w)))>.5))return false;
        }
        return true;
    }
    void list(const Forest& f,int parent,int id,int child,int level,const Transform& m){
        if(!valid || level>31 || id<0 || size_t(id)>=f.part.size()){valid=false;return;}
        if(f.part[id].order.empty())return;
        if(paths.size()>=maxItems){valid=false;return;}
        const int path=int(paths.size());
        paths.push_back({parent,id,child});
        const Part& part=f.part[id];
        // Open the top two levels to find nearby objects across copy
        // boundaries. Below that, stop at a reusable local tree.
        if((level>1&&count(f,id,level)<=moduleLimit)||!canOpen(part,level)){
            // At the root there is no enclosing copy. Keep the whole tree
            // rather than indexing a reference back to the compiled root.
            if(!level){valid=false;return;}
            const auto& b=part.box;
            const P t=m.t+m.line((b.hi+b.lo)*.5),h=(b.hi-b.lo)*.5;
            insert(path,-1,t,m.u*h.x,m.v*h.y,m.w*h.z);
            return;
        }
        for(size_t i=0;valid&&i<part.solid.size();++i){
            const auto& s=part.solid[i];
            const P t=m.t+m.line(s.c),u=m.line(s.u)*s.h.x,v=m.line(s.v)*s.h.y,w=m.line(s.w)*s.h.z;
            if(!rigid(s.u,s.v,s.w)){
                // meet() projects onto the axes. Invert that projection
                // to bound the actual box. Only a ray near this box
                // needs the original part's grouping and clipping tests.
                const P x=s.v.cross(s.w),y=s.w.cross(s.u),z=s.u.cross(s.v);
                const double det=s.u.dot(x);
                insert(path,-2,t,m.line(x)*(s.h.x/det),m.line(y)*(s.h.y/det),m.line(z)*(s.h.z/det));
                continue;
            }
            // Partition a full elliptical band along quadrant arcs.
            if(s.kind==Arch&&std::max(s.h.x,s.h.y)>16&&s.s[2]>0&&s.s[3]>0&&s.s[2]<=s.s[6]&&s.s[3]<=s.s[7]&&s.s[0]==s.s[4]&&s.s[1]==s.s[5]){
                // Inner and outer arcs share a centre. In one quadrant
                // both normalized coordinates are bounded by endpoints.
                const int N=4*int(std::clamp(std::max(s.h.x,s.h.y)/5.,4.,256.));
                for(int j=0;j<N;++j){
                    double x=1.,y=1.,X=-1.,Y=-1.;
                    for(double h:{j*6.283185307179586/N,(j+1)*6.283185307179586/N})
                    for(int i:{2,6}){
                        const double m=s.s[0]+std::cos(h)*s.s[i],n=s.s[1]+std::sin(h)*s.s[i+1];
                        x=std::min(x,m);X=std::max(X,m);y=std::min(y,n);Y=std::max(Y,n);
                    }
                    x=std::max(x,-1.);y=std::max(y,-1.);X=std::min(X,1.);Y=std::min(Y,1.);
                    if(x>X+1e-12||y>Y+1e-12)continue;
                    insert(path,int(i),t+u*(.5*(X+x))+v*(.5*(Y+y)),u*(.5*(X-x)),v*(.5*(Y-y)),w);
                }
            }else if(s.kind==Box&&std::max({s.h.x,s.h.y,s.h.z})>18&&std::min({s.h.x,s.h.y,s.h.z})<14){
                const auto slices=[](double length){return 1+int(std::min(63.,length/18.));};
                const int a=slices(s.h.x),b=slices(s.h.y),c=slices(s.h.z);
                const P h=u*(1./a),k=v*(1./b),l=w*(1./c);
                for(int x=0;x<a;++x)for(int y=0;y<b;++y)for(int z=0;z<c;++z)
                    insert(path,int(i),t+h*(2*x+1-a)+k*(2*y+1-b)+l*(2*z+1-c),h,k,l);
            }else if(s.kind==Cylinder&&v.size()>24&&u.size()<1&&w.size()<1){
                const int n=1+int(std::min(127.,v.size()/10.));
                for(int j=0;j<n;++j)insert(path,int(i),t+v*((2.*j+1-n)/n),u,v*(1./n),w);
            }else insert(path,int(i),t,u,v,w);
        }
        for(size_t i=0;valid&&i<part.copy.size();++i){
            const Copy& c=part.copy[i];list(f,path,c.part,int(i),level+1,m.child(c));
        }
    }
    Arm split(Arm& a){
        constexpr int N=12;
        struct Bin{Bounds box;int n=0;void take(const Bounds& q,int count=1){box.take(q);n+=count;}};
        Bin bins[3][N];Bounds c;
        for(int i=a.begin;i<a.end;++i){
            const auto& q=tmp[i].box;
            for(int k=0;k<3;++k){
                float x=q.a[k]+q.b[k];c.a[k]=std::min(c.a[k],x);c.b[k]=std::max(c.b[k],x);
            }
        }
        const float sc[3]={N/std::max(1e-8f,c.b[0]-c.a[0]),N/std::max(1e-8f,c.b[1]-c.a[1]),N/std::max(1e-8f,c.b[2]-c.a[2])};
        auto which=[&](const Bounds& q,int k){return std::min(N-1,int((q.a[k]+q.b[k]-c.a[k])*sc[k]));};
        for(int i=a.begin;i<a.end;++i)for(int k=0;k<3;k++){
            const auto& q=tmp[i].box;
            bins[k][which(q,k)].take(q);
        }
        int axis=-1,stop=0;double best=1e290;
        for(int k=0;k<3;++k){
            Bin r,l;double right[N]={};
            for(int j=N-1;j>0;--j){
                if(bins[k][j].n)r.take(bins[k][j].box,bins[k][j].n);
                right[j]=r.n==0?1e300:double(r.n)*r.box.size();
            }
            for(int j=0;j<N-1;++j){
                if(!bins[k][j].n)continue;
                l.take(bins[k][j].box,bins[k][j].n);
                double cost=double(l.n)*l.box.size()+right[j+1];
                if(cost<best){best=cost;axis=k;stop=j+1;}
            }
        }
        int mid=(a.begin+a.end)/2;
        if(axis>=0)mid=int(std::partition(tmp.begin()+a.begin,tmp.begin()+a.end,[&](const Outline& p){
            return which(p.box,axis)<stop;})-tmp.begin());
        if(mid<=a.begin||mid>=a.end)mid=(a.begin+a.end)/2;
        Arm b{mid,a.end,{}};
        a.end=mid;a.box=Bounds{};
        for(int i=a.begin;i<mid;++i)a.box.take(tmp[i].box);
        for(int i=mid;i<b.end;++i)b.box.take(tmp[i].box);
        return b;
    }
    int build(Arm a,int level){
        if(!valid || level*15+16>512){valid=false;return -1;}
        if(a.n()==1){int i=int(refs.size());refs.push_back(tmp[a.begin].id);return ~i;}
        Arm group[16];int count=1;group[0]=a;
        while(count<16){
            int at=-1;float best=-1;
            for(int t=0;t<count;++t)if(group[t].n()>1){
                float area=group[t].box.size();
                if(area>best){best=area;at=t;}
            }
            if(at<0)break;
            group[count++]=split(group[at]);
        }
        if(level<4){
            const int index=int(upper.size());
            upper.emplace_back();
            Upper w{};
            w.count=unsigned(count);
            for(int i=0;i<count;++i){
                for(int j=0;j<3;++j){
                    w.side[j][i]=group[i].box.a[j];
                    w.side[j+3][i]=group[i].box.b[j];
                }
                w.child[i]=build(group[i],level+1);
            }
            upper[index]=w;
            return upperTag+index;
        }
        const int index=int(nodes.size());nodes.emplace_back();
        Wide16 c{};
        for(int j=0;j<3;++j){
            c.origin[j]=a.box.a[j];
            c.step[j]=std::max(1.e-7f,(a.box.b[j]-a.box.a[j])/254.f);
        }
        for(int i=0;i<count;++i){
            for(int j=0;j<3;++j){
                const auto& g=group[i].box;
                const float o=c.origin[j],r=c.step[j];
                int x=std::clamp(int((g.a[j]-o)/r),0,255),y=std::clamp(int((g.b[j]-o)/r),0,255);
                while(x>0&&o+x*r>g.a[j])--x;
                while(y<255&&o+y*r<g.b[j])++y;
                if(!(o+x*r<=g.a[j]&&o+y*r>=g.b[j]))valid=false;
                c.side[j][i]=uint8_t(x);c.side[j+3][i]=uint8_t(y);
            }
            c.child[i]=build(group[i],level+1);
        }
        c.count=unsigned(count);nodes[index]=c;
        return index;
    }
    explicit Spatial(const Forest& f,int id):base(id){
        // If a single transform places the whole forest, keep it outside
        // the index. A float box in planet coordinates would lose detail.
        weight.assign(f.part.size(),-1);
        const Transform identity{{0,0,0},{1,0,0},{0,1,0},{0,0,1}};
        relative=f.part[id].solid.empty()&&f.part[id].copy.size()==1;
        if(relative){
            paths.push_back({-1,id,-1});
            list(f,0,f.part[id].copy.front().part,0,1,identity);
        }else list(f,-1,id,-1,0,identity);
        std::vector<int>().swap(weight);
        if(!valid||tmp.size()<2)return;
        Arm a{0,int(tmp.size()),{}};
        for(const auto& it:tmp)a.box.take(it.box);
        nodes.reserve(tmp.size()/4);
        refs.reserve(tmp.size());
        entry=build(a,0);
        std::vector<Outline>().swap(tmp);
    }

    size_t bytes()const{
        return upper.capacity()*sizeof(Upper)+nodes.capacity()*sizeof(Wide16)+refs.capacity()*sizeof(Object)+paths.capacity()*sizeof(Path);
    }

    // The eye, hard shadows and the centre of an area light all use the
    // same conservative slab test. Inflate the slabs for a finite source.
    struct Range {
        __m512 on[3],of[3],in[3],least;
        int near_[3];
        Range(P o,P d,double from,double extra=1e-30){
            least=_mm512_set1_ps(float(from)*.999999f);
            const double od[3]={o.x,o.y,o.z},dd[3]={d.x,d.y,d.z};
            for(int k=0;k<3;++k){
                const double e=std::abs(dd[k])<1e-14?1e-14:dd[k],room=std::abs(od[k])*3e-7+extra;
                const bool neg=e<0;near_[k]=neg?k+3:k;
                in[k]=_mm512_set1_ps(float(1/e));
                on[k]=_mm512_set1_ps(float(neg?od[k]-room:od[k]+room));
                of[k]=_mm512_set1_ps(float(neg?od[k]+room:od[k]-room));
            }
        }
        template<class N> unsigned select(const N& w,float far,__m512& a)const{
            const auto read=[&](int k,int at){
                if constexpr(std::is_same_v<N,Upper>)return _mm512_load_ps(w.side[at]);
                else{
                    __m512 values=_mm512_cvtepi32_ps(_mm512_cvtepu8_epi32(_mm_load_si128((const __m128i*)w.side[at])));
                    return _mm512_add_ps(_mm512_set1_ps(w.origin[k]),_mm512_mul_ps(_mm512_set1_ps(w.step[k]),values));
                }
            };
            const auto lo=[&](int k){return _mm512_mul_ps(_mm512_sub_ps(read(k,near_[k]),on[k]),in[k]);};
            const auto hi=[&](int k){return _mm512_mul_ps(_mm512_sub_ps(read(k,2*k+3-near_[k]),of[k]),in[k]);};
            const __m512 less=_mm512_set1_ps(.9999994f),more=_mm512_set1_ps(1.0000006f);
            a=_mm512_max_ps(_mm512_mul_ps(_mm512_max_ps(_mm512_max_ps(lo(0),lo(1)),lo(2)),less),least);
            const __m512 b=_mm512_min_ps(_mm512_mul_ps(_mm512_min_ps(_mm512_min_ps(hi(0),hi(1)),hi(2)),more),_mm512_set1_ps(far));
            return unsigned(_mm512_cmp_ps_mask(a,b,_CMP_LE_OQ))&((1u<<w.count)-1u);
        }
        template<class N> void append(const N& w,float far,int* stack,int& n)const{
            __m512 a;
            const unsigned mask=select(w,far,a);
            if(!mask)return;
            _mm512_mask_compressstoreu_epi32(stack+n,__mmask16(mask),_mm512_loadu_si512(w.child));
            n+=__builtin_popcount(mask);
        }
    };
    // Visit every placement in the swept radius. The lighting code needs
    // the whole list again if only part of the light is in shadow.
    struct Sweep {
        const Spatial& tree;
        Range range;
        float far;
        int stack[512],n=1;
        Sweep(const Spatial& t,P o,P d,double radius,double distance):
            tree(t),range(o,d,0,radius*1.00001+1e-5),far(float(distance)*1.000001f){stack[0]=t.entry;}
        bool next(Object& id){
            while(n){
                const int i=stack[--n];
                if(i<0){id=tree.refs[~i];return true;}
                if(i>=upperTag)range.append(tree.upper[i-upperTag],far,stack,n);
                else range.append(tree.nodes[i],far,stack,n);
            }
            return false;
        }
    };

    template<bool Any,class Contact> bool shoot(const Forest& f,const Ray& r,Contact& h)const{
        // Equal depths can belong to distinct copies. Only the original order of
        // the part hierarchy decides those ties, so go back to it in that case.
        const auto recover=[&](){const int id=h.id;h=Found{};h.t=r.far;h.id=id;return f.traceBase(r.part,r.o,r.d,r.from,h,Any,r.key);};
        P o=r.o,d=r.d;
        if(relative){
            const auto& loc=f.part[base].copy[0];
            const auto proj=[&](P x){return P{x.dot(loc.u)/loc.sx,x.dot(loc.v)/loc.sy,x.dot(loc.w)/loc.sz};};
            o=proj(o-loc.at);d=proj(d);
        }
        const Range range(o,d,r.from);
        struct Pending{int i;float t;};
        // At each level at most 15 siblings wait. The builder checks this bound.
        std::conditional_t<Any,int,Pending> st[512];int n=0;bool found=false;
        float far_=float(h.t)*1.0000002f;
        if constexpr(Any)st[n++]=entry;else st[n++]={entry,0};
        int cached=-1,winning=-1;P s,v;int route[32];unsigned keys[32];int count=0;
        while(n){
            int index;
            if constexpr(Any)index=st[--n];
            else{
                const Pending next=st[--n];if(next.t>far_)continue;
                index=next.i;
            }
            if(index>=0){
                const auto visit=[&](const auto& w){
                    if constexpr(Any)range.append(w,far_,st,n);
                    else{
                        __m512 a;
                        unsigned mask=range.select(w,far_,a);
                        if(!mask)return;
                        const int start=n;
                        alignas(64) float at[16];_mm512_store_ps(at,a);
                        while(mask){
                            const int k=__builtin_ctz(mask);mask&=mask-1;
                            int i=n++;float t=at[k];
                            while(i>start&&st[i-1].t<t){st[i]=st[i-1];--i;}
                            st[i]={w.child[k],t};
                        }
                    }
                };
                if(index>=upperTag)visit(upper[size_t(index-upperTag)]);
                else visit(nodes[size_t(index)]);
                continue;
            }
            const auto idx=refs[size_t(~index)];
            if(cached!=idx.path){
                cached=idx.path;count=0;
                for(int b=cached;paths[b].parent!=-1;b=paths[b].parent){if(count>=31)return recover();route[count++]=b;}
                unsigned k=r.key;keys[count]=k;
                int begin=count;
                s=o;v=d;
                if(relative){
                    --begin;
                    if constexpr(!Any){
                        const auto& e=f.part[base].copy.front();
                        k=(k^e.seed)*2654435761u+label(e,1,0);
                        keys[begin]=k;
                    }
                }
                for(int i=begin;i-->0;){
                    const auto x=paths[route[i]];const Copy& e=f.part[paths[x.parent].which].copy[x.index];const P r0=s-e.at;
                    s={r0.dot(e.u)/e.sx,r0.dot(e.v)/e.sy,r0.dot(e.w)/e.sz};v={v.dot(e.u)/e.sx,v.dot(e.v)/e.sy,v.dot(e.w)/e.sz};
                    if constexpr(!Any){k=(k^e.seed)*2654435761u+label(e,unsigned(x.index+1),0);keys[i]=k;}
                }
            }
            // Admit an equal distance to detect ties across paths and
            // recheck those rays in the original binary order.
            double far=h.t;
            if constexpr(!Any){
                uint64_t bits;
                std::memcpy(&bits,&far,sizeof(bits));++bits;
                std::memcpy(&far,&bits,sizeof(far));
            }
            if(idx.solid<0){
                // Even an enclosing copy can clip a skewed box.
                if(idx.solid==-2)return recover();
                if constexpr(Any){
                    if(f.blocks(paths[cached].which,s,v,r.from,far))return true;
                    continue;
                }
                // The visitor returns in the saved coordinate frame, with
                // the same copy key it would have inherited in the forest.
                Found probe;probe.t=far;probe.id=h.id;
                if(!f.traceBase(paths[cached].which,s,v,r.from,probe,Any,keys[0]))continue;
                if(probe.t==h.t)return recover();
                if(probe.t>=h.t)continue;
                h=probe;winning=cached;
            }else{
                const Solid& obj=f.part[paths[cached].which].solid[idx.solid];
                double t;P m;
                if(!meet(obj,s,v,r.from,far,t,m))continue;
                if constexpr(Any)return true;
                if(t==h.t){
                    if(winning!=cached||h.what!=&obj)return recover();
                    continue;
                }
                if(t>=h.t)continue;
                winning=cached;
                unsigned key=keys[0];
                h.t=t;h.n=m;h.mat=obj.mat;h.house=0;h.size=std::max({obj.h.x,obj.h.y,obj.h.z});
                h.key=obj.mat==Sheet||obj.mat==Ashlar||obj.mat==Lime?key:key*31u+label(obj,unsigned(idx.solid),0);
                h.local=s+v*t;h.what=&obj;h.ld=v;h.owner=key;h.ln=m;
                if constexpr(Crew<Contact>::value)h.crew=0;
                h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};
            }
            for(int i=0;i<count;++i){
                const auto x=paths[route[i]];const Part& q=f.part[paths[x.parent].which];const auto& e=q.copy[x.index];
                for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();
                if(e.dress)h.mat=dressed(e.dress,h.mat);
                if(e.house)h.house=e.house;
                if constexpr(Crew<Contact>::value){
                    if(keys[i+1]!=1&&q.copy.size()<=128&&h.owner==keys[i])h.crew=keys[i+1];
                }
            }
            h.hit=found=true;
            far_=float(h.t)*1.0000002f;
        }
        return found;
    }

};
#if defined(__clang__)
#pragma clang attribute pop
#elif defined(__GNUC__)
#pragma GCC pop_options
#endif

inline void Forest::compile(int which){
    compiled=-1;
    spatial.reset();
    if(which<0||part.at(size_t(which)).order.empty())return;
    if(!__builtin_cpu_supports("avx512f")||!__builtin_cpu_supports("avx512bw")||
       !__builtin_cpu_supports("avx512vl")||!__builtin_cpu_supports("avx512dq"))return;
    auto ready=std::make_shared<Spatial>(*this,which);
    if(ready->valid&&ready->entry>=0){
        spatial=std::move(ready);
        compiled=which;
    }
}
inline bool Forest::accelerate(int which,P o,P d,double from,Found& h,bool any,unsigned key)const{
    const Spatial::Ray r{o,d,from,h.t,key,which};
    return any?spatial->shoot<true>(*this,r,h):spatial->shoot<false>(*this,r,h);
}
inline size_t Forest::indexBytes()const{return spatial?spatial->bytes():0;}
#else
inline void Forest::compile(int){}
inline size_t Forest::indexBytes()const{return 0;}
#endif
