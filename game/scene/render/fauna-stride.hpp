#pragma once
#include "fauna-reserve.hpp"

namespace peri::fauna::stride {
// C1 envelope, exact outside the blend interval.
inline double larger(double x,double y,double band){
    double t=std::max(0.,band-std::abs(x-y));
    return std::max(x,y)+(.25/band)*t*t;
}

// A sliding shoulder blade and the coxa can shift inside the socket.
// Only the muscular attachment travels, the bones are inextensible.
inline D preload(D root,D foot,double reach){
    D step=foot-root;
    double length=step.length();
    double extension=larger(0.,length-.979*reach,.074*reach);
    return root+step*(extension/std::max(length,1.e-7));
}

// Three rigid links with a preferred share of flexion at each hinge.
// Start from the straight-leg reach and apportion the spare length as
// squared distances. Both triangles close identically at every phase.
inline void ungulate(double a,double b,double c,bool front,D root,D ankle,D bend,D& elbow,D& hock){
    D delta=ankle-root;
    double length=std::max(1.e-6,delta.length());
    D axis=delta*(1./length);
    D outward=(bend-axis*axis.dp(bend)).unit();
    const double chord=(b+c)*(b+c);
    const double spare=std::max(0.,chord-(length-a)*(length-a));
    // Keep an open elbow on touchdown, then let the wrist fold in
    // swing without curtailing the lower bone or reversing the knee.
    double cosA=1.-(front?.666:.662)*spare/(2.*length*a);
    cosA=larger(cosA,front?.331:.261,.127);
    double along=a*cosA;
    double arc=std::sqrt(std::max(0.,a*a-along*along));
    elbow=root+axis*along+outward*arc;
    D rest=ankle-elbow;
    double d=std::max(1.e-6,rest.length());
    D down=rest*(1./d);
    double hinge=.5*(d+(b*b-c*c)/d);
    double width=std::sqrt(std::max(0.,b*b-hinge*hinge));
    D normal=(outward*(length-along)+axis*arc)*(1./d);
    hock=elbow+down*hinge-normal*width;
}

// Collector shells articulate at the coxa and the tarsus. Two equal
// links join those hinges. Each outer shield follows a point fixed on
// the corresponding link, including on the uphill return stroke.
inline void collector(int pair,D& socket,D end,D lateral,D& rise,D& knee,D& tibia){
    constexpr double bone=.361;
    socket=preload(socket,end,2.*bone);
    D line=end-socket;
    double run=std::sqrt(std::max(1.e-16,line.sq()));
    D length=line*(1./run);
    D flex=lateral+D{.316*(1.-pair),.817,0};
    flex=(flex-length*length.dp(flex)).unit();
    double a=.5*run;
    double b=std::sqrt(std::max(0.,bone*bone-a*a));
    knee=socket+length*a+flex*b;
    rise=lerp(socket,knee,.56)+(flex*a-length*b)*(.014/bone);
    tibia=lerp(knee,end,.67)+(flex*a+length*b)*(.024/bone);
}
}
