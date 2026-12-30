#pragma once
// slope_word.hpp: reads the file of slope_lines.py (PERI_CIV_SLOPEFILE, switch PERI_CIV_SLOPES=1) and builds it
#include "slope.hpp"
#include <cstdio>
#include <cstdlib>
#include <unordered_set>
namespace civ {
struct SlopeFile {
    std::vector<SlopeStreet> street;
    std::unordered_set<int> wall;
    std::string fault;
    int walls=-1;
    SlopeFile(){
        const char* on=std::getenv("PERI_CIV_SLOPES");
        if(on&&*on=='1')read(std::getenv("PERI_CIV_SLOPEFILE"));
    }
    explicit SlopeFile(const char* name){read(name);}
    void read(const char* name){
        if(!name||!*name){fault="PERI_CIV_SLOPEFILE is not set";return;}
        std::FILE* f=std::fopen(name,"r");
        if(!f){fault=std::string("cannot open ")+name;return;}
        char what[32];
        while(fault.empty()&&std::fscanf(f,"%31s",what)==1){
            const std::string k=what;
            if(k=="wall"){
                int n;
                if(std::fscanf(f,"%d",&n)!=1)fault="bad line wall";
                else wall.insert(n);
                continue;
            }
            if(k!="slope"){fault="unknown word "+k;break;}
            SlopeStreet q;
            int left,right,rows,rails;
            if(std::fscanf(f,"%lf%lf%lf%lf%lf%lf%lf%d%d%u%d%d%d",&q.a.x,&q.a.y,&q.a.z,&q.b.x,&q.b.y,&q.b.z,&q.width,&left,&right,&q.seed,&q.railStone,&rows,&rails)!=13||rows<2||rows>5000||rails<0||rails>1000){fault="bad line slope";break;}
            q.openLeft=left;q.openRight=right;
            for(int i=0;i<rows&&fault.empty();++i){
                SlopeStreet::Row r;
                int busy;
                if(std::fscanf(f,"%lf%lf%d",&r.left,&r.right,&busy)!=3)fault="bad row in slope";
                r.busy=busy;
                if(busy==2&&(std::fscanf(f,"%lf%lf%lf%lf",&r.legL,&r.lowL,&r.legR,&r.lowR)!=4))fault="bad legs in slope";
                if(busy>1&&std::fscanf(f,"%lf",&r.top)!=1)fault="bad height in slope";
                r.legs=busy==2;
                q.land.push_back(r);
            }
            for(int i=0;i<rails&&fault.empty();++i){
                std::array<double,3> r;
                if(std::fscanf(f,"%lf%lf%lf",&r[0],&r[1],&r[2])!=3)fault="bad rail in slope";
                q.rails.push_back(r);
            }
            street.push_back(std::move(q));
        }
        std::fclose(f);
    }
    bool nextWall(){++walls;return !wall.count(walls);}
    void build(HouseKit& kit,Build& all){
        size_t made=0;
        int arches=0;
        double tallest=0;
        for(SlopeStreet& q:street){
            const std::vector<Copy> c=slopeStreet(kit,q);
            if(c.empty()){std::fprintf(stderr,"PERI_CIV: street at %.0f %.0f stays bare: %s\n",q.a.x,q.a.z,q.fault.c_str());continue;}
            ++made;
            arches+=q.arches;
            tallest=std::max(tallest,q.tallest);
            all.copies.insert(all.copies.end(),c.begin(),c.end());
        }
        if(!street.empty())std::fprintf(stderr,"PERI_CIV: masonry under %zu of %zu streets, %d arches, tallest pier %.0f m\n",made,street.size(),arches,tallest);
    }
};
}
