#pragma once
// Streamers join two oppositely charged regions by competing for the
// electric potential drop. Every branch is in the body's frame and
// uses the same event time on every renderer.
    struct Leader {
        struct Link { D a,b; double radius,gain,phase; };
        std::vector<Link> links;
        D center{},apex{},sink{};
        double scale=0,power=0,size=0,progress=0;
        unsigned seed=0;
        static D direction(unsigned key){
            D d{random(key)-.5,random(key+8)-.5,random(key+12)-.5};
            return d.unit();
        }
        D grow(D a,D b,unsigned key,double width,double strength,int count,bool fork,double parent=0.){
            D pos=a;
            double span=beacons::magnitude(b-a);
            D trend=(b-a).unit();
            double core=.058*span;
            auto voltage=[&](D x){
                D u=x-a,v=x-b;
                return 1./std::sqrt(v.scalar(v)+core*core)-1./std::sqrt(u.scalar(u)+core*core);
            };
            for(int j=0;j<count;++j){
                unsigned h=key+unsigned(j)*0xb277a3cdu;
                D delta=b-pos;
                double length=beacons::magnitude(delta);
                D aim=delta.unit();
                double step=std::min(length,(.83+.57*random(h))*length/(count-j));
                double best=-1.e100,bias=voltage(pos);
                D next=b;
                if(j+1<count){
                    for(int i=0;i<5;++i){
                        unsigned s=h+unsigned(i)*0xd6e8feb9u;
                        D axis=(aim*.71+trend*.29+direction(s+7)*(.29+.94*random(s+61))).unit();
                        D q=pos+axis*step;
                        double drive=(voltage(q)-bias)*span;
                        double gain=drive*(.291+.72*random(s+1))+.183*random(s+2);
                        if(axis.scalar(aim)<.08)gain-=2.;
                        if(gain>best){best=gain;next=q;}
                    }
                }
                trend=(next-pos).unit();
                // Uneven conducting pockets form kinks below the main
                // step length and occasional subsidiary threads.
                D elbow=(pos+next)*.5+direction(h+38)*(step*.183);
                double phase=parent+double(j)/count*(fork?1.:.19);
                links.push_back({pos,elbow,width,strength,phase});
                links.push_back({elbow,next,width,strength,phase+.5/count});
                if(fork&&(j==7||j==13||j==19)){
                    D reach=(trend*.39+direction(h+171)).unit();
                    grow(pos,pos+reach*(span*(.111+.347*random(h+358))),
                         h+32,width*.61,strength*.483,7,false,phase);
                }
                pos=next;
            }
            return pos;
        }
        void solve(const Vent& v,const Jet& jet,const Charge& event,double now){
            if(event.luminous(now)<=0.)return;
            power=event.luminous(now);
            progress=(now-event.time)/event.duration;
            scale=jet.peak;
            seed=event.key;
            double phase=6.28318530718*random(seed+371);
            D side=jet.east*std::cos(phase)+jet.north*std::sin(phase);
            D tangent=jet.up.cross(side);
            double f=.169+.183*random(seed+29);
            Thermal high=jet.march(event.time,jet.life*f,seed+947);
            Thermal low=jet.march(event.time,jet.life*(.041+.071*random(seed+57)),seed+603);
            apex=high.center+side*(high.radius*.917);
            sink=low.center+(side*(1.73+1.57*random(seed+195))+tangent*(random(seed+41)-.5))*low.radius;
            if(random(seed+611)>.63)std::swap(apex,sink);
            center=(apex+sink)*.5;
            size=.081*scale;
            double width=scale*.000571;
            grow(apex,sink,seed+814,width,1.,27,true);
        }
    };
    void discharge(const Leader& flash,const Thermal* cloud,int packets,D base,double visible){
        if(flash.links.empty())return;
        ++layer;
        D radiance{.864,.893,1.653};
        double flux=flash.power*visible;
        // Nearby rock and ash see the same finite source, including
        // when all the conducting channels lie outside the viewport.
        sources.push_back({flash.seed^0xb52196e7u,base+flash.center,flash.size,radiance*(2.63*flux)});
        for(const auto& link:flash.links){
            D at=(link.a+link.b)*.5;
            D p=base+at;
            double distance=beacons::magnitude(p);
            double width=link.radius;
            double half=.5*beacons::magnitude(link.b-link.a);
            if(distance<.0001||half<.00001)continue;
            double advance=fade(float((flash.progress-.121*link.phase)*7.41));
            double limit=advance*fade(float(distance/(flash.scale*.093)));
            if(limit<=0.)continue;
            D axis=(link.b-link.a).unit();
            D direction=p*(-1./distance);
            double tau=0.;
            for(int j=0;j<packets;++j){
                SolarChord chord;
                chord.init(cloud[j],direction);
                tau+=chord.optical(at);
            }
            float strength=float(link.gain*flux*limit*std::exp(-.217*tau));
            if(strength<.000043f)continue;
            double pixel=2.*(distance+half)*view.tanHalf/view.h;
            double pad=half+22*width+2.7*pixel;
            add(p.single(),float(pad),strength,{.841f,.919f,1.326f},0.f,0.f,0.f,
                axis.single(),1.f,float(half),float(width));
        }
    }
