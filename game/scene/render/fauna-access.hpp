#pragma once
#include "fauna-reserve.hpp"
#include "fauna-sites.hpp"
#include "joint.hpp"
#include "void-store.hpp"
#include "habitat-bank.hpp"
#include "seedbed.hpp"

// The broad phase only rejects habitat. It cannot change a living
// animal's trajectory in response to a packet, a view or a draw pass.
namespace peri::fauna::space {
// A tree candidate is not yet a trunk. The stand has two routes to a
// root, ordinary and alluvial. Keep the larger probability, independent
// of the direction from which a forest tile happens to be visited.
inline bool canRoot(D up,double r,double vote){
    if(!cover::active.roots)return true;
    const double dir[]={up.x,up.y,up.z};
    auto smooth=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
    float collar=smooth((biosphere::active.treeEnd-
        std::abs(float(biosphere::latitude(dir[0],dir[1],dir[2]))))/biosphere::active.treeSpan);
    if(!(collar>0.f)||vote>.858*collar)return false;
    double opening=geo::woodlandAt(dir[0]*r,dir[1]*r,dir[2]*r);
    double chance=cover::rooted(dir,opening,0.)*collar;
    if(!(chance>0.))return false;
    const double ceiling=geo::regrowth::active()?geo::regrowth::ceiling:1.;
    bool river=geo::alluvial::active();
    if(!river&&vote>chance*ceiling)return false;
    geo::Frame site;
    site.init<true>(0,dir[0],dir[1],dir[2]);
    if(site.riverWet>.15f)return false;
    double elevation=site.scalarHeight*1.e6;
    float rooted=geo::alluvial::rooting(site);
    float habitat=smooth(float((elevation-7791.)/19.))*smooth(float((10390.-elevation)/923.));
    auto possible=[&](double v){return v>0.&&vote<=(v*habitat*rooted)*ceiling;};
    if(possible(chance))return true;
    if(!river||!(rooted>0.f&&habitat>0.f))return false;
    auto supply=geo::alluvial::at(site);
    geo::alluvial::substrate(supply,double(rooted),elevation);
    if(!(supply.change()>0.))return false;
    auto parent=geo::ecology::region(dir[0]*r,dir[1]*r,dir[2]*r);
    auto reach=geo::alluvial::establish(parent,supply);
    return possible(cover::alluvialChance(dir,opening,reach.available,reach.loss)*collar);
}
inline bool nearStem(D n,double r,double keep){
    // Reconstruct the stand seed before any climate, succession or
    // river rejection. Protect a stem even if recruitment is still
    // pending. The 3D seed shell is the one used by stands.hpp.
    constexpr double spacing=6.125;
    D center=n*r;
    double shell=.438*spacing;
    double reach=std::sqrt(keep*keep*(1.+shell/r)+shell*shell)+.001;
    int lower[3],upper[3];
    for(int i=0;i<3;i++){
        lower[i]=int(std::floor((center.at(i)-reach)/spacing));
        upper[i]=int(std::floor((center.at(i)+reach)/spacing));
    }
    for(int x=lower[0];x<=upper[0];++x)
    for(int y=lower[1];y<=upper[1];++y)
    for(int z=lower[2];z<=upper[2];++z){
        unsigned state=scramble(unsigned(x)*geo::pitchX+unsigned(y)*geo::pitchY+
                                unsigned(z)*geo::pitchZ+geo::groveSalt);
        auto draw=[&](){state=scramble(state+2992727u);return (state>>8)*(1./16777216.);};
        auto at=[&](int i){return (i+.5+(draw()-.5)*.844)*spacing;};
        D stem{at(x),at(y),at(z)};
        double length=stem.length();
        if(std::abs(length-r)>shell)continue;
        double vote=draw();
        if(vote>.858)continue;
        if((stem*(r/length)-center).sq()<keep*keep&&canRoot({stem.x/length,stem.y/length,stem.z/length},r,vote))return true;
    }
    return false;
}
inline bool rock(int id,D up,double h,double r,double guard,double height){
    // A convex cylinder covering the entire stance and turn must
    // clear the fixed physical faces of the larger geological pieces.
    // Fine shingle is smaller than the articulation's soft foot pad.
    using Point=geo::strata::D;
    Point direction{up.x,up.y,up.z};
    Point foot=direction*(r+h);
    Point body=foot+direction*(height*.58);
    for(int k=0;k<=4;k++){
        double c=geo::strata::spacing[k];
        double margin=guard+1.512*c;
        int lower[3],upper[3];
        for(int i=0;i<3;i++){
            lower[i]=int(std::floor((up.at(i)*r-margin)/c));
            upper[i]=int(std::floor((up.at(i)*r+margin)/c));
        }
        for(int x=lower[0];x<=upper[0];++x)
        for(int y=lower[1];y<=upper[1];++y)
        for(int z=lower[2];z<=upper[2];++z){
            geo::strata::Site s{};
            if(!s.pick(id,k,x,y,z,r))continue;
            double near=guard+6.01*s.radius;
            if(geo::strata::length((s.up-direction)*r)>near)continue;
            s.prepare(r);
            for(int j=0;j<s.count;j++){
                geo::strata::Polytope solid{};
                solid.form(s,j,r);
                if(solid.extent<.126)continue;
                Point delta=body-solid.center;
                if(geo::strata::length(delta)>guard+.54*height+solid.extent)continue;
                bool free=false;
                for(int face=0;face<solid.count;face++){
                    auto plane=solid.normals[face];
                    double cos=plane.scalar(direction);
                    double support=std::sqrt(std::max(0.,1.-cos*cos))*guard+.531*height*std::abs(cos);
                    if(plane.scalar(delta)>solid.offsets[face]+support){free=true;break;}
                }
                if(!free)return true;
            }
        }
    }
    return false;
}
}
