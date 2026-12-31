#pragma once
#include <cstdint>
#include "habitat-craft.hpp"
#include "habitat-material.hpp"

namespace peri::metropolis {
// Dimensions are metres. The parcel is centered at grade on p. Local +Y
// is up, +X spans width and the public frontage faces +Z. Positive yaw
// rotates +Z toward +X. Occupancy is a fraction in [0,1].
// family: 0 mixed, 1 residential, 2 civic, 3 rail, 4 cargo, 5 research,
// 6 refinery, 7 tower. Detail progresses from massing (0), skyline (1),
// building (2), street (3) and pedestrian (4).
struct Parcel {
    uint64_t seed;
    colonies::Pt p;
    double width,depth,height,yaw;
    int family,style;
    double occupancy;
    uint32_t detail;
    // Civic ribbons use local +Z toward the public street. A set bit
    // means the corresponding flank has an occupied neighbour at the
    // exact parcel edge. Datum measures the tangent coordinate at the
    // centre of this parcel, in metres along increasing local X.
    int join=0;                  // 1 on -X, 2 on +X
    double datum=0.;
    // Shared local crest elevation at the west (-X) and east (+X)
    // seams, metres over grade. Zero chooses a lower storefront tie.
    float west=0,east=0;
    int world=-1;               // Local planetary climate, if known.
};
inline void developParcel(yard::Kit& out,const Parcel& lot);
}
#include "habitat-courts.hpp"
