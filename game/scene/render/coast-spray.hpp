// Included in Garden before waveSpray. Spray of the breaking waves of coast-train.hpp: thrown up where and when a crest really tips over, looked for in the
// picture and not around the player. A burst is about 1.4 m high: as long as that is more than a pixel it is drawn, from the beach or from orbit through a
// telescope. Its drops, once smaller than a third of a pixel, hand their light over to the burst's mist, so it does not vanish with distance.
void coastSpray(const Camera& c,const Frame& f){
    if(f.id!=0||!f.sea.weather.active)return;
    using namespace coastal;constexpr double burst=1.4,ratio=1.+7790./1.e7;constexpr int lanes=sizeof(F)/4;
    const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6},range=focal*burst/.8;
    const double r2=eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2],sea=1.e7+7790.;
    auto keyOf=[&](const double* v){const double s=1.e7/std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]),q[3]={v[0]*s,v[1]*s,v[2]*s};
        int a=std::fabs(q[1])>std::fabs(q[0])?1:0;if(std::fabs(q[2])>std::fabs(q[a]))a=2;return Key{a*2+(q[a]<0.),0,int(std::floor(q[(a+1)%3]/(core*cell[0]))),int(std::floor(q[(a+2)%3]/(core*cell[0])))};};
    std::vector<Key> list;list.push_back(keyOf(eye));
    {const double b=eye[0]*view.forward.x+eye[1]*view.forward.y+eye[2]*view.forward.z,q=b*b-(r2-sea*sea);if(q>0.){const double t=-b-std::sqrt(q);if(t>0.&&t<range*1.2){const double g[3]={eye[0]+t*view.forward.x,eye[1]+t*view.forward.y,eye[2]+t*view.forward.z};const Key k=keyOf(g);if(!(k==list[0]))list.push_back(k);}}}
    const float gust=std::clamp(currentWind.gain,.45f,1.71f),exposure=littoral::energySea()?.831f:daylight*(1.f-.39f*air.shade);const double now=c.preciseTime();
    struct Source {Vec pos,up,ref;uint32_t hash;double turn;float age,near;};
    alignas(64) float a_[8][lanes];Source hold[lanes];int count=0,bursts=0;
    auto flush=[&]{if(!count)return;for(int q=count;q<lanes;++q){for(auto& w:a_)w[q]=w[0];}
        auto lane=[&](int k){F w;std::memcpy(&w.v,a_[k],sizeof(F));return w;};
        const V n(lane(3),lane(4),lane(5));const auto w=littoral::coastWave(f,V(0)-n,n,V(lane(0),lane(1),lane(2)),F(.1f),F(1.f),F(-1.f),lane(6));
        for(int q=0;q<count;++q){const float power=w.fresh.v[q];if(power<.05f)continue;++bursts;const Source& s=hold[q];
            const float tall=w.tall.v[q],dist=std::sqrt(dot3(s.pos,s.pos)),drops=screen::share(focal*.008/dist,.18,.42),whole=screen::share(focal*burst/dist,.8,2.2);
            const Vec forward{w.toward.x.v[q],w.toward.y.v[q],w.toward.z.v[q]},across=cross3(s.up,forward);Dice dice{mixBits(s.hash^uint32_t(int64_t(s.turn))*0x5d1dca47u^0x411332b7u)};
            const Vec foot=step(s.pos,s.up,.62f*w.height.v[q]+.3f*tall);const float light0=(.899f+.37f*dice())*exposure,lift=.8f+2.7f*std::sqrt(power*std::min(tall,2.2f)),speed=1.1f+2.1f*std::sqrt(tall);
            const Vec wind=step(scale(currentWind.flow,1.381f*gust),s.up,air.flow.w*.312f);
            for(int k=0;k<36;++k){const bool mist=k>=30;const float delay=.21f*dice(),side=(dice()-.5f)*(1.6f+1.4f*tall),vert=lift*(.42f+.58f*dice()),drive=speed*(.45f+.65f*dice()),spin=(dice()-.5f)*1.7f,r=dice(),light=light0*(.87f+.417f*dice());
                if(!mist&&drops<=0.f)continue;
                const float t=s.age-delay,duration=mist?1.05f:.079f+2.f/9.81f*vert;if(t<=0.f||t>=duration)continue;
                const Vec base=step(foot,across,side),v=step(step(scale(forward,drive),s.up,vert),across,spin);const float drag=mist?3.11f:1.482f-.917f*r,gravity=mist?5.26f:9.80665f,u=std::exp(-drag*t),tau=(1.f-u)/drag,shift=t-tau;
                const Vec p=step(step(step(base,v,tau),wind,shift),s.up,-gravity*shift/drag),jet=step(blend(wind,v,u),s.up,-gravity*tau);
                const float size=mist?.19f+.42f*t+.09f*r:.0031f+.0107f*r*r+.0038f*power;
                float alpha=whole*std::min(1.f,1.6f*power)*smooth1(t*28.f)*smooth1((duration-t)*7.84f);
                if(mist)alpha*=(.17f+.05f*(1.f-drops))*(1.f-t/duration);else alpha*=drops;
                droplet(p,jet,size,alpha*(mist?1.f:1.481f),light,mist);}
        }
        count=0;};
    std::vector<Key> seen;
    for(size_t at=0;at<list.size()&&at<96;++at){const Key k=list[at];double mid[3];place(mid,k,(k.i+.5)*core,(k.j+.5)*core);
        const Vec m{float(mid[0]*ratio-eye[0]),float(mid[1]*ratio-eye[1]),float(mid[2]*ratio-eye[2])},mu{float(mid[0]*1.e-7),float(mid[1]*1.e-7),float(mid[2]*1.e-7)};const float away=std::sqrt(dot3(m,m));constexpr float half=1240.f;
        if(at&&(away>range+half||outside(m,half)||(away>4.f*half&&dot3(m,mu)>.02f*away)))continue;
        for(int e=0;e<4;++e){const Key q{k.face,0,k.i+(e==0)-(e==1),k.j+(e==2)-(e==3)};bool known=false;for(const auto& o:list)known|=o==q;if(!known)list.push_back(q);}
        if(!(away>range+half||outside(m,half)))seen.push_back(k);
    }
    // Which tiles are needed does not depend on what is in them. So all threads make them side by side; every part begins with another one.
    if(crew&&seen.size()>1)crew->run(seen.size(),[&](size_t i){(void)coastal::tiles().get(seen[(i+seen.size()*size_t(shard)/size_t(shards))%seen.size()]);});
    for(const Key& k:seen){
        const auto tile=coastal::tiles().get(k);if(!tile->shore)continue;
        for(int y=0;y<core;++y)for(int x=0;x<core;++x){const int index=(y+hem)*extent+x+hem;const float deep_=tile->data[deep][index],T=tile->data[windsea][index];if(deep_<-.6f||deep_>4.2f||T>16.f)continue;
            for(int sub=0;sub<4;++sub){const uint32_t hash=mixBits(uint32_t((k.i*core+x)*4+sub)*0x9E3779B1u^uint32_t(k.j*core+y)*0x85EBCA77u^uint32_t(k.face)*0xC2B2AE3Du);
                if(hash%uint32_t(shards)!=uint32_t(shard))continue;
                Dice dice{hash};double site[3];const double down=k.j*core+y+(sub>>1)*.5+.5*dice(),over=k.i*core+x+(sub&1)*.5+.5*dice();place(site,k,over,down);
                Source s;s.pos={float(site[0]*ratio-eye[0]),float(site[1]*ratio-eye[1]),float(site[2]*ratio-eye[2])};const float dist=std::sqrt(dot3(s.pos,s.pos));if(dist>=range||outside(s.pos,4.7f))continue;
                s.up={float(site[0]*1.e-7),float(site[1]*1.e-7),float(site[2]*1.e-7)};s.hash=hash;const double stride=.55+.25*dice(),stamp=now/stride+dice(),turn=std::floor(stamp);
                for(int m2=0;m2<2;++m2){s.age=float((stamp-turn+m2)*stride);if(s.age>1.3f)continue;s.turn=turn-m2;
                    const float v[8]={float(site[0]-f.crust.xyz[0]),float(site[1]-f.crust.xyz[1]),float(site[2]-f.crust.xyz[2]),s.up.x,s.up.y,s.up.z,s.age,0.f};for(int q=0;q<8;++q)a_[q][count]=v[q];hold[count]=s;if(++count==lanes)flush();}
                if(bursts>6000){flush();return;}
            }}
        flush();}
}
