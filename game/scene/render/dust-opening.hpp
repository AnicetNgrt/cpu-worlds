// Dust leaves only unsealed ground. Test the inlet on the same soil
// and registered surfaces that accept wild shoots. This is a material
// property of its geographic source, independent of wind, sight or time.
struct DustGround {
    static constexpr double pitch[]={46.371,231.53,941.713,2370.19};
    static bool enabled(){
        static const bool active=[]{
            const char* p="1";
            return p&&p[0]=='1'&&p[1]==0;
        }();
        return active;
    }
    static double inlet(int tier){
        // Use the area of the initial parcel before wind stretches it.
        // Its mean radius factor is one and mean aspect is 2.377+.873/2.
        return pitch[tier]*.043*std::sqrt(2.377+.873*.5);
    }
    static bool closed(const civ::Growth& town,D n){
        const double site[]={n.x,n.y,n.z};
        if(!town.near(site,.06))return false;
        Frame f;
        f.init<true>(0,n.x,n.y,n.z);
        return town.occupied(site,1.e7+f.scalarHeight*1.e6,.06,2.);
    }
    template<int pairs>
    static double integrate(const civ::Growth& town,D n,const Frame& f,int tier,uint32_t code){
        const double pos[]={n.x,n.y,n.z};
        const double radius=inlet(tier);
        if(!town.near(pos,radius+.06))return 1.;
        int count=town.occupied(pos,1.e7+f.scalarHeight*1.e6,.06,2.);
        // Equal-area annuli with antipodal pairs avoid a preferential
        // downwind direction and exactly balance the two sides of a street.
        constexpr int rays=2*pairs+1;
        const D ex=n.cross(std::abs(n.z)<.9?D{0,0,1}:D{1,0,0}).unit();
        const D ey=n.cross(ex);
        const double a=6.283185307179586*double(code>>8)*(1./16777216.);
        D axis=ex*std::cos(a)+ey*std::sin(a);
        constexpr double turn=1.9416110387254666;
        for(int ring=1;ring<=pairs;++ring){
            const D step=axis*(radius*std::sqrt(double(2*ring)/rays)/(1.e7+f.level));
            count+=closed(town,(n+step).unit());
            count+=closed(town,(n-step).unit());
            axis=axis*std::cos(turn)+n.cross(axis)*std::sin(turn);
        }
        return double(rays-count)/rays;
    }
    static double exposure(D n,const Frame& f,int tier,uint32_t code){
        if(!enabled())return 1.;
        const auto& town=civ::growth();
        if(town.empty()||!town.ready())return 1.;
        return integrate<9>(town,n,f,tier,code);
    }
};
