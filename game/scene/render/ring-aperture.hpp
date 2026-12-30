// An unresolved ring projects onto a small fraction of a detector. In the
// plane the two edges of the dust sheet can both miss the centre ray.
// Integrate the projected rectangular pixel along the local ring normal.
// Sampling in probability space avoids flicker as a thin ribbon crosses a
// corner or passes from one detector to the next.
struct Aperture {
    V right,up;
    float slope=0,strength=0;
    int count=0;
    void init(const Camera& c,double eye,double h,bool local){
        if(local)return;
        static const int samples=[](){
            const char* text=std::getenv("PERI_RING_APERTURE");
            int n=text?std::atoi(text):0;
            return n==1?8:n==4||n==8||n==12||n==16?n:0;
        }();
        if(!samples)return;
        double gap=std::max(innerRadius-eye,eye-outerRadius);
        if(gap<=.45||std::abs(h)>=.15)return;
        auto ease=[](double t){
            t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);
        };
        strength=float(ease((gap-.45)/.45)*ease((.15-std::abs(h))/.05));
        slope=float((std::abs(h)+dustHalf)/gap);
        right=c.right;up=c.up;
        count=samples;
    }
    // Projected area of a unit square clipped by a line at distance q
    // from its centre. Projected edge lengths are a >= b.
    struct Square {
        F a,b,span;
        Square(F u,F v){
            a=hi(.00001f,hi(u,v));
            b=hi(.000001f,lo(u,v));
            span=(a+b)*.5f;
        }
        F area(F q)const{
            F x=hi(0,span-absF(q));
            F c=sel(x<b,sq(x)*.5f/b,x-.5f*b)/a;
            return sat(sel(q<0,c,1-c));
        }
        F quantile(F p)const{
            F x=lo(p,1-p)*a;
            F t=sel(x<.5f*b,sqrtF(2*x*b),x+.5f*b);
            return signCopy(span-t,p-.5f);
        }
    };
};
Aperture detector;
template<class Trace>
__attribute__((noinline)) bool edge(V d,V& color,F pixel,F distant,F after,F& alpha,Trace trace)const{
    const F nd=dot(d,N);
    if(!any(absF(nd)<detector.slope+pixel))return false;
    // Clip to the actual radial extent of the annulus and nearest
    // occultation. Angular limits occur at one of the projected ends.
    F k=hi(.0000001f,1-sq(nd)),b=dot(d,rad)*float(radial);
    F det=sq(b)-k*float(radial*radial-outerRadius*outerRadius);
    F r=sqrtF(det);
    F start=(-b-r)/k;
    if(radial<innerRadius){
        F inner=sq(b)-k*float(radial*radial-innerRadius*innerRadius);
        start=(-b+sqrtF(inner))/k;
    }
    start=hi(.00001f,hi(start,after));
    F end=lo(distant,(-b+r)/k);
    auto valid=(det>0)&(end>start)&(pixel>0);
    if(!any(valid))return false;
    F close=1/start,far=1/hi(end,start);
    F low=float(-dustHalf-height),high=float(dustHalf-height);
    F u=(lo(low*close,low*far)-nd)/hi(1.e-10f,pixel);
    F v=(hi(high*close,high*far)-nd)/hi(1.e-10f,pixel);
    F x=dot(N,detector.right)-nd*dot(d,detector.right);
    F y=dot(N,detector.up)-nd*dot(d,detector.up);
    Aperture::Square box(absF(x),absF(y));
    F blend=mask(smooth(19.f,9.f,(v-u)/box.a)*detector.strength,valid);
    F begin=box.area(u),area=hi(0,box.area(v)-begin);
    blend=mask(blend,area>0);
    if(!any(blend>0))return false;
    V sum=V(0);
    F opacity=0;
    const float inv=1.f/detector.count;
    for(int i=0;i<detector.count;++i){
        F q=box.quantile(begin+area*((i+.5f)*inv));
        // Conditional centroid of the chord across the detector.
        // Through the central parallelogram the shorter coordinate is
        // zero. In either corner its magnitude grows linearly to 1/2.
        F minor=signCopy(.5f*sat((absF(q)-.5f*(box.a-box.b))/box.b),q);
        F major=(q-minor*box.b)/box.a;
        auto horizontal=absF(x)>absF(y);
        F dx=sel(horizontal,major,minor)*signCopy(1,x);
        F dy=sel(horizontal,minor,major)*signCopy(1,y);
        V ray=norm(d+detector.right*(pixel*dx)+detector.up*(pixel*dy));
        V light=color;
        opacity=opacity+trace(ray,light);
        sum=sum+light;
    }
    V output=mix(color,sum*inv,area);
    V centre=color;
    F a=trace(d,centre);
    alpha=mix(a,opacity*(area*inv),blend);
    color=mix(centre,output,blend);
    return true;
}
