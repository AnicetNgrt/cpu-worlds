#pragma once
// The separable weights on a 2 by 2 square sum to one. A repeated
// volume needs just one ray if the contributing cells form a rectangle.
// Fold columns in each row first. Two equal columns also fold along y
// exactly when both rows merged the same horizontal support. In an L
// the third corner retains its own weight instead of a whole second row.
struct TileSupport {
    static constexpr unsigned across(int k){return 1u<<(8+(k&1));}
    static constexpr unsigned down(int k){return 1u<<(10+k);}
    template<class Same> static inline unsigned fold(Same same){
        const bool horizontal[2]={same(1,0),same(-1,0)};
        unsigned result=0;
        for(int i=0;i<2;++i){
            if(horizontal[i])result|=across(i);
            const int dy=1-2*i;
            if(!same(0,dy))continue;
            for(int j=0;j<2;++j){
                if(horizontal[j]==same(1-2*j,dy))result|=down(2*i+j);
            }
        }
        return result;
    }
    // A ray centred on a bisector has a single owner, also at the exact
    // intersection of the bisectors. Assign ties to the lower index.
    template<class Bits> static inline Bits duplicate(int k,Bits x,Bits y,Bits right,Bits below){
        return Bits((x&(k&1?~right:right))|(y&(k&2?~below:below)));
    }
};
