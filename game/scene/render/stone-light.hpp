// Included from Garden. Project every half-space of an angular
// boulder into the fixed solar direction. Paired limits bound the
// illuminated chord independently of the shape's screen coverage.
struct StoneCone {
    struct Plane { Vec delta;float intercept; };
    Plane planes[14];
    int count=0;
    Vec center;
    float radius,reach;
    StoneCone(Vec p,Vec axis,float r,float h,float seed,Vec sun,float length)
        :center(p),radius(r),reach(length){
        int rear=13;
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
        auto pair=[&](Vec n,float bound){half(n,bound);half(scale(n,-1.f),bound);};
        Vec side=unit(cross3(axis,{.403f,-.684f,.718f}));
        Vec flat=cross3(axis,side);
        float spin=seed*3.13f-.899f;
        Vec east=scale(step(scale(side,1.f-spin*spin),flat,2.f*spin),1.f/(1.f+spin*spin));
        Vec north=cross3(axis,east);
        pair(east,r*.942f);
        pair(north,r*(.56f+.38f*seed));
        pair(step(scale(east,.78f),north,.62578f),r*(.891f-.174f*seed));
        pair(step(scale(east,.5145f),north,-.85749f),r*(.623f+.219f*seed));
        pair(axis,h*.94f);
        half(step(step(scale(axis,.883f),east,.422f),north,.208f),h*.513f+r*.208f);
        half(step(step(scale(axis,.694f),east,-.55f),north,.464f),h*(.603f-.35f*seed)+r*.374f);
        half(step(step(scale(axis,.782f),east,-.202f),north,-.59f),h*(.52f+.128f*seed)+r*.171f);
        half(step(step(scale(axis,.545f),east,.576f),north,-.61f),h*.36f+r*.467f);
    }
    // Intersect the actual fourteen facets with the water plane.
    // In coordinates along and across the current, eliminate the
    // along-channel coordinate between each lower and upper bound.
    // The remaining interval is the obstruction seen by the water.
    static float waterline(Vec axis,float radius,float height,float seed,
                           Vec up,Vec forward,Vec across,float plane,Vec& offset){
        struct Limit {double x,y,h;};
        Limit limits[14];
        int front=0,back=14;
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
        if(front==0||back==14)return 0.f;
        for(int i=0;i<front&&hi>lo;i++)for(int j=back;j<14;j++){
            auto a=limits[i],b=limits[j];
            trim(b.x*a.y-a.x*b.y,b.x*a.h-a.x*b.h);
        }
        if(!(hi>lo))return 0.f;
        double y=(lo+hi)*.5,left=-2.*radius,right=2.*radius;
        for(int i=0;i<14;i++){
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
        for(int i=count;i<14;i++){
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
