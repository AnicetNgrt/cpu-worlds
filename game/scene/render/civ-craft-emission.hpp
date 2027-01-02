// Included by craft.hpp inside namespace craft. Geometry and emission are
// selected from the same immutable Piece for a first ray and its footprint.
inline bool emits(const Piece& p){return p.glow>0||p.kind==Lamp||p.kind==Screen;}
inline P diffuser(const Piece& p){
    return p.kind==Lamp?P{.75,.72,.66}:p.kind==Screen?P{.02,.025,.03}:kinds[p.kind].bare;
}
inline bool strip(const Piece& p){
    return p.kind==Lamp&&p.shape==Exact&&p.s.kind==civ::Cylinder&&p.s.h.y>=.12&&p.s.h.x<=.02;
}
inline constexpr double dotPitch=.006;
// Integrate active display dots across the clipped opening. Dots occupy
// the lower half of a row. A point query uses exactly the same predicate.
inline double display(const Piece& p,P at,double pitch){
    constexpr double width=1.5*dotPitch,height=2*dotPitch;
    const auto on=[&](double i,double j){return hash(i,j,p.id&4095)>.45;};
    if(!(pitch>0.))
        return (at.y-height*std::floor(at.y/height)<dotPitch&&
                on(std::floor(at.x/width),std::floor(at.y/height)))?1.:0.;
    const P h=p.shape==RoundBox?p.h:p.s.h,centre=p.shape==RoundBox||p.shape==Exact?P{}:p.h;
    const double x=std::max(centre.x-h.x,at.x-pitch*.5),y=std::max(centre.y-h.y,at.y-pitch*.5);
    const double right=std::min(centre.x+h.x,at.x+pitch*.5),top=std::min(centre.y+h.y,at.y+pitch*.5);
    if(!(right>x&&top>y))return display(p,at,0.);
    double active=0;
    for(double j=std::floor(y/height);j*height<top;j+=1.){
        const double h=std::min(top,j*height+dotPitch)-std::max(y,j*height);
        if(h<=0.)continue;
        for(double i=std::floor(x/width);i*width<right;i+=1.)
            if(on(i,j))active+=h*(std::min(right,(i+1)*width)-std::max(x,i*width));
    }
    return active/((right-x)*(top-y));
}
template<class Pose> inline void publish(const Piece& p,const Pose& to,double relief){
    const bool exact=p.shape==Exact;
    // Bent bodies keep their local box centre in h and half sizes in
    // s.h. Use the same enclosure as Craft::hold for every shape.
    const auto b=exact?to.child(p.s.c,p.s.u,p.s.v,p.s.w):
        to.child(p.shape==RoundBox?p.f.b:p.f.b+p.f.out(p.h),p.f.x,p.f.y,p.f.z);
    const P h=p.shape==RoundBox?p.h+P{relief,relief,relief}:p.s.h;
    const P x=b.x*h.x,y=b.y*h.y,z=b.z*h.z;
    // All visibility, housing cutouts and rounded edges are still traced.
    // A nonuniform screen or a separately calibrated strip is never pooled
    // by the intensity of a uniform diffuser.
    const double shape=!exact?0.:p.s.kind==civ::Oval?1.:p.s.kind==civ::Cylinder?2.:0.;
    const P colour=mul(p.tint,diffuser(p))*(p.glow*4);
    const double power=std::max({colour.x,colour.y,colour.z});
    const double hull[]={b.at.x,b.at.y,b.at.z,x.x,x.y,x.z,y.x,y.y,y.z,z.x,z.y,z.z,
        shape,p.kind==Screen?dotPitch:0.,p.kind==Screen||strip(p)||relief>0.?0.:power};
    b.visit(b.context,hull);
}
