#pragma once
// Test one original camera ray at sixteen increasing ranges. The earlier
// spoke and the coarse pressure cell are proposals only. They cannot
// replace a solved endpoint without a front-facing dry sign change on
// this ray. An unresolved interval always retains the original result.
inline float earlierDryContact(const Frame& frame,const Horizon& h,const Ray& source,
                         int i,float lo_,float hi_,float limit,F pixel){
    const V direction(source.ray.x.v[i],source.ray.y.v[i],source.ray.z.v[i]);
    const Ray one(frame,direction,pixel);
    const F index=_mm512_setr_ps(0.f,1.f,2.f,3.f,4.f,5.f,6.f,7.f,8.f,9.f,10.f,11.f,12.f,13.f,14.f,15.f);
    float a=lo_,b=std::min(hi_,limit),fa=0,fb=0;
    for(int pass=0;pass<4;++pass){
        if(!(a>0.f&&b>a))return limit;
        F t=a+(b-a)*(index*(1.f/15.f));
        t.v[15]=b;
        auto p=one.at(t);
        F bed=h.pressure.sampleBed(frame,p.dp,t,hi(.00001f,t*h.key.projection));
        F gap=frame.clearance+p.delta-bed;
        unsigned hit=_mm512_cmp_ps_mask(gap.v,F(0.f).v,_CMP_LE_OQ);
        if(!hit){
            if(pass>=2)return limit;
            // A grazing screen ray can dip through the crest and emerge
            // again between two samples. Revisit the narrowest positive
            // clearance. Only a measured sign change may select a hit.
            int least=0;
            for(int j=1;j<16;++j)if(gap.v[j]<gap.v[least])least=j;
            if(least==0||least==15||gap.v[least] > (b-a)/15.f)return limit;
            a=t.v[least-1];b=t.v[least+1];
            continue;
        }
        int n=__builtin_ctz(hit);
        if(!n){
            // If already underground, try one span nearer the eye.
            if(pass)return limit;
            const float length=b-a;
            b=a;a=std::max(.00001f,a-length);
            continue;
        }
        a=t.v[n-1];b=t.v[n];fa=gap.v[n-1];fb=gap.v[n];
        if(!(fa>0.f&&fb<=0.f&&bed.v[n]>frame.low))return limit;
        if((b-a)<.03f*a*h.key.projection){
            float s=fa/std::max(1.e-10f,fa-fb);
            return std::min(limit,a+(b-a)*s);
        }
    }
    if(!(fa>0.f&&fb<=0.f))return limit;
    return std::min(limit,a+(b-a)*(fa/std::max(1.e-10f,fa-fb)));
}
