    // A narrow terminal wing can run for the whole depth of a street.
    // Carry the original pressure core in a shear wall at one end and
    // turn a stack of occupied stair landings towards both side streets.
    // Longitudinal and transverse spans are independent. In particular a
    // tapered top must not turn a forty-metre inhabited wall into a blank.
    bool crosslights(int stone,C a,C c,double bevel,double side,unsigned key,
                     double foot,double head){
        double high=c.y-a.y;
        bool end=a.rz+c.rz>a.rx+c.rx;
        double length=end?std::min(a.rz,c.rz):std::min(a.rx,c.rx);
        double width=end?std::min(a.rx,c.rx):std::min(a.rz,c.rz);
        if(sealed||high<5.221||width<.326||length<1.751||high<foot+head+1.814)return false;
        double s=end?(b.a.z.z>.0?1.:-1.):side;
        double drift=.414+.141*use.exposed+.081*u(key+2103);
        int panel=use.residents>.39?residence:use.shift>.49?vertical:
                  use.service>.59?meeting:waterglass;
        auto station=[&](double v){return mix(a,c,std::clamp(v,0.,1.));};
        auto face=[&](C p,double centre,double span,double thickness){
            if(end){
                p.z+=centre*p.rz;p.rz*=span;p.rx*=thickness;
            }else{
                p.x+=centre*p.rx;p.rx*=span;p.rz*=thickness;
            }
            return p;
        };
        cut(panel,face(a,.0,.968,.913),face(c,.0,.954,.921),bevel*.57,foot,head);
        // The closed stair twists with the changing cross-section. Its
        // exposed tread-edge is wider at the entrance than at roof level.
        auto root=face(a,s*(.727-.103*drift),.291,1.);
        auto crown=face(c,s*(.527+.227*drift),.179,.986);
        cut(stone,root,crown,bevel*.734,foot+.069,head+.062);
        if(!b.level)return true;
        C start=station((foot+.188)/high);
        C stop=station(1.-(head+.197)/high);
        cut(use.shift>.471?trim:clay,
            face(start,-.693*s,.157,.981),
            face(stop,-.43*s,.104,.997),.143);
        if(b.level<2)return true;
        int n=std::clamp(int(high/(step*(4.78+.71*use.shift))+.377),1,6);
        for(int i=1;i<=n;++i){
            double t=(i+u(key+11+i)*.223)/(n+1.);
            double middle=foot+.581+(high-foot-head-1.312)*t;
            double depth=std::min(.116*high,.347+.133*u(key+131+i));
            auto lower=station((middle-depth)/high);
            auto upper=station((middle+.193)/high);
            // The chamfer follows the actual sloping return, keeping the
            // projected centre line inside the parcel at every ordinate.
            double axis=s*(i%2?.18:-.147);
            cut(i%2?stone:trim,face(lower,axis,.658,.938),
                                 face(upper,axis+s*.037,.723,1.),.181);
            if(b.level<3||length<2.71)continue;
            int bars=std::clamp(int(length/2.471),1,3);
            double rise=std::min(.37*high/(n+1.),1.731);
            for(int j=0;j<bars;++j){
                double at=s*((j+.5)/bars-.632)*.771;
                auto p=station((middle-rise)/high);
                auto q=station((middle+.147)/high);
                cut(trim,face(p,at,.019,.976),face(q,at+.039*s,.029,.971),.167);
            }
        }
        return true;
    }
