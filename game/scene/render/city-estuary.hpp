#pragma once
// Included in peri::metropolis::land after Bank. These cross-sections
// are consumed directly by the caisson lofts, wet mask and light atlas.
inline void Bank::estuary(const Island& site,std::vector<Parcel>& lots,size_t base){
    auto& root=lots[base];
    grade=root.height;
    const auto& ward=fabric(0).wards[site.ward];
    const Point anchor{root.p.x,root.p.z},u=site.e,v=u.right();
    const Point centre=site.p-anchor;
    const double x=centre.dot(u),z=centre.dot(v),W=.5*root.width,D=.5*root.depth;
    const Point current=plan::direction(.52);
    const double reach=anchor.length();
    const double swell=std::clamp((std::abs(anchor.dot(current.right()))-4140.)/9250.,0.,1.);
    const double shipping=std::exp(-reach/8400.);
    Draw draw{site.seed^0x73dd4f1cf533e21full};
    // Survey the oriented lot in the same chart as the retained wall.
    // The foundation of the upper town is independent. A buried seam
    // under that hull is enough to support the first intertidal walk.
    struct Keep {double lo,hi,side[2];};
    std::vector<Keep> dry;
    double start=z-.885*site.z,finish=z+.885*site.z;
    for(size_t j=base+1;j<lots.size();j++){
        const auto& a=lots[j];
        Point p=Point{a.p.x,a.p.z}-anchor;
        Point r=plan::direction(-a.yaw),s=r.right();
        auto half=[&](Point k){return .5*(a.width*std::abs(r.dot(k))+a.depth*std::abs(s.dot(k)));};
        double centre=p.dot(u),along=p.dot(v),h=half(u),b=half(v);
        Keep keep{along-b-4.81,along+b+4.81,{h-centre+5.88,h+centre+5.88}};
        dry.push_back(keep);
        start=std::min(start,keep.lo);finish=std::max(finish,keep.hi);
    }
    // A site on an exposed tongue carries a long down-current tail.
    // Extend no farther than the survey reserve except for a short lip
    // around a building that has already consumed that reserve.
    auto tip=[&](double room,int hand){
        double flow=current.dot(v)*hand;
        return std::max(21.,std::min(room,room*(.46+.24*flow+draw.pick(-.08,.24))+
                                  std::min(W*.083,39.)+swell*16.));
    };
    start-=tip(D+start,-1);finish+=tip(D-finish,1);
    const double length=finish-start;
    constexpr int max=36;
    const int n=std::clamp(int(std::ceil(length/30.)),14,max-1);
    struct Section {double z=0.,need[2]{6.,6.},side[2]{},shelf[2]{},slope[2]{};};
    Section belt[max];
    for(int i=0;i<=n;i++)belt[i].z=start+.5*length*(1.-std::cos(.5*plan::tau*i/n));
    for(int i=0;i<n;i++){
        auto& a=belt[i];auto& b=belt[i+1];
        for(auto& q:dry){
            if(q.lo>b.z||q.hi<a.z)continue;
            for(int j:{0,1}){
                a.need[j]=std::max(a.need[j],q.side[j]);
                b.need[j]=std::max(b.need[j],q.side[j]);
            }
        }
        // The clipped sides of the raised hull give an oblique return
        // rather than a square corner dropped to water level.
        if(a.z>z+.85*site.z||b.z<z-.85*site.z)continue;
        const double s=std::clamp(z,a.z,b.z)-z;
        for(int j:{0,1}){
            int hand=j?1:-1;
            double room=hand*x+site.limit(s,hand,4.)-8.;
            a.need[j]=std::max(a.need[j],room);
            b.need[j]=std::max(b.need[j],room);
        }
    }
    // Cubic lobes are macroscopic land uses: the harbour cut and its
    // sheltering head, a second point on a long fetch, a soft tidal flat.
    auto lobe=[](double dz,double radius){
        double f=std::max(0.,1.-dz*dz/(radius*radius));return f*f;
    };
    for(int j:{0,1}){
        int hand=j?1:-1;
        double weather=.5+.5*hand*current.dot(u);
        double exposure=.27*weather+.48*swell+.25*(1.-shipping);
        bool works=ward.use==4||ward.use==5||ward.use==6;
        double commerce=std::min(.89,.11+shipping*.24+.42*works+.19*(ward.use==7));
        mode[j]=draw.u()<commerce?Quay:
                draw.u()<.24+.52*exposure?Reed:
                draw.u()<.56?Steps:Pointbar;
        double bend=draw.pick(.18,.83);
        double throat=length*draw.pick(.102,.253);
        double bay=start+length*bend;
        double sign=(current.dot(v)<0?-1.:1.);
        double head=bay-sign*throat*1.1;
        double lee=bay+sign*throat*1.22;
        double drift=draw.pick(-.19,.17)*W;
        double neck=draw.pick(6.6,14.4);
        double shoal=draw.pick(1.,1.4);
        double y[max]{},target[max]{};
        for(int i=0;i<=n;i++){
            auto& q=belt[i];
            double t=(q.z-start)/length;
            double shape=std::sqrt(std::max(0.,4.*t*(1.-t)));
            double r=lobe(q.z-bay,throat);
            double leeSide=lobe(q.z-lee,throat*1.28);
            double hook=lobe(q.z-head,throat*.93);
            double free=std::max(0.,W-site.x);
            double amplitude=std::min(92.,14.+.49*free);
            double reserve=mode[j]==Quay?.36:mode[j]==Reed?.76:.59;
            double shoulder=hand*x+site.x+free*reserve;
            double trend=shoulder+drift*(2.*t-1.)+
                amplitude*(.78*hook+.61*leeSide-(mode[j]==Quay?1.54:1.04)*r);
            double limit=std::max(q.need[j]+4.,W-2.);
            double crest=std::min(limit,neck+shape*(trend-neck));
            double headland=3.6+shape*(4.4+shoal*(2.3+6.6*exposure)*(.2+leeSide+hook));
            target[i]=y[i]=std::max(q.need[j]+headland,crest);
        }
        for(int k=0;k<8;k++){
            double next[max];
            for(int i=1;i<n;i++){
                double a=belt[i].z-belt[i-1].z,b=belt[i+1].z-belt[i].z;
                double avg=(y[i-1]*b+y[i+1]*a)/(a+b);
                double force=mode[j]==Quay?.61:.79;
                next[i]=std::max(belt[i].need[j]+2.8,target[i]+force*(avg-target[i]));
            }
            std::copy(next+1,next+n,y+1);
        }
        // Return a tongue of surplus reclaimed ground to the water.
        // Seek a deep gap between real addresses, not a regular series
        // of slips. Retain the protected headland at either end and
        // the complete service margin on every occupied cross-section.
        if(length>227.){
            int inlet=0;
            double gain=0.;
            for(int i=3;i<n-2;i++){
                double room=y[i]-belt[i].need[j]-9.5;
                double approach=std::min(y[i-1]-belt[i-1].need[j],y[i+1]-belt[i+1].need[j]);
                double value=room+.25*approach-.21*std::abs(y[i-1]-y[i+1]);
                if(room>=17.&&value>gain){inlet=i;gain=value;}
            }
            if(inlet){
                double gap=y[inlet]-belt[inlet].need[j]-9.5;
                double room=std::min(69.,gap*(mode[j]==Quay?.87:.73));
                double width=std::clamp(.65*room+.56*(belt[inlet+1].z-belt[inlet-1].z),43.,98.);
                for(int i=2;i<n-1;i++){
                    double dz=belt[i].z-belt[inlet].z;
                    double wanted=room*lobe(dz,width*(dz*sign>0.?1.21:.91));
                    double available=std::max(.0,y[i]-belt[i].need[j]-9.5);
                    y[i]-=std::min(available,wanted);
                }
            }
        }
        for(int i=0;i<=n;i++){
            auto& q=belt[i];
            // Retain the central navigation throat even where a long
            // sheltered inlet points back towards the orbital terminal.
            double dz=std::abs(anchor.dot(v)+q.z);
            double centre=-hand*anchor.dot(u);
            if(centre>0.&&dz<214.){
                double limit=centre-std::sqrt(214.*214.-dz*dz);
                y[i]=std::min(y[i],std::max(q.need[j]+2.8,limit));
            }
            q.side[j]=y[i];
            double room=std::max(.0,y[i]-q.need[j]-1.25);
            double width=mode[j]==Reed?.73:mode[j]==Pointbar?.59:mode[j]==Steps?.43:.19;
            double tide=std::min(59.,std::max(1.34,width*room))*
                (.62+.33*lobe(q.z-lee,throat*1.23)+.19*lobe(q.z-head,throat));
            q.shelf[j]=std::clamp(tide,.75,room);
        }
        // Fritsch-Carlson monotone slopes. On every interval the two
        // BÃ©zier controls stay between the endpoints. Every support
        // that constrains both endpoints is therefore valid throughout.
        for(int i=0;i<=n;i++){
            auto secant=[&](int k){return (y[k+1]-y[k])/(belt[k+1].z-belt[k].z);};
            double l=secant(std::max(0,i-1)),h=secant(std::min(n-1,i));
            belt[i].slope[j]=(l*h<=0.)?0.:2.*l*h/(l+h);
        }
    }
    edge.reserve(2*n+8);
    for(int k=0;k<n;k++){
        auto& a=belt[k];auto& b=belt[k+1];
        double dz=b.z-a.z;
        auto at=[&](double t){
            double s=1.-t;
            Margin m{};m.z=a.z+t*dz;
            for(int j:{0,1}){
                double r=s*s*((1.+2.*t)*a.side[j]+t*dz*a.slope[j])+
                         t*t*((1.+2.*s)*b.side[j]-s*dz*b.slope[j]);
                (j?m.right:m.left)=r;
                double hard=std::min(a.need[j],b.need[j]);
                double tidal=std::min(s*a.shelf[j]+t*b.shelf[j],r-hard-1.07);
                m.terrace[j]=float(r-std::max(.64,tidal));
                m.reserve[j]=float(std::max(0.,m.terrace[j]-hard));
            }
            return m;
        };
        auto connect=[&](auto& self,double lo,double hi,Margin p,Margin r,int depth)->void{
            auto q=at(.5*(lo+hi));
            double span=std::max(std::abs(r.left-p.left),std::abs(r.right-p.right));
            double error=std::max(std::abs(2.*q.left-r.left-p.left),std::abs(2.*q.right-r.right-p.right));
            if(depth<6&&(span*span+(r.z-p.z)*(r.z-p.z)>51.*51.||error>1.92)){
                auto mid=.5*(lo+hi);
                self(self,lo,mid,p,q,depth+1);
                self(self,mid,hi,q,r,depth+1);
            }else edge.push_back(r);
        };
        if(!k)edge.push_back(at(0.));
        connect(connect,0.,1.,edge.back(),at(1.),0);
    }
    count=int(edge.size());
    for(int i=0;i<count;i++){
        const auto& q=edge[i];
        west=std::max(west,q.left);east=std::max(east,q.right);
        if(!i)continue;
        const auto& p=edge[i-1];
        // A loft stores one conservative box around both cross-sections.
        // A changing half-width can make this box extend farther than
        // either endpoint. Include the wetted toe, upper town, and every
        // intermediate tidal ribbon before the page asks for its bounds.
        auto enclose=[&](double l,double r,double m,double n){
            double centre=.5*std::max(std::abs(l+r),std::abs(m+n));
            bound=std::max(bound,centre+.5*std::max(r-l,n-m));
        };
        enclose(-p.left,p.right,-q.left,q.right);
        enclose(-p.terrace[0],p.terrace[1],-q.terrace[0],q.terrace[1]);
        enclose(p.terrace[0],p.left,q.terrace[0],q.left);
        enclose(p.terrace[1],p.right,q.terrace[1],q.right);
    }
    root.width=2.*(bound+7.5);
    root.depth=2.*(std::max(-start,finish)+7.5);
    root.height=grade+9.2;
    root.detail=4;
}
