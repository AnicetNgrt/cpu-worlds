// Inside Garden. Keep a second affine frame on the inhabited shell.
// At 200 km one float step at the eye already spans 1.56 cm. Resolve
// the pixel's two tangent coordinates in this frame before intersecting
// a branch, so the error scales with the stand depth, not the range.
struct Focus {
    float plane=0.f;
    float pixel=0.f;
    int w=0,h=0;
    Vec across{},vertical{},forward{};
    double pin[3]{};
    bool active()const{return plane>0.f;}
    void aim(const Camera& c,const double* eye,double radius,double distance){
        plane=0.f;
        pixel=c.tanHalf/c.h;
        // Below the local tree cap all work already uses small eye
        // coordinates. At 2^-14 the angular quantisation is below one
        // thousandth of a pixel per ulp. A plane at the same cap joins
        // the eye continuously as the observer descends.
        double r=radius+10575.;
        if(pixel>=0x1p-14f||distance<=r)return;
        double radial=-(eye[0]*c.forward.x+eye[1]*c.forward.y+eye[2]*c.forward.z);
        double square=(distance-r)*(distance+r);
        double discriminant=radial*radial-square;
        if(!(radial>0.))return;
        // A central ray outside the shell can still have inhabited
        // peripheral rays. At grazing incidence use closest approach.
        plane=discriminant>0.?float(square/(radial+std::sqrt(discriminant))):float(radial);
        forward=c.forward;across=c.right;vertical=c.up;w=c.w;h=c.h;
        pin[0]=eye[0]+double(plane)*forward.x;
        pin[1]=eye[1]+double(plane)*forward.y;
        pin[2]=eye[2]+double(plane)*forward.z;
    }
    // A grazing telephoto view can contain both a nearby root and
    // trees tens of kilometres down the same axis. Centre each resolved
    // skeleton on its own plane. Subtract the origin in doubles before
    // constructing any joint, branch or bud.
    Vec target(const Camera& c,const double* eye,const double* root){
        double x=root[0]-eye[0],y=root[1]-eye[1],z=root[2]-eye[2];
        forward=c.forward;across=c.right;vertical=c.up;w=c.w;h=c.h;
        pixel=c.tanHalf/c.h;
        plane=std::max(1.f,float(x*forward.x+y*forward.y+z*forward.z));
        return {float(x-double(forward.x)*plane),float(y-double(forward.y)*plane),
                float(z-double(forward.z)*plane)};
    }
    Vec camera(Vec p)const{
        return active()?step(p,forward,plane):p;
    }
    struct Packet {
        V shift=V(0);
        F extra=0.f;
        float origin=0.f;
    };
    F travel(F t,const Packet* offset)const{
        return offset?offset->origin+(t+offset->extra):t;
    }
    Packet at(int x,int y)const{return at(x,y,plane);}
    Packet at(int x,int y,float anchor)const{
        F lane;
        for(int i=0;i<rays;++i)lane.v[i]=float(1+2*i);
        F a=(lane+F(2*x-w))*pixel;
        float b=float(h-2*y-1)*pixel;
        F p=a*a+b*b;
        // |forward + a right + b up| - 1 without cancellation.
        return {V(across)*(a*anchor)+V(vertical)*(b*anchor),
                p*(anchor/(sqrtF(1.f+p)+1.f)),anchor};
    }
};
Focus focus;
