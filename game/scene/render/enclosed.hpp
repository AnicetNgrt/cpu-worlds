#pragma once
#include <fstream>
// weather.hpp includes this inside namespace peri: the standard headers it needs stand at the top of weather.hpp (put-enclosed.py)
// Spaces that keep outdoor cloud and ground fog out: the inside of a hull, a dome, a hall. One question: how much of this ray's cloud counts here?  clip() answers it for a whole ray.
// A place names them in FOLDER/enclosed.txt, in its own metres (axes and origin of its place.txt). Without such a file nothing changes anywhere.
//   box X Y Z  HX HY HZ [TURN]          middle, half sizes, turn about y in radians
//   section Z  X0 X1  Y0 Y1             cross-sections along z; two that follow each other close the space between them, straight from one to the next. `end` starts a new row
//   cylinder AX AY AZ  BX BY BZ  R      the two ends of the axis, radius
// Cloud is summed along the ray, so its amount changes steadily when the edge of a space moves through the view: no soft edge is needed.
namespace enclosed {
struct Plane {double n[3],at[3];};                                           // body axes; n outward, at: a point of it in metres from the body's middle
struct Space {int body=0;std::vector<Plane> side;double axis[3]{},on[3]{},r=0;};      // r>0: also a round wall about the axis
inline const std::vector<Space>& all(){
    static const std::vector<Space>* const list=[]{
        auto* out=new std::vector<Space>;const char* index=std::getenv("PERI_CIV_PLACES");if(!index||!*index)return out;
        std::string base=index,line;base=base.find_last_of('/')==std::string::npos?".":base.substr(0,base.find_last_of('/'));std::ifstream in(index);
        while(std::getline(in,line)){
            char name[128]="",folder[512]="";if(std::sscanf(line.c_str(),"place %127s %511s",name,folder)!=2)continue;const std::string at=base+"/"+folder;std::ifstream f(at+"/enclosed.txt");if(!f)continue;
            double o[3]{},m[9]{};int body=0;bool placed=false,turned=false;std::string word;{std::ifstream p(at+"/place.txt");while(std::getline(p,line)){std::istringstream s(line);s>>word;if(word=="origin")placed=bool(s>>o[0]>>o[1]>>o[2]);if(word=="axes"){turned=true;for(double& q:m)turned=turned&&bool(s>>q);}}}
            {std::ifstream p(at+"/settings.txt");while(std::getline(p,line))if(line.rfind("PERI_CIV_BODY=",0)==0)body=std::atoi(line.c_str()+14);}
            if(!placed||!turned){std::fprintf(stderr,"PERI_CIV: %s/enclosed.txt: no origin or axes in place.txt, left out\n",at.c_str());continue;}
            const auto world=[&](double x,double y,double z,bool point,double (&q)[3]){for(int c=0;c<3;++c)q[c]=(point?o[c]:0)+m[c]*x+m[3+c]*y+m[6+c]*z;};
            const auto plane=[&](Space& s,double nx,double ny,double nz,double x,double y,double z){const double l=std::sqrt(nx*nx+ny*ny+nz*nz);Plane p;world(nx/l,ny/l,nz/l,false,p.n);world(x,y,z,true,p.at);s.side.push_back(p);};
            double was[5]{};bool open=false;int number=0;const size_t before=out->size();
            while(std::getline(f,line)){++number;std::istringstream s(line);word.clear();s>>word;if(word.empty()||word[0]=='#')continue;Space q;q.body=body;bool good=true;double v[7]{};const auto read=[&](int n){for(int i=0;i<n;++i)good=good&&bool(s>>v[i]);};
                if(word=="end"){open=false;continue;}
                if(word=="box"){read(6);double t=0;if(!(s>>t))t=0;const double c=std::cos(t),n=std::sin(t);good=good&&v[3]>0&&v[4]>0&&v[5]>0;if(good){for(int e:{-1,1}){plane(q,e*c,0,-e*n,v[0]+e*c*v[3],v[1],v[2]-e*n*v[3]);plane(q,0,e,0,v[0],v[1]+e*v[4],v[2]);plane(q,e*n,0,e*c,v[0]+e*n*v[5],v[1],v[2]+e*c*v[5]);}out->push_back(q);}}
                else if(word=="section"){read(5);good=good&&v[1]<v[2]&&v[3]<v[4]&&(!open||v[0]>was[0]);if(good){if(open){const double l=v[0]-was[0];
                        plane(q,0,0,-1,0,0,was[0]);plane(q,0,0,1,0,0,v[0]);plane(q,-1,0,(v[1]-was[1])/l,was[1],0,was[0]);plane(q,1,0,-(v[2]-was[2])/l,was[2],0,was[0]);plane(q,0,-1,(v[3]-was[3])/l,0,was[3],was[0]);plane(q,0,1,-(v[4]-was[4])/l,0,was[4],was[0]);out->push_back(q);}
                        for(int i=0;i<5;++i)was[i]=v[i];open=true;}}
                else if(word=="cylinder"){read(7);const double a[3]={v[3]-v[0],v[4]-v[1],v[5]-v[2]},l=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);good=good&&l>0&&v[6]>0;if(good){plane(q,-a[0],-a[1],-a[2],v[0],v[1],v[2]);plane(q,a[0],a[1],a[2],v[3],v[4],v[5]);world(a[0]/l,a[1]/l,a[2]/l,false,q.axis);world(v[0],v[1],v[2],true,q.on);q.r=v[6];out->push_back(q);}}
                else good=false;
                if(!good){std::fprintf(stderr,"PERI_CIV: %s/enclosed.txt, line %d cannot be read, the whole file is left out: %s\n",at.c_str(),number,line.c_str());out->resize(before);break;}}      // a fault in one file must never stop the program
        }
        if(!out->empty())std::fprintf(stderr,"PERI_CIV: %zu spaces keep the cloud out\n",out->size());return out;}();
    return *list;
}
// The spaces of one body as one camera sees them; lengths in 1000 km like the rest of the air
struct Here {
    struct Wall {float n[3],e;};struct Near {std::vector<Wall> side;float axis[3]{},on[3]{},r=0;};std::vector<Near> space;
    void prepare(int body,double x,double y,double z){                         // eye, 1000 km from the body's middle
        for(const Space& s:all())if(s.body==body){const double eye[3]={x*1e6,y*1e6,z*1e6};double far=0;for(int c=0;c<3;++c)far+=(s.side[0].at[c]-eye[c])*(s.side[0].at[c]-eye[c]);if(far>4e5*4e5)continue;
            Near q;for(const Plane& p:s.side){Wall w;double e=0;for(int c=0;c<3;++c){w.n[c]=float(p.n[c]);e+=p.n[c]*(p.at[c]-eye[c]);}w.e=float(e*1e-6);q.side.push_back(w);}
            q.r=float(s.r*1e-6);for(int c=0;c<3;++c){q.axis[c]=float(s.axis[c]);q.on[c]=float((s.on[c]-eye[c])*1e-6);}space.push_back(q);}
    }
    bool any()const{return !space.empty();}
    // The part of a ray inside one space, a..b; b<a: misses it
    void span(const Near& s,V d,F& a,F& b)const{
        a=F(-1.e6f);b=F(1.e6f);
        for(const Wall& w:s.side){const F k=d.x*w.n[0]+d.y*w.n[1]+d.z*w.n[2],flat=F(1.e-7f);const F t=F(w.e)/sel(absF(k)>flat,k,flat);
            b=sel(k>flat,lo(b,t),b);a=sel(k<-flat,hi(a,t),a);if(w.e<0)b=sel(absF(k)>flat,b,F(-1.e6f));}
        if(s.r>0){const V u(s.axis[0],s.axis[1],s.axis[2]),o(-s.on[0],-s.on[1],-s.on[2]);const V p=o-u*dot(o,u),q=d-u*dot(d,u);const F A=hi(F(1.e-12f),dot(q,q)),B=dot(p,q),C=dot(p,p)-F(s.r*s.r),D=B*B-A*C;const F r=sqrtF(hi(F(0),D));
            a=sel(D>0.f,hi(a,(-B-r)/A),a);b=sel(D>0.f,lo(b,(-B+r)/A),F(-1.e6f));}
    }
    // begin..end: where the ray would gather cloud. Takes off what lies in the spaces at its near and its far end, through as many as join. A space crossed in the middle, with cloud before and behind, stays: then a wall would have to be missing on both sides.
    // Returns 1 where something was taken off
    F clip(V d,F& begin,F& end)const{
        const F b0=begin,e0=end;const F touch(1.e-7f);                           // 10 cm: neighbours share a wall
        for(size_t turn=0;turn<space.size();++turn){const F b1=begin,e1=end;
            for(const Near& s:space){F a,b;span(s,d,a,b);const auto in=b>a;begin=sel(in&(a<begin+touch)&(b>begin),lo(b,end),begin);end=sel(in&(b>end-touch)&(a<end),hi(a,begin),end);}
            if(!::peri::any((begin>b1)|(end<e1)))break;}
        return mask(F(1),(begin>b0)|(end<e0));
    }
    F inside(V d,F t)const{F r(0);for(const Near& s:space){F a,b;span(s,d,a,b);r=hi(r,mask(F(1),(a<t)&(b>t)));}return r;}      // 1: the point at t lies in a space
};
}
