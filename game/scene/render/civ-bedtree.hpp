#pragma once
#ifndef CIV_VEILS
#define CIV_VEILS 1      // the engine draws Form::veils from stage-746 on
#endif
// All beds of a town as ONE civcity::Form with a search tree inside: 8 boxes tested at once, any number of beds.
//   place.txt:  form beds 0 0 0 0 0         one line for the whole town, instead of one `form bed` line for each bed
//   maker:      if(name=="beds")return &civcity::beds::town;       needs PERI_CIV_PLACE and PERI_CIV_BEDS; beside the bed list lies LIST.rims (beds.py)
// The beds come from civ::growth() once civ::plant() has published them, so they are in memory once; otherwise the lists are read here.
// A bed's body (no colour worked out, no lock) is made when a ray first reaches its box.
#include "civ-bedform.hpp"
#include "civ-tally.hpp"
#include "civ-wire.hpp"
#include <atomic>
#include <immintrin.h>
namespace civcity::beds {
class Town:public Form {
    struct Item {P at;int style;double rim;P mean;};
    struct Node {alignas(32) float lo[3][8],hi[3][8];int child[8];};     // child >= 0: node, < 0: bed ~child; empty places have an impossible box
    const peri::civ::Growth* all;Chart chart;std::vector<Item> items;std::vector<Node> nodes;P middle;
    mutable std::unique_ptr<std::atomic<const Bed*>[]> made;
    struct Leaf {P lo,hi;int bed;};
    struct Span {std::unique_ptr<const Wire> body;P at;};std::vector<Span> spans;      // wires for climbers: numbers after the last bed
    bool ask(int i,P o,P d,double from,double far,double pixel,FormHit& h)const{const int k=i-int(items.size());return k<0?bed(i).trace(o-items[size_t(i)].at,d,from,far,pixel,h):spans[size_t(k)].body->trace(o-spans[size_t(k)].at,d,from,far,pixel,h);}
    bool dark(int i,P o,P d,double from,double far,double pixel)const{const int k=i-int(items.size());return k<0?bed(i).blocks(o-items[size_t(i)].at,d,from,far,pixel):spans[size_t(k)].body->blocks(o-spans[size_t(k)].at,d,from,far,0);}
    static double part(P p,int k){return k==0?p.x:k==1?p.y:p.z;}
    int build(std::vector<Leaf>& l,int a,int b){
        const int me=int(nodes.size());nodes.emplace_back();int cut[9]={a,b};int n=1;
        while(n<8){                                                // split the group with most beds in the middle of its longest axis
            int g=-1;for(int i=0;i<n;++i)if(cut[i+1]-cut[i]>1&&(g<0||cut[i+1]-cut[i]>cut[g+1]-cut[g]))g=i;
            if(g<0)break;const int x=cut[g],y=cut[g+1],m=(x+y)/2;P lo{1e18,1e18,1e18},hi{-1e18,-1e18,-1e18};
            for(int i=x;i<y;++i){const P c=(l[i].lo+l[i].hi)*.5;lo={std::min(lo.x,c.x),std::min(lo.y,c.y),std::min(lo.z,c.z)};hi={std::max(hi.x,c.x),std::max(hi.y,c.y),std::max(hi.z,c.z)};}
            const P s=hi-lo;const int k=s.x>=s.y&&s.x>=s.z?0:s.z>=s.y?2:1;
            std::nth_element(l.begin()+x,l.begin()+m,l.begin()+y,[k](const Leaf& p,const Leaf& q){const double u=part(p.lo,k)+part(p.hi,k),v=part(q.lo,k)+part(q.hi,k);return u!=v?u<v:p.bed<q.bed;});
            for(int i=n;i>g;--i)cut[i+1]=cut[i];cut[g+1]=m;++n;
        }
        for(int i=0;i<8;++i){
            P lo{1e18,1e18,1e18},hi{-1e18,-1e18,-1e18};int to=0;
            if(i<n){
                for(int j=cut[i];j<cut[i+1];++j){const Leaf& q=l[j];lo={std::min(lo.x,q.lo.x),std::min(lo.y,q.lo.y),std::min(lo.z,q.lo.z)};hi={std::max(hi.x,q.hi.x),std::max(hi.y,q.hi.y),std::max(hi.z,q.hi.z)};}
                to=cut[i+1]-cut[i]==1?~l[cut[i]].bed:build(l,cut[i],cut[i+1]);
            }
            Node& q=nodes[me];q.child[i]=to;for(int k=0;k<3;++k){q.lo[k][i]=i<n?float(part(lo-middle,k)-2e-3):1e30f;q.hi[k][i]=i<n?float(part(hi-middle,k)+2e-3):-1e30f;}
        }
        return me;
    }
    const Bed& bed(int i)const{
        const Bed* b=made[i].load(std::memory_order_acquire);if(b)return *b;
        const Bed* mine=new Bed(all->beds[size_t(i)].w,items[size_t(i)].style,items[size_t(i)].rim,chart,&items[size_t(i)].mean);
        if(made[i].compare_exchange_strong(b,mine,std::memory_order_acq_rel))return *mine;
        delete mine;return *b;
    }
    // Calls hit(bed, far) for the beds whose box the ray meets, nearest box first; it returns the new far, or a negative number to end.
    template<class Hit> void walk(P o,P d,double from,double far,Hit hit)const{
        if(nodes.empty())return;const P e=o-middle;__m512 at[3],way[3];
        for(int k=0;k<3;++k){double q=part(d,k);if(std::abs(q)<1e-12)q=q<0?-1e-12:1e-12;at[k]=_mm512_set1_ps(float(part(e,k)));way[k]=_mm512_set1_ps(float(1/q));}
        struct Wait {float t;int to;};Wait stack[160];int top=0;stack[top++]={float(from),0};const float grow=1.00001f,slack=4e-3f;
        while(top){
            const Wait w=stack[--top];if(w.t>far+slack)continue;
            if(w.to<0){far=hit(~w.to,far);if(far<0)return;continue;}
            const Node& q=nodes[size_t(w.to)];__m512 a=_mm512_set1_ps(float(from)-slack),b=_mm512_set1_ps(float(std::min(far,1e30))*grow+slack);
            for(int k=0;k<3;++k){const __m512 x=_mm512_mul_ps(_mm512_sub_ps(_mm512_load_ps(q.lo[k]),at[k]),way[k]),y=_mm512_mul_ps(_mm512_sub_ps(_mm512_load_ps(q.hi[k]),at[k]),way[k]);a=_mm512_max_ps(a,_mm512_min_ps(x,y));b=_mm512_min_ps(b,_mm512_max_ps(x,y));}
            const __m512 wide=_mm512_add_ps(_mm512_mul_ps(b,_mm512_set1_ps(grow)),_mm512_set1_ps(slack));
            unsigned met=unsigned(_mm512_movemask_ps(_mm512_cmp_ps(a,wide,_CMP_LE_OQ)));alignas(32) float t[8];_mm512_store_ps(t,a);const int base=top;
            while(met){const int i=__builtin_ctz(met);met&=met-1;if(q.lo[0][i]>q.hi[0][i])continue;int j=top++;while(j>base&&stack[j-1].t<t[i]){stack[j]=stack[j-1];--j;}stack[j]={t[i],q.child[i]};}
        }
    }
public:
    // styles: one number per bed, style + 10 * rim in cm.
    Town(const peri::civ::Growth& g,const std::vector<int>& styles,const Chart& c,P origin):all(&g),chart(c),made(new std::atomic<const Bed*>[g.beds.size()+1]()){
        std::vector<Leaf> l;lo={1e18,1e18,1e18};hi=lo*-1.;
        items.resize(g.beds.size());l.resize(g.beds.size());
        peri::civ::everyone(g.beds.size(),[&](size_t i){
            const auto& w=g.beds[i].w;const P q=P{w.origin.x,w.origin.y,w.origin.z}-origin,at{q.dot(c.east),q.dot(c.up),q.dot(c.north)};items[i]={at,styles[i]%10,styles[i]/10*.01,{}};
            const Bed b(w,items[i].style,items[i].rim,c);items[i].mean=b.tone();l[i]={b.lo+at,b.hi+at,int(i)};
        });
        for(const auto& v:g.vines)if(v.wire){
            const auto into=[&](peri::civ::D3 p){const P q{p.x,p.y,p.z};return P{q.dot(c.east),q.dot(c.up),q.dot(c.north)};};const P at=into(v.ends[0]-peri::civ::D3{origin.x,origin.y,origin.z});
            spans.push_back({std::make_unique<const Wire>(into(v.ends[1]-v.ends[0]),into(v.face.up),v.sag,unsigned(v.seed)),at});l.push_back({spans.back().body->lo+at,spans.back().body->hi+at,int(items.size()+spans.size())-1});
        }
        for(const Leaf& q:l){
            lo={std::min(lo.x,q.lo.x),std::min(lo.y,q.lo.y),std::min(lo.z,q.lo.z)};hi={std::max(hi.x,q.hi.x),std::max(hi.y,q.hi.y),std::max(hi.z,q.hi.z)};
        }
        middle=(lo+hi)*.5;if(!l.empty())build(l,0,int(l.size()));nodes.shrink_to_fit();
    }
    ~Town()override{for(size_t i=0;i<items.size();++i)delete made[i].load();}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
        CIV_NOTE(View+(pixel>.1));
        bool any=false;walk(o,d,from,far,[&](int i,double now){CIV_ASKED(1);FormHit h;if(ask(i,o,d,from,now,pixel,h)&&h.t<now){out=h;any=true;return h.t;}return now;});CIV_HIT(any);return any;
    }
    bool blocks(P o,P d,double from,double far,double pixel)const override{
        CIV_NOTE(Sun);
        bool any=false;walk(o,d,from,far,[&](int i,double now){CIV_ASKED(1);any=dark(i,o,d,from,now,pixel);return any?-1.:now;});CIV_HIT(any);return any;
    }
#ifdef CIV_VEILS
    // Wires finer than a pixel; asked one by one, because such a pixel reaches out of a wire's box.
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{int n=0;for(const Span& q:spans)if(n<most){n+=q.body->veils(o-q.at,d,from,far,pixel,out[n]);}
        for(int i=1;i<n;++i)for(int j=i;j>0&&out[j].t<out[j-1].t;--j)std::swap(out[j],out[j-1]);return n;}
#endif
    bool average(P,FormHit&,double&)const override{return false;}    // a whole town is never a few pixels of one colour
    // For tests: the same by asking every bed in turn, as a list of single forms does.
    bool plain(P o,P d,double from,double far,double pixel,FormHit& out)const{
        bool any=false;for(size_t i=0;i<items.size();++i){const Bed& b=bed(int(i));const P a=o-items[i].at;double x=from,y=far;
            for(int k=0;k<3&&x<=y;++k){const double v=part(d,k),p=part(a,k);if(std::abs(v)<1e-12){if(p<part(b.lo,k)||p>part(b.hi,k))x=1e300;continue;}const double s=(part(b.lo,k)-p)/v,t=(part(b.hi,k)-p)/v;x=std::max(x,std::min(s,t));y=std::min(y,std::max(s,t));}
            FormHit h;if(x<=y&&b.trace(a,d,from,far,pixel,h)&&h.t<far){far=h.t;out=h;any=true;}}
        for(const Span& q:spans){FormHit h;if(q.body->trace(o-q.at,d,from,far,pixel,h)&&h.t<far){far=h.t;out=h;any=true;}}
        return any;
    }
    bool plainBlocks(P o,P d,double from,double far,double pixel)const{for(size_t i=0;i<items.size();++i)if(bed(int(i)).blocks(o-items[i].at,d,from,far,pixel))return true;for(const Span& q:spans)if(q.body->blocks(o-q.at,d,from,far,0))return true;return false;}
    bool exact(P o,P d,double from,double far)const{bool any=false;walk(o,d,from,far,[&](int i,double now){any=i<int(items.size())?bed(i).exact(o-items[size_t(i)].at,d,from,now):dark(i,o,d,from,now,0);return any?-1.:now;});return any;}
    void explain(P o,P d,double from,double far,bool tree)const{    // for tests: why do the tree and the list of all beds not agree on this ray?
        for(size_t i=0;i<items.size();++i){const Bed& b=bed(int(i));const P a=o-items[i].at;if(!b.blocks(a,d,from,far,0))continue;
            P U,V,N;b.axes(U,V,N);double x=from,y=far;for(int k=0;k<3;++k){const double v=part(d,k),p=part(a,k),s=(part(b.lo,k)-p)/v,t=(part(b.hi,k)-p)/v;x=std::max(x,std::min(s,t));y=std::min(y,std::max(s,t));}
            FormHit h;const bool far_=b.trace(a,d,from,far,.4,h);const P q=a+d*(far_?h.t:x);
            std::printf("      tree %d, bed %zu style %d blocks; box from %.9f to %.9f, hit %d at %.9f, there %.6f %.6f %.6f on the bed; start %.4f %.4f %.4f, way %.4f %.4f %.4f; exact %d\n",tree,i,items[i].style,x,y,far_,h.t,q.dot(U),q.dot(V),q.dot(N),a.dot(U),a.dot(V),a.dot(N),d.dot(U),d.dot(V),d.dot(N),b.exact(a,d,from,far));
            for(int e=0;e<b.patch().count;++e)std::printf("        corner %.4f %.4f, side %.3f, seam %d\n",b.patch().outline[e][0],b.patch().outline[e][1],b.patch().sides[e],int(b.patch().seams>>e&1));}
    }
#ifdef CIV_BED_PROOF
    void prove(int i,double u,double v)const{bed(i).prove(u,v);}double reach(int i)const{return .5*(bed(i).hi-bed(i).lo).size();}
#endif
    size_t count()const{return items.size();}size_t awake()const{size_t n=0;for(size_t i=0;i<items.size();++i)n+=made[i].load()!=nullptr;return n;}
    size_t bytes()const{return sizeof *this+items.capacity()*sizeof(Item)+nodes.capacity()*sizeof(Node)+items.size()*sizeof(void*)+awake()*sizeof(Bed);}
    P at(int i)const{return items[size_t(i)].at;}
};
inline std::shared_ptr<const Form> town(unsigned,double){
    static const std::shared_ptr<const Form> one=[]{
        const char *place=std::getenv("PERI_CIV_PLACE"),*list=std::getenv("PERI_CIV_BEDS");if(!place||!list)stop("PERI_CIV_PLACE or PERI_CIV_BEDS is not set");
        const peri::civ::Growth* g=&peri::civ::growth();
        if(g->beds.empty()){auto* own=new peri::civ::Growth;std::string why;if(!peri::civ::fill(own,place,list,nullptr,why))stop(why);g=own;}      // lives as long as the program
        Chart c;P origin;bool have=false;char line[1024];double v[9];std::FILE* f=std::fopen(place,"r");
        while(f&&!(c.ok&&have)&&std::fgets(line,sizeof line,f)){
            if(std::sscanf(line,"origin %lf %lf %lf",v,v+1,v+2)==3){origin={v[0],v[1],v[2]};have=true;}
            else if(std::sscanf(line,"axes %lf %lf %lf %lf %lf %lf %lf %lf %lf",v,v+1,v+2,v+3,v+4,v+5,v+6,v+7,v+8)==9)c={{v[0],v[1],v[2]},{v[3],v[4],v[5]},{v[6],v[7],v[8]},true};
        }
        if(f)std::fclose(f);if(!c.ok||!have)stop(std::string("no origin or axes in ")+place);
        std::vector<int> styles;const std::string rims=std::string(list)+".rims";f=std::fopen(rims.c_str(),"r");int s;while(f&&std::fscanf(f,"%d",&s)==1)styles.push_back(s);if(f)std::fclose(f);
        if(styles.size()!=g->beds.size())stop(rims+" has "+std::to_string(styles.size())+" numbers for "+std::to_string(g->beds.size())+" beds");
        for(int q:styles)if(q<0)stop("unknown style in "+rims);
        return std::make_shared<Town>(*g,styles,c,origin);
    }();
    return one;
}
}
