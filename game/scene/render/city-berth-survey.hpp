// Survey all approaches once, in the town's tangent chart. The survey
// has no exposure, light, clock or camera input. Cropping a page cannot
// change either an address or which side of a wharf has a public walk.
struct Berth {
    int station,hand;
    Point mid,axis;
    double deep,run;
    unsigned seed;
    bool planted;
    bool covered()const{return deep>5.28&&run>4.8;}
    bool occupied()const{return !planted&&(seed>>6)%7u!=0;}
    double yaw()const{return std::atan2(-axis.z,axis.x);}
};
struct Landings {
    std::once_flag ready;
    Channel route[2];
    std::vector<Berth> fronts[2];
};
const Landings& landingPlan(const plan::Island& m,const land::Bank& bank,Point centre)const{
    static const auto list=std::make_unique<Landings[]>(fabric(0).islands.size());
    auto& plot=list[index];
    std::call_once(plot.ready,[&]{
        Point u=m.e,v=u.right();
        for(int side:{0,1}){
            auto& route=plot.route[side];
            route=crossCut(m,bank,side,centre);
            int hand=side?1:-1;
            bool works=bank.mode[side]==land::Bank::Quay,garden=bank.mode[side]==land::Bank::Reed;
            auto edge=[&](const land::Margin& p){return side?p.right:p.left;};
            plan::Draw tide{m.seed^(side?0x326ea53f1b6d38e1ull:0x9be228d49e1a79a4ull)};
            double interval=tide.pick(22.,69.),since=0.;
            auto& fronts=plot.fronts[side];
            for(int i=1;i<bank.count&&fronts.size()<7;i++){
                const auto& a=bank.edge[i-1];const auto& b=bank.edge[i];
                double va=a.terrace[side],vb=b.terrace[side];
                Point p{hand*va,a.z},q{hand*vb,b.z};
                double reach=(p-q).length();
                since+=reach;
                if(since<interval||(route&&i>=route.first&&i<=route.last+1))continue;
                Point axis=(p-q)*(hand/reach),out=axis.right(),mid=(p+q)*.5;
                double normal=std::abs(axis.z);
                double room=std::min(edge(a)-va,edge(b)-vb)*normal;
                // Both outer corners must remain above the armoured toe.
                double deep=std::min(room-.38,garden?10.3:works?16.8:12.4);
                double leave=1.6+std::abs(out.z)*std::max(deep,1.8)/normal;
                double run=std::min(.5*reach-leave,works?19.5:15.);
                if(deep<=3.64||run<=3.25)continue;
                Point from=centre+u*mid.x+v*mid.z;
                Point direction=u*axis.x+v*axis.z;
                auto plaza=from+direction.right()*(.5*deep-1.6);
                piazza::Apron footprint{plaza,direction,run+.91,.5*deep+2.35};
                if(!yard::gardens::clear(index,footprint,.75))continue;
                since=0.;interval=tide.pick(garden?52.:71.,works?168.:129.);
                unsigned seed=architecture::choice(m.seed,819u+2u*i+side);
                fronts.push_back({i,hand,mid,axis,deep,run,seed,garden||(!works&&seed%5==1)});
            }
        }
    });
    return plot;
}
template<class Visit> void quayVisitors(Visit visit)const{
    if(body||index<0||size_t(index)>=fabric(0).islands.size())return;
    const auto& belt=land::foreshore(0);
    const auto& bank=belt.banks[index];
    if(!bank.count)return;
    const auto& p=belt.lots[belt.first[index]].p;
    const auto& site=fabric(0).islands[index];
    const auto& plot=landingPlan(site,bank,{p.x,p.z});
    for(const auto& front:plot.fronts)for(const auto& d:front){
        if(!d.occupied())continue;
        // The deck top is .152 above grade. Posts and stay wires lie
        // farther out than the promenade. A separate bench looks to sea.
        auto deck=world.shift({d.mid.x,bank.grade+.152,d.mid.z}).yaw(d.yaw());
        double width=1.52*d.run-3.4;
        double yaw=lot.yaw+d.yaw();
        unsigned key=architecture::choice(lot.seed,d.seed^0x2a97e617u);
        if(width>4.54&&key%3){
            visit(deck.at({0.,0.,.34*d.deep}),yaw,key,width,1.84,2u,0.);
        }else visit(deck.at({0.,0.,.34*d.deep}),yaw,key,2.4,1.63,1u,0.);
        if(d.covered()&&((key>>4)&1u)){
            double x=.76*.67*d.run*((key>>8)&1u?1.:-1.);
            visit(deck.at({x,0.,.81*d.deep+.143}),yaw,key^0x2c8a9ae3u,0.,0.,0u,.4565);
        }
    }
}

// A replaceable salt bed is supported by the actual lower course.
// Where the tidal ledge is too narrow, a sheltered pocket can instead
// occupy the dry margin behind the promenade. There must still be a
// continuous 3.4 metre walk to the inner side of the retaining rail.
bool verge(const plan::Island& m,Point centre,Point mid,Point axis,int i,int side,
           double ya,double yb,double grade,double room,double reach,double spare,
           land::Bank::Coast use){
    unsigned seed=architecture::choice(m.seed,4113u+2u*i+side);
    bool reed=use==land::Bank::Reed;
    bool rock=use==land::Bank::Pointbar;
    bool flood=use==land::Bank::Steps;
    if((seed&15u)>(reed?12u:rock?8u:flood?2u:1u))return false;
    bool quay=use==land::Bank::Quay;
    bool dry=quay||room<2.35||((seed>>13)&7u)==0;
    double normal=std::abs(axis.z);
    if(dry&&(spare*normal<5.4||normal<.64))return false;
    double deep=dry?3.5:std::min(room-.51,7.4);
    double outer=dry?-3.52:deep;
    double offset=outer-.5*deep;
    double leave=1.5+std::abs(axis.x)*(.5*deep+std::abs(offset))/normal;
    double run=std::min(.5*reach-leave,dry?12.:17.8);
    if(deep<1.78||run<2.41)return false;
    Point along=m.e*axis.x+m.e.right()*axis.z;
    Point from=centre+m.e*mid.x+m.e.right()*mid.z+along.right()*offset;
    piazza::Apron footprint{from,along,run+.34,.5*deep+.14};
    if(!yard::gardens::clear(index,footprint,.63))return false;
    double y=dry?grade+.393:std::max(ya,yb)+.376;
    auto bed=world.shift({mid.x,y,mid.z}).yaw(std::atan2(-axis.z,axis.x)).shift({0,0,offset});
    double bottom=(dry?grade:std::min(ya,yb))-y-.106;
    double r=.435*deep;
    kit.profile(bed,dry?bronze:basalt,{0,bottom,0},{0,-.074,0},run,r,.962,.99,.063);
    kit.profile(bed,moss,{0,-.16,0},{0,0,0},.952*run,.966*r,1.,.992,.025);
    if(level>1)yard::arboretum::plant(kit,bed,{1.71*run,dry?4.1:std::min(3.21,1.08+.61*r),1.69*r},
        seed,std::min(1u,level-2),.87,.94,0.,dry?yard::arboretum::Habitat::local:yard::arboretum::Habitat::tide);
    return !dry;
}
