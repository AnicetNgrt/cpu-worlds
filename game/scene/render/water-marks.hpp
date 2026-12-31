#pragma once
// What water leaves on stone that stands in it, one rule for all towns, by the height over the mean water alone:
// weed where the water stands more than half of the time, a black film up to the highest water, wet as far as waves throw it, and a pale rim of lime or salt dried above that.
#include <algorithm>
#include <cmath>
namespace watermarks {
struct Water {double high=0,spray=.3;bool sea=false;bool washes(double up)const{return high>0&&up<high+.5*spray;}};      // highest water of the year over the mean; how far over it the waves wet a wall; metres
inline double soft(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double spot(int i,int j,unsigned c){unsigned h=unsigned(i)*0x9e3779b1u^unsigned(j)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
inline double cloud(double x,double y,unsigned c){const int i=int(std::floor(x)),j=int(std::floor(y));const double u=soft(x-i),v=soft(y-j);return (spot(i,j,c)*(1-u)+spot(i+1,j,c)*u)*(1-v)+(spot(i,j+1,c)*(1-u)+spot(i+1,j+1,c)*u)*v;}
// along: metres along the wall, up: metres over the mean water, px: width of a pixel in metres
template<class P> inline void mark(P& colour,double& rough,double along,double up,const Water& w,double px){
    if(up>w.high+2.6*w.spray+.3)return;
    const auto lerp=[](P a,P b,double t){return a*(1-t)+b*t;};const auto keep=[&](double size){return soft(1.5-2*px/size);};
    const double reach=std::max(.12,w.high),edge=std::max(px,.05),h=up+.22*reach*(cloud(along/2.6,up/3,3)-.5)+.10*keep(.35)*(cloud(along/.31,up/.4,4)-.5);
    const double wet=1-soft((h-w.high-.2*w.spray)/(.8*w.spray+edge)),film=1-soft((h-w.high+.05)/(.12+.1*reach+edge)),green=1-soft((h-.35*w.high)/(.3*reach+edge));
    const double k=keep(.12),tuft=soft((.6*cloud(along/.23,up/.34,5)+.4*cloud(along/.06,up/.15,6)-.36)*5)*k+.62*(1-k),lift=h-w.high-.9*w.spray,rim=soft(lift/.12)*(1-soft((lift-.1)/(.7*w.spray+.1)))*soft((cloud(along/.8,up/.3,7)-.42)*4);
    colour=lerp(colour,P{.42,.41,.385},(w.sea?.38:.24)*rim);colour=colour*((1-.36*wet)*(1-.42*film));
    colour=lerp(colour,lerp(P{.026,.034,.012},P{.080,.090,.026},cloud(along/.09,up/.21,8)),.86*green*tuft);rough=std::min(rough,1-.42*std::max(.6*wet,film));}
}
