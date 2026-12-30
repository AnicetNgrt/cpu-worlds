#pragma once
// The joint has already displaced the terrain and reoriented the
// normal. Use its projected cross-section to sort the surface deposit,
// leaving the physical slope and illumination functions untouched.
struct BedFace {
    F relief=0,edge=0,local=0;
    BedFace(const Surface& bed,V ray,V normal,F width,float depth){
        local=smooth(.093f,.016f,width)*smooth(.008f,.314f,bed.jointGain);
        if(!any(local>0.f))return;
        V slope=bed.jointSlope-normal*dot(bed.jointSlope,normal);
        F grade=dot(slope,slope);
        F stretch=dot(slope,ray)/hi(.07f,-dot(ray,normal));
        F variance=sq(width)*(grade+sq(stretch))*(1.f/12.f);
        F stain=sq(depth)+sq(bed.jointChip);
        relief=local*bed.jointChip/sqrtF(stain+variance);
        edge=local*grade/(.063f+grade)*(stain/(stain+variance));
    }
};
