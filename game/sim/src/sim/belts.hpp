// The gas giant keeps its climate. Included in namespace sim after Jets and Filaments.
// Winds and clouds move freely, but over hundreds of its days small losses add up: the belts pale and the swirls wear out.
// So each circle of latitude is led back to the mean and the spread it had at the beginning, within about eight hours of the planet's time.
// That moves or draws no single cloud: it says how high, how thick, how orange and how lively a belt is as a whole.
struct Belts {
    static constexpr float time=8*3600.f;
    struct Row {float mean,spread;};
    vector<vector<Row>> kept;
    template<class P> static Row measure(const P* row,int w,float P::*field){
        double a=0,b=0;
        for(int i=0;i<w;++i)a+=row[i].*field;
        a/=w;
        for(int i=0;i<w;++i)b+=sq(row[i].*field-a);
        return {float(a),float(std::sqrt(b/w))};
    }
    template<class P> struct Part {float P::*field;float low,high;};
    static auto parts(const Jets&){return std::array{Part<Jets::Parcel>{&Jets::Parcel::q,-400,400},Part<Jets::Parcel>{&Jets::Parcel::dye,0,1}};}
    static auto parts(const Filaments&){
        using P=Filaments::Parcel;
        return std::array{Part<P>{&P::wet,0,1},Part<P>{&P::soot,0,1},Part<P>{&P::omega,-1,1},Part<P>{&P::top,-1,1}};
    }
    template<class Layer> explicit Belts(const Layer& a){
        for(auto part:parts(a)){
            auto& rows=kept.emplace_back(a.h);
            #pragma omp parallel for schedule(static)
            for(int j=0;j<a.h;++j)rows[j]=measure(a.state.data()+j*a.w,a.w,part.field);
        }
    }
    template<class Layer> void hold(Layer& a,float dt)const{
        int n=0;
        for(auto part:parts(a)){
            const auto& rows=kept[n++];
            #pragma omp parallel for schedule(static)
            for(int j=0;j<a.h;++j){
                auto* row=a.state.data()+j*a.w;
                const Row now=measure(row,a.w,part.field);
                const float rate=dt/time,mean=(rows[j].mean-now.mean)*rate;
                const float more=(clamp(rows[j].spread/max(now.spread,1e-6f),.5f,2.f)-1)*rate;
                for(int i=0;i<a.w;++i){
                    float& v=row[i].*part.field;
                    v=clamp(v+mean+(v-now.mean)*more,part.low,part.high);
                }
            }
        }
    }
};
