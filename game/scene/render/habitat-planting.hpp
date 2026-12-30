#pragma once
#include "habitat-arboretum.hpp"

// A soil plane is part of the building. A planter can also reserve the
// outer 15 percent of its depth as an open edge. Beds share the exact
// same dimensional contract on a market sill, balcony and tower roof.
// All dimensions are metres, Y up, Z out. Growth never uses world
// position (the same lot is also constructed at the ray-page origin).
namespace peri::yard::arboretum {
enum class Habitat {local,tide};
// A planting section in metres. Below the medium sit a drainage mat
// and a connected cistern. Size growth for a dry interval from the
// collecting area, capillary storage and reclaimed supply. Seasonal rain
// affects wetting and flexure in the optical pass, not the mature roots.
struct RootZone {
    double medium,tank,supply;
    // The existing fibre chart uses whole steps. Half steps distinguish
    // living top cover, and three high address bits carry water access.
    static float ground(unsigned key,double supply){
        unsigned age=unsigned(std::clamp(supply*7.+.5,0.,7.));
        return float(0x550000u|(age<<13)|(key&8191u))+.5f;
    }
    static RootZone section(double height,double ratio,double recycled,double exposure,double capacity){
        double tank=std::min(.176,height*(.184+.104*capacity));
        double filter=std::min(.064,.112*height);
        double medium=std::max(.049,height-filter-tank);
        // Litres available and needed per square metre of planted area.
        // A broad overhang cannot charge a cistern beyond its capacity.
        double catchment=.703+.641*std::clamp(ratio,.0,3.8);
        double recharge=(8.6+21.4*capacity)*catchment+16.9*recycled;
        double stock=std::min(712.*tank,recharge);
        double accessible=stock+std::min(12.4,medium*31.)*(.44+.45*capacity);
        double load=(8.17+7.13*exposure)*(2.97+1.92*exposure);
        return {medium,tank,std::clamp(.083+.838*accessible/load,.137,.973)};
    }
};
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
    // The buttress of a mature tree widens below the root collar. Its
    // long axis runs from inside the trunk to the outermost root. Keep
    // the whole oriented profile inside the planted core.
    void flare(Pt root,Pt leader,double radius,unsigned i)const{
        if(level<4||radius<.086||Z<.72||X<1.3)return;
        Pt trunk=leader-root;
        int n=radius>.129?3:2;
        for(int j=0;j<n;++j){
            unsigned k=i+228+3*j;
            double azimuth=tau*(u(i+227)+(j+.211*sway(k))/n);
            Pt outward{std::cos(azimuth),0,std::sin(azimuth)};
            double h=std::min(trunk.y*.28,radius*(1.72+1.61*u(k+1)));
            if(h<.112)continue;
            double rx=radius*(.984+.472*u(k+3));
            double rz=radius*(.439+.175*u(k+2));
            Pt side{-outward.z,0,outward.x};
            Pt foot{rx+.27*radius,0,0};
            Pt p=trunk*(h/trunk.y);
            Pt tip{p.dp(outward)+.431*radius,h,p.dp(side)};
            auto span=[&](double along,double across){
                return std::abs(along)*rx+std::abs(across)*rz;
            };
            auto inside=[&](Pt q){
                Pt t=root+outward*q.x+side*q.z;
                return std::abs(t.x)+span(outward.x,side.x)<.884*X&&
                       std::abs(t.z)+span(outward.z,side.z)<.793*Z;
            };
            if(!inside(foot)||!inside(tip))continue;
            Pt mid=(tip+foot)*.5;
            Pt c=root+outward*mid.x+alongY*mid.y+side*mid.z;
            Pt half{rx+.5*std::abs(tip.x-foot.x),.5*h,rz+.5*std::abs(tip.z)};
            if(fit(c,{c,outward,alongY,side},half)<.99999)continue;
            Axes frame{a.at(root),a.dir(outward),a.y,a.dir(side)};
            out.profile(frame,metropolis::moss,foot,tip,rx,rz,1.,.181,.044);
            auto family=unsigned(127.*u(33+i/32));
            out.parts.back().origin=float(0x550000u|(family<<9)|(unsigned(32.*h+.5)&511u));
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
        // Upright clumps tangent to their soil carry a taproot inside
        // the existing footprint. Half units are exact throughout both
        // leaf tag ranges and their signed transition representation.
        bool basal=lean==0.&&std::abs(p.y-radii.y*scale)<.0000001;
        out.parts.back().origin=float(mark)+(basal?.5f:0.f);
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
        flare(root,top,log,i);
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
        flare(root,elbow,wide,i);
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
    // A clonal salt marsh grows out from a wandering rhizome. Wetter
    // pockets carry rushes, the exposed edge a low mat of fleshy leaves.
    // The highest culms and their joint at mud level persist at a distance.
    void marsh()const{
        double lee=.43*sway(77)+.31*a.x.z;
        double pool=sat(.71*supply+.317*u(80)-.201*exposure);
        double ceiling=std::min(H,(.42+1.94*pool)*(.65+.35*sat(2.4*Z)));
        int n=std::clamp(int(1.1+X/(.54+.641*Z)),1,4);
        double radius=X/n;
        double slope=.42*sway(83);
        for(int j=0;j<n;++j){
            unsigned k=71+173*j;
            double t=(2.*j+1.-n)/n;
            double x=t*X+.237*radius*sway(k+7);
            double z=Z*(slope*t+.193*sway(k+8));
            double tall=sat(.64*pool+.671*u(k+9)-.317*std::abs(t));
            double h=ceiling*(.312+.657*tall);
            double width=std::min(.826*radius,X-std::abs(x));
            double depth=std::min(.698*Z,Z-std::abs(z));
            double age=.268+.557*tall;
            Pt foot{x,0,z};
            Pt p=foot+Pt{.162*lee*width,.394*h,0};
            stem(foot,p,std::min({.037*h,.096*depth,.078*width}),.631,k);
            crown(p,{width,p.y,depth},k,age,.164*sway(k+11),-.131*lee,true);
            if(!level)continue;
            // Each flowering stem rises from the same soil column.
            // These folded rosettes retain a visible neck at high tide.
            int shoots=level==1?1:level==2?2:level==3?4:6;
            for(int q=0;q<shoots;q++){
                unsigned l=k+37+q*13;
                double sign=(q&1)?1.:-1.;
                double r=(q+.267*u(l))*.149;
                Pt root=foot+Pt{sign*width*r,0,depth*.633*sway(l+1)};
                double length=h*(.761+.193*u(l+2))*(1.-.33*r);
                double broad=std::min({width*.643,depth*.816,.617*length});
                double lean=.338*lee+.163*sway(l+3);
                Pt joint=root+Pt{.129*lee*broad,.147*length+.153*broad,0};
                double neck=std::min(.017,.046*broad);
                stem(root,joint,neck,.746,l);
                shoot(joint,broad,.709*length,tall>.373?2:0,l+4,lean);
                if(level<3||u(l+5)>tall||length<.42||q>=3)continue;
                Pt bud=root+Pt{broad*.387*lean,.927*length,.082*broad*sway(l+6)};
                stem(joint,bud,neck*.412,.624,l+7);
                double spike=std::min({.127,broad*.477,length*.189});
                shoot(bud,spike,.981*spike,3,l+8,lean);
            }
        }
    }
    // An exposed tree grows through two competing leaders. A persistent
    // wind keeps the scaffold on the lee side. In abundant water, supple
    // outer rods hang under their tips. The driest trees instead retain
    // a narrow spire and a tapering series of old horizontal whorls.
    void fork(double x,double reach,double height,double wet,double wind,unsigned i,int shape)const{
        bool taper=shape==1,trail=shape==2;
        double h=height*(.841+.141*u(i+2));
        double w=std::min({reach*.939,h*(taper?.459:1.381),X-std::abs(x)});
        double z=std::min(.851*Z,.911*w);
        double r=std::min({.037*h,.103*w,.112*z,.294});
        double lean=std::clamp(.27*wind+.151*sway(i+3),-.302,.302);
        double pigment=taper?.103+.211*u(i):.257+.572*u(i);
        Pt root{x,0,-.179*z};
        Pt fork=root+Pt{w*lean*.287,h*(taper?.269:.381),z*.139};
        Pt head{x+w*lean,h*(taper?.712:trail?.627:.753),-.101*z};
        stem(root,fork,r,.736,i);
        flare(root,fork,r,i);
        stem(fork,head,r*.776,.271,i+1);
        Pt size{w*(taper?.437:.751),h-head.y,.791*z};
        crown(head,size,i+1,pigment,.179*sway(i+4),-.167*lean);
        if(!level)return;
        double side=lean>0?-1.:1.;
        int last=level==1?2:level==2?4:6;
        for(int j=0;j<last;++j){
            unsigned k=i+11+31*j;
            double pair=j/2;
            double sign=j%2==0?side:-side;
            double t=(pair+.454*u(k))/3.;
            double spread=(taper?1.-.478*t:1.-.169*t)*(.857+.139*u(k+1));
            double radial=sign*spread*(pair==1?.293:.587);
            Pt crotch=fork+(head-fork)*(.145+.76*t);
            Pt tip{x+w*(lean*.712+radial),
                   h*(taper?.381+.386*t:trail?.695-.153*t:.667+.24*t),
                   z*(pair==1?.547*sign:.292*sway(k+2))};
            double q=r*(.516-.297*t);
            stem(crotch,tip,q,.341,k);
            Pt tuft{w*spread*(taper?.477:.52),h*(taper?.168:trail?.211:.113),
                    z*(pair==1?.421:.616)};
            crown(tip,tuft,k,pigment+.151*sway(k+3),.284*sway(k+4),-.279*sign);
            if(level<3||j>=4)continue;
            double fall=trail?-.331-.197*wet:taper?.117:.056*sway(k+5);
            Pt bud=tip+Pt{.124*w*sign,fall*h,.113*z};
            stem(tip,bud,.446*q,.217,k+1);
            Pt mid=tip+(bud-tip)*(trail?.641:1.);
            Pt leaf=trail?Pt{.233*w,.38*h,.261*z}:tuft*.735;
            crown(mid,leaf,k+1,pigment+.112*sway(k+6),.164*sway(k+7),-.074*sign,true);
            if(level<4||j>=2||!trail)continue;
            double width=std::min({.139*w,.19*h,.21*z,.489});
            shoot(bud,width,.791*width,wet>.713?3:1,k+17,.31*sign);
        }
    }
    // A continuous bed shares root space between successive stations.
    // Wide settling cells develop standards. Shallow coarse media feed
    // much shorter plants even when they have abundant air overhead.
    void orchard(double depth,unsigned culture=0)const{
        double wet=sat(.221+.737*supply-.281*exposure+.136*sway(28));
        double amount=std::max(.08,3.151*X*Z*depth);
        double wind=.66*sway(41)+.31*a.x.z;
        int n=std::clamp(int(1.+.594*X/(1.46+std::min(.387*H,1.52*Z))),1,3);
        double step=X/n;
        double leader=std::min({H,(.62+2.54*std::cbrt(amount/n))*(.659+.376*wet),
                                .421+std::min(step,Z)*(2.97+wet)});
        double grove=u(39)+.112*wet-.073*exposure;
        for(int j=0;j<n;++j){
            unsigned k=420+373*j;
            double x=(2.*j+1.-n)*step+sway(k)*.157*step;
            double w=std::min(.981*step,X-std::abs(x));
            double h=leader*(j==n/2?.992:.487+.477*u(k+1));
            double habit=grove+.149*sway(k+2);
            if(h<1.09||w<.478||Z<.289||depth<.193||culture==3){
                double rise=h*(.261+.207*u(k+3));
                Pt tip{x,rise,.013*Z};
                crown(tip,{.933*w,rise,.831*Z},k+4,.276+.514*u(k+5),0.,0.,h<.886);
                if(level>=1){
                    double size=std::min({.91*h,.786*w,1.046*Z});
                    Pt origin{x,0,-.236*Z},bud=origin+Pt{0,size*.19,0};
                    stem(origin,bud,.026*size,.734,k+6);
                    shoot(bud,size,.726*size,exposure>.61?2:1,k+7,.14*wind);
                }
            }else if(culture==2||habit<.183)train(x,w,h,wet,wind,k+40,habit<.086);
            else if(habit<.396)thicket(x,w,h,wet,wind,k+40);
            else fork(x,w,h,wet,wind,k+40,habit<.614?1:habit>.823?2:0);
            if(!level||h<1.03)continue;
            double rise=h*(.119+.051*u(k+27));
            crown({x,rise,.353*Z},{.876*w,rise,.364*Z},k+12,.187+.631*u(k+26),0.,0.,true);
            if(level<2)continue;
            int m=level==2?1:level==3?3:5;
            for(int q=0;q<m;++q){
                unsigned p=k+261+q*19;
                double sign=(q&1)?1.:-1.;
                double width=std::min({.628*w,.867*Z,.329*h,1.091});
                double height=width*(.63+.617*u(p));
                Pt base{x+sign*w*(.089+.167*q),0,(q<3?.296:-.401)*Z};
                Pt bud=base+Pt{0,.216*height,0};
                stem(base,bud,width*.017,.761,p);
                shoot(bud,width,height,wet>.48?0:2,p+1,.231*sway(p+2));
                if(level<3||q>1||u(p+5)>.174+.61*wet)continue;
                Pt high=base+Pt{.18*width*sign,1.114*height,.165*width};
                stem(bud,high,.012*width,.32,p+7);
                shoot(high,.278*width,.316*width,3,p+8,.317*sign);
            }
        }
        if(drop<.312||Z<.221||X<.416)return;
        // A mature spill survives even when the small lateral cuttings
        // are absent. The lower stem clears the lip at z = .70 Z.
        int count=std::clamp(int(.78+.36*X+.746*wet),1,3);
        for(int j=0;j<count;++j){
            if(j&&level<1)break;
            unsigned k=2161+j*149;
            double x=(2.*j+1.-count)*.777*X/count+.114*X*sway(k)/count;
            double width=std::min({.891*X/count,3.721*Z,3.271})*(.523+.46*u(k+6));
            runner(x,width,drop*(.416+.562*u(k+1)),wet,k);
        }
    }
    // The outlet crosses the coping above the soil. Every descending
    // shoot stays in the measured air beyond the widest point of the
    // supporting room, including a flared or rounded one below the lip.
    void curtain(double face)const{
        double air=Z-face;
        if(air<.234||H<.141||drop<.524||X<.782)return;
        int n=std::clamp(int(.78+.389*X+.711*supply),1,4);
        double roll=.713*sway(642)+.264*a.x.z;
        double reach=X/n;
        double breadth=std::min({reach,.766*drop,2.411});
        for(int j=0;j<n;++j){
            if(!level&&j!=n/2)continue;
            unsigned k=931+137*j;
            double x=(j*2.+1.-n)*reach+sway(k)*.133*reach;
            double length=drop*(j==n/2?.947:.404+.511*u(k+1));
            double d=.269*air,w=breadth*(.631+.293*u(k+2));
            double wind=w*(.176*roll+.137*sway(k+3));
            double green=.138+.431*u(k+4)+.139*supply;
            double thick=std::min({.037,d*.19,.093*w});
            Pt root{x,0,-Z+.054},support{x+.041*w*roll,.116,face+.49*air};
            Pt low{x+wind,-length*.813,face+.534*air};
            stem(root,support,thick,.941,k);
            stem(support,low,.864*thick,.427,k+1);
            Pt main=support+(low-support)*.53;
            crown(main,{w,.493*length,d},k,green,0.,.26*wind/length,true);
            if(level<2)continue;
            for(int m=0;m<(level>2?4:2);++m){
                unsigned p=k+15+17*m;
                double sign=(m&1)?1.:-1.;
                double along=(m*.174+.171*u(p)+.119);
                Pt joint=support+(low-support)*along;
                Pt bud=joint+Pt{sign*(.369+.177*u(p+1))*w,-length*(.074+.128*u(p+2)),
                                (.057+.112*u(p+3))*air};
                stem(joint,bud,thick*.562,.412,p);
                Pt tip=joint+(bud-joint)*.844;
                Pt size{.471*w,std::min(.27*length,.653),.751*d};
                crown(tip,size,p,green+.197*u(p+4),0.,sign*.29,true);
                if(level>3&&m<2){
                    double bloom=std::min({.35,.336*air,.367*length,.313*w});
                    shoot(bud,bloom,.972*bloom,u(p+8)>.61?3:1,p+7,.542*sign);
                }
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
            // In a deep bed the sheltered row colonises the inner
            // margin. Leave the outer row in reach of rain and sky.
            bool inner=Z>.72&&H>2.43&&X>1.3&&((seed+k)&1u);
            double z=Z*(inner?-.426-.243*u(k+1):.151+.34*u(k+1))*(1.-.61*t*t);
            double width=std::min({1.366,2.461*X/n,Z*(border?1.073:.731)})*(.728+.39*u(k+2));
            double h=std::min(.81*crest,width*((border?1.146:.73)+.991*u(k+3)));
            double lean=.295*sway(k+4);
            unsigned kind=u(k+5)>.39+.483*wet?2:u(k+6)>.446?1:0;
            Pt origin{x,0,z},bud=origin+Pt{0,.166*h+.181*width*std::abs(lean),0};
            stem(origin,bud,std::min(.013,.029*width),.731,k);
            shoot(bud,width,h,kind,k+7,lean);
            if(level<4&&(!border||level<2))continue;
            // At anthesis the oldest green whorl dies back. The
            // inflorescence stretches clear of the arch of its own
            // leaves. A lower soffit keeps a shaded specimen vegetative.
            double bloom=std::min({.313,.443*width,h*.472});
            double stretch=std::min(.907*h+.043*width,H-bud.y-.624*bloom-.009);
            bool flowers=u(k+12)<.19+.44*wet||(border&&j==0);
            if(flowers&&stretch>.723*h){
                Pt stalk=bud+Pt{.124*width*sway(k+13),stretch,.137*width};
                stem(bud,stalk,std::min(.009,width*.018),.531,k+14);
                shoot(stalk,bloom,.718*bloom,3,k+15,.241*sway(k+17));
            }else
                shoot(bud,width*.738,.631*h,(kind+1)%3,k+9,.41*sway(k+11));
        }
    }
};

inline void plant(Kit& out,const Axes& soil,Pt span,unsigned seed,int level,
                  double green,double exposed,double drop=0.,
                  Habitat habitat=Habitat::local) {
    if(std::min({span.x,span.y,span.z})<.121)return;
    Copse plants{out,soil,.5*span.x,span.y,.5*span.z,seed,level,
          Copse::sat(green),Copse::sat(exposed),std::max(0.,drop)};
    if(habitat==Habitat::tide)plants.marsh();
    else plants.grow();
}
}
