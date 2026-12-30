// Exclude an entire geocentric seed volume only when its ocean floor
// is provably below the entrance to the fluvial solver. A single deep
// sample at the eye would miss reefs, pools and coastlines.
struct DeepFloor {
    static constexpr double R=planets[0][0]*1.e6;
    static constexpr double reach=384.;
    struct Box {int x0,x1,y0,y1;};
    static_assert(R==10000000.&&planets[0][2]==7790.&&octaves==17);
    static_assert(types[0][0]==0&&types[0][1]==0&&types[0][2]==1&&types[0][3]==0&&
                  types[0][4]==5&&types[0][5]==5&&types[0][6]==1&&types[0][7]==8&&types[0][8]==7);
    static_assert(types[0][9]==0&&types[0][10]==3&&types[0][11]==2&&types[0][12]==7&&
                  types[0][13]==3&&types[0][14]==0&&types[0][15]==1&&types[0][16]==0);
    static_assert(wavelength[0]<0.&&wavelength[1]<0.);
    // Each tangential coordinate lies within (count+1)*cell < 116 m
    // of the camera's radial foot. Normalization moves it by < 1.7 m.
    // The remaining coordinate is on the dominant hemisphere and
    // starts above R/sqrt(3). A 167 m tangential norm can move that
    // coordinate by at most 291 m, so reach encloses both scatters.
    // The full continental carriers are cubic corner fields. Between
    // lattice faces each is monotone in one coordinate at a time.
    // Axis endpoints and integer faces therefore enclose every value
    // over a box. Feed the signed range of the first carrier to the
    // three warped coordinates of the second.
    struct Range {double lower,upper;};
    struct Cuts {
        double knot[5];
        int count=1;
        Cuts(double phase,double extent,double skew,Range previous){
            double a=skew*previous.lower,b=skew*previous.upper;
            double left=phase-extent+std::min(a,b),right=phase+extent+std::max(a,b);
            knot[0]=left;
            for(double f=std::floor(left)+1.;f<right;f+=1.){
                if(count>=4){count=0;return;}
                knot[count++]=f;
            }
            knot[count++]=right;
        }
    };
    static Range band(const Stratum& s,double radius,Range warp,const Vec* centre=nullptr){
        double r=radius*s.scale*1.001+.000007;
        // The shifted proof uses the observer's own split phase and
        // salt. Fold in the physical centre before bounding the support.
        auto phase=[&](double value,const Vec& axis){
            if(!centre)return value;
            return value+double(axis.x)*centre->x+double(axis.y)*centre->y+double(axis.z)*centre->z;
        };
        Cuts a(phase(s.phaseX,s.axisU),r,.391,warp);
        Cuts b(phase(s.phaseY,s.axisV),r,-.277,warp);
        Cuts c(phase(s.phaseZ,s.axisW),r,.197,warp);
        // The linear differential can survive in the first two
        // bands. Enclose dot(gradient,p) / amplitude too. Both the
        // interpolated height and the warp passed to the next band
        // are convex combinations of these values.
        const Vec g=s.gradient;
        double slope=double(g.x)*g.x+double(g.y)*g.y+double(g.z)*g.z;
        double linear=radius*1.001*std::sqrt(slope)/s.amp;
        if(!a.count||!b.count||!c.count)
            return {std::min(-linear,-1.0001-s.origin),std::max(linear,1.0001-s.origin)};
        Range bounds{-linear,linear};
        for(int i=0;i<a.count;++i)for(int j=0;j<b.count;++j)for(int k=0;k<c.count;++k){
            double x=a.knot[i],y=b.knot[j],z=c.knot[k];
            int l=int(std::floor(x)),m=int(std::floor(y)),n=int(std::floor(z));
            uint32_t hash=uint32_t(s.salt)+uint32_t(l)*pitchX+uint32_t(m)*pitchY+uint32_t(n)*pitchZ;
            double delta=scalar(0,hash,x-l,y-m,z-n).h-s.origin;
            bounds.lower=std::min(bounds.lower,delta);
            bounds.upper=std::max(bounds.upper,delta);
        }
        // Outward allowance includes float noise evaluation, amplitude
        // scaling and recovery of the original normalised increment.
        return {bounds.lower-.000016,bounds.upper+.000016};
    }
    static bool absent(const Frame& f,double* proof=nullptr,double extent=reach,bool pressure=false,
                       const Vec* centre=nullptr){
        if(!(extent>=reach&&extent<=(pressure?98304.:32768.))||f.id!=0||f.level!=7790.f||f.raw> -60.f||f.crust.evolved!=1.)return false;
        const auto& chart=plates::pelagos();
        if(!chart.bed)return false;
        const auto& eye=f.crust.xyz;
        double a[]={eye[0],eye[1],eye[2]};
        if(centre){
            // Only the analytic, fully evaluated continental carriers
            // can use the translated domain. Keep a single chart for
            // the entire tested volume, including both end points.
            if(!pressure)return false;
            a[0]+=centre->x;a[1]+=centre->y;a[2]+=centre->z;
            for(int j=0;j<3;++j)if(a[j]*eye[j]<=0.)return false;
        }
        if(std::min({std::abs(a[0]),std::abs(a[1]),std::abs(a[2])})<extent+1.)return false;
        lithosphere::Query q(a[0],a[1],a[2]);
        // A folded coordinate is a ratio. Its numerator moves by
        // <= sqrt(2) d and its denominator by <= sqrt(3) d. No
        // active source crosses a sign plane after the margin test.
        auto cells=[&](int size){
            double x=(1+q.u)*(.5*size)+.5,y=(1+q.v)*(.5*size)+.5;
            double m=(.5*size)*(3.16*extent)/(R-1.74*extent)+1.e-6;
            if(pressure){
                // On an octant u = numerator / L1. The derivative of
                // the numerator minus u times the derivative of L1 has
                // squared norm 1-2|u|+3u² or 2-4|u|+3u². Both are <=2.
                // L1 falls by at most sqrt(3) times the radial distance.
                double scale=1./q.r-1.74*extent;
                m=(.5*size)*(1.417*extent)/scale+.005;
            }
            return Box{int(x-m),int(x+m),int(y-m),int(y+m)};
        };
        auto valid=[](Box b,int n){return b.x0>=0&&b.x1<=n&&b.y0>=0&&b.y1<=n;};
        auto gauge=cells(lithosphere::N);
        if(!valid(gauge,lithosphere::N))return false;
        for(int j=gauge.y0;j<=gauge.y1;j++)for(int i=gauge.x0;i<=gauge.x1;i++)
            if(lithosphere::atlas().gauge[i+j*lithosphere::width])return false;
        const int n=int(chart.header->n),stride=n+2;
        if(chart.channels&&basin::levels().n!=n)return false;
        auto region=cells(n);
        if(!valid(region,n))return false;
        double highest=-1.e6,relief=0;
        if(chart.channels){
            const auto& wet=basin::levels().wet;
            for(int j=region.y0;j<=region.y1;j++)for(int i=region.x0;i<=region.x1;i++)
                if(wet[i+j*stride])return false;
        }
        // The union of all four corners of each patch is a rectangle
        // extended by one node on the upper edge of each axis.
        for(int j=region.y0;j<=region.y1+1;j++){
            const auto* row=chart.bed+j*stride;
            for(int i=region.x0;i<=region.x1+1;i++){
                const auto k=lithosphere::read(row[i],24);
                highest=std::max(highest,k.h);
                relief=std::max(relief,k.r);
            }
        }
        // The bicubic bed has two slope terms, each bounded by
        // |slope|*t*(1-t) <= (16*24)/4. Relief uses convex weights.
        highest+=192.;
        // The first two continental bands are cubic corner fields.
        // Each coordinate derivative is at most 3. Include the warp
        // inherited from the preceding band and float storage error.
        if(isles::on()){const double a=centre?centre->x:0.,b=centre?centre->y:0.,c=centre?centre->z:0.;if(isles::near(f.crust.xyz[0]+a,f.crust.xyz[1]+b,f.crust.xyz[2]+c,extent))return false;}
        double error=0,plate=0,ground=planets[0][1];
        Range carry{0.,0.};
        for(int k=0;k<2;k++){
            double w=std::abs(wavelength[k])*R;
            error=9.*(1.001*extent/w+.391*error)+.000002;
            double upper=std::min(1.00001,double(f.layers[k].origin)+error);
            if(pressure){
                carry=band(f.layers[k],extent,carry,centre);
                upper=double(f.layers[k].origin)+carry.upper;
            }
            plate+=upper*basinWeight[k];
            ground+=upper*height[k];
        }
        // Province height is .0887+.434 times a normalized sum of
        // values <= .71+.91*sqrt(1.5). Ridge crest heights are
        // bounded by .328+.455*.098. All finer bands are <= 1.222.
        constexpr double province=.90;
        plate+=province*basinWeight[2]+basinWeight[3]*1.00001;
        ground+=province*height[2];
        ground+=basinDepth*(terrane::smooth01((plate-basinEdge)/basinRange)-1.);
        ground+=std::max(0.,1800.*terrane::smooth01((plate-.046)/.257)-790.);
        constexpr double ridge=1.00001*height[3]+.373*(height[4]+height[5])+
                               .46*height[6]+.281*height[7]+1.222*height[8];
        ground+=highest+relief*ridge;
        for(int k=9;k<octaves;k++)ground+=1.222*height[k];
        // A resistant bed projects above the incised parent. Both its
        // modern-rock gain and its projected coverage are bounded by
        // one. For x=d/14 the maximum of 1.24*14*x*(1-x*x)^3 occurs
        // at x=1/sqrt(7) and is less than 4.133 m. Retain the separate
        // two metres of hydraulic slack below after this addition.
        ground+=4.14;
        if(proof)*proof=ground;
        // Erosion and incision are zero below 8047 m. The flow solver
        // itself admits bed heights above 7730 m. Keep two extra metres
        // of outward slack before suppressing any actual world query.
        return ground<7728.;
    }
};
