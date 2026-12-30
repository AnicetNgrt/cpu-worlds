#pragma once
// Included after Block in peri::geo::strata. Work entirely in each
// object's normalized local coordinates until crossing back into air.
namespace crystal {
struct Exit {
    V normal;
    F distance;
};
inline Exit inside(const Block& b,V p,V d,F footprint,F active=1){
    F bound=8,cosine=1,coreStart=0,coreEnd=8;
    F origin[faces],slope[faces];
    V normal=d;
    for(int i=0;i<faces;i++){
        V axis(b.planes[i].axis);
        F h=dot(axis,p)-b.planes[i].extent;
        F c=dot(axis,d);
        origin[i]=h;slope[i]=c;
        F t=-(h+.01397f)/hi(.00001f,c);
        F u=-(h+.061f)/signCopy(hi(.0000001f,absF(c)),c);
        coreStart=sel(c<0,hi(coreStart,u),coreStart);
        coreEnd=sel(c>0,lo(coreEnd,u),coreEnd);
        auto select=(c>.00001f)&(t<bound);
        cosine=sel(select,c,cosine);
        normal=sel(select,axis,normal);
        bound=sel(select,t,bound);
    }
    bound=hi(0,bound);
    // The eroded body lies everywhere between two convex clips.
    // The erosion field in clear ice is bounded by 0.0602 units.
    // A ray between those inner clip roots is guaranteed to remain
    // inside. March its two possible boundary layers, even at grazing
    // angles where an oblique ray can cross several weathered ridges.
    F minStep=lo(.012f,0.000178f+.127f*footprint);
    F step=lo(.001f,bound);
    F lower=0,upper=bound;
    F left=-.0001f,right=b.spall(p+d*bound)-.01397f;
    auto found=F(0)>1;
    auto density=[&](F t){
        F shell=-1.e6f;
        for(int i=0;i<faces;i++)shell=hi(shell,origin[i]+slope[i]*t);
        return shell+b.spall(p+d*t);
    };
    #pragma GCC unroll 1
    for(int j=0;j<256;j++){
        auto searching=(active>0)&(step<bound)&(upper>lower);
        if(!any(searching))break;
        F gap=density(step);
        auto crossed=searching&(gap>0)&(lower>0);
        auto under=searching&(gap<0);
        left=sel(under,gap,left);
        lower=sel(under,step,lower);
        right=sel(crossed,gap,right);
        upper=sel(crossed,step,upper);
        found=found|crossed;
        F next=step+hi(minStep,-0.78f*gap);
        next=sel((next>coreStart)&(next<coreEnd),coreEnd,next);
        step=sel(found,bound,next);
    }
    F current=lower+(upper-lower)*sat(-left/hi(.0000001f,right-left));
    for(int j=0;j<5;j++){
        F gap=density(current);
        auto outside=gap>0;
        upper=sel(outside,current,upper);lower=sel(outside,lower,current);
        right=sel(outside,gap,right);left=sel(outside,left,gap);
        F k=-left/hi(.0000001f,right-left);
        float e=j<3?.107f:.0001f;
        current=lower+(upper-lower)*lo(1.f-e,hi(e,k));
    }
    F shell=-1.e6f;
    for(int i=0;i<faces;i++){
        F side=origin[i]+slope[i]*current;
        normal=sel(side>shell,V(b.planes[i].axis),normal);
        shell=hi(shell,side);
    }

    V point=p+d*current;
    F epsilon=hi(.017f,lo(.116f,footprint*.72f));
    V tangent=norm(cross(normal,V(.131f,-.322f,.938f)));
    V side=cross(normal,tangent);
    F inv=.37f/epsilon;
    F tx=(b.spall(point+tangent*epsilon)-b.spall(point-tangent*epsilon))*inv;
    F ty=(b.spall(point+side*epsilon)-b.spall(point-side*epsilon))*inv;
    V n=norm(normal+tangent*tx+side*ty);
    n=sel(dot(d,n)>0,n,normal);
    return {n,current};
}
struct Edge {V direction,bands;};
inline Edge outside(V d,V n,F cone){
    // Snell at ice -> air. Average transmission over the projected
    // cone around the critical angle rather than switching abruptly.
    constexpr float eta=1.3106f;
    F c=sat(dot(d,n));
    F discriminant=1-sq(eta)*(1-sq(c));
    F t=sqrtF(hi(0,discriminant));
    V ray=norm(d*eta+n*(t-eta*c));
    F projected=lo(.34f,.038f+2.6f*cone);
    // Resolve the change in transmission across a prism's critical
    // angle. The middle band supplies the common path direction.
    auto edge=[&](F loss){
        F x=sqrtF(hi(0,loss));
        return smooth(-1,1,loss/projected)*(1-iceflow::fresnel(hi(x,.13f)));
    };
    F red=edge(1-sq(eta-.0037f)*(1-sq(c)));
    F green=edge(discriminant);
    F blue=edge(1-sq(eta+.0041f)*(1-sq(c)));
    return {ray,V(red,green,blue)};
}
struct Path {
    V point,out,normal;
    F metres,bounced;
    V bands;
};
inline Path refract(const Block& b,V p,V d,F cone,F active){
    Exit first=inside(b,p,d,cone,active);
    V a=p+d*first.distance;
    Edge outer=outside(d,first.normal,cone);
    V exit=outer.direction,n=first.normal;
    F reach=first.distance,reflected=0;
    V bands=outer.bands;
    F bounce=smooth(.784f,.213f,outer.bands.y)*smooth(.003f,.047f,first.distance);
    if(any((active>0)&(bounce>0))){
        V inner=d-first.normal*(2*dot(d,first.normal));
        Exit second=inside(b,a,inner,cone+.012f,bounce*active);
        Edge next=outside(inner,second.normal,cone+.012f);
        reflected=bounce;
        V q=a+inner*second.distance;
        a=mix(a,q,reflected);
        n=sel(reflected>0,norm(mix(n,second.normal,reflected)),n);
        exit=sel(reflected>0,norm(mix(exit,next.direction,reflected)),exit);
        reach=reach+second.distance*reflected;
        bands=mix(bands,next.bands,reflected);
    }
    return {a,exit,n,reach*b.scale,reflected,bands};
}
struct TerrainPoint{
    V delta,up;
    F range,height;
};
inline TerrainPoint site(const Frame& f,V q){
    V n(f.up);
    F length=sqrtF(hi(.000001f,dot(q,q)));
    F twice=dot(q,q)+2*f.eye*dot(q,n);
    F dr=twice/(sqrtF(f.eye*f.eye+twice)+f.eye);
    V dp=(q-n*dr)*(f.r/hi(.001f,f.eye+dr));
    return {dp,norm(n+dp*(1/f.r)),length,dr+f.clearance};
}
inline V outsideWorld(const Frame& frame,V from,V up,V d,F width,F footprint,F terminator,F daylight,F active){
    V sky=skylight::mirror(frame,from,up,up,d,frame.level,width);
    F toward=dot(up,d);
    F gate=smooth(.511f,.076f,toward)*active;
    V floor=mix(V(.178f,.378f,.508f),V(.673f,.812f,.886f),sat(.38f+.62f*daylight))*(.103f+.897f*terminator);
    V backdrop=mix(floor,sky,smooth(-.23f,.22f,toward));
    if(!any(gate>0))return backdrop;
    // Refract onto actual terrain. Start at the rear interface, use two
    // projected height corrections and recover the final normal. The cone
    // grows with path length, suppressing unresolved details.
    F distance=0;
    for(int j=0;j<2;j++){
        auto q=site(frame,from+d*distance);
        F size=hi(.0001f,footprint+distance*width);
        F bed=evaluate<false>(frame,q.delta,q.range,size).bed;
        F gap=q.height-bed;
        F advance=gap/hi(.193f,-dot(q.up,d));
        distance=lo(720.f,hi(0,distance+advance));
    }
    auto q=site(frame,from+d*distance);
    F size=hi(.0001f,footprint+distance*width);
    auto field=evaluate<true>(frame,q.delta,q.range,size);
    V slope=field.normal-q.up*dot(field.normal,q.up);
    V normal=norm(q.up-slope);
    F coverage=smooth(.54f,-.17f,toward)*smooth(710.f,365.f,distance);
    F exposure=sqrtF(sat(dot(normal,key())+.05f));
    F snow=sat(.967f-.61f*len(slope)-.63f*field.rock+.37f*field.grain);
    V albedo=mix(V(.131f,.391f,.554f),V(.748f,.849f,.927f),snow);
    V ground=albedo*((.205f+.791f*exposure)*terminator+.029f)+V(.023f,.061f,.091f)*terminator;
    return mix(backdrop,mix(sky,ground,coverage),gate);
}
inline F stratum(V p,V d,V axis,F offset,F path,F cone,F seed){
    F cosine=dot(d,axis),plane=dot(p,axis)-offset;
    F angle=absF(cosine);
    F thickness=.021f+1.6f*cone;
    F t=-plane/signCopy(hi(.023f,angle),cosine);
    F width=thickness/hi(.023f,angle);
    F hit=smooth(-1,1,t/width)*smooth(-1,1,(path-t)/width)*smooth(.02f,.086f,angle);
    V q=p+d*hi(0,lo(path,t));
    F clumps=noise(q*4.83f+V(seed,seed,seed));
    F splinters=noise(q*18.62f)*smooth(.062f,.017f,cone);
    return hit*sat(.28f+.77f*clumps+.52f*splinters)*sat(.39f+.32f/(angle+.15f));
}
} // namespace crystal
