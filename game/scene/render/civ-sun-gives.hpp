// Bit 0: the main sun, bit 1: the second. A cleared bit means that fieldAt() gives exactly nothing from this sun anywhere in the town, so nobody uses its shadow rays.
// up: the town's upright in the planet's axes; metres: height of its highest point; wide: half its width as an angle. Above the clouds of Aurelia things have a light of their own: always both.
extern "C" __attribute__((used)) int civSunGives(int body,const double* up,double metres,double wide){
    using namespace peri;if(body<0||body>4||body==1)return 3;
    const float u0=float(up[0]),u1=float(up[1]),u2=float(up[2]);const V n0{F(u0),F(u1),F(u2)};int bits=0;
    for(int k=0;k<2;++k){
        const V s=k?sunlight():key();const F mu=dot(n0,s);const V side=s-n0*mu;const F l=len(side);
        const V n=any(l<1.e-4f)?n0:norm(n0+side*(F(float(std::tan(wide+.003)))/l));const F high=dot(n,s);V got(0);
        if(body==0){const V sent=k?radiometry::amber():radiometry::primary();const F z=hi(0.f,F(float(metres))*1.e-6f-.00779f);
            const V a=foliage::boundary::gas(high,k!=0),b=radiometry::beam(0,n,z,high,k?.0029f:.0055f,0.);got=sent*V(hi(a.x,b.x),hi(a.y,b.y),hi(a.z,b.z));}
        else {struct Keep {int was=civcitydraw::here;const geo::Frame* land=civcitydraw::landFrame;~Keep(){civcitydraw::here=was;civcitydraw::landFrame=land;}} keep;
            civcitydraw::here=body;civcitydraw::landFrame=nullptr;foliage::Field q;civcitydraw::otherWorld(q,n,F(float(metres)),0);got=k?q.red:q.keyLight;}
        if(any((got.x+got.y+got.z)>.9e-6f))bits|=1<<k;
    }
    return bits;
}
