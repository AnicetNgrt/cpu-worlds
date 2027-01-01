#pragma once
// Included after Stratum, inside peri::geo. Only the frame object makes
// these reductions. There is no second terrain generator or baked table.
#ifdef PART_FRAME
namespace mineralarea {
struct Pair {
    double sum=0,square=0;
    void put(double x){sum+=x;square+=x*x;}
    double variance(double n)const{double mean=sum/n;return std::max(0.,square/n-mean*mean);}
    Pair operator+(const Pair& b)const{return {sum+b.sum,square+b.square};}
};
struct Moment {
    Pair height,pigment,vein,exposed,wear;
    double elevation=0,tangent=0,rock=0,grain=0,sediment=0,fine=0;
    double residual=0,transfer=0,single=0;
    Moment operator+(const Moment& b)const{
        return {height+b.height,pigment+b.pigment,vein+b.vein,exposed+b.exposed,wear+b.wear,
            elevation+b.elevation,tangent+b.tangent,rock+b.rock,grain+b.grain,
            sediment+b.sediment,fine+b.fine,residual+b.residual,
            transfer+b.transfer,single+b.single};
    }
    Spectrum read(double count)const{
        return {float(elevation/count),float(height.variance(count)),float(tangent/count),
                float(pigment.variance(count)),float(vein.sum/count),float(vein.variance(count)),
                float(rock/count),float(grain/count),float(sediment/count),float(fine/count)};
    }
    Loss correction(double count)const{
        return {float(height.variance(count)-exposed.variance(count)),float(wear.variance(count)),
                float((tangent-residual)/count),float(transfer/count)};
    }
};
struct Vector {
    double x=0,y=0,z=0;
    Vector operator+(Vector b)const{return {x+b.x,y+b.y,z+b.z};}
    Vector operator-(Vector b)const{return {x-b.x,y-b.y,z-b.z};}
    Vector operator*(double s)const{return {x*s,y*s,z*s};}
    double dot(Vector b)const{return x*b.x+y*b.y+z*b.z;}
    double slope(Vector n)const{
        const double vertical=dot(n);
        return std::max(0.,dot(*this)-vertical*vertical);
    }
};
struct Leaf {
    Vector gradient{},wear{};
    double unit=0,height=0,cut=0,grain=0,sediment=0,fine=0,vein=0,rock=0;
};
struct Columns {
    std::array<Moment,octaves> from{};
    Columns operator+(const Columns& b)const{
        Columns sum;
        for(int k=0;k<octaves;++k)sum.from[k]=from[k]+b.from[k];
        return sum;
    }
    using Stack=std::array<Leaf,octaves>;
    static Stack materialize(Vector n,int id,bool folded){
        const auto position=n*(planets[id][0]*1.e6);
        Vec prior{};
        double previous=0;
        Stack stack{};
        lithosphere::Location crust{};
        crust.evolved=folded?1.:0.;
        minerals::Bedding<float> bed;
        for(int k=0;k<octaves;++k){
            Stratum s{};
            previous=s.source(id,k,position.x,position.y,position.z,previous,prior,folded?&crust:nullptr);
            auto& m=stack[k];
            m.unit=previous;
            m.height=previous*amplitude(id,k);
            const auto& g=s.gradient;
            if(minerals::exposed(id,k))m.gradient={g.x,g.y,g.z};
            if(id==0&&k==10)m.gradient=m.gradient*minerals::curve(0.f,.68f,s.origin);
            const float tint=s.kind>=9&&s.kind<15?0.f:s.originTint;
            // Keep the full warp as input to the next band even when
            // this layer is covered. Overlap is resolved at the site.
            if(s.kind==3)m.rock=std::max(0.,previous);
            if(k>=4)m.grain=tint*minerals::grainWeight(k);
            if(minerals::carries(s.kind)){
                m.fine=minerals::worn(tint)*minerals::age(k);
                if(k>=4)m.sediment=tint*minerals::sedimentWeight(k);
            }
            bed.add(id,k,s.kind,tint,[&](float v){m.vein=v;});
            if(id==0&&(k==11||k==12)){
                // Native carrier at the same lattice address and phase.
                // Its derivative must include the warp by the older band.
                auto raw=scalar(0,uint32_t(s.salt),s.phaseX,s.phaseY,s.phaseZ);
                Vector u{s.axisU.x,s.axisU.y,s.axisU.z},v{s.axisV.x,s.axisV.y,s.axisV.z};
                Vector w{s.axisW.x,s.axisW.y,s.axisW.z},p{prior.x,prior.y,prior.z};
                const Vector slope=(u*raw.u+v*raw.v+w*raw.w+p*(.391*raw.u-.277*raw.v+.197*raw.w))*s.amp;
                const double base=minerals::carrier(k);
                m.cut=(m.height-s.amp*base*tint)*minerals::loss(k);
                m.wear=(m.gradient-slope*base)*minerals::loss(k);
            }
            prior={g.x/s.amp,g.y/s.amp,g.z/s.amp};
        }
        return stack;
    }
    void add(Vector n,int id,bool folded){
        add(n,materialize(n,id,folded));
    }
    void add(Vector n,const Stack& stack){
        // Reduce from the smallest physical detail toward the planet.
        // Aggregate the joint signal, including correlated warps,
        // displacements, pigment and overlap of adjacent fractures.
        Leaf all;
        for(int k=octaves-1;k>=0;--k){
            auto& a=from[k];
            const auto& m=stack[k];
            a.elevation+=m.unit;
            all.gradient=all.gradient+m.gradient;
            all.wear=all.wear+m.wear;
            all.height+=m.height;all.cut+=m.cut;
            all.grain+=m.grain;all.sediment+=m.sediment;all.fine+=m.fine;
            all.vein=std::max(all.vein,m.vein);all.rock=std::max(all.rock,m.rock);
            a.height.put(all.height);a.tangent+=all.gradient.slope(n);
            a.exposed.put(all.height-all.cut);a.wear.put(all.cut);
            a.residual+=(all.gradient-all.wear).slope(n);
            a.transfer+=all.wear.slope(n);a.single+=m.wear.slope(n);
            a.pigment.put(minerals::pigment(all.grain,all.sediment));
            a.vein.put(all.vein);a.rock+=all.rock;
            a.grain+=all.grain;a.sediment+=all.sediment;a.fine+=all.fine;
        }
    }
};

// Equal solid angle in longitude and sine of latitude. Each tile has
// the same weight. Rotate the subcell lattice per tile to avoid aligned
// meridians. Reduction order is fixed across all worker thread counts.
constexpr int side=32,sites=256;
using Tree=footprint::Parents<side>;
inline void sample(Columns& tile,int x,int y,int id,bool folded){
    const unsigned shift=mixBits(unsigned(y*side+x));
    for(unsigned i=0;i<sites;i++){
        const double u=double((i*159u+shift)%sites+.5)/sites;
        const double v=(i+.5)/sites;
        const double z=((y+v)*2./side)-1.;
        const double r=std::sqrt(1.-z*z),a=(x+u)*(6.283185307179586/side);
        tile.add({r*std::cos(a),r*std::sin(a),z},id,folded);
    }
}
}
IN_FRAME Population measureStrata(){
    using namespace mineralarea;
    Population result{};
    constexpr int area=side*side;
    constexpr int count=area*sites;
    auto cells=std::make_unique<Columns[]>((Population::worlds+1)*area);
    // This runs before main. Starting a persistent OpenMP pool here
    // would bypass the caller's thread setup and accounting.
    for(int i=0;i<(Population::worlds+1)*area;i++){
        const int row=i/area;
        mineralarea::sample(cells[i],i%side,i/side%side,row%Population::worlds,row==Population::worlds);
    }
    auto parents=std::make_unique<Columns[]>(Tree::count);
    for(int row=0;row<=Population::worlds;row++){
        const auto leaf=[&](int x,int y)->const Columns&{return cells[row*area+y*side+x];};
        Tree::collect(parents.get(),leaf);
        const auto& root=parents[Tree::count-1].from;
        auto& table=row==Population::worlds?result.continent:result.body[row];
        for(int k=0;k<octaves;k++){
            table[k]=root[k].read(count);
            if(!row)result.loss[k]=root[k].correction(count);
        }
        if(!row)result.ripple=float(root[11].single/(count*minerals::loss(11)*minerals::loss(11)));
    }
    return result;
}
#endif
