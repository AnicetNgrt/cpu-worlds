#pragma once
namespace peri::colonies {
// The eye is constant over a primary packet. Only the supporting planes
// violated by that eye can supply a positive entry root. All the others
// need an exit inequality at the winning root, and no quotient except
// within a few ulps of a silhouette. Return -1 for an exit-face solve.
struct LoftEntry {
    template<class Primitive> static int clip(const Primitive& b,V w,F limit,F& near,F& far,V& n){
        const auto& k=b.section;
        const Vec p=b.p;
        const float ax=-k.dx+k.ox,az=-k.dz+k.oz,bx=-k.dx-k.ox,bz=-k.dz-k.oz;
        const float corner=k.x+k.z-k.cut;
        const float bias=.02f;
        struct Plane{F slope;float room;int index;};
        Plane planes[10]{
            {w.y,1-p.y,0},{-w.y,1+p.y,0},
            {-w.x+w.y*ax,k.x-(-p.x+p.y*ax),-3},
            {-w.z+w.y*az,k.z-(-p.z+p.y*az),-1},
            {w.x+w.y*bx,k.x-(p.x+p.y*bx),3},
            {w.z+w.y*bz,k.z-(p.z+p.y*bz),1}
        };
        auto edge=[&](int x,int z){
            float taper=-k.dx-k.dz+k.dc-k.ox*x-k.oz*z;
            return Plane{x*w.x+taper*w.y+z*w.z,corner-(x*p.x+taper*p.y+z*p.z),3*x+z};
        };
        planes[6]=edge(-1,-1);planes[7]=edge(-1,1);
        planes[8]=edge(1,-1);planes[9]=edge(1,1);
        F entering(0);near=0.f;
        auto parallel=F(0)>F(1);
#ifdef __clang__
        #pragma clang loop unroll(full)
#elif defined(__GNUC__)
        #pragma GCC unroll 10
#endif
        for(auto& q:planes){
            if(q.room>=0)continue;
            F incline=-q.slope;
            parallel=parallel|(absF(incline)<1.e-37f);
            F start=sel(incline>0,(-q.room)/hi(incline,1.e-15f),1.e16f);
            entering=sel(start>near,float(q.index),entering);
            near=hi(near,start);
        }
        if(any(parallel|(near<bias+.000001f)))return -1;
        auto live=near<limit;
        if(!any(live))return 0;
#ifdef __clang__
        #pragma clang loop unroll(full)
#elif defined(__GNUC__)
        #pragma GCC unroll 10
#endif
        for(auto& q:planes){
            if(q.room<0)continue;
            // The original division is ordered against the winning
            // entry. Test the equivalent product only away from the
            // rounding interval and use the exact quotient at ties.
            F offset=sel(q.slope>0,hi(q.slope,1.e-15f)*near,F(-1));
            F room=q.room;
            if(any(live&(absF(offset-room)<hi(1.e-32f,room*3.59e-7f))))return -1;
            live=live&(offset<room);
        }
        if(!any(live))return 0;
        F x=floorF((entering+1)*F(1.f/3.f)),z=entering-3*x;
        F y=sel(absF(z)<.5f,-k.dx-k.ox*x,
                sel(absF(x)<.5f,-k.dz-k.oz*z,(-k.dx-k.dz+k.dc)-k.ox*x-k.oz*z));
        n=V(x,sel(absF(entering)<.5f,-signCopy(1,w.y),y),z);
        // An outside primary uses far only for the final interval
        // ordering. Preserve valid and empty lanes without synthesizing
        // an exit root for the inside-eye case, handled by hull().
        far=sel(live,F(1.e16f),F(-1.e16f));
        return 1;
    }
};
}
