// The form factor of a convex stone is the projected solid angle of
// its silhouette above the receiver's tangent plane. The 14 planes
// and orientation are shared with the finite solar projections.
struct StoneView {
    struct Face { Vec normal;float extent; };
    struct Edge { Vec a,b;int i,j; };
    Face faces[14];
    // Euler's bound on the edges of a 14-face convex polyhedron.
    Edge edges[36];
    Vec ground;
    float inverse,brightest=1.35f;      // most that the heaped soil is lit more than the ground round it
    int count=0;
    StoneView(Vec axis,Vec normal,float r,float h,float seed):ground(normal),inverse(1.f/r){
        // Clip each pairwise line once in the canonical stone chart.
        // Coordinates in radii keep the clipping independent of scale.
        auto half=[&,index=0](Vec n,float bound)mutable{faces[index++]={n,bound};};
        auto pair=[&](Vec n,float bound){half(n,bound);half(scale(n,-1.f),bound);};
        float height=h/r;
        pair({1,0,0},.942f);
        pair({0,1,0},.56f+.38f*seed);
        pair({.78f,.62578f,0},.891f-.174f*seed);
        pair({.5145f,-.85749f,0},.623f+.219f*seed);
        pair({0,0,1},height*.94f);
        half({.422f,.208f,.883f},height*.513f+.208f);
        half({-.55f,.464f,.694f},height*(.603f-.35f*seed)+.374f);
        half({-.202f,-.59f,.782f},height*(.52f+.128f*seed)+.171f);
        half({.576f,-.61f,.545f},height*.36f+.467f);
        Vec side=unit(cross3(axis,{.403f,-.684f,.718f}));
        Vec flat=cross3(axis,side);
        float spin=seed*3.13f-.899f;
        Vec east=scale(step(scale(side,1.f-spin*spin),flat,2.f*spin),1.f/(1.f+spin*spin));
        Vec north=cross3(axis,east);
        auto world=[&](Vec p){return step(step(scale(east,p.x),north,p.y),axis,p.z);};
        for(int i=1;i<14;i++)for(int j=0;j<i;j++){
            auto a=faces[i],b=faces[j];
            Vec d=cross3(a.normal,b.normal);
            float dd=dot3(d,d);
            if(dd<1.e-9f)continue;
            Vec p=scale(cross3(diff(scale(b.normal,a.extent),scale(a.normal,b.extent)),d),1.f/dd);
            float low=-100.f,high=100.f;
            for(int k=0;k<14&&high>low;k++)if(k!=i&&k!=j){
                auto c=faces[k];
                float m=dot3(d,c.normal),gap=c.extent-dot3(p,c.normal);
                if(m>1.e-7f)high=std::min(high,gap/m);
                else if(m<-.0000001f)low=std::max(low,gap/m);
                else if(gap<0)high=low;
            }
            if(high>low&&count<36)
                edges[count++]={world(step(p,d,low)),world(step(p,d,high)),i,j};
        }
        for(auto& face:faces)face.normal=world(face.normal);
    }
    // The soil round the foot: heaped against the upslope side, washed out below, a damp seam where stone and soil meet. The sun is the light it leans to.
    inline void seat(V delta,V up,V sun,F pixelSize,float fade,V& color)const{
        const V p=delta*inverse;F gap(-9.f);for(const auto& face:faces)gap=hi(gap,dot(p,V(face.normal))-face.extent);
        gap=gap+.10f*noise(p*2.9f+V(ground)*7.f)+.05f*noise(p*8.3f);
        const F first_=smooth(.75f,.06f,gap)*smooth(.55f,.16f,pixelSize*inverse)*fade,step_=smooth(.004f,.012f,first_),near=smooth(.75f,.06f,gap)*smooth(.55f,.16f,pixelSize*inverse)*fade*step_;if(!any(near>0.f))return;
        const V n(ground),fall=n-up*dot(n,up);const F S=sqrtF(dot(fall,fall)+1.e-8f),grade=smooth(.05f,.34f,S);
        V out=p-n*dot(p,n);out=out*(1.f/sqrtF(dot(out,out)+1.e-6f));const F down=dot(out,fall)*(1.f/S);
        const F lean=near*(.13f+grade*(.36f*hi(0.f,-down)-.44f*hi(0.f,down))),flat=hi(.16f,dot(n,sun));
        const F turned=hi(0.f,(flat+lean*dot(out,sun))*(1.f/(flat*sqrtF(1.f+lean*lean))));
        color=color*(lo(F(brightest),hi(F(.62f),1.f+.60f*(turned-1.f)))*(1.f-.16f*smooth(.16f,.0f,gap)*near));
    }
    inline F projected(V delta)const{
        V p=delta*inverse;
        F extent=dot(p,p);
        auto active=extent<6.25f;
        if(!any(active))return F(0);
        F signedGap[14];
        for(int i=0;i<14;i++)signedGap[i]=dot(p,V(faces[i].normal))-faces[i].extent;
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
