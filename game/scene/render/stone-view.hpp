// The form factor of a convex stone is the projected solid angle of
// its silhouette above the receiver's tangent plane. The planes
// and orientation are shared with the finite solar projections.
struct StoneView {
    struct Face { Vec normal;float extent; };
    struct Edge { Vec a,b;int i,j; };
    static constexpr int planeCount=stones::planes;
    static constexpr int edgeCount=3*planeCount-6;
    Face faces[planeCount];
    // Euler's bound on the edges of a convex polyhedron.
    Edge edges[edgeCount];
    Vec ground;
    float inverse;
    int count=0;
    StoneView(Vec axis,Vec normal,float r,float h,float seed):ground(normal),inverse(1.f/r){
        // Clip each pairwise line once in the canonical stone chart.
        // Coordinates in radii keep the clipping independent of scale.
        auto half=[&,index=0](Vec n,float bound)mutable{faces[index++]={n,bound};};
        const float shape=stones::shapeDraw(seed);
        stones::Form{1.f,h/r,shape,1.f}.faces(half);
        const StoneChart world(axis,shape);
        for(int i=1;i<planeCount;i++)for(int j=0;j<i;j++){
            auto a=faces[i],b=faces[j];
            Vec d=cross3(a.normal,b.normal);
            float dd=dot3(d,d);
            if(dd<1.e-9f)continue;
            Vec p=scale(cross3(diff(scale(b.normal,a.extent),scale(a.normal,b.extent)),d),1.f/dd);
            float low=-100.f,high=100.f;
            for(int k=0;k<planeCount&&high>low;k++)if(k!=i&&k!=j){
                auto c=faces[k];
                float m=dot3(d,c.normal),gap=c.extent-dot3(p,c.normal);
                if(m>1.e-7f)high=std::min(high,gap/m);
                else if(m<-.0000001f)low=std::max(low,gap/m);
                else if(gap<0)high=low;
            }
            if(high>low&&count<edgeCount)
                edges[count++]={world(step(p,d,low)),world(step(p,d,high)),i,j};
        }
        for(auto& face:faces)face.normal=world(face.normal);
    }
    inline F projected(V delta)const{
        V p=delta*inverse;
        F extent=dot(p,p);
        auto active=extent<6.25f;
        if(!any(active))return F(0);
        F signedGap[planeCount];
        for(int i=0;i<planeCount;i++)signedGap[i]=dot(p,V(faces[i].normal))-faces[i].extent;
        V exit(0),enter(0),normal(ground);
        F integral=0;
        for(int k=0;k<count;k++){
            const Edge& edge=edges[k];
            F i=signedGap[edge.i],j=signedGap[edge.j];
            // Exactly one adjacent face must be visible. Resolve equal
            // distances on the inside to keep the polygon closed.
            auto front=i>0.f;
            F low=lo(i,j);
            auto live=active&(hi(i,j)>0.f)&(low<1.e-24f);
            if(!any(live))continue;
            V a=V(edge.a)-p,b=V(edge.b)-p;
            F u=dot(normal,a),v=dot(normal,b);
            live=live&(hi(u,v)>0.f);
            if(!any(live))continue;
            auto cut=live&(lo(u,v)<1.e-24f);
            if(any(cut)){
                V point=a+(b-a)*(u/sel(cut,u-v,F(1)));
                auto toward=sel(front,u,v)>0.f;
                exit=sel(cut,sel(toward,point,exit),exit);
                enter=sel(cut,sel(toward,enter,point),enter);
                a=sel(cut,sel(u>0.f,a,point),a);
                b=sel(cut,sel(v>0.f,b,point),b);
            }
            // Unit-sphere edge integral, with its sign given by the
            // orientation of the visible adjacent face.
            V wedge=cross(a,b);
            F length=sqrtF(hi(1.e-24f,dot(wedge,wedge)));
            F part=dot(normal,wedge)*(met::angle(length,dot(a,b))/length);
            integral=integral+mask(sel(front,part,-part),live);
        }
        // A clipped silhouette closes with a single horizon arc.
        F arc=met::angle(dot(normal,cross(exit,enter)),dot(exit,enter));
        return sat((integral+arc)*(-.5f/3.14159265358979f))*smooth(6.25f,4.f,extent);
    }
};
