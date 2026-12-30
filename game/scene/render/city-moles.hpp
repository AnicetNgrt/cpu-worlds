// Pedestrian links span an existing drowned cut. Both bridgeheads must
// have bearing within the armoured toe and continuous access back to
// the dry path. No piers are placed in
// a shipping channel. The raised tied arch leaves dry headroom and the
// two paths still meet at the surveyed upper grade.
struct Channel {
    int first=-8,last=-8;
    Point a{},b{},arrival[2]{};
    double half=0.,length=0.;
    explicit operator bool()const{return first>0;}
    // An angled access ramp needs an open landing inside the end
    // posts. Its abutment was surveyed 1.35 m either side of the
    // bearing centre, so a recessed post and its cap still bear on it.
    double setback(int j)const{
        return (arrival[j]-(j?b:a)).length()>1.?.98:0.;
    }
};
Channel crossCut(const plan::Island& m,const land::Bank& s,int side,Point centre)const{
    Channel best;
    const int hand=side?1:-1;
    const double half=s.mode[side]==land::Bank::Quay?2.45:1.88;
    const double land=half+1.54;
    auto outer=[&](const land::Margin& t){return side?t.right:t.left;};
    auto dock=[&](int i){
        const auto& p=s.edge[i];
        double w=p.terrace[side],shelf=outer(p)-w;
        return Point{hand*(w+(shelf>6.?shelf:0.)-land),p.z};
    };
    auto inland=[&](int i){
        const auto& p=s.edge[i];
        return Point{hand*(double(p.terrace[side])-land),p.z};
    };
    auto dry=[&](Point p,bool wet){
        auto lo=std::lower_bound(s.edge.begin(),s.edge.end(),p.z,[](const auto& a,double z){
            return a.z<z;
        });
        if(lo==s.edge.begin()||lo==s.edge.end())return false;
        const auto& a=*(lo-1);
        double t=(p.z-a.z)/(lo->z-a.z);
        double x=wet?(1.-t)*outer(a)+t*outer(*lo):
                     (1.-t)*a.terrace[side]+t*lo->terrace[side];
        return x-hand*p.x>.54;
    };
    auto bearing=[&](Point p,Point tangent,Point away,bool wet){
        // A chord and a socket edge are both linear in z. Their
        // narrowest clearance occurs at a socket vertex or where an
        // edge crosses a surveyed station, including on a tight cusp.
        Point u=tangent*1.35,v=away*(half+.5);
        Point corners[]={p+u+v,p+u-v,p-u-v,p-u+v,p+u+v};
        for(int k=0;k<4;k++){
            Point a=corners[k],b=corners[k+1];
            if(!dry(a,wet))return false;
            if(a.z>b.z)std::swap(a,b);
            for(const auto& section:s.edge){
                if(section.z>=b.z)break;
                if(section.z<=a.z)continue;
                double t=(section.z-a.z)/(b.z-a.z);
                double x=wet?outer(section):section.terrace[side];
                if(x-hand*(a.x+t*(b.x-a.x))<=.54)return false;
            }
        }
        return true;
    };
    auto clear=[&](Point a,Point b,double half){
        const double l=(b-a).length();
        const auto v=m.e.right(),p=(a+b)*.5,e=(b-a)*(1./l);
        piazza::Apron footprint{centre+m.e*p.x+v*p.z,m.e*e.x+v*e.z,l*.5+2.,half+.78};
        return yard::gardens::clear(index,footprint,.92);
    };
    auto abutment=[&](int i,int dir,Point& approach){
        const auto& edge=s.edge[i];
        auto from=dock(i);approach=inland(i);
        if((from-approach).length()<.01)return true;
        const auto& next=s.edge[i+dir];
        double t=std::min(.39,.46*(from-approach).length()/std::abs(next.z-edge.z));
        // Take the heading of the adjoining dry path. Let the walk
        // continue diagonally away from the head of the bridge.
        approach=approach*(1.-t)+inland(i+dir)*t;
        double l=(from-approach).length();
        if(l<3.68||l>48.||hand*(from.x-approach.x)<.45*l)return false;
        auto tangent=(from-approach)*(1./l);
        return bearing(approach,tangent,tangent.right(),false)&&clear(from,approach,half);
    };
    double score=0.;
    for(int i=1;i+3<s.count;i++){
        auto a=dock(i);
        for(int j=i+2;j+1<s.count;j++){
            auto b=dock(j);
            double dz=b.z-a.z;
            if(dz>159.)break;
            if(dz<22.)continue;
            double length=(b-a).length();
            if(length<36.||length>159.||dz<.44*length)continue;
            double area=0.,gap=0.,prev=-land;
            double projected=dz/length;
            for(int k=i+1;k<j;k++){
                const auto& e=s.edge[k];
                double t=(e.z-a.z)/dz;
                double off=projected*(hand*(a.x+(b.x-a.x)*t)-(side?e.right:e.left));
                area+=.5*(e.z-s.edge[k-1].z)*(std::max(prev,0.)+std::max(off,0.));
                gap=std::max(gap,off);
                prev=off;
            }
            area+=.5*(b.z-s.edge[j-1].z)*std::max(prev,0.);
            // A shore path must make a real detour around open water.
            // Avoid redundant crossings on a straight working frontage.
            double gain=area/length+.46*gap;
            if(gap<5.2||gain<6.4||gain<=score)continue;
            Point e=(b-a)*(1./length),z=e.right();
            Point from,to;
            if(!bearing(a,e,z,true)||!bearing(b,e,z,true)||!clear(a,b,half))continue;
            if(!abutment(i,-1,from)||!abutment(j,1,to))continue;
            // Enter the open end. A turn across either rail would
            // produce a disconnected path despite a shared floor.
            if((from-a).dot(e)>.02||(to-b).dot(e)<-.02)continue;
            score=gain;
            best={i,j,a,b,{from,to},half,length};
        }
    }
    return best;
}
void arches(const Channel& c,double grade,bool works,unsigned pattern){
    auto d=(c.b-c.a)*(1./c.length);
    auto road=world.shift({c.a.x,grade,c.a.z}).yaw(std::atan2(d.x,d.z));
    double half=c.half;
    double rise=std::min(6.89,.087*c.length);
    double crown=.48+std::min(.89,.008*c.length);
    int rail=works?iron:(pattern%3==0?bronze:patina);
    int rib=works?rust:(pattern&1?limestone:enameled);
    int cap=works?iron:heartwood;
    constexpr int n=10;
    auto walk=[&](double t){return .069+4.*crown*t*(1.-t);};
    auto arc=[&](double t){return walk(t)-.143+4.*rise*t*(1.-t);};
    auto frame=[&](double t,double x,double y,double w,double h){
        return Kit::Frame{t*c.length,x,y,w,h,.073};
    };
    const double inset[]={c.setback(0),c.setback(1)};
    for(int i=1;i<=n;i++){
        double l=double(i-1)/n,h=double(i)/n;
        kit.loft(road,cap,frame(l,0,walk(l)-.191,half,.191),frame(h,0,walk(h)-.191,half,.191));
        if(i==1)l+=inset[0]/c.length;
        if(i==n)h-=inset[1]/c.length;
        for(int hand:{-1,1}){
            double x=hand*(half-.19);
            kit.loft(road,rib,frame(l,x,arc(l),.212,.27),frame(h,x,arc(h),.212,.27));
            if(!level)continue;
            kit.loft(road,rail,frame(l,x,walk(l)+1.04,.098,.064),frame(h,x,walk(h)+1.04,.098,.064));
            if(i%2==1){
                double dx=hand*(half-.31);
                kit.loft(road,works?cool:warm,frame(l,dx,walk(l)+.984,.07,.040),frame(h,dx,walk(h)+.984,.07,.040));
            }
            if(i<n){
                double top=std::max(arc(h),walk(h)+1.05);
                double y=walk(h)-.22;
                box(road,rail,x,.5*(top+y),h*c.length,.125,top-y,.18);
            }
            if(level>1){
                int pick=std::max(2,int(std::ceil((h-l)*c.length/2.39)));
                for(int k=1;k<pick;k++){
                    double t=double(k)/pick;
                    double surface=walk(l)*(1.-t)+walk(h)*t;
                    box(road,rail,x,surface+.465,(l*(1.-t)+h*t)*c.length,.072,1.12,.072);
                }
            }
        }
    }
    for(int j:{0,1}){
        double z=j*c.length;
        box(road,basalt,0,.5*(.185-grade),z,2.*half+.42,grade-.215,inset[j]>0.?2.62:2.18);
        Point base=j?c.b:c.a;
        Point r=c.arrival[j]-base;
        double span=r.length();
        if(span>1.){
            auto approach=world.shift({base.x,grade,base.z}).yaw(std::atan2(r.x,r.z));
            double width=half-.32;
            box(approach,cap,0,-.127,.5*span,2.*width,.456,span+1.36);
            if(level&&span>5.9){
                for(int sign:{-1,1}){
                    double x=sign*(width-.11);
                    box(approach,rail,x,1.08,.5*span,.116,.14,span-4.9);
                    int n=std::max(1,int(std::ceil((span-5.)/2.65)));
                    for(int i=0;i<=n;i++)box(approach,rail,x,.54,2.5+(span-5.)*i/n,.088,1.1,.105);
                }
            }
        }
        const double station=z+(j?-1.:1.)*inset[j];
        const double offset=walk(inset[j]/c.length)-walk(0.);
        for(int hand:{-1,1}){
            double x=hand*(half-.19);
            box(road,rail,x,.42+offset,station,.39,1.43,.43);
            if(level)box(road,bronze,x,1.16+offset,station,.53,.098,.53);
        }
    }
}
