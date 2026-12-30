#pragma once
// Where every small craft of a section is at a given second. Same rules, same order of arithmetic as at() in civ/fleet/flights.mjs.
// Reads flights.tab (pads, craft, flights) and flights.bin (float32 x y z yaw every half second), both written by flights.mjs.
// Chart of city.gnd: x east, y above the frame's zero, z south, metres. Nothing here remembers anything: only the time counts.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace fleet {
struct Pose {double x,y,z,yaw;bool flying;double door,spin;int flight;double fold=0;};        // door 0..1 open, spin 0..1 of the fans' full speed, flight -1 on a pad; fold 0 legs out, 1 folded
struct Flights {
    struct Pad {double at[3],yaw;};
    struct Flight {int id,round,craft,from,to,first,count;double off,on,start;};  // start: second at which its round begins
    struct Craft {std::string type;int seed,home;std::vector<Flight> own;};      // own flights by time of take-off
    double period=0;std::vector<Pad> pads;std::vector<Craft> crafts;std::vector<float> line;
    static double ease(double x){x=std::min(1.,std::max(0.,x));return x*x*(3-2*x);}
    static Flights load(const std::string& folder){
        Flights f;std::ifstream in(folder+"/flights.tab");std::string row,word;if(!in)throw std::runtime_error("no flights.tab in "+folder);
        while(std::getline(in,row)){std::istringstream s(row);s>>word;
            if(word=="period")s>>f.period;
            else if(word=="pad"){Pad p{};s>>p.at[0]>>p.at[1]>>p.at[2]>>p.yaw;f.pads.push_back(p);}
            else if(word=="craft"){Craft c;s>>c.type>>c.seed>>c.home;f.crafts.push_back(c);}
            else if(word=="flight"){Flight q{};s>>q.id>>q.round>>q.craft>>q.from>>q.to>>q.first>>q.count>>q.off>>q.on>>q.start;if(!s||q.craft<0||size_t(q.craft)>=f.crafts.size())throw std::runtime_error("bad flight: "+row);f.crafts[q.craft].own.push_back(q);}
            else throw std::runtime_error("unknown line: "+row);
            if(!s)throw std::runtime_error("bad line: "+row);}
        std::ifstream b(folder+"/flights.bin",std::ios::binary|std::ios::ate);if(!b)throw std::runtime_error("no flights.bin in "+folder);
        f.line.resize(size_t(b.tellg())/4);b.seekg(0);b.read(reinterpret_cast<char*>(f.line.data()),std::streamsize(f.line.size()*4));
        for(const Craft& c:f.crafts){if(c.home<0||size_t(c.home)>=f.pads.size())throw std::runtime_error("craft without a pad");
            for(const Flight& q:c.own)if(q.count<2||q.first<0||(size_t(q.first)+q.count)*4>f.line.size()||q.to<0||size_t(q.to)>=f.pads.size())throw std::runtime_error("flight outside the samples");}
        if(!(f.period>0))throw std::runtime_error("no period");return f;
    }
    Pose rest(int pad,double door,double spin)const{const Pad& p=pads[pad];return {p.at[0],p.at[1],p.at[2],p.yaw,false,door,spin,-1};}
    // keep(round,cycle): whether that round takes place in that period.
    template<class Keep> Pose at(int craft,double t,Keep&& keep)const{
        const Craft& c=crafts[craft];const int n=int(c.own.size());const double cycle=std::floor(t/period),u=t-cycle*period;
        for(int i=n-1;i>=-n;--i){const int me=(i+n)%n;const Flight& q=c.own[me];const int k=i<0;const double s=u+k*period-q.off;if(s<0)continue;
            const double turn=cycle-k;if(!keep(q.round,q.off<q.start?turn-1:turn))return rest(c.home,0,0);
            const double T=q.on-q.off;
            if(s<T){const double w=s/T*(q.count-1);const int j=std::min(q.count-2,int(std::floor(w)));const double e=w-j;
                const auto v=[&](int d){return &line[size_t(q.first+std::min(q.count-1,std::max(0,j+d)))*4];};const float *A=v(-1),*B=v(0),*C=v(1),*D=v(2);
                const auto m=[&](int a){const double p=A[a],b=B[a],g=C[a],h=D[a];return b+e*(.5*(g-p)+e*(p-2.5*b+2*g-.5*h+e*(1.5*(b-g)+.5*(h-p))));};
                const auto soft=[](double x){x=std::min(1.,std::max(0.,x));return x*x*x*(10-15*x+6*x*x);};return {m(0),m(1),m(2),m(3),true,0,1,q.id,std::min(soft((s-2.5)/5),soft((T-4-s)/5.5))};}
            const double since=s-T,wait=std::fmod(std::fmod(c.own[(me+1)%n].off-q.on,period)+period,period);
            if(q.to!=c.home)return rest(q.to,std::min(ease((since-4)/2),ease((wait-4-since)/2)),1-.8*ease(since/4)*(1-ease((since-wait+4)/4)));
            return rest(q.to,ease((since-4)/2)*(1-ease((since-34)/2)),1-ease(since/6));}
        return rest(c.home,0,0);
    }
    Pose at(int craft,double t)const{return at(craft,t,[](int,double){return true;});}
};
}
