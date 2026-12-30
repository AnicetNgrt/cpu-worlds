#pragma once
// Whole blocks on real plots: the layout follows from size, slope and streets; the die only sets widths and details.
// Plot: x -w/2..w/2, z 0..d, front street along z = 0. Ground before building: y = sx x + sz z. A block is turned so that it climbs away from its front (sz >= 0).
// Every house stands on a level piece of ground (Pad). Between pads and slope: walls that hold the earth, with a parapet where one could fall, and steps.
#include "homes.hpp"
#include "seams.hpp"
namespace civ::fresh {
struct Plot {double w,d,sx,sz;int streets;};                         // streets: 1 front, 2 right, 4 back, 8 left
struct Pad {double x0,x1,z0,z1,y,r=0;};                              // r > 0: half ring of six straight bays behind (x0, z0)
struct Blocks:Homes {
    using Homes::Homes;
    Plot plot{0,0,0,0,1};std::vector<Pad> pads;const char* layout="";int seams=0;
    static double bayRadius(double x,double z){const double a=std::atan2(z,x),s=M_PI/6,m=(std::floor(a/s)+.5)*s;return std::hypot(x,z)*std::cos(a-m);}      // distance as the straight bays of a half ring see it
    double plane(double x,double z)const{return plot.sx*x+plot.sz*z;}
    double height(double x,double z)const{for(size_t i=pads.size();i--;){const Pad& p=pads[i];if(p.r>0?z>=p.z0&&bayRadius(x-p.x0,z-p.z0)<p.r:x>=p.x0&&x<=p.x1&&z>=p.z0&&z<=p.z1)return p.y;}return plane(x,z);}
    double before(P p)const{const P q=out(p);return plane(q.x,q.z);}
    void pad(P a,P c,double y){const P p=out(a),q=out(c);pads.push_back({std::min(p.x,q.x),std::max(p.x,q.x),std::min(p.z,q.z),std::max(p.z,q.z),y});}
    // Wall along a..c on the border of two levels. tall > 0: at least so high over the higher side. gap: left open, g0..g1 metres from a.
    void bound(P a,P c,double tall=0,double g0=0,double g1=0,int m=Quarry){
        const P u=(c-a).unit(),n{u.z,0,-u.x};const double l=(c-a).size();std::vector<double> cut{0,l};if(g1>g0){cut.push_back(g0);cut.push_back(g1);}std::sort(cut.begin(),cut.end());
        for(size_t k=0;k+1<cut.size();++k){const double A=cut[k],B=cut[k+1];if(B-A<.05||(g1>g0&&A>=g0-.01&&B<=g1+.01))continue;const int N=std::max(1,int(std::ceil((B-A)/2.4)));
            for(int i=0;i<N;++i){const double s=A+(B-A)*i/N,e=A+(B-A)*(i+1)/N;double lo=1e9,hi=-1e9,drop=0;for(int j=0;j<=6;++j){const P p=a+u*(s+(e-s)*j/6);const P q=out(p+n*.3),r=out(p-n*.3);const double y0=height(q.x,q.z),y1=height(r.x,r.z);lo=std::min({lo,y0,y1});hi=std::max({hi,y0,y1});drop=std::max(drop,std::abs(y0-y1));}
                if(drop<.22&&tall<=0)continue;const double top=hi+std::max(tall,drop>.5?1.05:.14);const P m0=a+u*((s+e)/2);const double hw=(e-s)/2;const bool X=std::abs(u.x)>.5;b.box(m0.x-(X?hw:.18),m0.x+(X?hw:.18),lo-.5,top,m0.z-(X?.18:hw),m0.z+(X?.18:hw),m);}}
    }
    double slopeX()const{return before({1,0,0})-before({0,0,0});}double slopeZ()const{return before({0,0,1})-before({0,0,0});}
    void yard(double x0,double x1,double z0,double z1,double y,const char* use){      // a garden or yard behind one house: a bed along its end wall
        if(z1-z0>2.6)lowBed(x0+.5,x1-.5,z1-1.4,z1-.2,y,.5);{In f(b,{0,y,0},0);room({(x0+x1)/2,0,z0+std::min(1.,(z1-z0)/2)},use,true);}
    }

    // ==== RING ====================================================================================================================
    // Hoops side by side in the current frame: street line z = 0, first pier at x = 0. Each takes the height of the street at its own door.
    double hoopStrip(int n,double garden){
        const bool steep=std::abs(slopeX())>.04;const double f=steep?1.9:.4,S=HoopStep;std::vector<double> L;for(int i=0;i<n;++i)L.push_back(before({(i+.5)*S-2.7,0,0}));
        for(int i=0;i<n;++i)pad({i*S,0,0},{(i+1)*S,0,f+8+garden},L[size_t(i)]);
        for(int i=0;i<n;++i){In g(b,{(i+.5)*S,L[size_t(i)],f+4},0);hoop();}
        for(int i=0;i<=n;++i){const double p=L[size_t(std::max(0,i-1))],q=L[size_t(std::min(n-1,i))];b.box(i*S-.4,i*S+.4,std::min(p,q)-1,std::max(p,q)+5.2,f+.3,f+7.7,Concrete);if(steep)bound({i*S,0,0},{i*S,0,f+.3});if(garden>.5)bound({i*S,0,f+7.7},{i*S,0,f+8+garden},1.8,0,0,Concrete);}
        for(int i=0;i<n;++i){if(steep)bound({i*S,0,0},{(i+1)*S,0,0},0,S/2-3.6,S/2-1.8);if(garden>.5){bound({i*S,0,f+8+garden},{(i+1)*S,0,f+8+garden},1.8,0,0,Concrete);yard(i*S,(i+1)*S,f+8,f+8+garden,L[size_t(i)],"garden");}}
        return f+8+garden;
    }
    static constexpr double RowF=8;
    void ringBlock(){
        const double w=plot.w,d=plot.d,sx=std::abs(plot.sx),sz=plot.sz;const int n=std::max(1,int(w/HoopStep));
        if(sz>.1&&w>=25.5&&d>=15){                                   // half rings dug into the slope, open to the valley, one above the other
            layout="half rings";const double R=12.6,S=15.4;const int up=std::max(1,int((d+.6)/S)),wide=std::max(1,int(w/(2*R+.4)));plot.d=up*S-.3;plot.w=wide*(2*R+.4);
            for(int k=0;k<up;++k)for(int j=0;j<wide;++j){const double x=(j-(wide-1)/2.)*(2*R+.4),z=k*S+2.2,L=plane(x,z-1.1);pads.push_back({x-R-.2,x+R+.2,z-2.2,z+.02,L});pads.push_back({x,x,z,z,L,R-.15});}
            for(int k=0;k<up;++k){const double z=k*S+2.2;for(int j=0;j<wide;++j){const double x=(j-(wide-1)/2.)*(2*R+.4),L=plane(x,z-1.1);{In g(b,{x,L,z},0);arcs({0,0,0},6,R,0,M_PI/6,6,3,1,-1,false,true);for(int e:{-1,1})rail({e*6.2,3.15,.12},{e*(R-.15),3.15,.12});for(int e:{-1,1})lowBed(e*2.6-1.5,e*2.6+1.5,2.6,3.8,0,.5);room({0,0,1},"open court",false);rooms.back().outside=true;}}
                const double W=plot.w/2;bound({-W,0,z-2.2},{W,0,z-2.2});for(int e:{-1,1})bound({e*W,0,z-2.2},{e*W,0,z},0,.3,1.9);}
        }else if(w>=39&&d>=40&&sx<.02&&sz<.02){layout="court ring";plot.w=39.4;plot.d=40.7;In g(b,{-.2,0,19.9},0);ringPlace();
        }else if(w<22&&d>=2*HoopStep){                               // narrow and deep: hoops turned to a lane of their own
            layout="lane";const int m=int(d/HoopStep);const double lane=3.6;plot.d=m*HoopStep;In g(b,{-w/2+lane,0,plot.d},M_PI/2);hoopStrip(m,std::max(1.6,w-lane-RowF-(sz>.04?1.9:.4)));plot.w=lane+(sz>.04?1.9:.4)+RowF+std::max(1.6,w-lane-RowF-(sz>.04?1.9:.4));
        }else if(d>=22&&(plot.streets&4)){                           // two rows, backs and gardens against each other
            layout="two rows";plot.w=n*HoopStep;const double f=sx>.04?1.9:.4,g=(d-2*(f+RowF))/2;{In a(b,{-plot.w/2,0,0},0);hoopStrip(n,g);}{In a(b,{plot.w/2,0,d},M_PI);hoopStrip(n,g);}
        }else{layout="one row";plot.w=n*HoopStep;const double f=sx>.04?1.9:.4;plot.d=std::min(d,17.5);In a(b,{-plot.w/2,0,0},0);hoopStrip(n,plot.d-f-RowF);}
        done();
    }

    // ==== GARDENERS ===============================================================================================================
    // Houses side by side in the current frame. lane: level ground before the beds. garden 0: open behind. force: one height for the whole row instead of the street's at each door.
    double gardenStrip(const std::vector<double>& l,double lane,double garden,const double* force=nullptr,bool endWalls=true){
        const bool steep=!force&&std::abs(slopeX())>.04;const double f=1+(steep?std::max(lane,1.5):lane),up=slopeZ()>.06?.74:0,T=.6;const size_t n=l.size();std::vector<double> x{0},L;for(double q:l)x.push_back(x.back()+q);
        for(size_t i=0;i<n;++i)L.push_back(force?*force:before({x[i]+1.9,0,0}));
        for(size_t i=0;i<n;++i){pad({x[i],0,0},{x[i+1],0,f+Deep-.02},L[i]);if(garden>0)pad({x[i],0,f+Deep-.02},{x[i+1],0,f+Deep+garden},L[i]+up);}
        for(size_t i=0;i<n;++i){In g(b,{x[i],L[i],f},0);gardenHouse(l[i],T,up);}
        for(size_t i=0;i<=n;++i){const double p=L[i?i-1:0],q=L[std::min(n-1,i)],lo=std::min(p,q),hi=std::max(p,q);{In g(b,{0,lo,f},0);side(x[i],false,T,hi-lo);}if(steep)bound({x[i],0,0},{x[i],0,f});if(garden>0&&(endWalls||(i>0&&i<n)))bound({x[i],0,f+Deep},{x[i],0,f+Deep+garden},1.8,0,0,Brick);}
        for(size_t i=0;i<n;++i){if(steep)bound({x[i],0,0},{x[i+1],0,0},0,1.,2.8);if(garden>0){bound({x[i],0,f+Deep+garden},{x[i+1],0,f+Deep+garden},1.8,0,0,Brick);yard(x[i],x[i+1],f+Deep,f+Deep+garden,L[i]+up,"garden");}}
        return f+Deep+garden;
    }
    std::vector<double> widths(double w){const int n=std::max(1,int(w/8.6));std::vector<double> l;double s=0;for(int i=0;i<n;++i){l.push_back(d.of(8.5,9.5));s+=l.back();}const double k=std::min(9.8,w/n)*n/s;for(double& q:l)q=std::max(8.4,q*k);return l;}
    static double sum(const std::vector<double>& l){double s=0;for(double q:l)s+=q;return s;}
    void gateWall(P a,P c,bool gate){                                // garden wall between two buildings
        const P u=c-a;const double l=std::hypot(u.x,u.z);In f(b,{(a.x+c.x)/2,a.y,(a.z+c.z)/2},std::atan2(-u.z,u.x));std::vector<Hole> h;if(gate)h={{-.8,.8,0,2.15,2}};wall(-l/2,l/2,0,.36,-.5,2.6,h,Brick);b.box(-l/2,l/2,2.6,2.7,-.22,.22,Ashlar);
    }
    void gardenBlock(){
        const double w=plot.w,D=plot.d,sx=std::abs(plot.sx),sz=plot.sz;
        if(sz>.06&&(plot.streets&10)&&D>=26){                        // rows above one another along the contour, each with a level lane that meets the side streets
            layout="hill rows";const double lane=3.2,back=1.6,S=lane+1+Deep+back;const int k=int((D+1)/S);const auto l=widths(w);const double W=sum(l);plot.w=W;plot.d=k*S;
            for(int i=0;i<k;++i){const double z=i*S,L=plane(0,z+lane/2);In g(b,{-W/2,0,z},0);gardenStrip(l,lane,back,&L);if(i==0)bound({0,0,0},{W,0,0});for(double x:{0.,W})bound({x,0,0},{x,0,lane+1},0,lane/2-.75,lane/2+.75);}
        }else if(sz>.06&&(plot.streets&4)&&D>=26){                   // two rows; the court between them climbs in steps
            layout="stepped court";const auto l=widths(w);const double W=sum(l),court=D-2*(1+Deep),L1=plane(0,0),L2=plane(0,D)-.74;plot.w=W;In g(b,{-W/2,0,0},0);gardenStrip(l,0,0,&L1);const double z0=1+Deep,base=L1+.74,climb=L2-base;const int k=std::max(1,int(std::ceil(climb/1.5)));
            for(int i=0;i<=k;++i)pad({0,0,z0+court*i/(k+1)-(i?0:.02)},{W,0,z0+court*(i+1)/(k+1)},base+climb*i/k);{In r(b,{0,0,z0+court},0);gardenStrip(l,0,0,&L2);}
            const double s=climb/k,xs=W*d.of(.3,.7);for(int i=0;i<k;++i){const double z=z0+court*(i+1)/(k+1),y=base+s*i;bound({0,0,z},{W,0,z},0,xs-.5,xs+.5,Brick);flight({xs,y,z-run(s)+.18},0,s,1.,Ashlar);for(int e:{-1,1}){const double a=e<0?1.2:xs+2,c=e<0?xs-2:W-1.2;lowBed(a,c,z-1.3,z-.18,y,.5);}}
            for(double x:{0.,W})bound({x,0,z0},{x,0,z0+court},2.2,0,0,Brick);{In r(b,{0,base,0},0);room({W/2,0,z0+.8},"court",true);}
        }else if(w>=31&&D>=31&&sx<.02&&sz<.02&&plot.streets==15){    // streets all round: four rows like a windmill, a square in the middle
            layout="windmill";const double S=std::min(w,D);plot.w=plot.d=S;const double A=S-9.1-4.2;const std::vector<double> l{A*d.of(.48,.52)};std::vector<double> q{l[0],A-l[0]};
            {In g(b,{-S/2,0,0},0);gardenStrip(q,0,0);}{In g(b,{S/2,0,0},-M_PI/2);gardenStrip(q,0,0);}{In g(b,{S/2,0,S},M_PI);gardenStrip(q,0,0);}{In g(b,{-S/2,0,S},M_PI/2);gardenStrip(q,0,0);}
            const double h=S/2,e=h-A,g=9.1-1.2;const P c{0,0,h};for(int i=0;i<4;++i){In f(b,c,-i*M_PI/2);gateWall({-e+.3,0,-h+g-3},{h-9.1+.1,0,-h+g-3},i%2==0);}room({0,0,h-4.2},"square",true);b.ring(0,h,-.4,.5,2.2,2.2,.3,Lime);b.drum(0,h,-.4,.36,1.95,1.95,Pane);for(int e1:{-1,1})for(int e2:{-1,1}){const double x=e1*4.4,z=h+e2*4.4;lowBed(x-1.2,x+1.2,z-.8,z+.8,0,.5);b.box(x-1.2,x+1.2,-.2,.5,z+.8,z+1.04,Brick);}
        }else if(D>=26&&!(plot.streets&14)){                         // one street only: a lane runs in from it, two rows face each other across it
            layout="mews";const double lane=3.6,g=(w-lane)/2-1-Deep-(sz>.04?1.5:0);const auto l=widths(D);const double Z=sum(l);plot.d=Z;{In a(b,{-lane/2,0,0},-M_PI/2);gardenStrip(l,0,std::max(1.6,g));}{In a(b,{lane/2,0,Z},M_PI/2);gardenStrip(std::vector<double>(l.rbegin(),l.rend()),0,std::max(1.6,g));}plot.w=lane+2*(1+Deep+std::max(1.6,g)+(sz>.04?1.5:0));
        }else if(D>=26&&(plot.streets&2)&&sx<.02&&sz<.02){layout="shared court";In g(b,{0,0,15},0);gardenPlace();plot.d=30.2;const double c=(block[0]+block[1])/2;(void)c;
        }else if(D>=26&&(plot.streets&4)&&sz<=.06){                  // street before and behind: two rows, gardens against each other
            layout="two rows";const auto l=widths(w);const double W=sum(l),f=sx>.04?2.5:1.,g=(D-2*(f+Deep))/2;plot.w=W;{In a(b,{-W/2,0,0},0);gardenStrip(l,0,g);}{In a(b,{W/2,0,D},M_PI);gardenStrip(std::vector<double>(l.rbegin(),l.rend()),0,g);}
        }else{layout="one row";const auto l=widths(w);const double W=sum(l),f=sx>.04?2.5:1.;plot.w=W;plot.d=std::min(D,17.);In a(b,{-W/2,0,0},0);gardenStrip(l,0,plot.d-f-Deep);}
        done();
    }

    // ==== SHIP on a slope =========================================================================================================
    void shipBlock(){
        const double sx=std::abs(plot.sx),sz=plot.sz,B=3.75,Lr=9.5,S=2*B+.36;const int n=std::max(2,int(plot.w/S));
        const auto row=[&](double f,const double* force,double back){                                    // slices side by side, each at the height of its own door
            std::vector<double> L;for(int i=0;i<n;++i)L.push_back(force?*force:before({(i+.5)*S-1.6,0,0}));for(int i=0;i<n;++i)pad({i*S,0,0},{(i+1)*S,0,f+Lr+back},L[size_t(i)]);
            for(int i=0;i<n;++i){Own own(*this);In g(b,{(i+.5)*S,L[size_t(i)],f+Lr/2},0);std::vector<Cut> c;const int m=cols({Lr,B,4.3,2.75,-.5,.5,true})/2;if(i==0&&!sx)c.push_back({-1,m,1});if(i==n-1&&!sx)c.push_back({1,m,1});upturned(Lr,B,4.3,-.5,.5,2,c);}
            return L;};
        if(sx>.04){layout="stepped row";const double f=1.9,g=std::min(plot.d,18.)-f-Lr;plot.d=f+Lr+g;plot.w=n*S;In a(b,{-plot.w/2,0,0},0);const auto L=row(f,nullptr,g);
            for(int i=0;i<=n;++i){if(i==0||i==n){const double x=i?n*S+.2:-.2;bound({x,0,0},{x,0,f+Lr/2});bound({x,0,f+Lr/2},{x,0,f+Lr+g},1.9,0,0,SheetSlate);continue;}bound({i*S,0,0},{i*S,0,f+.2*Lr});bound({i*S,0,f+.8*Lr},{i*S,0,f+Lr+g},1.9,0,0,SheetSlate);}for(int i=0;i<n;++i){bound({i*S,0,0},{(i+1)*S,0,0},0,S/2-2.5,S/2-.7);bound({i*S,0,f+Lr+g},{(i+1)*S,0,f+Lr+g},1.9,0,0,SheetSlate);yard(i*S,(i+1)*S,f+Lr,f+Lr+g,L[size_t(i)],"yard");}
        }else if(sz>.02){                                            // slices along the street, a shut yard behind them, whole ships lying along the contour above it
            layout="ships on the hill";plot.w=n*S;const double y=3.4,z1=.35+Lr+y,lane=2.8,L1=plane(0,0),W=plot.w,L2=plane(0,z1+lane/2);In a(b,{-W/2,0,0},0);row(.35,&L1,y);plot.d=z1+lane+8.8+1.;pad({0,0,z1},{W,0,plot.d},L2);
            bound({0,0,z1},{W,0,z1});for(double x:{-.2,W+.2}){bound({x,0,0},{x,0,.35+Lr/2});bound({x,0,.35+Lr/2},{x,0,z1},2.2,0,0,SheetSlate);bound({x,0,z1},{x,0,plot.d},0,lane/2-.7,lane/2+.7);}bound({0,0,plot.d},{W,0,plot.d});{In g(b,{0,L1,0},0);room({W/2,0,.35+Lr+1.5},"yard",true);}
            const int k[4]={Upturned,OnKeel,Stacked,Upturned};const int m=std::max(1,int(W/18.2)),r=int(d.of(0,3.999));for(int i=0;i<m;++i){In g(b,{W*(i+.5)/m,L2,z1+lane+4.4},M_PI/2);ship(k[(r+i)%4]);}
        }else{layout="yard";In g(b,{0,0,18.8},0);shipPlace();layout=plan==0?"yard with corner":plan==1?"working yard":"ship across the yard";for(int i:{2,3})block[i]+=18.8;seams=settle(b.all,[&](double x,double z){return height(x,z);});return;}
        done();
    }
    void done(){if(std::string(layout)=="court ring"||std::string(layout)=="shared court"){const double s=std::string(layout)=="court ring"?19.9:15;block[2]+=s;block[3]+=s;}else{block[0]=-plot.w/2;block[1]=plot.w/2;block[2]=0;block[3]=plot.d;}seams=settle(b.all,[&](double x,double z){return height(x,z);});}
};
}
