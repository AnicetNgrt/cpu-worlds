// Small lamps of a place made of repeated quarters, on top of a70b2d80e634ea75e's points-edit.py (PERI_CIV_POINTS=1). Included in civ-city.cpp behind seenShare.
// Every stored part keeps its lamps once, with a tree; above it stands a tree over the copies. A node smaller than one pixel is one point with the summed light of all its lamps.
// The sum depends on the direction: per lamp ten directions with rays through its own part (hoods, walls, roofs). Other copies and the land are asked with rays from the eye, once per picture.
#pragma once
struct SeaDots {
    static constexpr int ways=10;
    static P way(int i){if(i==0)return {0,1,0};if(i==1)return {0,-1,0};const double a=M_PI/2*((i-2)%4)+(i<6?0:M_PI/4),h=i<6?0:std::sqrt(.5);return {std::cos(a)*(i<6?1:h),h,std::sin(a)*(i<6?1:h)};}
    // Light towards d from the ten stored directions
    static double towards(const float (&power)[ways],P d){
        const double high=std::asin(std::clamp(d.y/std::max(1e-12,d.size()),-1.,1.))/(M_PI/4),turn=std::atan2(d.z,d.x)/(M_PI/2);
        const auto ring=[&](int from,double shift){double q=turn-shift;q-=4*std::floor(q/4);const int i=int(q)%4;const double f=q-std::floor(q);return power[from+i]*(1-f)+power[from+(i+1)%4]*f;};
        if(high>=1){const double k=std::min(1.,high-1);return power[0]*k+ring(6,.5)*(1-k);}if(high>=0)return ring(6,.5)*high+ring(2,0)*(1-high);const double k=std::min(1.,-high/2);return power[1]*k+ring(2,0)*(1-k);
    }
    struct One {P at;float r,wide,share[ways];bool large;float back[ways]{};};               // r: a ball round the glowing body, wide: its longest half axis, share: how much of the ball's disc glows towards that direction
    struct Twig {P mid;double r;float power[ways];float colour[3];int a,b,left,right;float back[ways]{};};      // power: cd/250 through the disc, colour: its mean colour, luminance 1
    struct Kind {std::vector<One> one;std::vector<Twig> twig;};
    std::unordered_map<int,Kind> kind;std::vector<Copy> copy;std::vector<Twig> top;std::vector<int> order;P mean[2];double lamps=0;bool ready=false;

    static P spin(const Copy& c,P e){return c.u*(e.x*c.sx)+c.v*(e.y*c.sy)+c.w*(e.z*c.sz);}
    static P back(const Copy& c,P d){return P{d.dot(c.u),d.dot(c.v),d.dot(c.w)};}      // a direction into the copy's own axes
    void gather(const Place& p,int which,P at,P u,P v,P w,std::vector<One>& out,int deep=0)const{
        const Part& q=p.kit.lib.f.part[size_t(which)];const double k=std::cbrt(u.size()*v.size()*w.size());
        for(const Solid& s:q.solid)if(s.mat==Lamp){const double a=s.h.x*k,b=s.h.y*k,c=s.h.z*k;const double wide=std::max({s.h.x,s.h.y,s.h.z});out.push_back({at+u*s.c.x+v*s.c.y+w*s.c.z,float(s.kind==Oval?std::max({a,b,c}):std::sqrt(a*a+b*b+c*c)),float(wide*k),{},wide>.13});}
        if(deep<12)for(const Copy& c:q.copy)if(p.lit[size_t(c.part)]){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};gather(p,c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),out,deep+1);}
    }
    template<class Add>static int split(std::vector<int>& ids,int a,int b,std::vector<Twig>& all,const std::function<P(int)>& place,const Add& leaf){
        const int at=int(all.size());all.push_back({});if(b-a==1){Twig t=leaf(ids[size_t(a)]);t.a=a;t.b=b;t.left=t.right=-1;all[size_t(at)]=t;return at;}
        P lo=place(ids[size_t(a)]),hi=lo;for(int i=a;i<b;++i){const P q=place(ids[size_t(i)]);lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}
        const P size=hi-lo;const int m=(a+b)/2,axis=size.x>=size.y&&size.x>=size.z?0:size.y>=size.z?1:2;const auto of=[&](int i){const P q=place(i);return axis==0?q.x:axis==1?q.y:q.z;};
        std::nth_element(ids.begin()+a,ids.begin()+m,ids.begin()+b,[&](int i,int j){const double x=of(i),y=of(j);return x<y||(x==y&&i<j);});
        const int l=split(ids,a,m,all,place,leaf),r=split(ids,m,b,all,place,leaf);const Twig &x=all[size_t(l)],&y=all[size_t(r)];Twig t{};double wx=1e-12,wy=1e-12;for(int i=0;i<ways;++i){t.power[i]=x.power[i]+y.power[i];t.back[i]=x.back[i]+y.back[i];wx+=x.power[i];wy+=y.power[i];}
        t.mid=(x.mid*wx+y.mid*wy)*(1/(wx+wy));t.r=std::max((x.mid-t.mid).size()+x.r,(y.mid-t.mid).size()+y.r);for(int i=0;i<3;++i)t.colour[i]=float((x.colour[i]*wx+y.colour[i]*wy)/(wx+wy));t.a=a;t.b=b;t.left=l;t.right=r;all[size_t(at)]=t;return at;
    }
    void make(const Place& p){
        const auto began=std::chrono::steady_clock::now();const auto& part=p.kit.lib.f.part;
        for(int k=0;k<2;++k){P sum{0,0,0};uint64_t s=99;for(int i=0;i<4096;++i){const auto next=[&]{s^=s<<13;s^=s>>7;s^=s<<17;return double(s>>11)/9007199254740992.*2e5-1e5;};const double x=next(),y=next(),z=next();sum=sum+p.tint({x,y,z},k?.3:.05);}mean[k]=sum*(1./4096);}
        // Down to the part whose copies are the quarters; what glows beside them stands as a copy of its own
        std::vector<std::pair<int,Copy>> open{{p.root,Copy{}}};open[0].second.part=p.root;open[0].second.u={1,0,0};open[0].second.v={0,1,0};open[0].second.w={0,0,1};open[0].second.at={0,0,0};open[0].second.sx=open[0].second.sy=open[0].second.sz=1;int own=0;
        while(!open.empty()){const auto [which,me]=open.back();open.pop_back();const Part& q=part[size_t(which)];const bool great=which==p.root||q.copy.size()>10000;if(!great){copy.push_back(me);continue;}for(const Solid& s:q.solid)own+=s.mat==Lamp;
            for(const Copy& c:q.copy)if(p.lit[size_t(c.part)]){Copy n=c;n.at=me.at+spin(me,c.at);n.u=me.u*c.u.x+me.v*c.u.y+me.w*c.u.z;n.v=me.u*c.v.x+me.v*c.v.y+me.w*c.v.z;n.w=me.u*c.w.x+me.v*c.w.y+me.w*c.w.z;n.sx=c.sx*me.sx;n.sy=c.sy*me.sy;n.sz=c.sz*me.sz;open.push_back({c.part,n});}}
        std::vector<int> names;for(const Copy& c:copy)if(!kind.count(c.part)){kind[c.part];names.push_back(c.part);}
        std::vector<Kind*> to;for(int n:names)to.push_back(&kind[n]);std::atomic<size_t> next{0};std::atomic<long long> rays{0};
        const auto work=[&]{for(size_t i;(i=next++)<names.size();){Kind& k=*to[i];gather(p,names[i],{0,0,0},{1,0,0},{0,1,0},{0,0,1},k.one);if(k.one.empty())continue;const Box3& b=part[size_t(names[i])].box;const double out=(b.hi-b.lo).size()+10;
                const int n=int(k.one.size());for(int j=0;j<n;++j){One& o=k.one[size_t(j)];for(int d=0;d<ways;++d){const P e=way(d),a=(std::abs(e.y)<.9?P{0,1,0}:P{1,0,0}).cross(e).unit(),c=e.cross(a);constexpr int most=5;int hit=0;
                        for(int r=0;r<most;++r){const double q=o.r*std::sqrt((r+.5)/most),w=2.39996*r+j*1.7+d;const P to_=o.at+a*(q*std::cos(w))+c*(q*std::sin(w));Found h;h.t=o.r*1.1;      // from the body outwards is cheaper than from far away: first onto the body, then on to the open
                            if(!p.kit.lib.f.trace(names[i],to_+e*(o.r*1.02),e*-1.,0,h)||h.mat!=Lamp)continue;Found f;f.t=out;if(!p.kit.lib.f.trace(names[i],to_+e*(o.r*1.02),e,.0,f,true))++hit;}rays+=most;o.share[d]=float(hit)/most;}
                    // What it throws on the walls and the ground of its own part, and what they send on: `throws` rays evenly round, from every hit one ray towards each of the ten directions. back: in units of the disc's own light
                    constexpr int throws=12;for(int r=0;r<throws;++r){const double y=1-2*(r+.5)/throws,s=std::sqrt(1-y*y),w=2.39996323*r+j*1.31;const P e{s*std::cos(w),y,s*std::sin(w)},from=o.at+e*(o.r*1.02);Found h;h.t=o.r*1.1;if(!p.kit.lib.f.trace(names[i],from,e*-1.,0,h)||h.mat!=Lamp)continue;
                        Found f;f.t=60;++rays;if(!p.kit.lib.f.trace(names[i],from,e,0,f)||f.mat==Lamp||f.mat==Pane||f.mat==Shopfront||f.mat==Workpane)continue;P n=f.n;if(n.dot(e)>0)n=n*-1.;const P c=sea::ours(f.mat)?P(sea::look(f.mat,f.local,f.ln.unit(),.3,f.owner,false).s.colour):civ::surface(f.mat,f.local,f.ln.unit(),.3,f.key,weather).colour;const double white=.2126*c.x+.7152*c.y+.0722*c.z;const P at=from+e*f.t+n*.02;
                        for(int d=0;d<ways;++d){const double k=n.dot(way(d));if(k<=0)continue;Found g;g.t=out;++rays;if(!p.kit.lib.f.trace(names[i],at,way(d),0,g,true))o.back[d]+=float(4*white*k/throws);}}}
                std::vector<int> ids(k.one.size());for(int j=0;j<n;++j)ids[size_t(j)]=j;split(ids,0,n,k.twig,[&](int j){return k.one[size_t(j)].at;},[&](int j){const One& o=k.one[size_t(j)];Twig t{};t.mid=o.at;t.r=o.r;const P c=mean[o.large];const double y=.2126*c.x+.7152*c.y+.0722*c.z;for(int d=0;d<ways;++d){const double all=y*Place::shining*M_PI/250*M_PI*o.r*o.r*1.0201;t.power[d]=float(all*o.share[d]);t.back[d]=float(all*o.back[d]);}t.colour[0]=float(c.x/y);t.colour[1]=float(c.y/y);t.colour[2]=float(c.z/y);return t;});
                std::vector<One> sorted;for(int j:ids)sorted.push_back(k.one[size_t(j)]);k.one=std::move(sorted);}};
        std::vector<std::thread> team;for(unsigned i=0;i<std::clamp(std::thread::hardware_concurrency(),1u,8u);++i)team.emplace_back(work);for(auto& t:team)t.join();
        copy.erase(std::remove_if(copy.begin(),copy.end(),[&](const Copy& c){return kind[c.part].one.empty();}),copy.end());order.resize(copy.size());for(size_t i=0;i<order.size();++i)order[i]=int(i);
        if(!copy.empty())split(order,0,int(order.size()),top,[&](int i){return copy[size_t(i)].at;},[&](int i){const Copy& c=copy[size_t(i)];const Twig& o=kind[c.part].twig[0];const double s=std::max({c.sx,c.sy,c.sz}),s2=std::pow(c.sx*c.sy*c.sz,2/3.);Twig t=o;t.mid=c.at+spin(c,o.mid);t.r=o.r*s;for(int d=0;d<ways;++d){t.power[d]=float(towards(o.power,back(c,way(d)))*s2);t.back[d]=float(towards(o.back,back(c,way(d)))*s2);}return t;});
        if(!top.empty()&&std::getenv("SEA_LAMP_PROOF")){std::fprintf(stderr,"SEA WAYS");for(int d=0;d<ways;++d)std::fprintf(stderr," %.4g/%.4g",double(top[0].power[d]),double(top[0].back[d]));std::fprintf(stderr,"\n");}
        size_t stored=0,most=0;double bytes=0;for(const auto& [n,k]:kind){stored+=k.one.size();most=std::max(most,k.one.size());bytes+=double(k.one.size()*sizeof(One)+k.twig.size()*sizeof(Twig));(void)n;}for(const Copy& c:copy)lamps+=double(kind[c.part].one.size());bytes+=double(top.size()*sizeof(Twig)+copy.size()*(sizeof(Copy)+4));ready=true;
        std::fprintf(stderr,"SEA LAMPS: %.0f lamps in all, %zu stored in %zu parts, at most %zu in one; %zu copies with lamps, %d lamps outside of copies are NOT in it; %lld rays, %.1f MB, %.2f s\n",lamps,stored,kind.size(),most,copy.size(),own,rays.load(),bytes/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count());
        if(!top.empty()&&std::getenv("SEA_LAMP_PROOF")){const P test[4]={{0,1,0},P{.5,.7,.3}.unit(),P{-.8,.25,.6}.unit(),P{.2,.9,-.4}.unit()};for(const P& d:test){double single=0,thrown=0;for(const Copy& c:copy)for(const One& o:kind[c.part].one){const P m=mean[o.large],w=back(c,d);const double k=(.2126*m.x+.7152*m.y+.0722*m.z)*o.r*o.r*std::pow(c.sx*c.sy*c.sz,2/3.);single+=k*towards(o.share,w);thrown+=k*towards(o.back,w);}const double k=Place::shining*M_PI/250*M_PI*1.0201,a=towards(top[0].power,d),b=towards(top[0].back,d);
            std::fprintf(stderr,"SEA LAMPS: towards %.2f %.2f %.2f: bodies %.6g from the tree, %.6g lamp by lamp (%+.2f %%); thrown light %.6g and %.6g (%+.2f %%)\n",d.x,d.y,d.z,a,single*k,100*(a/(single*k)-1),b,thrown*k,100*(b/(thrown*k)-1));}}
    }
    static const SeaDots& of(const Place& p){static SeaDots q;static std::once_flag once;std::call_once(once,[&]{q.make(p);});return q;}

    // The points of one picture. a = -1: a whole node, a = -2: one lamp
    void list(const View& v,Dots& q)const{
        if(top.empty())return;const double hw=v.w*.5/v.scale,hh=v.h*.5/v.scale,nw=1/std::hypot(1,hw),nh=1/std::hypot(1,hh);
        const auto outside=[&](P e,double r){const double z=e.dot(v.ahead),x=std::abs(e.dot(v.right)),y=std::abs(e.dot(v.over)),more=r+.01*std::abs(z);return z<-r||(x-z*hw)*nw>more||(y-z*hh)*nh>more;};
        const auto joined=[&](double away,double r){return away>r&&r*v.scale<.5*(away-r);};
        const auto put=[&](P at,P light,double ball,int sort){const P e=at-v.eye;const double far=e.size(),z=e.dot(v.ahead);if(!(z>.05)||!(light.x+light.y+light.z>0))return;const double front=z/far,x=e.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-e.dot(v.over)/z*v.scale,reach=std::max(2.,.0031*v.scale/(front*front));
            if(x+reach<0||y+reach<0||x-reach>v.w||y-reach>v.h)return;q.dot.push_back({sort,sort+1,float(x),float(y),float(far),float(v.scale*v.scale/(front*front*front)),float(reach),e*(1/far),light*(1/(far*far)),float(ball)});};
        const auto pool=[&](P at){const double wide=8*v.scale/(at-v.eye).size(),k=std::clamp((2-wide)/1.2,0.,1.);return (at-Place::seaEye).size()<Place::seaLamps+400?0.:k*k*(3-2*k);};
        const auto sum=[&](const Twig& t,P towardsEye,double times,double thrown){const double k=(towards(t.power,towardsEye)+thrown*towards(t.back,towardsEye))*times;return P{t.colour[0]*k,t.colour[1]*k,t.colour[2]*k};};
        std::vector<int> open{0},in;
        while(!open.empty()){const Twig& t=top[size_t(open.back())];open.pop_back();const P e=t.mid-v.eye;const double away=e.size();if(outside(e,t.r))continue;
            if(joined(away,t.r)){put(t.mid,sum(t,e*(-1/away),1,pool(t.mid)),t.r,-1);continue;}if(t.left>=0){open.push_back(t.right);open.push_back(t.left);continue;}
            const Copy& c=copy[size_t(order[size_t(t.a)])];const Kind& k=kind.at(c.part);const double s=std::max({c.sx,c.sy,c.sz}),s2=std::pow(c.sx*c.sy*c.sz,2/3.);in.assign(1,0);
            while(!in.empty()){const Twig& g=k.twig[size_t(in.back())];in.pop_back();const P at=c.at+spin(c,g.mid),f=at-v.eye;const double far=f.size(),r=g.r*s;if(outside(f,r))continue;
                if(g.left>=0){if(joined(far,r))put(at,sum(g,back(c,f*(-1/far)),s2,pool(at)),r,-1);else{in.push_back(g.right);in.push_back(g.left);}continue;}
                const One& o=k.one[size_t(g.a)];const double R=o.r*s,z=f.dot(v.ahead);if(!(z>.05)||far<4*R)continue;const double share=1-bodyShare(o.wide*s,far,z/far/v.scale);if(share>0)put(at,v.at.tint(at,o.large?.3:.05)*(Place::shining*M_PI/250*M_PI*R*R*1.0201*share),R,-2);}}
    }
    // What of a point is hidden. One lamp: 24 rays onto its glowing body. A node: its own walls are in the sum already, so only what stands in front of its ball.
    static float seen(const View& v,const Dots::Dot& q){
        const P e=q.way*double(q.far),w=q.way,a=(std::abs(w.y)<.9?P{0,1,0}:P{1,0,0}).cross(w).unit(),c=w.cross(a);const bool one=q.a==-2;const int rays=one?24:8;int hit=0;
        for(int j=0;j<rays;++j){const double k=q.ball*(one?1.01:.8)*std::sqrt((j+.5)/rays),t=2.3999632297*j+q.x*.37+q.y*.61;const P to=e+a*(k*std::cos(t))+c*(k*std::sin(t));const double l=to.size();const P d=to*(1/l);Found h;h.t=one?l+q.ball:std::max(.03,l-q.ball*1.05);const bool met=v.at.kit.lib.f.trace(v.at.root,v.eye,d,.02,h,!one);
            if(one){if(!met||h.mat!=Lamp||(v.eye+d*h.t-(v.eye+e)).size()>q.ball*1.05+1e-2)continue;}else if(met)continue;
            FormHit form;if(!v.forms->empty()&&meet(v,v.eye,d,.02,h.t,1/v.scale,form))continue;++hit;}
        return float(hit)/rays;
    }
};
