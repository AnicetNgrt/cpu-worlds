#pragma once
    // A compact triaxial element of the excavation sheet. Stretch in
    // the launch-radius and azimuth derivatives independently. The third
    // dimension resolves the velocity spread across the curtain normal.
    struct Ejectum {
        Vec x,y,z,projected,solar;
        float density,lengthSun,phase,span,detail;
        Vec tint,glow,lamp,energy;
        float radius;
    };
    std::vector<Ejectum> ejectaField;
    void curtainCell(D center,D a,D b,D c,double ra,double rb,double rc,double area,
                     D tint,D glow,double direct,double phase,D lamp,D energy,double radius){
        if(area<1.e-14)return;
        D fw=point(view.forward),right=point(view.right),up=point(view.up);
        double z=center.scalar(fw);
        double stretch=std::max({ra,rb,rc});
        if(z+stretch<0.)return;
        double blur=1.29*std::max(0.,z)/lens;
        auto widen=[&](double r){return std::sqrt(r*r+blur*blur);};
        ra=widen(ra);rb=widen(rb);rc=widen(rc);
        double span=std::max({ra,rb,rc});
        double extinction=area*(3.5/3.141592653589793)/(ra*rb*rc);
        if(extinction*span<.000021)return;
        auto transform=[&](D d){return D{a.scalar(d)*ra,b.scalar(d)*rb,c.scalar(d)*rc};};
        D forward=transform(fw);
        double A=z*z-forward.scalar(forward);
        int x0=0,x1=view.w,y0=0,y1=view.h;
        if(z>0&&A>0){
            auto cover=[&](D dir,int size,int& low,int& high){
                D axis=transform(dir);
                double offset=dir.scalar(center);
                double B=z*offset-axis.scalar(forward);
                double C=offset*offset-axis.scalar(axis);
                double extent=lens*std::sqrt(std::max(0.,B*B-A*C))/A+2.;
                double projected=.5*size+lens*B/A;
                if(projected+extent<0||projected-extent>size)return false;
                low=int(std::max(0.,projected-extent));
                high=int(std::min(double(size),projected+extent+1.));
                return true;
            };
            if(!cover(right,view.w,x0,x1)||!cover(up*(-1.),view.h,y0,y1))return;
        }else{
            auto outside=[&](D dir,int pixels){
                double k=(pixels*.5+3.)/lens;
                D test=dir-fw*k;
                return test.scalar(center)>length(transform(test));
            };
            if(outside(right,view.w)||outside(right*(-1.),view.w)||
               outside(up,view.h)||outside(up*(-1.),view.h))return;
        }
        auto local=[&](D d){return D{a.scalar(d)/ra,b.scalar(d)/rb,c.scalar(d)/rc};};
        D sun=local(shadeworld::solar);
        double reciprocal=1./length(sun);
        double size=std::min({ra,rb,rc});
        Particle p{};
        p.center=center.single();
        p.radius=float(size);p.extent=float(span);
        p.depth=float(extinction*size);
        p.drift=-2.f;p.light=float(direct);
        p.lower=float(length(center)-span)-.273f;
        p.left=x0;p.right=x1;p.low=y0;p.high=y1;
        p.tube=unsigned(ejectaField.size());
        parcels.push_back(p);
        auto power=[](D v){return Vec{float(v.x*v.x),float(v.y*v.y),float(v.z*v.z)};};
        ejectaField.push_back({(a*(1/ra)).single(),(b*(1/rb)).single(),(c*(1/rc)).single(),
            local(center).single(),(sun*reciprocal).single(),float(extinction),float(reciprocal),
            float(phase),float(span),float(smoothD((extinction*span-0.00437)/0.013547)),power(tint),power(glow),lamp.single(),energy.single(),float(radius)});
    }
    [[gnu::noinline]] inline void fallout(int x,int y,V d,F pixel,V& color,F depth,F blocker,F cover)const{
        const auto& group=ejecta[(y/binHeight)*width+x/binWidth];
        if(group.empty())return;
        F limit=depth*1.e6f;
        F mu=dot(d,key());
        F phaseResponse=.674f*phase(mu,.329f)+.326f*phase(mu,-.273f);
        V incoming(0);
        F extinction=0;
        for(unsigned id:group){
            const auto& p=parcels[id];
            if(x>=p.right||x+int(sizeof(F)/4)<=p.left||y<p.low||y>=p.high)continue;
            if(!any(limit>p.lower))continue;
            const auto& sheet=ejectaField[p.tube];
            V dir(dot(d,V(sheet.x)),dot(d,V(sheet.y)),dot(d,V(sheet.z)));
            V center(sheet.projected);
            F inverse=1/dot(dir,dir);
            F t=dot(dir,center)*inverse;
            auto visible=(t> -sheet.span)&(t<limit+sheet.span);
            if(!any(visible))continue;
            V mid=dir*t-center;
            F support=mask(sat(1.f-dot(mid,mid)),visible);
            if(!any(support>0))continue;
            F h=sqrtF(hi(1.e-16f,support*inverse));
            F start=-1,end=1,fraction=1;
            if(any(t<h)||any(limit-t<h)){
                start=hi(-1,lo(1,-t/h));end=hi(-1,lo(1,(limit-t)/h));
                fraction=hi(0,cumulative(end)-cumulative(start));
            }
            if(any(cover>0)){
                F cut=hi(start,lo(end,(blocker-t)/h));
                fraction=fraction-cover*hi(0,cumulative(end)-cumulative(cut));
            }
            F mass=sheet.density*sq(support)*h*fraction;
            if(!any(mass>0))continue;
            F pivot=h*(.5f*(start+end));
            F radius=p.radius;
            F lit=1;
            // Keep the full integrated mass and first-order scattering
            // of thin cells. Smoothly resolve the higher-order attenuation
            // and intra-cell structure as their optical depth increases.
            if(sheet.detail>0){
                V q=mid+dir*pivot;
                F scale=hi(0,t)*pixel/radius;
                V cells=q*1.83f+V(sheet.phase*11.419f,sheet.phase*3.71f,sheet.phase*4.113f);
                F texture=noise(cells)*smooth(.813f,.281f,scale);
                if(any(scale<.26f))texture=texture+.452f*noise(cells*3.71f)*smooth(.26f,.071f,scale);
                mass=mass*hi(.171f,1+.861f*sheet.detail*texture);
                F u=dot(q,V(sheet.solar));
                F area=hi(.000001f,1-dot(q,q)+sq(u));
                F chord=sqrtF(area);
                F shadow=sheet.density*sheet.lengthSun*sq(area)*chord*(.5f-cumulative(u/chord));
                lit=1+sheet.detail*(iceflow::extinction(shadow)-1);
            }
            V tint=V(sheet.tint);
            V source=tint*((.149f+.684f*lit)*phaseResponse*visibility(id))+V(sheet.glow);
            if(sheet.radius>0){
                V toLamp=V(sheet.lamp)-d*(t+pivot);
                F d2=dot(toLamp,toLamp);
                F projected=sq(sheet.radius)/(d2+sq(sheet.radius)+.171f*sq(radius));
                F aperture=1-sqrtF(sat(1-projected));
                F cosine=dot(toLamp,d)/sqrtF(hi(1.e-12f,d2+.116f*sq(sheet.radius)));
                F fraction=.5f*aperture*phase(cosine,.296f);
                source=source+tint*V(sheet.energy)*fraction;
            }
            incoming=incoming+source*mass;
            extinction=extinction+mass;
        }
        if(!any(extinction>0))return;
        F tr=iceflow::extinction(extinction);
        V display=iceflow::display(iceflow::linear(color)*tr+incoming*((1-tr)/hi(.00001f,extinction)));
        color=sel(extinction>0,display,color);
    }
