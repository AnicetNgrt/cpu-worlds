#pragma once
// Included after Solid and Quad in each structure kit. A local boundary has
// one definition whether it clips a camera ray, an aperture or a light beam.
namespace boundary {
template<class Sink,class Origin,class Direction>
__attribute__((always_inline)) inline void loftSides(const double* k,Sink& s,const Origin& p,const Direction& d){
    for(int i:{-1,1}){
        s.plane({double(i),-k[2]-k[4]*i,0},k[0],p,d);
        s.plane({0,-k[3]-k[5]*i,double(i)},k[1],p,d);
        if(k[6]>0||k[7]!=0)for(int j:{-1,1})
            s.plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6],p,d);
    }
}

// Shape parameters are in the solid's unit box. A groin vault removes
// the union of two barrels. A pointed arch removes their intersection.
struct Wall {
    int kind;
    const double* k;
    template<class Item> explicit Wall(const Item& q):kind(q.kind),k(q.s){}
    bool rounded()const{
        return (kind==Arch&&k[6]>0)||(kind==Shell&&k[5]>0);
    }
    bool parabolic()const{
        return kind==Arch&&k[6]<=0&&k[5]>0;
    }
    bool pointed()const{
        return kind==Arch&&k[6]<=0&&!parabolic()&&k[4]>0;
    }
    Quad outside()const{
        return kind==Shell?Quad({0,k[4],0},{k[5],k[6],k[7]}):Quad({k[4],k[5],0},{k[6],k[7],0});
    }
    Quad opening()const{
        return kind==Shell?Quad({0,k[0],0},{k[1],k[2],k[3]}):Quad({k[0]-(pointed()?k[4]:0),k[1],0},{k[2],k[3],0});
    }
    Quad other()const{
        return kind==Groin?Quad({0,k[5],k[4]},{0,k[7],k[6]}):Quad({k[0]+k[4],k[1],0},{k[2],k[3],0});
    }
};
}
