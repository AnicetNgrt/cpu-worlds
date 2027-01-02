struct StoneChart {
    Vec east,north,axis;
    StoneChart(Vec up,float shape):axis(up){
        Vec side=cross3(axis,{.403f,-.684f,.718f});
        if(dot3(side,side)<1.e-12f)side=cross3(axis,{1,0,0});
        side=unit(side);
        const Vec flat=cross3(axis,side);
        const float turn=shape*3.13f-.899f;
        east=scale(step(scale(side,1.f-turn*turn),flat,2.f*turn),1.f/(1.f+turn*turn));
        north=cross3(axis,east);
    }
    Vec operator()(Vec n)const{
        return step(step(scale(east,n.x),north,n.y),axis,n.z);
    }
};
// Included from Garden. Project every half-space of an angular
// boulder into the fixed solar direction. Paired limits bound the
// illuminated chord independently of the shape's screen coverage.
struct StoneCone {
    struct Plane { Vec delta;float intercept; };
    Plane planes[stones::planes];
    int count=0;
    Vec center;
    float radius,reach;
    StoneCone(Vec p,Vec axis,float r,float h,float seed,Vec sun,float length)
        :center(p),radius(r),reach(length){
        int rear=stones::planes-1;
        auto half=[&](Vec n,float bound){
            float along=dot3(sun,n);
            float inv=1.f/(std::abs(along)>.0000001f?along:.0000001f);
            int i=inv<0?count++:rear--;
            planes[i]={scale(n,-inv),bound*inv};
        };
        facets(axis,r,h,seed,half);
    }
    template<class Half>
    static void facets(Vec axis,float r,float h,float seed,Half half){
        const float shape=stones::shapeDraw(seed);
        const StoneChart chart(axis,shape);
        stones::Form{r,h,shape,1.f}.faces([&](Vec n,float extent){half(chart(n),extent);});
    }
    // Intersect the source facets with the water plane.
    // In coordinates along and across the current, eliminate the
    // along-channel coordinate between each lower and upper bound.
    // The remaining interval is the obstruction seen by the water.
    static float waterline(Vec axis,float radius,float height,float seed,
                           Vec up,Vec forward,Vec across,float plane,Vec& offset){
        struct Limit {double x,y,h;};
        Limit limits[stones::planes];
        int front=0,back=stones::planes;
        double lo=-2.*radius,hi=2.*radius;
        auto trim=[&](double slope,double bound){
            if(slope<0.)lo=std::max(lo,bound/slope);
            else if(slope>0.)hi=std::min(hi,bound/slope);
            else if(bound<0.)hi=lo;
        };
        facets(axis,radius,height,seed,[&](Vec n,float bound){
            double x=dot3(n,forward),y=dot3(n,across);
            double h=double(bound)-double(plane)*dot3(n,up);
            if(x==0.)trim(y,h);
            else limits[x<0.?front++:--back]={x,y,h};
        });
        if(front==0||back==stones::planes)return 0.f;
        for(int i=0;i<front&&hi>lo;i++)for(int j=back;j<stones::planes;j++){
            auto a=limits[i],b=limits[j];
            trim(b.x*a.y-a.x*b.y,b.x*a.h-a.x*b.h);
        }
        if(!(hi>lo))return 0.f;
        double y=(lo+hi)*.5,left=-2.*radius,right=2.*radius;
        for(int i=0;i<stones::planes;i++){
            if(i>=front&&i<back)continue;
            auto p=limits[i];
            double d=(p.h-p.y*y)/p.x;
            if(i<front)left=std::max(left,d);
            else right=std::min(right,d);
        }
        if(right<=left)return 0.f;
        offset=step(step(scale(up,plane),forward,float(.5*(left+right))),across,float(y));
        return float(.5*(hi-lo));
    }
    inline F penumbra(V receiver,F pixelSize,bool second=false)const{
        V p=receiver-V(center);
        F near=0,far=reach;
        V front(0),back(0);
        for(int i=0;i<count;i++){
            auto& plane=planes[i];
            F t=dot(p,V(plane.delta))+plane.intercept;
            front=sel(t>near,V(plane.delta),front);
            near=hi(near,t);
        }
        for(int i=count;i<stones::planes;i++){
            auto& plane=planes[i];
            F t=dot(p,V(plane.delta))+plane.intercept;
            back=sel(t<far,V(plane.delta),back);
            far=lo(far,t);
        }
        F distance=hi(.0f,near);
        // The chord closes on the projected edge where the first and
        // last clipping planes meet. Its gradient converts length to
        // distance perpendicular to this edge on the light plane.
        V slope=back-front;
        F gradient=sqrtF(hi(.00001f,dot(slope,slope)));
        float disc=shadeworld::sourceRadius(second?1:0);
        F aperture=sqrtF(sq(disc*distance)+sq(.51f*pixelSize)+.000000000009f);
        F blur=hi(.0000001f,gradient*aperture);
        auto segment=[](F gap){
            F p=hi(-1,lo(1,gap));
            F u=sq(p);
            return .5f+p*(.5f+(1-u)*(.13293457f+.05236816f*u));
        };
        return segment((far-near)/blur)*smooth(reach,.739f*reach,distance);
    }
};
std::vector<StoneCone> cones;
void castStone(Vec center,Vec axis,float r,float h,float tone,float fade,float incidence,Vec source,bool second){
    float length=r*std::min(5.2f,1.763f/std::max(.147f,incidence));
    float size=std::sqrt(h*h+r*r*1.79f)+.041f*r;
    float weight=fade*smooth1((incidence+.11f)*4.7f);
    size_t before=list.size();
    addBlade(view,step(center,source,-length*.5f),source,size,size+.5f*length,weight,float(cones.size()),second?-7:-5);
    if(before<list.size())cones.emplace_back(center,axis,r,h,tone,source,length);
}
void castStone(Vec center,Vec axis,float r,float h,float tone,float fade,float incidence){
    castStone(center,axis,r,h,tone,fade,incidence,sun,false);
}
