#pragma once
// The blended orbital trace must approach the same intersection as
// the polar trace at its lower boundary. A single residual prediction
// can be several detector widths from the signed contact on a scarp.
IN_GROUND F polarEndpoint(const Frame& frame,const Horizon& horizon,const Ray& ray,
                       const Horizon::Interval& interval)
#ifdef PART_GROUND
{
    F x=hi(.00001f,interval.guess);
    F dc=hi(.081f,interval.fall);
    Point p=ray.at(x);
    F footprint=hi(.00001f,x*horizon.key.projection);
    F altitude=horizon.pressure.sampleBed(frame,p.dp,x,footprint);
    F residual=frame.clearance+p.delta-altitude;
    F next=lo(hi(x+residual/dc,interval.t0*.944f),interval.t1*1.061f);
    F x0=x;
    x=sel(interval.t0<.0000001f,x+residual,next);
    // A bounded secant correction resolves rocks between profile
    // radii. Use the denser radial lattice on higher passes.
    F confidence=1;
    for(int q=0;q<3;q++){
        // Stop individual lanes coherently. A neighboring hard ray may
        // prolong the packet, but cannot re-enable a converged ray.
        F weight=lo(confidence,smooth(q==2?.21f:.03f,q==2?.61f:.12f,absF(residual)/footprint));
        confidence=weight;
        if(!any(weight>0))break;
        p=ray.at(x);
        footprint=hi(.00001f,x*horizon.key.projection);
        F f=frame.clearance+p.delta-horizon.pressure.sampleBed(frame,p.dp,x,footprint);
        F dx=x-x0;
        F inverse=dx/hi(.0000001f,sq(dx));
        F angle=hi(.106f,lo(3.21f,(residual-f)*inverse));
        F trust=hi(.0001f,footprint*(q?.83f:1.75f)+absF(dx)*1.12f);
        F step=f/(.081f*dc+.919f*angle);
        x0=x;residual=f;
        x=x+lo(trust,hi(-trust,step))*weight;
    }
    return x;
}
#else
;
#endif
