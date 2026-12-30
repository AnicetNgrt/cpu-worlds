#pragma once
#include "fauna-reserve.hpp"
#include "fauna-access.hpp"
#include "fauna-civic.hpp"

// Needs fields, terrestrial and loft. Resolve the same datum as root,
// loose-rock and plume sites. Weather snapshots only move the animals'
// surroundings; redistributing a packet must never redistribute the animals.
namespace peri::fauna {
struct Vertical {
    int id;
    double radius;
    explicit Vertical(int i):id(i),radius(radial[i]){}
    bool occupied(D anchor,double span)const{
        if(space::reserved(id,anchor,span))return true;
        if(id!=0)return false;
        D n=anchor.unit();
        double dir[]={n.x,n.y,n.z};
        return harbor::cleared(dir)||!caverns::soil(dir)||volcano::barren(0,radius,dir);
    }
    bool clear(D n,const Habitat& a,double size,double route)const{
        double keep=(route+1.24)*size+.084;
        if(id==0)return !space::nearStem(n,radius,keep+.41);
        return !space::rock(id,n,a.elevation,radius,keep,size*(id==4?1.57:1.04));
    }
    void sample(geo::Frame& f,D n)const{
        if(id==0)f.init<true>(0,n.x,n.y,n.z);
        else f.init(id,n.x,n.y,n.z);
    }
    // At a thermal joint the thin exposed vein may be much narrower
    // than loft's vent field. Test the same fresh core as the hot floor
    // shading at the physical support, independently of pixel width.
    template<class Frame>
    static auto conduit(const Frame& f,int)->decltype(f.carved.live,int()){
        if(!f.carved.live)return 0;
        auto source=f.carved.template read<3,false,true>(f.layers,V(0),F(0));
        return any(source.glow>.007f)?2:1;
    }
    template<class Frame> static int conduit(const Frame&,...){return 0;}
    Grounds value(const geo::Frame& f,D n)const{
        double head=id?0.:std::max(0.,-double(f.bedOffset));
        bool water=!id&&(head>.003||f.level<7790.16f||f.riverWet>.23f);
        return {f.scalarHeight*1.e6,head,n,water,id==3?conduit(f,0):0};
    }
    Grounds bed(D n)const{
        geo::Frame f{};sample(f,n);
        return value(f,n);
    }
    // Keep the geological recurrence identical to the stand sampler.
    // World, plant and animal groups share its exact double columns.
    // The pinned watershed uses Frame's existing scalar fallback.
    friend inline void contacts(const Vertical& terrain,const D* point,Grounds* surface,int count){
        int i=0;
        if(terrain.id==0){
            constexpr int width=geo::nursery::lanes;
            while(count-i>=width/2+1){
                geo::nursery::D x,y,z;
                int n=std::min(width,count-i);
                for(int j=0;j<width;j++){
                    D q=point[i+std::min(n-1,j)];
                    x[j]=q.x;y[j]=q.y;z[j]=q.z;
                }
                geo::nursery::Roots bulk;
                bulk.solve(x,y,z);
                for(int j=0;j<n;j++){
                    geo::Frame f{};
                    D q=point[i+j];
                    f.init<true>(0,q.x,q.y,q.z,&bulk,j);
                    surface[i+j]=terrain.value(f,q);
                }
                i+=n;
            }
        }
        for(;i<count;++i)surface[i]=terrain.bed(point[i]);
    }
    Habitat at(D n,double pitch,bool airborne)const{
        geo::Frame f{};sample(f,n);
        auto site=value(f,n);
        Habitat a{};
        a.elevation=site.h;a.water=site.water;a.wetDepth=site.head;
        a.jointed=site.thermal>0;
        a.coast=site.h<7794.&&id==0;
        // The raised ports keep a clear approach to their take-off beds.
        a.settled=geo::terrace::weight(id,n.x,n.y,n.z,airborne?.28*pitch:6.)>.02;
        if(!id){
            auto environment=geo::terrestrial::sample(V(f.up));
            auto lane=[](F x){float y;std::memcpy(&y,&x,sizeof y);return double(y);};
            a.temperature=lane(environment.temperature);
            a.moisture=lane(environment.moisture);
            a.trees=lane(environment.crowns);
            double browse=lane(environment.grass)+.293*lane(environment.trees);
            double frost=lane(environment.frost);
            double waterTable=std::min(double(f.riverMargin),site.h-7790.-f.lakeStage);
            double reed=ease((22.-std::abs(waterTable))/22.)*(1.-frost);
            double climate=ease((31.-std::abs(a.temperature-11.))/19.);
            double pasture=cap(.112+1.231*browse+.226*reed+.329*a.moisture);
            a.food=site.water?cap(.501+.36*climate+.119*reed):pasture*(.211+.789*climate)*(1.-.67*frost);
        }else if(id==3){
            double hot=std::max(geo::loft::Source::hot(f,8),geo::loft::Source::hot(f,10));
            double lava=hot*ease((8910.-site.h)/1820.);
            a.stress=lava;
            // Pioneers subsist on an oxidation front. They avoid the
            // liquid rock itself and the quiescent high chalk plateaux.
            a.food=cap(.167+.647*ease((9070.-site.h)/2700.)+.304*hot);
            a.moisture=ease((site.h-6500.)/3200.);
            if(!airborne&&lava>.105)a.settled=true;
        }else if(id==4){
            double seams=ease(4.*std::abs(f.layers[7].origin));
            double benthic=ease((9060.-site.h)/2000.);
            a.moisture=benthic;
            a.food=cap(.112+.443*benthic+.361*seams);
        }else{
            // The airless body's slow crawlers collect surface charge
            // on their backs and feed on exposed fracture minerals.
            double fractures=ease(std::abs(f.layers[6].origin)*3.6);
            a.moisture=fractures;
            a.food=cap(.09+.387*fractures+.138*(1.-std::abs(n.y)));
        }
        return a;
    }
};
}
