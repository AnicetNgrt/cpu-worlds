#pragma once
// Included by biomass.hpp in peri::geo. Both the renderer and the flight
// solver test the same neighbouring seed lattice, including the other side
// of a chart fold. A decision never requires generating a neighbouring tile.
namespace standSpace {
constexpr double cell=6.125,shell=.438*cell,R=1.e7;
constexpr double gap=.003,largest=1.65;
inline uint32_t mix(uint32_t s){
    s^=s>>16;s*=0x7feb352du;s^=s>>15;s*=0x846ca68bu;return s^(s>>16);
}
struct Seed {
    uint32_t code;
    double x,y,z;
    double draw(){code=mix(code+2992727u);return double(code>>8)*(1./16777216.);}
    Seed(int i,int j,int k,uint32_t key):code(key){
        x=cell*(i+.5+(draw()-.5)*.844);
        y=cell*(j+.5+(draw()-.5)*.844);
        z=cell*(k+.5+(draw()-.5)*.844);
    }
    double radius()const{return std::sqrt(x*x+y*y+z*z);}
    // The azimuth is a seed property. Bound the bend in the direction
    // of the other base, including either choice of polar tangent.
    double facing(double r,double a,double b,double c)const{
        double y0=y/r;
        if(std::abs(std::abs(y0)-.96)<1.e-6)return std::sqrt(a*a+b*b+c*c);
        bool cap=std::abs(y0)>.96;
        double i=cap?0.:z,j=cap?-z:0.,k=cap?y:-x;
        double phase=(code>>8)*(6.283185307179586/16777216.);
        double l=(i*a+j*b+k*c),m=((y*k-z*j)*a+(z*i-x*k)*b+(x*j-y*i)*c)/r;
        return std::max(0.,(l*std::cos(phase)+m*std::sin(phase))/std::sqrt(i*i+j*j+k*k));
    }
};
// Upper bound from timber::habit and succession::grow with full soil,
// stand maturity and water. Substituting reach <= (1-.5 alpine)(1-.75 dry)
// bounds height(age=1)*stout by 1.624*1.123. 50.45 rounds up this
// product times 12.55*1.2*1.835. Keep the actual age and girth draws.
struct Potential {
    double h,g,base;
    explicit Potential(Seed& seed){
        seed.draw(); // type
        double age=seed.draw(),size=.78+.46*seed.draw();
        double growth=(3.25+9.3*std::sqrt(age))*1.2*std::max(1.,.973+.651*age)*(1.354+.481*age*age*age);
        h=growth*size;
        g=std::min(50.45,1.347*growth)*size*(.01+.016*seed.draw());
        base=.012+std::max(g,.38*g+.0057*h);
        seed.draw(); // phase
    }
    double reach(double a)const{
        return .004+std::max({base,.774*g+.008*h*a,.576*g+.045*h*a,
                             .38*g+(.0057+.109*a)*h});
    }
};
// Negative means the other tree won the planting space. Otherwise
// return the permitted fraction of the existing bend in 255ths.
// All three tapers and the full tip sway must fit. A linear taper's
// support on each side of a plane is largest at one of its endpoints.
inline int permit(int i,int j,int k,bool pine,double h,double g){
    constexpr uint32_t X=501125321u,Y=1136930381u,Z=1720413743u;
    uint32_t lattice=uint32_t(i)*X+uint32_t(j)*Y+uint32_t(k)*Z+4580571u;
    Seed tree(i,j,k,mix(lattice));
    double r=tree.radius(),ticket=tree.draw();
    Potential mine(tree);
    double lower=(pine?.004:.008)*h,middle=(pine?.017:.045)*h,tip=(pine?.013:.109)*h;
    double upper=.38*g+.0057*h;
    double span=std::max({mine.base,.774*g+lower,.576*g+middle,upper+tip});
    double limit=2.*(span+gap)-mine.base+largest;
    // Convert horizontal reach back to a safe distance on the unprojected
    // shell. Outside this index radius even a fully grown peer fits.
    double radial=shell+std::abs(r-R),limit2=limit*limit*1.000002+radial*radial;
    double dx=tree.x-cell*(i+.5),dy=tree.y-cell*(j+.5),dz=tree.z-cell*(k+.5);
    double offset=std::max({std::abs(dx),std::abs(dy),std::abs(dz)});
    int n=1;
    while(((n+.578)*cell-offset)*((n+.578)*cell-offset)<limit2)++n;
    auto near=[](int s,double at){
        if(!s)return 0.;
        double v=(std::abs(s)-.422)*cell-(s<0?-at:at);
        return v*v;
    };
    double fraction=1.;
    for(int z=-n;z<=n;z++)for(int y=-n;y<=n;y++){
        double yz=near(z,dz)+near(y,dy);
        if(yz>=limit2)continue;
        for(int x=-n;x<=n;x++){
            if(!(x|y|z)||near(x,dx)+yz>=limit2)continue;
            uint32_t key=mix(lattice+uint32_t(x)*X+uint32_t(y)*Y+uint32_t(z)*Z);
            Seed peer(i+x,j+y,k+z,key);
            double other=peer.draw();
            if(other>.858)continue;
            double a=peer.x-tree.x,b=peer.y-tree.y,c=peer.z-tree.z;
            double d2=a*a+b*b+c*c;
            if(d2>=limit2)continue;
            double s=peer.radius();
            if(std::abs(s-R)>shell)continue;
            double chord=(d2-(s-r)*(s-r))*(R*R/(s*r));
            if(chord>=limit*limit)continue;
            Potential side(peer);
            if(chord<(mine.base+side.base)*(mine.base+side.base)){
                // Prefer the better establishment rank. The signed
                // lattice offset orders even exact ties consistently.
                if(other<ticket||(other==ticket&&(z?z:y?y:x)<0))return -1;
                continue;
            }
            double d=std::sqrt(chord),width=.5*(d+mine.base-side.base)-gap;
            if(width>=span)continue;
            double toward=tree.facing(r,a,b,c)*R/(s*d);
            if(toward<=0.)continue;
            // Each tree gets half the spare room. Return any part that
            // the neighbour could never reach, for example on opposite
            // bends. The decision stays reciprocal at a tile boundary.
            double incoming=peer.facing(s,-a,-b,-c)*R/(r*d);
            width=std::max(width,d-side.reach(incoming)-gap);
            auto clip=[&](double radius,double turn){
                if(width<radius+fraction*toward*turn)fraction=(width-radius)/(toward*turn);
            };
            clip(.774*g,lower);clip(.576*g,middle);clip(upper,tip);
        }
    }
    return int(255.*std::clamp(fraction,0.,1.));
}
}
