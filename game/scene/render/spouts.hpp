#pragma once
// Inside Air. Ballistic liquid is a separate depth pass. Each launch
// has one immutable world birth time and one continuously cooling skin.
    static double pressure(unsigned seed,double cell,double time){
        // A shared reservoir fills slowly and releases in slugs. The
        // cycle changes at zero excess pressure, with zero derivative.
        double interval=(1.74+3.46*std::sqrt(cell/11.35))*(.814+.47*sample01(seed+12));
        double t=time/interval+sample01(seed+26);
        double turn=std::floor(t),f=t-turn;
        unsigned q=seed+uint32_t(int64_t(turn))*0x5ca0f24du;
        double release=smoothD(f*(11.2+12.4*sample01(q+61)));
        double tail=smoothD((1.-f)*(1.03+.438*sample01(q+35)));
        double strain=.647+.35*sample01(q+41);
        return .181+.81*release*tail*strain;
    }
    void spout(const Source& s,D origin,double cell,double fade,
            const transport::Wind& wind,double day,beacons::Fountain& light){
        constexpr double gravity=11.35;
        double supply=s.strength*fade*smoothD((s.heat-.392)*3.844);
        if(supply<.00014)return;
        D up=s.up;
        D east=D{up.z,0,-up.x}.unit(),north=up.cross(east);
        double height=cell*(.311+.438*s.heat)*(.63+.62*sample01(s.seed+23));
        height=height/(1.+.0017*height);
        double launch=std::sqrt(2*gravity*height),span=2*launch/gravity;
        // Unresolved liquid spray entrains a much wider column of
        // glowing dust. The buoyant core stays luminous longest.
        int packets=9;
        double clock=(view.preciseTime()/span+sample01(s.seed+165))*packets*1.63;
        double stage=std::floor(clock),cycle=clock-stage;
        for(int i=0;i<packets;++i){
            unsigned h=s.seed+uint32_t(int64_t(stage)-i)*0xaca68e2du;
            double f=(i+cycle)/packets;
            double age=f*span*.61349;
            double start=view.preciseTime()-age;
            double push=pressure(s.seed,cell,start);
            double state=(.312+.631*push)*(.791+.33*sample01(h+1));
            double decay=std::min(1.,std::sqrt(height*.78)+.35);
            double speed=launch*state;
            double radius=height*(.046+.108*f)*(.81+.37*sample01(h+2));
            double entrain=span*(.172+.107*sample01(h+3));
            double carry=-entrain*std::expm1(-age/entrain);
            D moving=wind.speed*std::min(.622,.487*launch/(.001+length(wind.speed)));
            D aim=east*(sample01(h+4)-.5)+north*(sample01(h+5)-.5);
            D liquid=aim*(speed*.394)+up*speed;
            D vapor=moving+up*(speed*.231);
            D center=origin+liquid*carry+vapor*(age-carry);
            D sweep=liquid+(vapor-liquid)*(carry/entrain);
            double opacity=supply*smoothD(f*13.)*smoothD((1-f)*1.78)*(.26+.78*state);
            double temp=1359.+52.*s.heat-53.*sample01(h+9)-309.*std::sqrt(f)*decay;
            double q=1423./temp-1;
            D glow=D{std::exp(-7.77759*q),.4158706*std::exp(-9.02756*q),
                     .1144001*std::exp(-10.75624*q)}*2.813;
            add(center,sweep,radius,radius*1.95,.524*opacity,
                {.37,.292,.321},glow,day,1.38,sample01(h+13),f);
            light.add(center,radius,glow,.127*opacity);
        }
        // A continuous stream and a spray that breaks out to its sides.
        // Particle identities pass from slot i to i+1, never respawning
        // while their support intersects the visible flight.
        for(int bank=0;bank<2;++bank){
            int count=bank?111:67;
            double epoch=(view.preciseTime()/span+sample01(s.seed+31+bank))*count;
            double serial=std::floor(epoch),phase=epoch-serial;
            unsigned tag=s.seed+unsigned(bank)*0x921bc18du;
            double heading=shadeworld::tau*sample01(tag+13);
            D aim=east*std::cos(heading)+north*std::sin(heading);
            D side=up.cross(aim);
            for(int i=0;i<count;++i){
                unsigned h=tag+uint32_t(int64_t(serial)-i)*0xd62af86du;
                auto rnd=[&](unsigned q){return sample01(h+q);};
                double part=(i+phase)/count,age=part*span;
                double birth=view.preciseTime()-age;
                double push=pressure(s.seed,cell,birth);
                double force=bank?.424+.67*rnd(2):.973+.05*rnd(2);
                double speed=launch*(.393+.581*push)*force;
                double turn=.097*std::sin(2.917*birth/span+heading);
                D impulse=(aim*((bank?.417:.067)*(.16+.96*rnd(4)))+
                     side*((bank?.817:.178)*(rnd(5)-.5)+turn))*speed;
                double tau=span*(bank?.88:2.41)*(.823+.318*rnd(7));
                double inertia=-tau*std::expm1(-age/tau);
                D carry=wind.speed*std::min(.653,launch*.232/(.001+length(wind.speed)));
                D offset=impulse*inertia+carry*(age-inertia);
                double lift=speed*age-.5*gravity*age*age;
                double rise=std::sqrt(std::max(.0,push));
                double radius=height*(bank?.00131+.0068*rnd(8)*rnd(8):.0053+.0076*rnd(8))*
                    (.61+.373*rise)*(.67+.34*std::sqrt(1-part));
                if(lift< -radius)continue;
                double impact=smoothD((lift+radius)/(radius*3.1));
                double mask=impact*smoothD(part*54.)*smoothD((1-part)*12.)*supply;
                if(mask<.00015)continue;
                D p=origin+offset+up*lift;
                D velocity=impulse+(carry-impulse)*(inertia/tau)+up*(speed-gravity*age);
                // dT for a radiating skin on a semi-infinite body is
                // proportional to the square root of the contact age.
                double kelvin=1381.+35.*s.heat-81.*rnd(9)-
                    (35.+78.*rnd(10))*std::sqrt(age);
                double q=1423./std::max(700.,kelvin)-1;
                D display=D{std::exp(-7.77759*q),.4158706*std::exp(-9.02756*q),
                    .1144001*std::exp(-10.75624*q)}*(3.13*(.73+.37*rise));
                // The projected shutter integral lengthens the path
                // while preserving its luminous area.
                D apparentVelocity=apparent(p,velocity,.013);
                double blur=std::sqrt(radius*radius+.000127*apparentVelocity.scalar(apparentVelocity));
                double mass=mask*radius/blur;
                double stretch=bank?1.:1.042+.371*push;
                add(p,apparentVelocity,radius,blur*stretch,3.773*mass,{.136,.122,.138},display,day,
                    -1.,rnd(11),std::sqrt(age));
                light.add(p,radius,display,.481*mask*stretch);
            }
        }
    }
    inline void molten(int x,int y,V d,F pixel,V& color,F& depth)const{
        if(ejecta.empty())return;
        const auto& group=ejecta[(y/binHeight)*width+x/binWidth];
        if(group.empty())return;
        F limit=depth*1.e6f;
        V total(0);
        F extinction=0,dist=0;
        V sun=key();
        for(unsigned id:group){
            const auto& p=parcels[id];
            if(x>=p.right||x+int(sizeof(F)/4)<=p.left||y<p.low||y>=p.high)continue;
            if(!any(limit>p.lower))continue;
            V center(p.center),axis(p.axis);
            F along=dot(axis,d);
            F inv=1/(1+p.metric*sq(along));
            F t=(dot(d,center)+p.metric*along*p.back)*inv;
            V q=d*t-center;
            F support=mask(sat(1.f-(dot(q,q)+p.metric*sq(dot(axis,q)))*p.invArea),
                           (t> -p.extent)&(t<limit+p.extent));
            if(!any(support>0))continue;
            F half=p.radius*sqrtF(hi(1.e-10f,support*inv));
            F entry=t-half,exit=t+half;
            F segment=hi(0,lo(limit,exit)-hi(0,entry));
            F visible=segment/hi(1.e-7f,2*half);
            if(!any((support>0)&(visible>0)))continue;
            F cone=hi(0,t)*pixel*p.reciprocal;
            V surface=q+d*sel(entry>0,-half,half);
            V gradient=surface+axis*(dot(surface,axis)*p.metric);
            V n=gradient*(1/sqrtF(hi(1.e-12f,dot(gradient,gradient))));
            n=sel(entry>0,n,-n);
            F edge=ease(sat(support/hi(.069f,lo(1,2.12f*cone))));
            F shell=sat(.057f+.141f*p.elapsed);
            if(any(cone<.392f)){
                V local=(surface+axis*(dot(surface,axis)*p.shift))*p.reciprocal;
                V seed(p.phase*57.17f,p.phase*13.39f,p.elapsed*.34f);
                F form=noise(local*1.934f+seed);
                F grit=noise(local*5.31f+seed*3.188f)*smooth(.21f,.053f,cone);
                F fine=noise(local*14.19f+seed*9.671f)*smooth(.09f,.016f,cone);
                F shape=form+grit*.631f+fine*.395f;
                F blend=smooth(.392f,.113f,cone);
                F notch=.227f+.288f*shape;
                F side=support-notch;
                F opacity=ease(sat(.5f+side/hi(.081f,cone*2.39f)));
                edge=edge*mix(1,opacity,blend);
                F charred=smooth(-.216f,.765f,shape+.323f*grit+.214f*p.elapsed);
                charred=charred*charred+.04f*smooth(-.39f,.48f,fine);
                shell=mix(shell,charred,blend);
            }
            F tau=p.depth*edge*visible;
            F gloss=pow16(sat(dot(n,norm(sun-d))))*p.light;
            F direct=sat(dot(n,sun))*p.light;
            V body=V(p.flux)*(.28f+.718f*direct)+V(.394f,.228f,.194f)*gloss;
            V glow=V(p.ambient)*(.439f+.496f*sat(-dot(n,d)))*(1-.903f*shell);
            dist=dist+hi(0,t)*tau;
            extinction=extinction+tau;
            total=total+(glow+body)*tau;
        }
        if(!any(extinction>0))return;
        F tr=iceflow::extinction(extinction);
        F inv=1/hi(.00001f,extinction);
        // The molten spray is self luminous. Only the finite local air
        // column between the droplet and the eye can extinguish it.
        F optical=(.000069f*dist)*inv;
        F trans=1/(1+optical*(1+.48f*optical));
        V lit=total*inv*trans+V(.34f,.086f,.037f)*(1-trans);
        V display=iceflow::display(iceflow::linear(color)*tr+lit*(1-tr));
        color=sel(extinction>0,display,color);
    }
