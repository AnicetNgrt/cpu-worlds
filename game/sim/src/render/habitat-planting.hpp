#pragma once
#include "habitat-arboretum.hpp"

// A soil plane is part of the building. A planter can also reserve the
// outer 15 percent of its depth as an open edge. Beds share the exact
// same dimensional contract on a market sill, balcony and tower roof.
// All dimensions are metres, Y up, Z out. Growth never uses world
// position (the same lot is also constructed at the ray-page origin).
namespace peri::yard::arboretum {
struct Copse {
    Kit& out;
    Axes a;
    double X,H,Z;
    unsigned seed;
    int level;
    double supply,exposure,drop;
    double u(unsigned i)const{
        return double(Draw::mix(seed+i*0x9e3779b9u)>>8)*(1./16777216.);
    }
    double sway(unsigned i)const{return 2.*u(i)-1.;}
    static double sat(double x){return std::clamp(x,0.,1.);}
    // Fit a tilted joint or leaf group as a whole. Testing the oriented
    // support here also bounds the conservative shadow and BVH boxes.
    double fit(Pt center,const Axes& axes,Pt r)const{
        auto reach=[&](Pt n){
            return std::abs(n.dp(axes.x))*r.x+std::abs(n.dp(axes.y))*r.y+
                   std::abs(n.dp(axes.z))*r.z;
        };
        return std::min({1.,(X-std::abs(center.x))/reach(alongX),
                         (Z-std::abs(center.z))/reach(alongZ),
                         std::min(H-center.y,center.y+drop)/reach(alongY)});
    }
    void stem(Pt foot,Pt tip,double width,double collar,unsigned i)const{
        Pt delta=tip-foot;
        if(delta.dp(delta)<.000001)return;
        // A leader grows from a real flat cut on the soil, so a leaning
        // specimen has no gap or diagonal cut at the foot.
        size_t first=out.parts.size();
        if(foot.y==0&&delta.y>.0041){
            // In a shallow planter even a short lateral offset may
            // produce an oblique cut below the soil. Use a horizontal
            // cut at every root, including the smallest flower stem.
            width=std::min({std::max(.0042,width),X-std::max(std::abs(foot.x),std::abs(tip.x)),
                           Z-std::max(std::abs(foot.z),std::abs(tip.z))});
            out.profile(a,metropolis::moss,foot,tip,width,width*.963,1.,collar,.035);
        }else if(delta.y>.052&&width>.0046&&std::abs(delta.x)+std::abs(delta.z)<1.07*delta.y){
            out.profile(a,metropolis::moss,foot,tip,width,width*.963,1.,collar,.035);
        }else{
            // The analytic chart of a crooked branch runs along it.
            Pt y=delta.unit(),x=y.cp(std::abs(y.z)<.87?alongZ:alongX).unit();
            Pt center=(foot+tip)*.5;
            Axes local{center,x,y,x.cp(y)};
            double length=.5*delta.size();
            if(fit(center,local,{width,length,width})<.99999)return;
            Axes b{a.at(center),a.dir(x),a.dir(y),a.dir(local.z)};
            if(width>.0046&&length>.0021)
                out.profile(b,metropolis::moss,{0,-length,0},{0,length,0},width,width*.962,1.,collar,.021);
            else out.shaft(a,metropolis::moss,foot,tip,width);
        }
        if(out.parts.size()!=first){
            auto family=unsigned(127.*u(33+i/32));
            auto y=unsigned(64.*std::abs((foot.y+tip.y)*.5)+.5)&511u;
            out.parts.back().origin=float(0x550000u|(family<<9)|y);
        }
    }
    void crown(Pt p,Pt radii,unsigned id,double dye,double turn,double lean,bool fine=false)const{
        // A broad overhang needs less rotation than a narrow plume.
        // Restrict wind deflection before shrinking the entire plant.
        turn*=std::min({1.,radii.z/radii.x,radii.x/radii.z});
        lean*=std::min({1.,radii.y/radii.x,radii.x/radii.y});
        auto local=Axes{}.yaw(turn).roll(lean);
        auto scale=fit(p,local,radii);
        if(scale<.146||scale*std::min({radii.x,radii.y,radii.z})<.012)return;
        // Reuse the fitted basis. Reconstructing both rotations after
        // each support query used to repeat the same trigonometry.
        Axes axes{a.at(p),a.dir(local.x),a.dir(local.y),a.dir(local.z)};
        out.oval(axes,metropolis::moss,{0,0,0},radii*(2.*scale));
        unsigned tone=unsigned(127.*sat(dye));
        auto mark=(fine?0x570000u:0x540000u)|(tone<<9)|(Draw::mix(seed+id)&511u);
        out.parts.back().origin=float(mark);
    }
    void shoot(Pt foot,double width,double h,unsigned kind,unsigned id,double lean)const{
        double turn=tau*u(id);
        auto local=Axes{}.yaw(turn).roll(lean);
        Pt radius{.5*width,.5*h,width*(.36+.116*u(id+1))};
        Pt center=foot+local.y*(.412*h);
        // Frond's root is 0.824 local radii below its centre. Scaling
        // about that root preserves the contact point at every tier.
        auto support=[&](Pt n){
            return std::abs(n.dp(local.x))*radius.x+std::abs(n.dp(local.y))*radius.y+
                   std::abs(n.dp(local.z))*radius.z+n.dp(center-foot);
        };
        double s=std::min({1.,(X-foot.x)/support(alongX),(X+foot.x)/support(alongX*(-1)),
                 (Z-foot.z)/support(alongZ),(Z+foot.z)/support(alongZ*(-1)),
                 (H-foot.y)/support(alongY),(foot.y+drop)/support(alongY*(-1))});
        if(s<.19||s*std::min(width,h)<.034)return;
        Axes at{a.at(foot),a.dir(local.x),a.dir(local.y),a.dir(local.z)};
        out.oval(at,metropolis::moss,{0,.412*h*s,0},radius*(2.*s));
        out.parts.back().origin=float(0x600000u|(kind<<14)|(Draw::mix(seed+id)&16383u));
    }
    // A leader and its apical crown are present even at regional
    // scale. Basal shoots grow into the unoccupied space on either side.
    // Successive forks carry progressively smaller leaf-bearing sprays.
    void thicket(double x,double radius,double height,double wet,double wind,unsigned i)const{
        double thin=sat(exposure*.57+u(i)*.83-wet*.31);
        double h=height*(.88+.113*u(i+1));
        double w=std::min(radius*.972,h*(.951-.247*thin));
        double d=std::min(Z*.764,w*(.874+.221*u(i+2)));
        double log=std::min({.034*h,.132*w,.154*d,.194});
        double pigment=.183+.594*u(i+3)+.121*exposure-.108*wet;
        double lean=w*(.147*wind+.101*sway(i+4));
        Pt root{x,0,-Z*(.141+.097*u(i+5))};
        Pt top=root+Pt{lean,h*(.649+.073*thin),.173*d};
        stem(root,top,log,.344,i);
        crown(top,{w*(.937-.162*thin),h-top.y,d*.979},i,pigment,.151*sway(i+6),-.127*wind);
        if(level<1)return;
        // Arm elevation, apical control and prevailing wind choose the
        // split. Both joints belong to the woody centreline. The same
        // branch address survives when the next whorl is introduced.
        double phase=u(i+7)*tau;
        for(int j=0;j<4;j++){
            if(j>=1&&level<2)break;
            unsigned n=i+19+31*j;
            double f=(j+u(n)*.44)*.25;
            double angle=phase+j*2.39996323+.143*sway(n+1);
            double c=std::cos(angle),s=std::sin(angle);
            Pt direction{c*w,0,s*d},cross{-s*w,0,c*d};
            Pt crotch=root+(top-root)*(.257+.594*f);
            Pt tip=root+direction*((.522+.096*sway(n+2))*(1.-.423*f*thin));
            tip.x+=lean*(.51+.463*f);
            tip.y=(.369+.346*f+.079*sway(n+3))*h;
            tip.z+=d*.153;
            double r=log*(.512-.219*f);
            stem(crotch,tip,r,.281,n);
            Pt size{w*(.617-.094*f),h*(.228+.053*u(n+4)),.574*d};
            crown(tip,size,n,pigment+.077*sway(n+5),.238*sway(n+6),-.327*c);
            if(level<3||(level==3&&j>=2))continue;
            double side=u(n+7)<.5?-1.:1.;
            Pt elbow=crotch+(tip-crotch)*.63;
            Pt bud=tip+cross*(side*.279)+direction*.096;
            bud.y+=size.y*(.273+.547*sway(n+8));
            stem(elbow,bud,r*.461,.432,n+1);
            crown(bud,size*.736,n+1,pigment+.099*sway(n+9),-.297*side,.233*sway(n+10));
            if(level<4)continue;
            Pt node=tip+direction*.109+cross*(side*.097);
            node.y-=size.y*(.31+.539*wet);
            stem(tip,node,r*.329,.397,n+2);
            crown(node,size*.487,n+2,pigment+.094*sway(n+11),-.241*side,.383*sway(n+12),true);
        }
    }
    // Suspended runners spill over a real open edge. Main channels are
    // preserved at distance. Shorter ramets propagate along the same
    // stem and fill the sheltered side of each curtain on approach.
    void runner(double x,double w,double length,double wet,unsigned i)const{
        double drift=.217*w*sway(i);
        double depth=std::min({Z*.139,w*.549,.763});
        double h=std::min({.122,.18*H,.165*length});
        double dye=.227+.427*u(i+1)+.102*wet;
        Pt hip{x,h,.831*Z},end{x+drift,-.819*length,.842*Z};
        double width=std::min({.027,depth*.142,h*.46});
        // The elbow is buried in a bank that extends to this lip.
        // Fine woody support goes in before its own compound leaves.
        Pt root{x*.833,.0,.323*Z};
        stem(root,hip,width,.85,i);
        stem(hip,end,width*.746,.311,i+1);
        Pt center=hip+(end-hip)*.484;
        crown(center,{w*.928,length*.554,depth},i,dye,0.,.61*drift/length,true);
        if(level<2)return;
        int n=std::clamp(int(1.46*length),2,4);
        for(int j=0;j<n;j++){
            if(j>=2&&level<3)break;
            unsigned k=i+16+j*11;
            double f=(j+u(k)*.714+.142)/n;
            Pt p=hip+(end-hip)*f;
            double sign=j%2==0?1.:-1.;
            Pt bud=p+Pt{w*sign*(.436-.184*f),-(.087+.049*u(k+1))*length,depth*.289};
            stem(p,bud,width*(.431-.267*f),.357,k);
            double spread=(.618-.236*f)*w;
            crown(bud,{spread,std::min(.41,length*.263),depth*.863},k,
                dye+.162*u(k+2),.097*sway(k+3),.287*sign,true);
            if(level>3)shoot(bud,std::min(w,.371),std::min(.382,.319*length),u(k+4)>.817?3:1,k+5,.949*sign);
        }
    }
    // Two different systems for shallow rooting space. On the sunny
    // side a fan trains long, stiff pinnae from a high graft union.
    // In a wet lee a fruiting espalier opens lower and reaches laterally.
    // Both fill a single continuous plane of soil. The cuticle, shadows
    // and mirrored geometry use the very same bent centreline.
    void train(double x,double radius,double height,double wet,double wind,unsigned i,bool fan)const{
        double reach=std::min({radius*.938,X-std::abs(x)-.038,height*(fan?.651:1.168)});
        double depth=std::min(.851*Z,.798*reach);
        double wide=std::min({.049*height,.116*reach,.118*depth,.163});
        double age=(fan?.132:.403)+.265*u(i)-.061*wet;
        Pt root{x,0,-.213*depth};
        Pt elbow=root+Pt{(.247*wind+.091*sway(i+1))*reach,
                         height*(fan?.687:.491),.101*depth};
        stem(root,elbow,wide,.684,i);
        Pt shade{reach*(fan?.764:.658),height*(fan?.224:.296),depth*.896};
        crown(elbow,shade,i,age,.181*wind,.142*sway(i+2),height<1.53);
        if(!level)return;
        int arms=level<2?2:level<3?4:6;
        double first=u(i+3)<.5?-1.:1.;
        for(int j=0;j<arms;++j){
            unsigned k=i+19+31*j;
            double sign=(j&1)?first:-first;
            double t=(j/2+.427*u(k))/3.;
            // Screened beds carry paired branch scaffolds of different
            // lengths. A fan's blades droop first on the exposed side.
            Pt base=fan?elbow:root+(elbow-root)*(.42+.441*t);
            Pt end{ x+sign*reach*(.639-.294*t+.099*sway(k+1)),
                    height*(fan?.713+.121*t-.097*wind*sign:.398+.437*t+.096*sway(k+2)),
                    depth*(j<2?.093:j<4?-.453:.387) };
            double width=wide*(fan?.242:.531)*(1.-.361*t);
            stem(base,end,width,fan?.49:.361,k);
            Pt tip=fan?base+(end-base)*.788:end;
            Pt size{reach*(.396-.095*t),height*(fan?.106:.174),depth*.564};
            crown(tip,size,k,age+.187*u(k+3),.149*sway(k+4),sign*(fan?.218:.337),true);
            if(level<3||j>=4)continue;
            Pt spur=end+Pt{sign*reach*.083,(fan?-.143:.087)*height,depth*.231};
            stem(end,spur,width*.569,.38,k+5);
            crown(spur,size*(fan?.621:.74),k+5,age+.238*u(k+6),0.,sign*(fan?-.672:.316),true);
            if(level>=4&&!fan&&j<3){
                double f=std::min({.492,.318*height,.467*depth,.163*reach});
                shoot(spur,f,f*.894,3,k+7,sign*.59);
            }
        }
    }
    void grow()const{
        const double edge=sat(.5+.5*a.z.z);
        const double wind=.763*sway(5)+.237*a.x.z;
        // Rootable depth, orientation and neighbourhood water demand
        // couple the upper crown, bank and trailing foliage species.
        const double wet=sat(.141+.687*supply+.211*sat(Z*.61)-.229*exposure+.079*edge+.09*sway(2));
        const double head=std::min(H,(3.49+1.89*wet)*std::min(Z,X)+.431);
        const bool narrow=Z>.242&&Z<.614&&X>.782&&head>1.087;
        const bool trees=narrow||(head>1.543&&X>.571&&Z>.369);
        const double crest=std::min(head,.697+.773*wet+.217*u(7)+.63*sat(.331*Z));
        const bool edgeGarden=drop>.174&&Z>.213&&X>.373;
        int count=trees?std::clamp(int(X/(.79+.282*head)+.48),1,2):0;
        double station=count?X/count:X;
        for(int j=0;j<count;j++){
            unsigned i=500+j*256;
            double t=(2.*j+1.-count)/count;
            double x=t*.892*X+.163*station*sway(i+8);
            double height=head*(j==0?.998:.567+.431*u(i+9));
            double variety=u(73+43*j)+.167*(exposure-wet);
            if(narrow||variety>.483)
                train(x,station,height,wet,wind,i,variety>.734);
            else thicket(x,station,height,wet,wind,i);
        }
        // A sill or table has room for a border of sun-seeking
        // rosettes even at the first street-detail level.
        bool border=!trees&&X<1.38&&H<1.55&&Z>.104;
        int banks=std::clamp(int(X/(.332+.669*crest)+.73),1,4);
        if(border&&X>.573&&Z>.143)banks=std::max(2,banks);
        double step=2.*X/banks;
        for(int j=0;j<banks;j++){
            if(!level&&trees&&(count==2?j!=banks/2:j%2))continue;
            unsigned i=1600+j*37;
            double t=(2.*j+1.-banks)/banks;
            double x=X*t*.909+.116*step*sway(i);
            double h=crest*(trees?.601+.389*u(i+1):.773+.22*u(i+1));
            double z=Z*(.133+.179*u(i+2))*(1.-.57*t*t);
            if(trees&&banks==1)x+=.207*X*wind;
            double dye=(border?.433:.218)+.455*u(i+3)-.057*wet;
            if((narrow||border)&&u(76)>.591)dye=.619+.184*u(i+3);
            Pt base{x,0,z};
            Pt tip=base+Pt{.047*step*sway(i+4),.483*h,.072*Z};
            double width=std::min(.723*step,X-std::abs(tip.x));
            // The broad bank itself reaches the soil plane. No thin
            // twigs are needed to support its distant outline.
            Pt size{width,tip.y,std::min(Z*(.513+.116*u(i+5)),Z-std::abs(tip.z))};
            if(level>1)stem(base,tip,std::min({.047*h,.071*Z,.092*width}),.489,i);
            crown(tip,size,i,dye,0.,0.,h<.667);
            if(level<2)continue;
            Pt lateral=tip+Pt{.421*width*sway(i+6),.174*h,-.421*Z};
            stem(tip,lateral,std::min(.019*h,.031*Z),.439,i+1);
            crown(lateral,size*.756,i+1,dye+.093,.127*sway(i+7),-.149*wind,h<1.17);
        }
        if(edgeGarden&&level>0){
            int n=std::clamp(int(.416*X+.51),1,2);
            double breadth=std::min({X/n*.949,3.8*Z,3.271});
            for(int j=0;j<n;j++){
                if(level<2&&j>0)break;
                unsigned k=2000+j*113;
                double x=X*.686*((2.*j+1.-n)+.485*sway(k+2))/n;
                double length=drop*(.534+.451*u(k+3))*(.787+.211*wet);
                runner(x,breadth*(.578+.421*u(k+5)),length,wet,k);
            }
        }
        if(level<3&&(!border||level<1))return;
        // The sheltered and exposed edges grow different rosette
        // families. Blooms take their water from the same soil column.
        int n=std::clamp(int(X*3.47+1.66),2,12);
        for(int j=0;j<n;j++){
            if(level==3&&n>8&&j%3==2)continue;
            unsigned k=2800+j*47;
            double t=(2.*j+.41+.961*u(k))/n-1.;
            double x=.782*X*t;
            double z=Z*(.151+.34*u(k+1))*(1.-.61*t*t);
            double width=std::min({1.366,2.461*X/n,Z*(border?1.073:.731)})*(.728+.39*u(k+2));
            double h=std::min(.81*crest,width*((border?1.146:.73)+.991*u(k+3)));
            double lean=.295*sway(k+4);
            unsigned kind=u(k+5)>.39+.483*wet?2:u(k+6)>.446?1:0;
            Pt origin{x,0,z},bud=origin+Pt{0,.166*h+.181*width*std::abs(lean),0};
            stem(origin,bud,std::min(.013,.029*width),.731,k);
            shoot(bud,width,h,kind,k+7,lean);
            if(level<4&&(!border||level<2))continue;
            shoot(bud,width*.738,.631*h,(kind+1)%3,k+9,.41*sway(k+11));
            if(u(k+12)<.19+.44*wet||(border&&j==0)){
                Pt stalk=bud+Pt{.124*width*sway(k+13),.609*h,.076*width};
                stem(bud,stalk,std::min(.009,width*.018),.531,k+14);
                double bloom=std::min({.313,.443*width,h*.472});
                shoot(stalk,bloom,.718*bloom,3,k+15,.241*sway(k+17));
            }
        }
    }
};

inline void plant(Kit& out,const Axes& soil,Pt span,unsigned seed,int level,
                  double green,double exposed,double drop=0.) {
    if(std::min({span.x,span.y,span.z})<.121)return;
    Copse{out,soil,.5*span.x,span.y,.5*span.z,seed,level,
          Copse::sat(green),Copse::sat(exposed),std::max(0.,drop)}.grow();
}
}
