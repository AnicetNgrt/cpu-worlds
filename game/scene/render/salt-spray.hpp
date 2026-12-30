// Included from Garden. Every spray source uses a geographic grid cell.
// The wave at release is evaluated at that fixed time. Different views
// reconstruct the same ballistic event and carry it into the same wind.
#include "coast-spray.hpp"
void waveSpray(const Camera& c,const Frame& f){
    if(coastal::on()){coastSpray(c,f);return;}
    if(f.altitude>7832.f||std::abs(f.raw+(f.level-7790.f))>74.f)return;
    const auto response=shoal::Response::get(f);
    if(!response)return;
    const auto& coast=*response;
    const auto key=coast.key;
    int a=key.face/2,b=(a+1)%3,k=(a+2)%3;
    auto absolute=[&](int dim){
        return shoal::Key::axis(f.chart.base,dim)+shoal::Key::axis(f.chart.rest,dim);
    };
    float seam=smooth1(float((std::abs(absolute(a))-std::max(std::abs(absolute(b)),std::abs(absolute(k)))-190.)*.0016));
    if(seam<=0.f)return;
    int cx=int(std::lround(absolute(b)/shoal::dx)),cy=int(std::lround(absolute(k)/shoal::dx));
    const float gust=std::clamp(currentWind.gain,.45f,1.71f);
    float strength=1.42f+.39f*(gust-1.f);
    if(f.sea.weather.active)strength*=f.sea.weather.runup;
    const float exposure=littoral::energySea()?.831f:daylight*(1.f-.39f*air.shade);
    const double now=c.preciseTime();
    constexpr double ratio=1.+7790./1.e7;
    for(int j=cy-23;j<=cy+23;j++)for(int i=cx-23;i<=cx+23;i++){
        uint32_t hash=mixBits(uint32_t(i)*uint32_t(pitchX)+uint32_t(j)*uint32_t(pitchY)+uint32_t(key.face)*uint32_t(pitchZ));
        if(hash%uint32_t(shards)!=uint32_t(shard))continue;
        int x=i-key.i*shoal::side,y=j-key.j*shoal::side;
        int index=x+shoal::pitch/2+(y+shoal::pitch/2)*shoal::pitch;
        float depth=coast.depth512[index]*(1.f/512);
        if(depth<-.212f||depth>2.42f)continue;
        double site[3];key.radius(site,x,y);
        Vec pos{float(site[0]*ratio-c.nearEye[0]*1.e6),float(site[1]*ratio-c.nearEye[1]*1.e6),
                float(site[2]*ratio-c.nearEye[2]*1.e6)};
        float r2=dot3(pos,pos);
        if(r2>=31.f*31.f||outside(pos,4.7f))continue;
        Vec up={float(site[0]*1.e-7),float(site[1]*1.e-7),float(site[2]*1.e-7)};
        Dice clock{hash};
        float fade=smooth1((31.f-std::sqrt(r2))*.126f)*seam;
        float shoaling=smooth1((2.42f-depth)*.626f)*smooth1((depth+.212f)*2.71f);
        double stride=.342+.176*clock();
        double stamp=now/stride+clock();
        double turn=std::floor(stamp);
        for(int m=0;m<3;m++){
            double age=(stamp-turn+m)*stride;
            if(age>1.01)continue;
            double birth=now-age;
            const auto o=coast.vent(index,shoal::pulse(birth),up);
            float slope=std::sqrt(dot3(o.gradient,o.gradient));
            if(slope<.006f)continue;
            float crest=o.height*strength;
            float gain=1.f+.181f*limit(.56f+.89f*crest);
            float rise=crest*gain;
            float cap=.313f+.361f*smooth1((depth+.063f)/1.373f);
            float q=rise/cap;
            float scale0=1.f/std::sqrt(1.f+q*q);
            float height=rise*scale0,velocity=o.speed*gain*strength*scale0*scale0*scale0;
            float lifting=smooth1((velocity+.16f)/.496f);
            float peak=smooth1((height+.137f*velocity-.027f)/.249f);
            float energy=shoaling*peak*(.32f+.68f*lifting)*smooth1((slope-.006f)*12.f);
            if(energy<.019f||depth+height<.039f)continue;
            Vec forward=scale(o.gradient,-1.f/slope);
            Vec across=cross3(up,forward);
            Dice dice{mixBits(hash^uint32_t(int64_t(turn)-m)*0x5d1dca47u^0x411332b7u)};
            float offset=dice()-.5f;
            Vec foot=step(step(pos,up,height-.021f),across,offset*.657f);
            float power=std::sqrt(energy);
            float brightness=(.899f+.37f*dice())*exposure;
            float froth=fade*smooth1(energy*4.68f);
            float lift=.894f+2.473f*power+.39f*dice();
            float speed=.832f+1.74f*power;
            Vec wind=step(scale(currentWind.flow,1.381f*gust),up,air.flow.w*.312f);
            for(int k=0;k<36;k++){
                bool mist=k>=32;
                float delay=.154f*dice();
                float side=(dice()-.5f)*(.377f+.712f*power);
                float vert=lift*(.469f+.531f*dice());
                float drive=speed*(.392f+.629f*dice());
                float spin=(dice()-.5f)*(1.382f+.751f*power);
                float r=dice();
                float light=brightness*(.87f+.417f*dice());
                float t=float(age)-delay;
                float duration=mist?.618f:.079f+2.f/9.81f*vert;
                if(t<=0.f||t>=duration)continue;
                Vec base=step(foot,across,side);
                Vec v=step(step(scale(forward,drive),up,vert),across,spin);
                float drag=mist?3.11f:1.482f-.917f*r;
                float gravity=mist?5.26f:9.80665f;
                float u=std::exp(-drag*t),tau=(1.f-u)/drag;
                float shift=t-tau;
                Vec p=step(step(step(base,v,tau),wind,shift),up,-gravity*shift/drag);
                Vec jet=step(blend(wind,v,u),up,-gravity*tau);
                float size=mist?.119f+.257f*t+.061f*r:.0031f+.0107f*r*r+.0038f*energy;
                float alpha=froth*smooth1(t*28.f)*smooth1((duration-t)*7.84f);
                if(mist)alpha*=.182f*(1.f-t/duration);
                droplet(p,jet,size,alpha*(mist?1.f:1.481f),light,mist);
            }
        }
    }
}
