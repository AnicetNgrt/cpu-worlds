// Refine each activated polar interval in increasing radius and retain
// its visible uphill segments. An elevation maximum is enough to find
// the silhouette but is not the first contact of every lower ray.
struct Fine {
    int increment;
    const float ascent=fineRidges()?3.f:.75f; // steepest rise a crest between two samples may have
    static constexpr int parts=4096;
    struct Knot{float y0,y1,t0,t1;};
    // Each continuation inherits its exact start from the preceding
    // endpoint. At a break, two records carry the original start and
    // repeat the preceding skyline height. The ordered lookup skips
    // both records, even on a ray exactly at that height.
    struct End{
        float y1,signedRange;
        float range()const{return std::abs(signedRange);}
        bool starts()const{return std::signbit(signedRange);}
        static Knot read(const End* p){
            if(p->starts())return {p[-2].signedRange,p->y1,p[-1].signedRange,-p->signedRange};
            return {p[-1].y1,p->y1,p[-1].range(),p->signedRange};
        }
    };
    struct Strip{
        std::vector<End> points;
        Knot back()const{return End::read(&points.back());}
        void append(Knot k){
            bool start=points.empty()||points.back().range()!=k.t0||
                       std::memcmp(&k.y0,&points.back().y1,sizeof(float))!=0;
            if(start){
                const float lower=points.empty()?-2.f:points.back().y1;
                points.push_back({lower,k.y0});
                points.push_back({lower,k.t0});
            }
            points.push_back({k.y1,start?-k.t1:k.t1});
        }
        void pop(){
            bool start=points.back().starts();
            points.pop_back();
            if(start){points.pop_back();points.pop_back();}
        }
        float low=0,high=0;
        // An angular error bound alone says little near a grazing ray.
        // On a rise of height g spanning radius d, a straight segment
        // of slope s would put that same elevation at g / s. Constrain
        // this reconstructed radius as well as the original elevation.
        inline void constrain(float g,float d,float radius,float tolerance){
            if(!(g>0.f&&d>0.f))return;
            const float allowance=radius*tolerance*.25f;
            low=std::max(low,g/(d+allowance));
            if(d>allowance)high=std::min(high,g/(d-allowance));
        }

        // Merge consecutive ascending segments when the chord is within
        // a small fraction of a detector pixel at every old endpoint.
        // Never bridge a gap between disjoint visible pieces.
        inline void save(Knot mark,float tolerance,bool bounded=true){
            if(!points.empty()&&points.back().range()==mark.t0&&points.back().y1==mark.y0){
                const auto prev=back();
                float d=mark.t1-prev.t0,g=mark.y1-prev.y0;
                if(d>0&&g>=low*d&&g<=high*d){
                    auto& tail=points.back();
                    tail.signedRange=tail.starts()?-mark.t1:mark.t1;
                    tail.y1=mark.y1;
                    low=std::max(low,(g-tolerance)/d);
                    high=std::min(high,(g+tolerance)/d);
                    if(bounded)constrain(g,d,mark.t1,tolerance);
                    return;
                }
            }
            float d=1.f/std::max(1.e-10f,mark.t1-mark.t0),g=mark.y1-mark.y0;
            low=(g-tolerance)*d;
            high=(g+tolerance)*d;
            if(bounded)constrain(g,mark.t1-mark.t0,mark.t1,tolerance);
            append(mark);
        }
    };
    // Each strip has a single publisher. Separate tiers keep earlier
    // ranges readable while another worker builds a more distant tier.
    alignas(64) mutable Strip spine[tiers][spokes];
    mutable F prior[groups];
    // Retain just the rows whose visible edge rises above the coarse
    // profile. The surrounding frame, its light, current and wake are
    // not retained. Every phase owns its own row and illumination arrays.
    struct Raised {int offset; float edge[lanes];};
    struct Changes {
        std::once_flag ready;
        std::vector<Raised> rows;
    };
    std::unique_ptr<Changes[]> changes;
    explicit Fine(int factor,bool share):increment(parts/factor){
        if(share)changes=std::make_unique<Changes[]>(tiers*groups);
    }
    // The terrain filters use distance along a ray. Horizontal
    // distance on the reference sphere can be much smaller when
    // looking down a mountainside. Recover slant range by radius.
    inline F sample(const Horizon& h,V p,F t,F z,F y)const{
        F r=h.frame.r;
        F along=sqrtF(hi(1.e-10f,1-sq(y)));
        F denom=along*(1+z/r)-y*(t/r);
        F x=t*(h.frame.eye/r)/hi(.00001f,denom);
        return h.pressure.sampleBed(h.frame,p,x,hi(.00001f,x*h.key.projection));
    }
    struct Interval {
        using Mask=decltype(F(0)<F(1));
        const Horizon& h;
        const Fine& domain;
        Strip* strips;
        V tangent,up;
        F start,end,cutoff,best;
        const F* prepared=nullptr;
        inline F midpoint(F t,F u,F v)const{
            F dz=h.sag(t);
            V dp=tangent*t+up*dz;
            F y=lo(h.key.lens.upper,hi(h.key.lens.lower,(u+v)*.5f));
            F delta=domain.sample(h,dp,t,dz,y);
            F jac=1+(delta+h.frame.level)*(1/h.frame.r);
            F radial=t*jac,gap=(delta-h.frame.clearance)+dz*jac;
            return gap/sqrtF(sq(radial)+sq(gap));
        }
        inline void offer(F a,F b,F u,F v,Mask allowed){
            auto fresh=allowed&(v>hi(cutoff,best));
            if(!any(fresh))return;
            F record=sel(fresh,1,0);
            float tolerance=h.key.projection*.072f;
            for(int j=0;j<lanes;++j)if(record.v[j]>0){
                Knot mark{u.v[j],v.v[j],a.v[j],b.v[j]};
                strips[j].save(mark,tolerance,h.frame.id==0);
            }
            best=sel(fresh,v,best);
        }
        __attribute__((noinline)) void visit(int p,int q,F a,F b,F u,F v,Mask allowed,F room=1.f){
            F lowest=hi(cutoff,best);
            if(q-p<=domain.increment){
                offer(a,b,u,v,allowed);
                return;
            }
            // This rise allowance budgets extra probes near sharp
            // crests. It never removes the original terrain samples.
            F reach=(b-a)*domain.ascent/hi(.00001f,b);
            auto active=allowed&((hi(u,v)+reach)>lowest)&(lowest<h.key.lens.upper);
            if(!any(active))return;
            int k=(p+q)>>1;
            F t=mix(end,start,float(parts-k)*(1.f/parts));
            F elevation=prepared&&q-p>=parts/16?
                prepared[k/(parts/ProbeBlock::width)]:midpoint(t,u,v);
            // Once the original cell has been subdivided, stop on a
            // near-linear segment. A resolvable crest must retain its
            // full support even when the end-to-end span is short.
            if(q-p<=parts/16){
                const float pitch=h.key.projection,tolerance=.09f*pitch;
                F error=absF(elevation-(u+v)*.5f);
                auto rising=(elevation>u)&(v>elevation);
                auto falling=(elevation<u)&(v<elevation)&(u<lowest);
                auto smooth=active&(rising|falling)&((b-a)<t*(6.f*pitch))&(error<tolerance);
                if(h.frame.id==0){
                    // Admit detail as the chord outgrows its detector
                    // support or error tolerance. A midpoint outside
                    // the endpoints by one tolerance has full weight.
                    F span=(b-a)/hi(1.e-10f,t*(6.f*pitch));
                    F curve=error/hi(1.e-10f,F(tolerance));
                    F slope=4.f*error/hi(1.e-10f,absF(v-u)+2.f*tolerance);
                    room=lo(room,ease(sat(hi(hi(span,curve),slope)-1.f)));
                    // No remaining residual means all descendants lie
                    // on this angular chord. Record it only once.
                    smooth=active&(room<1.e-8f);
                }
                if(any(smooth)){
                    offer(a,b,u,v,smooth);
                    active=active&(sel(smooth,0,1)>0);
                    if(!any(active))return;
                }
            }
            if(h.frame.id==0){
                // A new leaf starts on the parent angular line. All
                // descendants inherit the support of an opening chord.
                if(q-p==2*domain.increment){
                    const float density=fineRidges()?.0156f:.0015f;
                    const float parentPitch=(parts/(q-p))*h.key.projection;
                    const float birth=std::clamp(2.f*(1.f-parentPitch/density),0.f,1.f);
                    room=lo(room,birth*birth*(3.f-2.f*birth));
                }
                elevation=sel(room<1.f,mix((u+v)*.5f,elevation,room),elevation);
            }
            visit(p,k,a,t,u,elevation,active,room);
            visit(k,q,t,b,elevation,v,active,room);
        }
    };
    // At spans greater than parts/16 there is neither smoothing nor a
    // birth blend when at least 32 subdivisions are available. Thus an
    // elevation before the first smoothness decision is independent of
    // all earlier crests, packet masks and traversal order. Speculate
    // only on ascending cells, leaving each block boundary to the owner.
    void prepare(const Horizon& h,Construction& work,int group,int part,int first,int last,
                 int column,F base,F scale,V tangent)const{
        constexpr int width=ProbeBlock::width;
        static_assert(width==32&&blockRows<=32);
        if(h.frame.id!=0||increment>parts/width||first==last)return;
        auto raw=[&](int i){return F(_mm512_loadu_ps(h.samples.get()+column+stripe*(i-h.firstSample+1)));};
        auto radius=[&](int i){return h.extent(gather(h.lattice,base+i)*scale);};
        F edge=h.key.lens.lower;
        if(part)edge=hi(edge,h.key.lens.arrival<1.f?h.nativeEdge[group]:raw(h.beginAt(part)-1));
        // Publish this block's raw maximum before computing any extra
        // samples. Later blocks already know that an earlier summit
        // hides every lower row. A late publisher merely leaves more
        // possible work here. Only the ordered pass decides visibility.
        auto* block=new(std::nothrow) ProbeBlock;
        if(!block)return;
        block->first=first;block->top=raw(first);
        for(int i=first+1;i<=last;++i)block->top=hi(block->top,raw(i));
        block->next=work.probes.load(std::memory_order_acquire);
        while(!work.probes.compare_exchange_weak(block->next,block,std::memory_order_acq_rel,std::memory_order_acquire)){}
        for(auto* q=block->next;q;q=q->next)if(q->first<first)edge=hi(edge,q->top);
        if(!any(block->top>edge))return;
        F previous=raw(first),t0=radius(first);
        for(int i=first+1;i<=last;++i){
            edge=hi(edge,previous);
            if(all(edge>h.key.lens.upper))break;
            F upper=raw(i),t1=radius(i);
            if(any((upper>edge)&(previous<h.key.lens.upper))){
                if(!block->rows)block->rows.reset(new(std::nothrow) ProbeBlock::Rows);
                if(!block->rows)return;
                F* row=block->rows->value[i-first];
                row[0]=previous;row[width]=upper;
                Interval cell{h,*this,nullptr,tangent,V(h.frame.up),t0,t1,edge,F(-1)};
                for(int half=width/2;half;half/=2)for(int j=half;j<width;j+=2*half){
                    F t=mix(t1,t0,float(width-j)*(1.f/width));
                    row[j]=cell.midpoint(t,row[j-half],row[j+half]);
                }
                block->active|=1u<<(i-first);
            }
            previous=upper;t0=t1;
        }
    }
    struct Prepared {
        std::unique_ptr<ProbeBlock> blocks[(steps+blockRows-1)/blockRows];
        explicit Prepared(Construction& work,int begin)noexcept{
            for(auto* q=work.probes.exchange(nullptr,std::memory_order_acquire);q;q=q->next)
                blocks[(q->first-begin)/blockRows].reset(q);
        }
        const F* at(int offset)const{
            auto* p=blocks[offset/blockRows].get();int row=offset%blockRows;
            return p&&(p->active&(1u<<row))?p->rows->value[row]:nullptr;
        }
    };
    void merge(const Horizon& h,int begin,int limit,int column,F base,F scale,V tangent,F initial,int group,int part)const{
        // All block owners have released their contributions before the
        // final owner enters merge. No cache outlives this radial tier.
        Prepared prepared(h.work[part][group],begin);
        auto buildRows=[&](Changes* result){
            build(h,begin,limit,column,base,scale,tangent,initial,group,part,result,prepared);
        };
        if(!changes){buildRows(nullptr);return;}
        auto& range=changes[part*groups+group];
        bool owner=false;
        std::call_once(range.ready,[&](){buildRows(&range);owner=true;});
        if(!owner)for(const auto& row:range.rows)
            std::memcpy(h.samples.get()+row.offset,row.edge,sizeof row.edge);
    }
    // The visibility test interpolates across spoke groups. Reproduce
    // the adjacent group's coarse pressure at this same world row. A
    // refined profile can only raise that elevation. Never wait for a
    // neighbour while publishing our own rows.
    bool over(const Horizon& h,int group,int row,int lane,float ceiling)const{
        if(group<0||group>=groups)return true;
        F q;
        for(int i=0;i<lanes;i++)q.v[i]=h.key.lens.sample(group*lanes+i);
        F x=absF(q-2)-1,y=sel(q>3,q-4,1-absF(q-1));
        V tangent=norm(V(h.a)*x+V(h.b)*y),up(h.frame.up);
        F ax=absF(tangent.x),ay=absF(tangent.y),az=absF(tangent.z);
        F dominant=hi(hi(ax,ay),az);
        F side=sel(ax<dominant,sel(ay<dominant,sel(tangent.z<0,5,4),sel(tangent.y<0,3,2)),sel(tangent.x<0,1,0));
        F t=h.extent(h.gather(h.lattice,side*(steps+1)+row)*(1.f/dominant));
        F dz=h.sag(t);
        F delta=sample(h,tangent*t+up*dz,t,dz,F((h.key.lens.lower+h.key.lens.upper)*.5f));
        F jac=1+(delta+h.frame.level)*(1/h.frame.r);
        F u=t*jac,v=(delta-h.frame.clearance)+dz*jac;
        F elevation=v/sqrtF(sq(u)+sq(v));
        return elevation.v[lane]>ceiling;
    }
    // A chain of ascending segments may still extend an earlier
    // visible knot even after the profile clears the detector.
    bool sealed(const Horizon& h,Strip* strips,int group,int row,F radius,float ceiling)const{
        for(int lane=0;lane<lanes;lane++){
            const auto& marks=strips[lane].points;
            if(marks.empty()||marks.back().y1<=ceiling)return false;
            const Knot last=strips[lane].back();
            if(last.y0<=ceiling&&last.t1>=radius.v[lane])return false;
        }
        return over(h,group-1,row,lanes-1,ceiling)&&over(h,group+1,row,0,ceiling);
    }
    void build(const Horizon& h,int begin,int limit,int column,F base,F scale,V tangent,F initial,int group,int part,Changes* result,const Prepared& prepared)const{
        auto radius=[&](int i){return h.extent(gather(h.lattice,base+i)*scale);};
        F edge=initial,previous=part?prior[group]:initial,t0=radius(begin-1);
        auto* next=spine[part]+group*lanes;
        // A completely sealed detector can drop the rest of the
        // angular guide, including in a later internal publication.
        const bool carry=part>0&&h.continues(part-1);
        if(carry&&all(previous>1.f))return;
        const bool terminal=part+1==h.levels||h.continues(part);
        bool closed=false;
        for(int i=begin;i<=limit;i++){
            // Later maxima cannot affect this camera once the entire
            // group is above its most elevated ray.
            if(all(edge>h.key.lens.upper)){closed=true;break;}
            // The original final tier still ends at exactly the same
            // cell, including the cell after an internal handoff.
            if(terminal&&(carry||i>begin)&&!(i%8)&&all(edge>h.key.lens.ceiling)&&
                sealed(h,next,group,i-1,t0,h.key.lens.ceiling)){closed=true;break;}
            int at=column+stripe*(i-h.firstSample+1);
            F raw=_mm512_loadu_ps(h.samples.get()+at);
            F t1=radius(i);
            F gate=hi(edge,h.key.lens.lower);
            F reach=(t1-t0)*ascent/hi(.00001f,t1);
            if(i!=h.firstSample&&any((hi(previous,raw)+reach)>gate)){
                Interval cell{h,*this,next,tangent,V(h.frame.up),t0,t1,gate,F(-1)};
                cell.prepared=prepared.at(i-begin);
                cell.visit(0,parts,t0,t1,previous,raw,edge<h.key.lens.upper);
                if(any(cell.best>raw)){
                    _mm512_storeu_ps(h.samples.get()+at,hi(raw,cell.best).v);
                    if(result){
                        auto& row=result->rows.emplace_back();
                        row.offset=at;
                        std::memcpy(row.edge,h.samples.get()+at,sizeof row.edge);
                    }
                }
                edge=hi(edge,cell.best);
            }
            edge=hi(edge,raw);
            previous=raw;
            t0=t1;
        }
        prior[group]=closed&&h.continues(part)?F(2.f):previous;
        if(!closed&&h.continues(part)){
            // save() can extend only the latest chord. Move that whole
            // chord and its admissible slope interval forward before
            // publishing this prefix. A query arriving on that chord
            // asks for the next tier through rise(), in the usual way.
            for(int j=0;j<lanes;j++){
                auto& from=next[j];
                if(from.points.empty())continue;
                auto& to=spine[part+1][group*lanes+j];
                to.append(from.back());
                to.low=from.low;to.high=from.high;
                from.pop();
            }
        }
    }
    // A crossing is valid from the preceding maximum (inclusive)
    // up to this rise's endpoint (exclusive). Keep the last left
    // and right results only within one detector packet. A missed
    // crossing covers the tail after all tiers were acquired.
    struct Crossing {
        int spoke=-1;
        float lower=0.f;
        const End* mark=nullptr;
        bool covers(int index,float y)const{
            return spoke==index&&y>=lower&&(!mark||y<mark->y1);
        }
    };
    inline Crossing rise(const Horizon& h,int index,int part,float y)const{
        float lower=-2.f;
        for(int i=0;i<h.levels;++i){
            if(i>part)h.ready(index/lanes,i);
            const auto& row=spine[i][index].points;
            if(row.empty())continue;
            if(row.back().y1<=y){
                lower=std::max(lower,row.back().y1);
                continue;
            }
            const auto* start=row.data()+2;
            auto* p=std::upper_bound(start,row.data()+row.size(),y,[](float a,const End& b){return a<b.y1;});
            if(p>start)lower=std::max(lower,p[-1].y1);
            return {index,lower,p};
        }
        return {index,lower,nullptr};
    }
    inline const End* rim(int index,int last)const{
        for(int i=last;i>=0;--i){
            const auto& strip=spine[i][index].points;
            if(!strip.empty())return &strip.back();
        }
        return nullptr;
    }
    __attribute__((noinline)) void contact(const Horizon& h,int part,F ix,F j,F weight,F y,F tangent,F alpha,
                                          F& t0,F& t1,F& guess,F& drop,F scale,F& fraction,F* previous=nullptr)const{
        Crossing past,next;
#ifdef __AVX512F__
        alignas(64) Knot first[lanes]{},second[lanes]{};
        unsigned touched=0;
#else
        F p=0,q=0,u=0,v=0,p1=0,q1=0,u1=0,v1=0,live=0;
#endif
        for(int i=0;i<lanes;i++){
            // The interval before the first sampled radius has no
            // refined knots. Its initial vertical estimate is the only
            // bracket that includes a near-nadir surface contact.
            if(alpha.v[i]<=0.f||t0.v[i]<=0.f)continue;
            // The interpolated edge certifies coverage. A lower
            // neighbour can still reach this ray in a later tier.
            // Resolve each missing contact on its own immutable
            // spoke before deciding that only one side contributes.
            auto crossing=[&](int spoke){
                float target=y.v[i];
                if(past.covers(spoke,target))return past;
                if(next.covers(spoke,target))return next;
                return rise(h,spoke,part,target);
            };
            Crossing left=crossing(int(ix.v[i])),right=crossing(int(j.v[i]));
            past=left;next=right;
            auto* a=left.mark;
            auto* b=right.mark;
            if(!a&&!b){
                // If only the lower edge of the detector is covered,
                // shade the last visible slope, never the empty tail.
                a=rim(int(ix.v[i]),h.levels-1);
                b=rim(int(j.v[i]),h.levels-1);
                if(!a&&!b)continue;
            }
            if(!a)a=b;
            if(!b)b=a;
#ifdef __AVX512F__
            first[i]=End::read(a);
            second[i]=End::read(b);
            touched|=1u<<i;
#else
            const Knot A=End::read(a),B=End::read(b);
            p.v[i]=A.t0;q.v[i]=A.t1;u.v[i]=A.y0;v.v[i]=A.y1;
            p1.v[i]=B.t0;q1.v[i]=B.t1;u1.v[i]=B.y0;v1.v[i]=B.y1;
            live.v[i]=1;
#endif
        }
#ifdef __AVX512F__
        if(!touched)return;
        // The four floats of a crossing are contiguous. Unpack four
        // records together after finishing the ordered strip searches.
        static_assert(sizeof(Knot)==4*sizeof(float)&&lanes==16);
        auto unpack=[](const Knot* row,F& u,F& v,F& p,F& q){
            const I lo=_mm512_setr_epi32(0,4,8,12,16,20,24,28,1,5,9,13,17,21,25,29);
            auto chunk=[&](int i){
                __m512 s;
                std::memcpy(&s,row+i,sizeof(s));
                return s;
            };
            auto pairs=[&](I key,F& a,F& b){
                __m512 l=_mm512_permutex2var_ps(chunk(0),key,chunk(4));
                __m512 r=_mm512_permutex2var_ps(chunk(8),key,chunk(12));
                a=F(_mm512_shuffle_f32x4(l,r,_MM_SHUFFLE(1,0,1,0)));
                b=F(_mm512_shuffle_f32x4(l,r,_MM_SHUFFLE(3,2,3,2)));
            };
            pairs(lo,u,v);
            pairs(addi(lo,ivec(2)),p,q);
        };
        F p,q,u,v;
        unpack(first,u,v,p,q);
        F live=sel(__mmask16(touched),1,0);
        F p1,q1,u1,v1;
        unpack(second,u1,v1,p1,q1);
#else
        if(!any(live>0))return;
#endif
        // A radial plane was intersected on the reference sphere.
        // Project it to the actual ray. A fixed sea-level scale can
        // move a steep highland encounter by kilometres near the limb.
        F radius=h.frame.r;
        auto at=[&](F axis){
            F jac=1+(h.frame.clearance+h.frame.level)/radius;
            F denom=tangent*(1+h.sag(axis)/radius)-y*(axis/radius);
            return axis*jac/hi(1.e-6f,denom);
        };
        F x0,x1,contact,position,fall,confidence=1.f;
        if(h.frame.id==0){
            // A compressed knot may span many cells. Intersect each
            // spoke independently before assigning its angular weight.
            const F pa=at(p),qa=at(q),pb=at(p1),qb=at(q1);
            const F fa=sat((y-u)/hi(1.e-10f,v-u));
            const F fb=sat((y-u1)/hi(1.e-10f,v1-u1));
            const F xa=mix(pa,qa,fa),xb=mix(pb,qb,fb);
            if(previous)*previous=sel(live>0.f,lo(xa,xb),guess);
            // The profile scale is 2.52 times tan(half angle)/height.
            // End support within two projected detector pitches.
            const F reach=hi(.00001f,guess*(h.key.projection*(4.f/2.52f)));
            auto support=[&](F x){
                return ease(sat(1.f-hi(t0-x,x-t1)/reach));
            };
            const F a=(1-weight)*support(xa),b=weight*support(xb);
            const F w=b/hi(1.e-8f,a+b);
            // Fade all coordinates toward the same visible cell as
            // the supported part of this angular footprint vanishes.
            confidence=ease(sat(4.f*(a+b)));
            x0=mix(pa,pb,w);x1=mix(qa,qb,w);
            contact=mix(xa,xb,w);
            position=mix(mix(p,q,fa),mix(p1,q1,fb),w);
            const F sa=(v-u)*qa/hi(1.e-8f,sq(tangent)*(qa-pa));
            const F sb=(v1-u1)*qb/hi(1.e-8f,sq(tangent)*(qb-pb));
            fall=mix(sa,sb,w);
        }else{
            F limit=8.f*hi(q-p,q1-p1);
            F w=sel(absF(p-p1)>limit,sel(weight<.5f,0.f,1.f),weight);
            p=mix(p,p1,w);
            q=mix(q,q1,w);
            u=mix(u,u1,w);
            v=mix(v,v1,w);
            x0=at(p);x1=at(q);
            F f=sat((y-u)/hi(1.e-10f,v-u));
            contact=mix(x0,x1,f);position=mix(p,q,f);
            fall=(v-u)*x1/hi(1.e-8f,sq(tangent)*(x1-x0));
        }
        auto use=(live>0)&(x1>x0)&(confidence>0.f);
        // Relighting and reflected rays still use the world lattice.
        // Recover the location of this crossing on its original cell.
        F rank=sat((position*scale-t0)/hi(1.e-7f,t1-t0));
        auto apply=[&](F coarse,F fine){
            return sel(use,sel(confidence<1.f,mix(coarse,fine,confidence),fine),coarse);
        };
        fraction=apply(fraction,rank);
        guess=apply(guess,contact);
        t0=apply(t0,x0);t1=apply(t1,x1);
        drop=apply(drop,fall);
    }
};
std::shared_ptr<Fine> detail;
