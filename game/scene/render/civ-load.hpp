// Fills civ::Growth from two texts: the engine's place.txt (houses and ways: closed floors, walls for climbers) and beds.txt
// (written by beds.py from the plan's corner.json). No renderer types. Call once, before the first picture:
//   static const civ::World world{hit,land};  std::string why;
//   if(!civ::plant("place.txt","beds.txt",&world,why))stop(why);
#pragma once
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include "civ-ground.hpp"
namespace peri::civ {
inline bool bedGround(int bed,double u,double v,double pixel,double& rise,double& soil){
    const auto& all=growth().beds;rise=0;soil=0;
    return bed>=0&&size_t(bed)<all.size()&&bedSurface(all[size_t(bed)].w,u,v,pixel,rise,soil);
}
// Only fills g. plant() below also publishes it.
inline bool fill(Growth* g,const char* place,const char* beds,const World* world,std::string& why){
    const auto fail=[&](const std::string& s){why=s;return false;};
    char word[32];double v[40];if(world)g->world=world;
    const auto read=[&](std::FILE* f,int n){for(int i=0;i<n;i++)if(std::fscanf(f,"%lf",v+i)!=1)return false;return true;};
    if(std::FILE* f=place?std::fopen(place,"r"):nullptr){
        D3 o,e,up,n;int houses=0;bool good=true;
        double over=6;      // put-cutpaint: how far above its line a cut takes the land away; above that the ground is as nature left it
        {std::string near=place;near.erase(near.rfind('/')==std::string::npos?0:near.rfind('/')+1);near+="extra.txt";const char* own=std::getenv("PERI_CIV_EXTRA");
            for(const char* name:{place,own?own:near.c_str()})if(std::FILE* q=std::fopen(name,"r")){char line[1024];double c;while(std::fgets(line,sizeof line,q))if(!std::strncmp(line,"clear ",6)&&std::sscanf(line+6,"%lf",&c)==1)over=std::max(over,c);std::fclose(q);}}
        while(good&&std::fscanf(f,"%31s",word)==1){
            const std::string k=word;
            const auto at=[&](double x,double y,double z){return o+e*x+up*y+n*z;};
            // Rectangle: middle, long axis (x, north), half sizes, heights in the engine's local chart.
            const auto rect=[&](double x,double z,double ax,double az,double hx,double hz,double low,double high){
                Floor q;const double mid=.5*(low+high);q.o=at(x,mid,z);q.n=up;q.u=e*ax+n*az;q.v=cross(q.n,q.u);q.low=low-mid;q.high=high-mid;q.count=4;q.rootOnly=k=="cut";
                const double c[4][2]={{-hx,-hz},{hx,-hz},{hx,hz},{-hx,hz}};for(int i=0;i<4;i++)for(int j=0;j<2;j++)q.side[i][j]=c[i][j];
                g->floor(q);
            };
            if(k=="origin"){good=read(f,4);o={v[0],v[1],v[2]};}
            else if(k=="clear"){good=read(f,1);}
            else if(k=="axes"){good=read(f,9);e={v[0],v[1],v[2]};up={v[3],v[4],v[5]};n={v[6],v[7],v[8]};}
            else if(k=="house"){
                if(!(good=read(f,12)))break;
                const double x=v[0],y=v[1],z=v[2],c=std::cos(v[3]),s=std::sin(v[3]),hw=v[4]/2,hd=v[5]/2,low=v[6],top=y+v[7];
                const uint64_t id=uint64_t(v[11]);houses++;
                rect(x,z,c,-s,hw,hd,low,top);
                // Its four walls. A bit more than half of the houses let something climb; which walls really do is decided by
                // soil, paving and openings when somebody comes near.
                if(!world||mix64(id^0x9a11)%100>=60)continue;
                const double side[4][3]={{-s,-c,0},{s,c,0},{c,-s,1},{-c,s,1}};
                for(int i=0;i<4;i++){
                    const double nx=side[i][0],nz=side[i][1],half=side[i][2]>0?hd:hw,off=side[i][2]>0?hw:hd;
                    Face w;w.n=e*nx+n*nz;w.up=up;w.u=cross(up,w.n);        // to the right for somebody who faces the wall
                    w.wide=2*half;w.high=std::min(top-low,30.);
                    w.o=at(x+nx*off,low,z+nz*off)-w.u*half;
                    g->wild(w,world,id*4+uint64_t(i));
                }
            }else if(k=="way"){
                if(!(good=read(f,8)))break;
                const double x=v[3]-v[0],z=v[5]-v[2],l=std::hypot(x,z);if(l<.3)continue;
                rect((v[0]+v[3])/2,(v[2]+v[5])/2,x/l,z/l,l/2,v[6]/2,std::min(v[1],v[4])-1.2,std::max(v[1],v[4]));
                if((int(v[7])&1)||std::abs(v[4]-v[1])>.25*l)for(double s:{-.5*v[6]/l,.5*v[6]/l})      // steps: nobody walks along their sides
                    g->stake(at(v[0]-z*s,v[1],v[2]+x*s),at(v[3]-z*s,v[4],v[5]+x*s),0);
            }else if(k=="form"){                               // a single thing: name x y z spin seed. Closes nothing here
                char name[64];good=std::fscanf(f,"%63s",name)==1&&read(f,5);
            }else if(k=="cut"){                                // land taken out above a way: closed like the way, and nothing may float where the old ground was
                if(!(good=read(f,8)))break;
                const double s=std::abs(v[7])*v[4];rect(v[0],v[1],v[2],v[3],v[4],v[5],v[6]-s-1.2,v[6]+s+over);
            }else if(k=="wall"){                               // beside a way: nothing roots inside it
                if(!(good=read(f,10)))break;
                const double x=v[2]-v[0],z=v[3]-v[1],l=std::hypot(x,z);if(l<.05)continue;
                rect((v[0]+v[2])/2,(v[1]+v[3])/2,x/l,z/l,l/2,v[8]/2,std::min(v[4],v[5]),std::max(v[6],v[7]));
                if(l<.35&&v[8]<.6){const D3 foot=at((v[0]+v[2])/2,(v[4]+v[5])/2,(v[1]+v[3])/2);g->stake(foot,foot,.5*std::max(l,v[8]));}      // a gate post
            }else good=false;
        }
        std::fclose(f);
        if(!good)return fail(std::string("bad or empty: ")+place);
        // PERI_CIV_QUAYS=1: quays of the extra file close the ground like houses. Without this the planet's own plants grow through the paving.
        // Close only the actual pavement. Quays remain independently optional.
        const char* on=std::getenv("PERI_CIV_QUAYS");std::string beside=place?place:"";beside.erase(beside.rfind('/')==std::string::npos?0:beside.rfind('/')+1);beside+="extra.txt";const char* own=std::getenv("PERI_CIV_EXTRA");const char* extra=own?own:beside.c_str();      // a place among several: extra.txt beside its place file
        const bool quay=on&&std::atoi(on)>0;
        if(extra)if(std::FILE* q=std::fopen(extra,"r")){
            char line[1024];int quays=0;// v runs from the water's edge (0) to the houses (wide): east, up, north is a left-handed frame, so cross(up,u) points away from the water
            while(std::fgets(line,sizeof line,q)){
                // A plaza or stair landing has its own surveyed ends and
                // widths. Its substrate cuts are only an approximation of
                // the pavement. Join the four corners without expanding
                // into the exposed soil between the slab and the houses.
                if(std::strncmp(line,"slab ",5)==0){
                    double x,y,z,a,b,c,w0,w1,d,ax,az;
                    if(std::sscanf(line+5,"%*s %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf",
                       &x,&y,&z,&a,&b,&c,&w0,&w1,&d,&ax,&az)!=11)continue;
                    const double scale=std::hypot(ax,az);
                    if(!(scale>0&&w0>=0&&w1>=0&&d>0))continue;
                    Floor p;
                    const double lower=std::min(y,b)-d,upper=std::max(y,b),mid=.5*(lower+upper);
                    p.u=(e*ax+n*az)*(1./scale);
                    p.n=up;p.v=cross(p.n,p.u);
                    p.o=o+e*(.5*(x+a))+n*(.5*(z+c))+up*mid;
                    p.low=lower-mid;p.high=upper-mid;
                    const D3 delta=(e*(a-x)+n*(c-z))*.5;
                    const double h=dot(delta,p.u),drift=dot(delta,p.v);
                    if(!(h>0.))continue;
                    p.paved=true;
                    p.count=4;
                    const double xy[4][2]={{-h,-drift-w0},{h,drift-w1},{h,drift+w1},{-h,-drift+w0}};
                    for(int i=0;i<4;i++)for(int j=0;j<2;j++)p.side[i][j]=xy[i][j];
                    g->floor(p);
                    if(std::abs(b-y)>.25*std::hypot(a-x,c-z))for(double s:{-1.,1.})      // steep: steps
                        g->stake(o+e*x+up*y+n*z+p.v*(s*w0),o+e*a+up*b+n*c+p.v*(s*w1),0);
                    continue;
                }
                // Lamps on a post of their own (not on a bracket), and single pillars.
                if(double q[11];std::sscanf(line,"lamp %lf %lf %lf %*f %*f %*f %lf",q,q+1,q+2,q+3)==4||std::sscanf(line,"light %lf %lf %lf %*f %*f %*f %lf",q,q+1,q+2,q+3)==4){
                    if(q[3]>.5){const D3 foot=o+e*q[0]+up*q[1]+n*q[2];g->stake(foot,foot,.08);}
                    continue;
                }else if(std::sscanf(line,"solid %lf %lf %lf %lf %*f %*f %*f %*f %lf %lf",q,q+1,q+2,q+3,q+4,q+5)==6){
                    if(std::max(q[4],q[5])<.45){const D3 foot=o+e*q[0]+up*(.5*(q[2]+q[3]))+n*q[1];g->stake(foot,foot,std::max(q[4],q[5]));}
                    continue;
                }
                if(!quay)continue;
                double x,z,a,half,wide,low,high;if(std::sscanf(line,"quay %lf %lf %lf %lf %lf %lf %lf",&x,&z,&a,&half,&wide,&low,&high)!=7)continue;
                Floor w;const double b=low-1.2,c=high+.5,mid=.5*(b+c);w.o=o+e*x+up*mid+n*z;w.n=up;w.u=e*std::cos(a)-n*std::sin(a);w.v=cross(w.n,w.u);w.low=b-mid;w.high=c-mid;w.count=4;
                const double hx=half+.3,s[4][2]={{-hx,.05},{hx,.05},{hx,wide},{-hx,wide}};for(int i=0;i<4;i++)for(int j=0;j<2;j++)w.side[i][j]=s[i][j];g->floor(w);quays++;
            }
            std::fclose(q);if(quay)std::fprintf(stderr,"PERI_CIV: %d quays closed to wild plants\n",quays);
        }
    }else return fail(std::string("cannot open ")+(place?place:"(no place file)"));
    if(std::FILE* f=beds?std::fopen(beds,"r"):nullptr){
        Place p;bool good=true;std::vector<std::pair<unsigned long long,int>> named;      // number of a bed in the list -> in g: unfold() gives it another one
        while(good&&std::fscanf(f,"%31s",word)==1){
            const std::string k=word;unsigned long long id[2];
            if(k=="place"){good=read(f,3)&&std::fscanf(f,"%llu",id)==1;for(int i=0;i<3;i++)p.up[i]=v[i];p.id=id[0];}
            else if(k=="old"){if(g->beds.empty()){good=false;break;}g->beds.back().old=true;}   // the bed just read carries the old tree
            else if(k=="door"){
                // 30 cm round a door stay clear of leaves. The size is not in the plan: 1.3 x 2.6 m, on the safe side.
                if(!(good=read(f,3)))break;
                const D3 at{v[0],v[1],v[2]};
                for(auto& w:g->vines){
                    const D3 q=at-w.face.o;const double a=dot(q,w.face.u),b=dot(q,w.face.up);
                    if(!w.hangs&&!w.wire&&std::abs(dot(q,w.face.n))<1.2&&a>-.3&&a<w.face.wide+.3&&b>-1&&b<w.face.high)w.face.holes.push_back({a-.95,b-.5,a+.95,b+2.9});
                }
            }
            else if(k=="wire"){                                // part of its bed, both ends, the foot under the first, sag
                if(!(good=std::fscanf(f,"%llu",id)==1&&read(f,10)))break;
                int root=-1;for(const auto& b:named)if(b.first==id[0])root=b.second;if(root<0){good=false;break;}
                const Bed bed=g->beds[size_t(root)];g->wire(bed,{v[6],v[7],v[8]},{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[9],world);
            }
            else if(k=="edge"){                                // written by beds.py --edges, fields of Curb in their order
                Curb q;if(!(good=std::fscanf(f,"%llu",id)==1&&read(f,21)))break;
                q.id=id[0];q.a={v[0],v[1],v[2]};q.b={v[3],v[4],v[5]};q.na={v[6],v[7],v[8]};q.nb={v[9],v[10],v[11]};
                for(int i=0;i<2;i++){q.ground[i]=v[12+i];q.top[i]=v[14+i];}
                q.thick=v[16];q.gutter=v[17];q.coped=v[18]>0;q.from=v[19];q.world=world;const int n=int(v[20]);
                if(n<0||n>400){good=false;break;}
                for(int i=0;i<n&&good;i++)if((good=read(f,2)))q.gaps.push_back({v[0],v[1]});
                if(good)g->edge(q);
            }
            else if(k=="bed"){                                // part, bed, then the fields of Patch in their order
                Patch q;good=std::fscanf(f,"%llu%llu",id,id+1)==2&&read(f,21);if(!good)break;
                q.part=id[0];q.bed=id[1];
                for(int i=0;i<3;i++){q.origin[i]=v[i];q.normal[i]=v[3+i];q.u[i]=v[6+i];}
                q.depth=float(v[9]);q.headroom=float(v[10]);q.side=float(v[11]);q.underpass=float(v[12]);q.water=float(v[13]);q.care=float(v[14]);q.rain=float(v[15]);
                q.level=int16_t(v[16]);q.kind=uint8_t(v[17]);q.edges=uint8_t(v[18]);q.seams=uint8_t(v[19]);q.count=uint8_t(v[20]);
                if(q.count<3||q.count>8||!read(f,q.count*2+8)){good=false;break;}
                for(int i=0;i<q.count*2;i++)q.outline[i]=float(v[i]);
                for(int i=0;i<8;i++)q.sides[i]=float(v[q.count*2+i]);
                const WorldPatch w=unfold(q,bedFrame(p,q),p.id,0);
                const int number=g->bed(w);if(number>=0)named.push_back({id[0],number});
                if(number>=0&&(w.kind&2))g->pocket(g->beds[size_t(number)],world,14,(w.kind&16)?2.6:(w.kind&32)?.05:1.2);      // 16: one plant for a whole wall, 32: a strip beside a door, no farther than its own bed
                if(number>=0&&(w.kind&4))g->hang(g->beds[size_t(number)],std::min(2.5,std::max(.3,w.side)));
            }else good=false;
        }
        std::fclose(f);if(!good)return fail(std::string("bad line in ")+beds);
    }else if(beds)return fail(std::string("cannot open ")+beds);
    if(world&&!plantWorld()){plantWorld()=world;ownFloors()=g->everyFloor().size();}
    return true;
}
inline bool plant(const char* place,const char* beds,const World* world,std::string& why){plantedFrom()=place?place:"";
    auto* g=new Growth;
    if(!fill(g,place,beds,world,why)){delete g;return false;}
    g->close();if(publish(g)){if(afterPlanting())afterPlanting()();return true;}
    why="a town is already planted";delete g;return false;
}
}
