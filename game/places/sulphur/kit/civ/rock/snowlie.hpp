#pragma once
// SNOW THAT LIES ON BUILT GROUND, AND SOOT (Glacia). Taken into skin.hpp in front of iceWorn. A maker tells where snow may lie (addLie) and where something burns (addSoot); without such a word nothing changes.
// Snow is no body: it is a thin cover of the stone, a few centimetres deep. Wind draws it out into streaks, blows the open side bare, heaps it on the lee side; where it runs out it is a dirty, grey, ragged rim.
#include <cstdint>
#include <unordered_map>
#include <vector>
struct Lie {P at,e,f;float hx,hz,deep,way;};      // a level patch with its two axes; way: the side of f the drift leans against
struct Soot {P at;float r;};
inline std::vector<Lie> lies;inline std::vector<Soot> soots;inline std::vector<float> lieFloor;inline P lieWind{1,0,0};inline std::unordered_map<std::uint64_t,std::vector<int>> lieCell,sootCell;
inline std::uint64_t lieKey(int x,int y,int z){return std::uint64_t(std::uint32_t(x+4096)&0x1fffff)<<42|std::uint64_t(std::uint32_t(y+4096)&0x1fffff)<<21|std::uint64_t(std::uint32_t(z+4096)&0x1fffff);}
inline int lieOf(double v){return int(std::floor(v/4));}
template<class M> inline void lieInto(M& m,int id,P a,P b){for(int x=lieOf(a.x);x<=lieOf(b.x);++x)for(int y=lieOf(a.y);y<=lieOf(b.y);++y)for(int z=lieOf(a.z);z<=lieOf(b.z);++z)m[lieKey(x,y,z)].push_back(id);}
inline void addLie(const Lie& q){const double X=std::abs(q.e.x)*q.hx+std::abs(q.f.x)*q.hz+.3,Z=std::abs(q.e.z)*q.hx+std::abs(q.f.z)*q.hz+.3;lies.push_back(q);lieInto(lieCell,int(lies.size())-1,q.at-P{X,.3,Z},q.at+P{X,.3,Z});}
inline void addSoot(P at,double r){soots.push_back({at,float(r)});lieInto(sootCell,int(soots.size())-1,at-P{1.6,.5,1.6},at+P{1.6,4.5,1.6});}
// Depth of the cover, 0 = bare, 1 = as deep as it gets there.
inline double lieDepth(P p,double px){
    const P w=lieWind;const double a=p.x*w.x+p.z*w.z,b=p.x*w.z-p.z*w.x,kl=skin::keep(.8,px),kf=skin::keep(.22,px),kg=skin::keep(.07,px);
    const double streak=(skin::noise(a/3.4,b/.80,971)-.5)*kl+.55*(skin::noise(a/1.1,b/.26,977)-.5)*kf,fine=(skin::noise(p.x/.21,p.z/.21,983)-.5)*kf+.6*(skin::noise(p.x/.065,p.z/.065,991)-.5)*kg,big=skin::noise(p.x/6.1,p.z/6.1,967)-.5;
    double d=std::min(.34,1.1*streak+.55*fine+.9*big-.33);      // dust in streaks, everywhere under the open sky
    const auto it=lieCell.find(lieKey(lieOf(p.x),lieOf(p.y),lieOf(p.z)));if(it!=lieCell.end())for(int i:it->second){const Lie& q=lies[size_t(i)];const P r=p-q.at;if(std::abs(r.y)>.25)continue;const double u=r.dot(q.e),v=r.dot(q.f),in=std::min(q.hx-std::abs(u),q.hz-std::abs(v));if(in<=0)continue;
        const double lean=skin::soft(.5+.5*v*q.way/q.hz),t=(.18+.95*lean)*skin::soft(in/std::max(.05,.55*double(q.hz)))+.95*streak+.60*fine+.5*big-(.30-.35*std::min(1.f,q.deep));d=std::max(d,t);}
    return d;}
inline bool lieOn(P p,double px,Surface& s){      // true: snow here
    const double d=lieDepth(p,px);if(d<=0)return false;const double share=std::clamp(d*9,0.,1.);if(px<.05){const double e=std::max(.012,px),k=.055/e*skin::keep(.12,px);s.normal=(s.normal-P{(std::min(1.,lieDepth(p+P{e,0,0},px))-std::min(1.,d))*k,0,(std::min(1.,lieDepth(p+P{0,0,e},px))-std::min(1.,d))*k}).unit();}
    const double grit=skin::noise(p.x/.05,p.z/.05,997)-.5,dirt=std::clamp(.62*std::exp(-d*d/.0121)+.16+.3*grit*skin::keep(.05,px)-.25*d,0.,.7);      // what the wind leaves at the rim is mostly dust of the rock
    s.colour=skin::mix(s.colour,skin::mix(P{.80,.85,.90}*(.88+.12*std::min(1.,d)),{.27,.245,.215},dirt),share);s.rough=s.rough*(1-share)+.70*share;static const bool marked=[]{const char* v=std::getenv("PERI_CIV_SNOW");return v&&std::atoi(v)==1;}();if(marked&&share*(1-dirt)>.3)s.rough=1.25+.25*share*(1-dirt);return true;}
// Above a flame the wall is black, in a tongue that widens and thins out upwards.
inline double sootOn(P p,double px){double k=0;const auto it=sootCell.find(lieKey(lieOf(p.x),lieOf(p.y),lieOf(p.z)));if(it!=sootCell.end())for(int i:it->second){const Soot& q=soots[size_t(i)];const double h=p.y-q.at.y,x=std::hypot(p.x-q.at.x,p.z-q.at.z);if(h<-.4||h>4.5||x>1.6)continue;const double w=q.r*(.55+.42*std::max(0.,h)),e=x/w;k=std::max(k,std::exp(-e*e)*std::exp(-std::max(0.,h)/1.7)*std::clamp((h+.4)*2.5,0.,1.)*(.72+.75*(skin::noise((p.x+p.z)/.33,p.y/.9,953)-.5)*skin::keep(.33,px)));}return k;}
