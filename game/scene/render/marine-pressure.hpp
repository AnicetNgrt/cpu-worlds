#pragma once
// The same physical bound used to prevent an ocean floor from hosting
// plants can certify the WATER PRESSURE returned by a terrain probe.
// Keep full final material, refracted relief, ice and wave contacts.
// Included in peri::geo after fields.hpp.
struct MarinePressure {
    #include "deep-floor.hpp"
    float limit2=0,range=0;
    float envelope=0,local=0;
    // A mapped reach may support a high free surface independently of
    // the local bed. Bound the exact quadratic chart used to look it up.
    // Axis::move stays on this polynomial inside 10km. Grouped packet
    // origins, including the recentered mean, lie in the same interval.
    static bool clear(const hydro::Chart& c,double span){
        if(!hydro::trunks::atlas.data)return true;
        if(!c.active||c.edge)return false;
        auto move=[&](const hydro::Chart::Axis& m){
            return span*(std::abs(double(m.a))+std::abs(double(m.b))+
                   span*(std::abs(double(m.c))+std::abs(double(m.d))+std::abs(double(m.e))))+2.;
        };
        double x=move(c.ax),y=move(c.ay);
        if(!(x<32000.&&y<32000.))return false;
        auto bin=[](double t){return int(std::floor(t/double(hydro::width)));};
        for(int j=bin(c.y-y);j<=bin(c.y+y);++j)
            for(int i=bin(c.x-x);i<=bin(c.x+x);++i)
                if(hydro::trunks::present({c.face,c.i+i,c.j+j}))return false;
        return true;
    }
    void prepare(const Frame& f){
        // The clipped datum must be exactly +0 in this world chart.
        // Leave the margin to both the local river and regional profile.
        if(f.id!=0||f.low!=0.f||f.lakeStage>0.f||f.raw> -60.f)return;
        // The entire enclosing disc has a dry-free ceiling. Prove it
        // once per observer. At larger separations the local chart and
        // the regional pressure model still have independent support.
        for(double r:{98304.,65536.,32768.,16384.,9984.,6464.}){
            if(!DeepFloor::absent(f,nullptr,r,true))continue;
            envelope=float((r-3.)*(r-3.));
            double inner=std::min(r,9984.);
            if(clear(f.chart,inner))local=float((inner-3.)*(inner-3.));
            break;
        }
        for(double r:{4096.,1536.,384.}){
            if(!DeepFloor::absent(f,nullptr,r)||!clear(f.chart,r))continue;
            limit2=float((r-2.)*(r-2.));
            range=5780.f/std::max(1.f,f.catchmentScale());
            break;
        }
    }
    // A long lens keeps local drainages active even when the eye
    // and receiver occupy different 4 km tiles. Use the same projection
    // and packet test as walkBasin. Only the chart's empty-tile path is
    // certified. Face crossings, recentered and split packets can still
    // carry water over a submerged bed.
    static inline bool dryPacket(const hydro::Chart& c,V p){
        F s=p.x,t=p.y,z=p.z;
        c.align(s,t,z);
        if(!c.edge&&!any(hi(absF(s),hi(absF(t),absF(z)))>13.f))
            return !hydro::trunks::present({c.face,c.i,c.j});
        F x=c.x+c.ax.move(s,z),y=c.y+c.ay.move(t,z);
        if(c.edge){
            F u=lo(float(hydro::limit-c.i*hydro::width)-x,float(hydro::limit+c.i*hydro::width)+x);
            F v=lo(float(hydro::limit-c.j*hydro::width)-y,float(hydro::limit+c.j*hydro::width)+y);
            if(any(lo(u,v)<-150.f))return false;
        }
        float px=hydro::value(x),py=hydro::value(y);
        if(!(px> -320000.f&&px<320000.f&&py> -320000.f&&py<320000.f)||
           any(hi(absF(x-px),absF(y-py))>175.f))return false;
        int i=int(std::floor(px*(1.f/hydro::width)));
        int j=int(std::floor(py*(1.f/hydro::width)));
        return !hydro::trunks::present({c.face,c.i+i,c.j+j});
    }
    // Local contact on either side of the water surface. The pressure
    // search needs only the clipped height. Resolve the entire relief,
    // optics and chemistry again at the actual intersection.
    static inline bool nearSea(const Frame& f,V p,F t,F band){
        const auto& q=f.localSea;
        return q.radius2>0.f&&
               all((absF(t)<q.range)&(dot(p,p)<q.radius2)&(band<64.f))&&
               (!landsheet::on()||!any(f.landSheet.at(p,band).inside>0.f));
    }
    inline bool blue(const Frame& f,V p,F t,F band)const{
        auto square=dot(p,p);
        // Both long continental carriers keep unit height weight.
        // The third and all shorter bands are past the quadratic
        // transition, including at the most slowly varying profile.
        static_assert(4096.*projectionTable[0][1].scale<.29);
        static_assert(57.*projectionTable[0][2].scale>
                      curveSupport(0,projectionTable[0][2].scale,1.f,1.f).outer+.0000004f);
        if(!all((square<envelope)&(band<4096.f)&(t>57.f)))return false;
        if(!hydro::trunks::atlas.data)return true;
        // Exact chart selection used by planetSurface. A local
        // projection is never certified beyond its quadratic radius.
        F r=t*f.catchmentScale();
        if(!f.chart.active)r=hi(r,10300.f);
        if(f.radialProfile)r=hi(r,len(p));
        else if(!Frame::byPixel())r=hi(r,t*(1.f/19.f));
        if(f.chart.active&&any(r<10300.f)&&(!(local>0.f)||!all(square<local))&&
           !dryPacket(f.chart,p))return false;
        return !any(r>5800.f)||!hydro::regional::possible(f.chart,p,band);
    }
    inline F sampleBed(const Frame& f,V p,F t,F band)const{
        // All lanes need a certificate. An aperture may straddle a
        // bank, a pressure chart edge or an out-of-range secant.
        if(limit2>0.f&&all((absF(t)<range)&(dot(p,p)<limit2)&(band<64.f))){
            return F(0);
        }
        if(nearSea(f,p,t,band))return F(0);
        if(envelope>0.f&&blue(f,p,t,band))return F(0);
        return evaluate<false>(f,p,t,band).bed;
    }
};

#ifdef PART_FRAME
inline void Frame::certifySea(){
    if(low!=0.f||lakeStage>0.f||raw> -60.f||!chart.active||landSheet.inside!=0.)return;
    // The local chart may fold onto an adjacent cube face. Prove
    // every possible packet origin, including recentered and split
    // bins. A mapped channel anywhere in the envelope cancels it.
    auto empty=[&](double span){
        if(MarinePressure::clear(chart,span))return true;
        if(!chart.edge)return false;
        const double p[3]={double(chart.base.x)+chart.rest.x,double(chart.base.y)+chart.rest.y,
                           double(chart.base.z)+chart.rest.z};
        double major=std::max({std::abs(p[0]),std::abs(p[1]),std::abs(p[2])});
        if(major<5700000.||span>4096.)return false;
        // A dominant coordinate can change by at most span in either
        // direction. The exact projection has derivative norm at most
        // scaleFace/(major-3*span), below two. Also enclose the origin
        // chart's own quadratic, as in MarinePressure::clear.
        auto radius=[&](const hydro::Chart::Axis& m){
            return span*(std::abs(double(m.a))+std::abs(double(m.b))+
                   span*(std::abs(double(m.c))+std::abs(double(m.d))+std::abs(double(m.e))))+8.;
        };
        auto bin=[](double t){return int(std::floor(t/double(hydro::width)));};
        for(int axis=0;axis<3;++axis){
            if(std::abs(p[axis])+2.*span+4.<major)continue;
            int face=2*axis+(p[axis]<0.);
            double u=hydro::project(p[(axis+1)%3],p[axis]);
            double v=hydro::project(p[(axis+2)%3],p[axis]);
            double r=2.*span+8.;
            if(face==chart.face)r=std::max({r,radius(chart.ax),radius(chart.ay)});
            for(int j=bin(v-r);j<=bin(v+r);++j)for(int i=bin(u-r);i<=bin(u+r);++i){
                hydro::Key key{face,i,j};
                if(hydro::trunks::present(key)&&!hydro::trunks::Receiver(key).arcs.empty())return false;
            }
        }
        return true;
    };
    for(double r:{4096.,1536.,384.}){
        if(!Sounding::DeepFloor::absent(*this,nullptr,r)||!empty(r))continue;
        // Stay inside the 5,800 m regional handoff and 10 km local chart.
        localSea={float((r-2.)*(r-2.)),5780.f/std::max(1.f,catchmentScale())};
        return;
    }
}
#endif
