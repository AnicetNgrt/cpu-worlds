#pragma once

// Pooled measurements of the same high-resolution shoots used by
// spraysNear. No branch colours, solar fit or leaf counts live here.
namespace peri::geo::bladeSense {
#ifdef PART_TREES
struct Inventory {
    using Sprays=Garden::Sprays;
    using Cuticle=Sprays::Cuticle;
    using Dice=Garden::Dice;
    struct Area {
        struct Coat {
            double b=0.,l=0.,r=0.,bb=0.,bl=0.,br=0.,ll=0.,lr=0.,rr=0.;
            void add(double w,double origin,double low,double high){
                b+=w*origin;l+=w*low;r+=w*high;
                bb+=w*origin*origin;bl+=w*2.*origin*low;br+=w*2.*origin*high;
                ll+=w*low*low;lr+=w*2.*low*high;rr+=w*high*high;
            }
            double mean(double a,double z)const{return b+l*a+r*z;}
            double power(double a,double z)const{return bb+bl*a+br*z+ll*a*a+lr*a*z+rr*z*z;}
        } channel[3];
        double n=0.;
        // The small vein and wound network has an additive component.
        // Measure the full exposed transfer, then apply its integrated
        // coefficients to all pigment curves at once. The receiver
        // remains free to illuminate each season independently.
        Area(int form,float phase){
            constexpr int samples=16,sides=4;
            alignas(64) float t[16];
            for(int j=0;j<samples;j++)t[j]=float(j+.5f)/samples;
            F a;std::memcpy(&a,t,sizeof a);
            const F width=sat(Garden::terminalOutline(form+1,a,1.f,phase));
            for(int j=0;j<sides;j++){
                F u((2.f*j+1.f)/sides-1.f);
                auto sample=[&](V paint){
                    return Garden::fineCuticle(paint,phase,1.f,form+1,a,u,F(1.f),F(1.f));
                };
                const V black=sample(V(0.f)),span=sample(V(1.f))-black;
                for(int l=0;l<samples;l++){
                    const double w=width.v[l]/(samples*sides);
                    n+=w;
                    auto one=[&](int i,float v,float s){
                        channel[i].add(w,v,s*(1.-t[l]),s*t[l]);
                    };
                    one(0,black.x.v[l],span.x.v[l]);
                    one(1,black.y.v[l],span.y.v[l]);
                    one(2,black.z.v[l],span.z.v[l]);
                }
            }
        }
    };
    struct Weight {
        double sum[3]{},sum2[3]{};
        void add(const Cuticle::Endpoints& q,const Area& area,double mass){
            const auto one=[&](int i,float a,float b){
                sum[i]+=mass*area.channel[i].mean(a,b);
                sum2[i]+=mass*area.channel[i].power(a,b);
            };
            one(0,q.base.x,q.tip.x);one(1,q.base.y,q.tip.y);one(2,q.base.z,q.tip.z);
        }
        Appearance::Moments value(double mass)const{
            auto mean=[&](const double* q){return Vec{float(q[0]/mass),float(q[1]/mass),float(q[2]/mass)};};
            return {mean(sum),mean(sum2)};
        }
    };
    Weight table[3][3]{};
    double mass=0.,incident=0.,normal=0.;
    void shoot(int form,int variant){
        Sprays::Orientation directions(form);
        Sprays::Skeleton plan;
        Sprays::Brick::describe(form,variant,plan,directions);
        directions.integrate();
        const auto& habit=Sprays::shape[form];
        const auto& page=Sprays::album(form,variant);
        unsigned next=0;
        for(int i=0;i<plan.branches;i++){
            Dice stem{mixBits(uint32_t(variant)+173671u*uint32_t(i+1))};
            const float phase=stem()*6.283185307f,variance=stem();
            for(int j=0;j<plan.links-2;j++){
                const auto& fan=page.fans[i][j+1];
                Dice seed{mixBits(stem.h+uint32_t(j)*177331u)};
                seed(); // azimuth of the apical rim
                Vec tissue[3][3];
                Dice rolls=seed;
                for(int w=0;w<3;w++)for(int x=0;x<3;x++){
                    rolls=seed;
                    float dye=x*.5f;
                    Cuticle cut(form,{dye,dye,dye});
                    tissue[w][x]=cut.bud(w*.5f,variance,fan.age,rolls);
                }
                for(int k=0;k<habit.leaves;k++){
                    while(next<directions.sheets.size()&&directions.sheets[next].width>0.f)++next;
                    if(next>=directions.sheets.size())return;
                    const auto& sheet=directions.sheets[next++];
                    const auto& leaf=fan.leaves[k];
                    Area contour(form,phase+1.173f*j+4.73f*leaf.age);
                    const double weight=std::sqrt(Garden::dot3(sheet.cofactor,sheet.cofactor));
                    const double area=weight*contour.n;
                    auto nearest=[](float v){return std::clamp(int((v+1.f)/Sprays::stepSize+.5f),0,Sprays::side-1);};
                    int cell=nearest(sheet.p.x)+Sprays::side*nearest(sheet.p.y)+Sprays::plane*nearest(sheet.p.z);
                    mass+=area;
                    normal+=area*std::abs(sheet.n.y);
                    incident+=area*directions.opening[cell].y;
                    seed=rolls;
                    for(int w=0;w<3;w++)for(int x=0;x<3;x++){
                        rolls=seed;
                        table[w][x].add(Cuticle::grow(tissue[w][x],rolls),contour,weight);
                    }
                }
            }
        }
    }
    Appearance close(int form)const{
        Appearance response;
        if(!(mass>0.))return response;
        for(int w=0;w<3;w++)for(int x=0;x<3;x++)response.tissue[w][x]=table[w][x].value(mass);
        double mean=0.,linear=0.,polar=0.;
        for(int k=0;k<Garden::Scaffold::diversity;k++){
            const auto& sun=Garden::CrownForms::moments(form,uint32_t(k)).sky;
            mean+=sun.mean.offset;linear+=sun.y.offset;polar+=sun.polar.offset;
        }
        const float u=1.f/Garden::Scaffold::diversity;
        response.branch={float(incident/mass),float(normal/mass),float(mean*u),float(linear*u),float(polar*u)};
        return response;
    }
};
IN_TREES const Appearance& observe(int form){
    static Appearance observed[std::size(Garden::Sprays::shape)];
    static std::once_flag done[std::size(observed)];
    std::call_once(done[form],[form](){
        Inventory q;
        for(int k=0;k<Garden::Sprays::variants;k++)q.shoot(form,k);
        observed[form]=q.close(form);
    });
    return observed[form];
}
#endif
}
