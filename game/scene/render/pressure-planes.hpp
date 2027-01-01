// Distances in megametres. A direction and a signed coordinate select
// planes in the atmosphere. Lens width, tile size and the interval clipped
// by the observer or the scene never select a different pressure profile.
struct PressureGrid {
    static constexpr int hop=4;
    static constexpr float spacing=4*.00184f;
    static constexpr float parcel=.5f*spacing,guide=hop*parcel;

    const F eye,major,inverse;
    PressureGrid(F origin,F direction):
        eye(sel(direction<0,-origin,origin)),
        major(hi(.25f,absF(direction))),inverse(1.f/major){}

    F first(F start)const{
        // Round back to a complete pair of guide endpoints. Include
        // the adjacent cell within the error of the dot product.
        const F knot=(eye+start*major)*(1.f/spacing);
        return floorF(knot*(1.f/hop)-.008f/hop)*float(hop);
    }
    F at(F knot)const{return (knot*spacing-eye)*inverse;}
    F period()const{return spacing*inverse;}

    struct Section {
        F centre,from,length;
        // First moment of the visible segment about the centre of
        // the entire parcel. Both this and length are additive.
        F moment()const{return length*(from+.5f*length-centre);}
    };
    Section section(F knot,F front,F back,F start,F end,Mask live)const{
        const F a=at(knot),b=at(knot+1);
        const F t=(hi(front,a)+lo(back,b))*.5f;
        const F clip=hi(start,a);
        return {t,clip,mask(lo(hi(0.f,b-clip),hi(0.f,end-clip)),live)};
    }
};
