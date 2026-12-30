#pragma once
// In peri::geo::beacons. Distributed emission from the finite upper
// surface of hot flows. Integrate each spherical quadrilateral by
// its four oriented great-circle arcs in a local orthonormal basis.
struct Heater {
    Vec base,axis,side,normal,radiance;
    float length,width,lower,upper,bankA,bankB,range2;
};
struct Target {
    const Heater** first=nullptr;
    unsigned count=0;
};
struct Heat {
    struct Entry {Footprint bounds; Heater heater;};
    std::vector<Entry> list;
    std::vector<const Heater*> pointers;
    void add(const Camera& c,D start,D end,D up,double width,D flux,double left,double right){
        if(flux.x<.00078||width<.008)return;
        D step=end-start;
        double len=magnitude(step);
        if(len<=1.e-6)return;
        double range=3.12*width;
        Footprint bounds;
        if(!bounds.window(c,start,end,range))return;
        D axis=step*(1./len),side=up.cross(axis).unit(),normal=axis.cross(side).unit();
        D foot=start-axis*std::clamp(start.scalar(axis),-len,0.);
        double near=magnitude(foot)-range,far=std::max(magnitude(start),magnitude(end))+range;
        Heater lamp{start.single(),axis.single(),side.single(),normal.single(),flux.single(),
            float(len),float(width),float(near),float(far),float(left),float(right),float(range*range)};
        list.push_back({bounds,lamp});
    }
    template<typename Bins> void partition(Bins& bins,int pitch,int gx,int gy){
        if(list.empty())return;
        auto fill=[&](Footprint b,auto set){
            for(int y=b.y0/gy;y*gy<b.y1;y++)
                for(int x=std::max(0,b.x0-15)/gx;x*gx<b.x1;x++)
                    set(bins[y*pitch+x].target);
        };
        for(auto& q:list)fill(q.bounds,[](Target& w){++w.count;});
        size_t count=0;
        for(auto& b:bins)count+=b.target.count;
        pointers.resize(count);
        size_t cursor=0;
        for(auto& b:bins){
            auto& w=b.target;
            if(!w.count)continue;
            w.first=pointers.data()+cursor;
            cursor+=w.count;
            w.count=0;
        }
        for(auto& q:list)fill(q.bounds,[&](Target& w){w.first[w.count++]=&q.heater;});
    }
};
// x0..x1 parallel to flow and y0..y1 across the channel. The
// outward polygon moment M = integral dOmega omega/pi becomes
// sum(cross(a,b) * angle(a,b) / |cross(a,b)|) / (2*pi) on
// its spherical boundary. Adjacent edges share corner factors.
// For a negative cosine use theta = pi - acos(abs(cos(theta))).
// Fit acos(c)/(2*pi*sqrt(1-c*c)), u=1-c, with the analytic limit
// at c=1, maximum absolute approximation error <4.8e-7.
inline F arcWeight(F u){
    return (.15915494309f+u*(-.0603156277f+.0015945392f*u))/
           (1+u*(-.712296130f+.1140323118f*u));
}
inline V rectangle(F x0,F x1,F y0,F y1,F h){
    F u0=sq(x0)+sq(h),u1=sq(x1)+sq(h);
    F v0=sq(y0),v1=sq(y1);
    F a=1/sqrtF(u0+v0),b=1/sqrtF(u0+v1);
    F c=1/sqrtF(u1+v1),d=1/sqrtF(u1+v0);
    auto edge=[](F r,F k,F ab,F step){
        F cosine=r*(k+ab);
        F u=1-absF(cosine);
        F weight=arcWeight(u);
        F w=weight*r*step;
        if(!any(cosine<0))return w;
        return sel(cosine<0,.5f/sqrtF(k)-w,w);
    };
    F left=edge(a*b,u0,y0*y1,y1-y0);
    F right=edge(c*d,u1,y0*y1,y1-y0);
    F bottom=edge(d*a,v0+sq(h),x0*x1,x1-x0);
    F top=edge(b*c,v1+sq(h),x0*x1,x1-x0);
    return V(h*(left-right),h*(bottom-top),x0*left-x1*right+y0*bottom-y1*top);
}
// Dot the polygon moment with n only after clipping the source
// to the receiver's tangent half-space. A partially visible edge
// contributes its positive sub-arc and a point of the closing arc.
inline F lambert(V n,F x0,F x1,F y0,F y1,F h,V moment){
    F ax=x0*n.x,bx=x1*n.x;
    F ay=y0*n.y-h*n.z,by=y1*n.y-h*n.z;
    F a=ax+ay,b=ax+by,c=bx+by,d=bx+ay;
    auto front=lo(lo(a,c),lo(b,d))>0;
    auto back=hi(hi(a,c),hi(b,d))<0;
    F whole=mask(dot(n,moment),front);
    if(all(front|back))return whole;
    F ex=0,ey=0,tx=0,ty=0;
    auto edge=[&](F u,F v,F fixed,F lu,F lv,F amplitude,bool vertical){
        F behindU=sel(lu<0,1.f,0.f),behindV=sel(lv<0,1.f,0.f);
        auto enter=behindU>behindV;
        auto leave=behindV>behindU;
        F f=lu/sel(enter|leave,lu-lv,1.f);
        F point=u+(v-u)*f;
        F sx=vertical?fixed:point,sy=vertical?point:fixed;
        ex=sel(enter,sx,ex);ey=sel(enter,sy,ey);
        tx=sel(leave,sx,tx);ty=sel(leave,sy,ty);
        u=sel(enter,point,u);v=sel(leave,point,v);
        F k=sq(fixed)+sq(h);
        F r=1/sqrtF((k+sq(u))*(k+sq(v)));
        F cosine=r*(k+u*v);
        F weight=arcWeight(1-absF(cosine))*r*absF(v-u);
        if(any(cosine<0))weight=sel(cosine<0,.5f/sqrtF(k)-weight,weight);
        return mask(amplitude*weight,hi(lu,lv)>0);
    };
    F total=edge(y0,y1,x0,a,b, h*n.x+x0*n.z,true);
    total=total+edge(x0,x1,y1,b,c,-h*n.y-y1*n.z,false);
    total=total+edge(y1,y0,x1,c,d,-h*n.x-x1*n.z,true);
    total=total+edge(x1,x0,y0,d,a, h*n.y+y0*n.z,false);
    F r=1/sqrtF((sq(ex)+sq(ey)+sq(h))*(sq(tx)+sq(ty)+sq(h)));
    F cosine=(ex*tx+ey*ty+sq(h))*r;
    F sine=absF(h*((ey-ty)*n.x+(tx-ex)*n.y)+(tx*ey-ty*ex)*n.z)*r;
    F closing=sine*arcWeight(1-absF(cosine));
    closing=sel(cosine<0,.5f-closing,closing);
    return sat(sel(front|back,whole,total+closing));
}
[[gnu::noinline]] inline V radiated(const Target& hit,V p,V wo,V n,F z,F pixel,V albedo,F rough){
    V energy(0);
    for(unsigned i=0;i<hit.count;i++){
        auto& q=*hit.first[i];
        auto near=(z>q.lower)&(z<q.upper);
        if(!any(near))continue;
        V dp=p-V(q.base),axis(q.axis);
        F s=dot(dp,axis),ext=q.length;
        F span=hi(0,lo(ext,s));
        V delta=axis*span-dp;
        F radius=q.width;
        F d2=dot(delta,delta);
        auto active=near&(d2<q.range2);
        if(!any(active))continue;
        F h=dot(dp,V(q.normal));
        F up=smooth(-.433f,.237f,h/radius);
        if(!any(active&(up>0.f)))continue;
        F hSpread=sqrtF(.0073f*sq(radius)+.21f*sq(pixel)+sq(hi(0,h)));
        F across=dot(dp,V(q.side));
        V moment=rectangle(-s,ext-s,-radius-across,radius-across,hSpread);
        V aim=axis*moment.x+V(q.side)*moment.y+V(q.normal)*moment.z;
        F solid=sat(sqrtF(dot(moment,moment)));
        F taper=smooth(1,.37f,d2/q.range2);
        // Receiver and channel crest in a common cross-section. The
        // bank can shadow low regolith, while taller outcrops still
        // receive the top of the hot sheet.
        F crossDistance=across;
        F crest=sel(crossDistance<0,q.bankA,q.bankB);
        F beyond=smooth(.74f,1.43f,absF(crossDistance)/radius);
        F rim=h*radius/hi(radius,absF(crossDistance))-crest;
        F penumbra=.214f*radius+.39f*pixel;
        F vis=mix(1.f,smooth(-1,1,rim/penumbra),beyond);
        F fraction=mask(solid*taper*up*vis,active);
        if(!any(fraction>0.f))continue;
        V wi=aim*(1/hi(1.e-8f,solid));
        V local(dot(n,axis),dot(n,V(q.side)),dot(n,V(q.normal)));
        F flux=lambert(local,-s,ext-s,-radius-across,radius-across,hSpread,moment);
        F cosine=flux/hi(1.e-8f,solid);
        F spec=skylight::solar(wi,wo,n,rough,.68f*solid,.047f);
        V lamp=V(q.radiance)*fraction;
        energy=energy+lamp*(albedo*(.937f*cosine)+V(1)*spec);
    }
    return energy;
}
