#pragma once
#include "parts.hpp"
// Included by terrain.hpp in namespace peri::geo, after terrestrial.hpp.
// The root seed determines where things live. Only the current plant,
// rock, soil and snow generators can provide their optical properties.
namespace newland {
// scour: the ice carried the soil away and left bare rounded rock between the trees.
#ifdef PART_FRAME
template<bool optics> inline void rootsAt(const cover::Index* at,int count,cover::Parent* out,
        const float* scour=nullptr,const uint8_t* fjord=nullptr,const cover::Parent* planted=nullptr){
    constexpr int lanes=sizeof(F)/sizeof(float);
    V n;
    for(int k=0;k<lanes;k++){
        const auto p=at[std::min(k,count-1)];const auto d=cover::sphere({(p.x+.5)/cover::size,(p.y+.5)/cover::size});
        n.x.v[k]=float(d.x);n.y.v[k]=float(d.y);n.z.v[k]=float(d.z);
    }
    auto c=terrestrial::substrate(n);
    for(int k=0;k<count;k++){
        if(planted){
            out[k].seed=planted[k].seed;
            continue;
        }
        const float share[cover::species]={c.soilCover.v[k],c.rock.v[k],c.grass.v[k],c.trees.v[k],c.frost.v[k]};
        float bare[cover::species];std::copy(share,share+cover::species,bare);
        if(scour&&scour[k]>0){const float a=scour[k]*share[0],b=.6f*scour[k]*share[2],c=.3f*scour[k]*share[3];bare[0]-=a;bare[2]-=b;bare[3]-=c;bare[1]+=a+b+c;}
        // Between fjord walls the woods stand in groups (ranges-beach.hpp thins out what lies between them): inside a group they are close.
        if(fjord&&fjord[k]&&bare[3]>.004f){float want=std::min(.80f,.05f+2.3f*bare[3])-bare[3];for(int j:{2,0,1}){const float a=std::clamp(want,0.f,.8f*bare[j]);bare[j]-=a;bare[3]+=a;want-=a;}}
        out[k].seed=cover::Mass::from(bare).pack();
    }
    if constexpr(!optics)return;
    else {
        for(int k=0;k<count;k++)c.trees.v[k]=out[k].population()[cover::tree]*(1.f/255.f);
        F h=7790.f+c.elevation;
        auto forest=terrestrial::stand(c,n,h,true,true);
        c.foliage=forest.pigment;
        c.crowns=terrestrial::projected(c.guilds,c.trees,terrestrial::shelter(n,h),forest.section);
        const V* color[cover::species]={&c.soil,&c.bedrock,&c.herb,&c.foliage,&c.snow};
        auto byte=[](float x){return uint8_t(std::clamp(x*255.f+.5f,0.f,255.f));};
        for(int k=0;k<count;k++){
            for(unsigned j=0;j<cover::species;j++)out[k].color[j]={{byte(color[j]->x.v[k]),byte(color[j]->y.v[k]),byte(color[j]->z.v[k])}};
            if(scour&&scour[k]>0){
                const float granite[3]={.70f,.655f,.63f};
                for(int a=0;a<3;a++)out[k].color[1].rgb[a]=byte(.35f*out[k].color[1].rgb[a]/255.f+.65f*granite[a]);
            }
            out[k].reserve=byte(c.crowns.v[k]);
        }
    }
}
#endif
IN_FRAME void bakeRoots(const cover::Index* at,int count,cover::Parent* out)
#ifdef PART_FRAME
{rootsAt<true>(at,count,out);}
#else
;
#endif
inline std::vector<cover::Index> rootCells(){
    std::vector<cover::Index> list;
    if(!cover::active.roots)return list;
    for(const auto& q:ranges::active.list){
        if(q.body!=0)continue;
        const int m=int(std::ceil((q.half*1.5+2.*cover::spacing)/cover::spacing))*2;
        // Walk the land itself at half the spacing of the inventory; an address is entered once.
        for(int j=-m;j<=m;j++)for(int i=-m;i<=m;i++){
            const double u=.5*i*cover::spacing,v=.5*j*cover::spacing;
            double p[3];for(int a=0;a<3;a++)p[a]=q.c[a]*hydro::R+q.e[a]*u+q.f[a]*v;
            const double r=hydro::R/std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);for(double& a:p)a*=r;
            if(!ranges::covers(0,p[0],p[1],p[2],0.)||!(hydro::elevation(p[0],p[1],p[2])>hydro::sea))continue;
            if(hydro::elevation(p[0],p[1],p[2])-ranges::height(0,p[0],p[1],p[2])>hydro::sea)continue;   // older land has its own bake
            const auto w=cover::map({p[0],p[1],p[2]});
            const cover::Index k={std::clamp(int(w.u*cover::size),0,cover::size-1),std::clamp(int(w.v*cover::size),0,cover::size-1)};
            list.push_back(k);
        }
    }
    std::sort(list.begin(),list.end(),[](auto a,auto b){return a.y!=b.y?a.y<b.y:a.x<b.x;});
    list.erase(std::unique(list.begin(),list.end()),list.end());
    return list;
}
#ifdef PART_FRAME
template<bool optics> inline void growRanges(cover::Parent* roots,const std::vector<cover::Index>& cells){
    constexpr int lanes=sizeof(F)/sizeof(float);cover::Parent made[lanes];float scour[lanes];uint8_t fjord[lanes];
    for(size_t k=0;k<cells.size();k+=lanes){
        const int n=int(std::min<size_t>(lanes,cells.size()-k));
        for(int j=0;j<n;j++){
            const auto d=cover::sphere({(cells[k+j].x+.5)/cover::size,(cells[k+j].y+.5)/cover::size});scour[j]=0;fjord[j]=0;
            for(const auto& q:ranges::active.list)if(q.body==0&&d.x*q.c[0]+d.y*q.c[1]+d.z*q.c[2]>0&&std::abs(d.x*q.e[0]+d.y*q.e[1]+d.z*q.e[2])*hydro::R<q.half+9e3&&std::abs(d.x*q.f[0]+d.y*q.f[1]+d.z*q.f[2])*hydro::R<q.half+9e3){scour[j]=q.beds>0?.15f:.42f;fjord[j]=q.kind==2&&q.beds>0;}
        }
        rootsAt<optics>(&cells[k],n,made,scour,fjord);
        for(int j=0;j<n;j++){
            auto& target=roots[cells[k+j].x+size_t(cover::size)*cells[k+j].y];
            if constexpr(optics)target=made[j];
            else target.seed=made[j].seed;
        }
    }
}
#endif
IN_FRAME bool fillRoots()
#ifdef PART_FRAME
{
    const auto cells=rootCells();
    if(cells.empty())return false;
    auto* head=const_cast<cover::Header*>(cover::active.head);
    auto* roots=const_cast<cover::Parent*>(cover::active.roots);
    // Private mapping. The simulator needs seeds here even without optics.
    if(mprotect(head,cover::active.bytes,PROT_READ|PROT_WRITE)!=0)throw std::runtime_error("PERI_RANGES cannot root new land");
    growRanges<false>(roots,cells);
    if(mprotect(head,cover::active.bytes,PROT_READ)!=0)throw std::runtime_error("cannot seal roots");
    return true;
}
#else
;
#endif
inline const bool rooted=fillRoots();
IN_FRAME bool resolveCover()
#ifdef PART_FRAME
{
    if(!cover::active.roots)return false;
    constexpr int n=cover::size,lanes=sizeof(F)/sizeof(float);
    static_assert(n%lanes==0);
    std::unique_ptr<cover::Parent[]> cells(new cover::Parent[size_t(n)*n]);
    (void)crownPopulation::survey();                                 // it takes all cores itself, and inside the loop only one
    // A block writes its own addresses only, and each island's rivers are found once. So the cores share the rows.
    #pragma omp parallel for schedule(dynamic,1)
    for(int y=0;y<n;y++)for(int x=0;x<n;x+=lanes){
        cover::Index block[lanes];
        for(int k=0;k<lanes;k++)block[k]={x+k,y};
        const size_t addr=size_t(y)*n+x;
        rootsAt<true>(block,lanes,cells.get()+addr,nullptr,nullptr,cover::active.roots+addr);
    }
    if(rooted)growRanges<true>(cells.get(),rootCells());
    cover::inventory.publish(std::move(cells));
    (void)cover::orbit();
    return true;
}
#else
;
#endif
}
