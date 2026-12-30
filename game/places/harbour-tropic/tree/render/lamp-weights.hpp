// What a stored lamp really gives, for farglow.hpp: most lamps of a town hang in rooms, under hoods or behind walls. Included in civ-city.cpp behind sea-dots.hpp, whose rays it uses.
// Every lamp body of every stored part is asked in up to 48 of the places where it hangs, inside the repeated part around it (a quarter, a tower).
#pragma once
struct LampWeights {
    NearLamps near_;
    struct Spot {P at;double r;};struct Lamp6 {std::vector<Spot> spot;double seen=0;int in=-1;std::vector<int> of;float give[6]={0,0,0,0,0,0};};
    std::unordered_map<uint64_t,Lamp6> all;
    static uint64_t name(int part,int k){return uint64_t(unsigned(part))<<32|unsigned(k);}
    static double disc(const Solid& s){return s.kind==Oval?std::pow((std::pow(s.h.x*s.h.y,1.6)+std::pow(s.h.x*s.h.z,1.6)+std::pow(s.h.y*s.h.z,1.6))/3,1/1.6)*M_PI:2*(s.h.x*s.h.y+s.h.x*s.h.z+s.h.y*s.h.z);}      // a quarter of its surface: the disc it shows on the mean
    void gather(const Place& p,int top,int which,P at,P u,P v,P w,int deep=0){
        const Part& q=p.kit.lib.f.part[size_t(which)];const double k=std::cbrt(u.size()*v.size()*w.size());
        static const bool rooms_=number("PERI_CIV_ROOMLIGHT",1)!=0;for(size_t i=0;i<q.solid.size();++i){const Solid& s=q.solid[i];if(rooms_&&(s.mat==Pane||s.mat==Shopfront||s.mat==Workpane)&&4*s.h.x*s.h.y*s.h.z/std::min({s.h.x,s.h.y,s.h.z})*k*k>.7){const double thin_=std::min({s.h.x,s.h.y,s.h.z}),wide_=4*s.h.x*s.h.y*s.h.z/thin_*k*k;const P o_=thin_==s.h.z?s.w:thin_==s.h.x?s.u:s.v,n_=(u*o_.x+v*o_.y+w*o_.z).unit(),c_=at+u*s.c.x+v*s.c.y+w*s.c.z;near_.set[size_t(top)].pane.push_back({float(c_.x),float(c_.y),float(c_.z),float(n_.x),float(n_.y),float(n_.z),float(wide_)});continue;}if(s.mat!=Lamp||std::max({s.h.x,s.h.y,s.h.z})>Place::smallLamp)continue;const double a=s.h.x*k,b=s.h.y*k,c=s.h.z*k;Lamp6& l=all[name(which,int(i))];const Spot e{at+u*s.c.x+v*s.c.y+w*s.c.z,s.kind==Oval?std::max({a,b,c}):std::sqrt(a*a+b*b+c*c)};
            if(s.s[6]==1)near_.awake[size_t(top)]=1;near_.set[size_t(top)].lamp.push_back({float(e.at.x),float(e.at.y),float(e.at.z),float(e.r),float(disc(s)*k*k),Place::useOf(s)});
            {const double big=std::max({a,b,c}),mid=a+b+c-big-std::min({a,b,c});if(big>3*mid){const P o_=big==a?s.u:big==b?s.v:s.w;const P d_=(u*o_.x+v*o_.y+w*o_.z).unit()*big;NearLamps::One& n_=near_.set[size_t(top)].lamp.back();n_.ax=float(d_.x);n_.ay=float(d_.y);n_.az=float(d_.z);n_.thin=float(mid);}
              else if(s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){const P d_=(u*s.v.x+v*s.v.y+w*s.v.z).unit();NearLamps::One& n_=near_.set[size_t(top)].lamp.back();n_.ax=float(d_.x);n_.ay=float(d_.y);n_.az=float(d_.z);n_.thin=-1;}}      // under a hood (Houses2::hood); ax ay az: its axis, up
            ++l.seen;if(l.spot.size()<48){l.spot.push_back(e);l.of.push_back(top);}else{const size_t j=size_t(skin::rnd(int(l.seen),int(i),45)*l.seen);if(j<48){l.spot[j]=e;l.of[j]=top;}}}      // an even choice of all places
        if(deep<12)for(const Copy& c:q.copy)if(p.lit[size_t(c.part)]){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};gather(p,top,c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    explicit LampWeights(const Place& p){
        const auto began=std::chrono::steady_clock::now();const Forest& f=p.kit.lib.f;std::vector<int> open{p.root},tops;std::vector<char> known(f.part.size(),0);
        while(!open.empty()){const int k=open.back();open.pop_back();if(known[size_t(k)])continue;known[size_t(k)]=1;if(k!=p.root&&f.part[size_t(k)].copy.size()<=10000){tops.push_back(k);continue;}for(const Copy& c:f.part[size_t(k)].copy)if(p.lit[size_t(c.part)])open.push_back(c.part);}
        near_.set.resize(f.part.size());near_.awake.assign(f.part.size(),0);for(int t:tops)gather(p,t,t,{0,0,0},{1,0,0},{0,1,0},{0,0,1});
        std::vector<std::pair<uint64_t,Lamp6*>> list;for(auto& [n,l]:all)list.push_back({n,&l});std::sort(list.begin(),list.end(),[](const auto& a,const auto& b){return a.first<b.first;});std::atomic<size_t> next{0};std::atomic<long long> rays{0};
        const auto work=[&]{for(size_t i;(i=next++)<list.size();){Lamp6& l=*list[i].second;double sum[6]={0,0,0,0,0,0};long long asked=0;
            for(size_t j=0;j<l.spot.size();++j){const Spot& o=l.spot[j];const int in=l.of[j];const Box3& b=f.part[size_t(in)].box;const double out=(b.hi-b.lo).size()+10;
                for(int band=0;band<3;++band)for(int r=0;r<3;++r){const P e=SeaDots::way(band==2?0:(band?6:2)+int(j+size_t(r))%4),a=(std::abs(e.y)<.9?P{0,1,0}:P{1,0,0}).cross(e).unit(),c=e.cross(a);const double q=o.r*std::sqrt((r+.5)/3),w=2.39996*r+double(j)*1.7;const P to=o.at+a*(q*std::cos(w))+c*(q*std::sin(w));      // onto the body first, then on to the open
                    Found h;h.t=o.r*2.06;++asked;if(!f.trace(in,to+e*(o.r*1.02),e*-1.,0,h)||h.mat!=Lamp)continue;Found g;g.t=out;++asked;if(!f.trace(in,to+e*(o.r*1.03-h.t),e,0,g,true))sum[band]+=1/3.;}
                constexpr int throws=6;for(int r=0;r<throws;++r){const double y=1-2*(r+.5)/throws,s=std::sqrt(1-y*y),w=2.39996323*r+double(j)*1.31;const P e{s*std::cos(w),y,s*std::sin(w)},from=o.at+e*(o.r*1.02);Found h;h.t=o.r*1.1;++asked;if(!f.trace(in,from,e*-1.,0,h)||h.mat!=Lamp)continue;
                    const P on=from-e*(h.t-.01*o.r);Found g;g.t=60;++asked;if(!f.trace(in,on,e,0,g)||g.mat==Lamp||g.mat==Pane||g.mat==Shopfront||g.mat==Workpane)continue;P n=g.n;if(n.dot(e)>0)n=n*-1.;const P c=sea::ours(g.mat)?P(sea::look(g.mat,g.local,g.ln.unit(),.3,g.owner,false).s.colour):civ::surface(g.mat,g.local,g.ln.unit(),.3,g.key,weather).colour;const double white=.2126*c.x+.7152*c.y+.0722*c.z;const P at=on+e*g.t+n*.02;
                    for(int band=0;band<3;++band){const P d=SeaDots::way(band==2?0:(band?6:2)+int(j+size_t(r))%4);const double k=n.dot(d);if(k<=0)continue;Found z;z.t=out;++asked;if(!f.trace(in,at,d,0,z,true))sum[3+band]+=4*white*k/throws;}}}
            // seen: rays onto the ball round it, of which a thin body fills little; thrown: from the body itself
            const Solid& s=f.part[size_t(list[i].first>>32)].solid[size_t(list[i].first&0xffffffffu)];const double r=s.kind==Oval?std::max({s.h.x,s.h.y,s.h.z}):s.h.size();for(int q=0;q<6;++q)l.give[q]=float((q<3?M_PI*r*r*1.0201:disc(s))*sum[q]/std::max<size_t>(1,l.spot.size()));std::vector<Spot>().swap(l.spot);std::vector<int>().swap(l.of);rays+=asked;}};
        std::vector<std::thread> team;for(unsigned i=0;i<std::clamp(std::thread::hardware_concurrency(),1u,4u);++i)team.emplace_back(work);for(auto& t:team)t.join();near_.close();{size_t n=0,parts=0,most=0;for(const auto& s:near_.set)if(!s.lamp.empty()){n+=s.lamp.size();++parts;most=std::max(most,s.lamp.size());}std::fprintf(stderr,"PERI_CIV: lamps per piece of town: %zu in %zu pieces, at most %zu in one; %.1f MB\n",n,parts,most,near_.bytes()/1e6);}
        std::fprintf(glowLog(),"PERI_CIV_FARGLOW: %zu stored lamps weighed with %lld rays in %.2f s\n",list.size(),rays.load(),std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count());
    }
    void of(int part,int k,double (&to)[6])const{const auto l=all.find(name(part,k));if(l!=all.end())for(int i=0;i<6;++i)to[i]=l->second.give[i];}
};
