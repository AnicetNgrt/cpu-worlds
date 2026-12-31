#pragma once
// The rays through a sun's disc are parallel over the town. Set them up once
// for the view. Boxes only rule out rays, they never substitute a shadow.
#include <cmath>

namespace civcity {
template<class Point> struct SolarDisc {
    Point ways[40], sun, a, b;
    struct Bound {
        Point middle;
        double x, y, z;
    } houses, moving;
    double slope;
    bool closed;

    template<class Forms> void start(Point s, double radius, Point low, Point high, bool carved, const Forms& forms) {
        sun = s;
        a = (std::abs(s.y)<.9 ? Point{0,1,0} : Point{1,0,0}).cross(s).unit();
        b = s.cross(a);
        slope = std::abs(radius)*1.00001 + 1e-8;
        closed = !carved && s.dot(s)>.99999 && s.dot(s)<1.00001;
        auto envelope = [&](Point lo, Point hi) {
            Point mid = (lo+hi)*.5, half = (hi-lo)*.5;
            auto reach = [&](Point d) {return std::abs(d.x*half.x) + std::abs(d.y*half.y) + std::abs(d.z*half.z) + .1;};
            return Bound{mid, reach(a), reach(b), reach(s)};
        };
        houses = envelope(low,high);
        moving = forms.node.empty() ? houses : envelope(forms.node[0].lo,forms.node[0].hi);
        auto way = [&](double r, double q) {return (s+a*(radius*r*std::cos(q))+b*(radius*r*std::sin(q))).unit();};
        ways[0] = ways[7] = way(0,0);
        for(int i=0;i<6;++i)ways[i+1] = way(.9,i*M_PI/3);
        for(int i=0;i<30;++i)ways[i+8] = way(std::sqrt((i+.5)/30),2.399963*i);
        ways[38] = ways[39] = ways[32];
    }
    bool misses(Point p, const Bound& box) const {
        const Point c = box.middle-p;
        // The transverse distance to any ray is at most slope per metre
        // along the central ray. Use the far side of the entire box.
        const double z = c.dot(sun)+box.z;
        return z<0 || std::abs(c.dot(a))>box.x+slope*z || std::abs(c.dot(b))>box.y+slope*z;
    }
};
}
