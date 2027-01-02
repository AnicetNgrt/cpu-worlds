#pragma once
#include "../core.h"
#include <cmath>

namespace peri::stones {
// The grain and its mineral tag travel together in a Blade. Only the
// fractional shape draw belongs to the geometric construction. A changed
// pigment must never reverse one of its half spaces.
inline float shapeDraw(float code){
    if(code>=4.f)code-=4.f*std::floor(code*.25f);
    if(code>=3.f)return code-3.f;
    if(code>=2.f)return code-2.f;
    return code;
}

// Emit each pair of opposite planes once. Receivers that need individual
// faces expand them using faces(). Clipping, solar transport, projection
// onto a bed and displacement of a stream all use this same construction.
struct Form {
    float radius,height,shape,worn;
    template<class Pair,class Cap> constexpr void describe(Pair pair,Cap cap)const{
        pair(Vec{1,0,0},radius*.942f);
        pair(Vec{0,1,0},radius*(.56f+.38f*shape));
        pair(Vec{.78f,.62578f,0},radius*(.891f-.174f*shape)*worn);
        pair(Vec{.5145f,-.85749f,0},radius*(.623f+.219f*shape)*worn);
        pair(Vec{0,0,1},height*.94f);
        cap(Vec{.422f,.208f,.883f},(height*.513f+radius*.208f)*worn);
        cap(Vec{-.55f,.464f,.694f},(height*(.603f-.35f*shape)+radius*.374f)*worn);
        cap(Vec{-.202f,-.59f,.782f},(height*(.52f+.128f*shape)+radius*.171f)*worn);
        cap(Vec{.576f,-.61f,.545f},(height*.36f+radius*.467f)*worn);
    }
    template<class Emit> constexpr void faces(Emit emit)const{
        describe([&](Vec n,float h){emit(n,h);emit({-n.x,-n.y,-n.z},h);},
                 [&](Vec n,float h){emit(n,h);});
    }
    static constexpr int count(){
        int n=0;
        Form{1,1,0,1}.faces([&](Vec,float){++n;});
        return n;
    }
};
inline constexpr int planes=Form::count();
}
