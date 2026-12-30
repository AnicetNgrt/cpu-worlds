    // Included inside struct City. THE STREETS OF THE NEAR QUARTER, real bodies: street i has its middle at radius 44 + 23 i, 3.6 i metres over the square (moon/quarter.py).
    // Paving of cast dust without joints that could grow anything; worn paler in the middle; two inlaid bands of metal to walk along; a grating for the floor wash before the houses.
    // Behind the houses of the street below runs a canal in a raised trough: it waters the gardens and holds the water store. On its upper side the street has a railing, benches and lookouts.
    // The stairs (way lines of quarter.py) cross the canal; the railing is open where they arrive.
    // PERI_MOON_PAVE=0: the stones as before, with 1 cm of air between them. A gap of air is a yes or a no per pixel: walking, every joint finer than the pixel broke into dashes (a4d3's strip). Now the stones touch and overlap by
    // what their straight sides miss of the circle, and the joint is worked out from the place: pave() in my-forms.hpp.
    static bool paved(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_PAVE");return !q||*q!='0';}();return on;}
    static constexpr double Joint=.005;static double lap(double hw,double m){return hw*hw/(2*m)+.001;}
    static void paving(Build& b,Dice& d,double m,double hd,double a,double hw,int mat,double y){
        if(paved()){hw+=Joint;hd+=.004+lap(hw,m);y=-.05+(y+.05)*.12;}
        Solid& q=b.put(civ::Loft,{m*std::cos(a),y,m*std::sin(a)},{hw,hd,.05},mat);q.v={std::cos(a),0,std::sin(a)};q.w={0,1,0};q.u=q.v.cross(q.w);const double form[8]={1,1,hd/m,0,0,0,0,0};std::copy(form,form+8,q.s);(void)d;}
    void streetsNear(Build& b){
        Dice d(20261223);const int N=int((NearR-24)/23);
        for(int i=0;i<N;++i){const double q=44+23.*i,y=3.6*i,r0=i?q-3.02:31.45,r1=q+2.97;constexpr int Parts=16;int kind[2];
            for(int& id:kind){Build e;const double arc=T/Parts;double r=r0;int row=0;while(r<r1-.05){const bool band=std::abs(r-(q-1.75))<.10||std::abs(r-(q+1.65))<.10;const double next=[&]{for(double c:{q-1.75,q+1.65,q+2.55})if(r<c-.12&&r+1.15>c-.12)return c-.06;return std::min(r+.92,r1);}();
                    const bool metal=std::abs(r-(q-1.81))<.02||std::abs(r-(q+1.59))<.02,grate=std::abs(r-(q+2.49))<.02;const double end=metal?r+.12:grate?r+.30:std::min(next,r1),m=(r+end)/2,hd=(end-r)/2-.004;(void)band;if(hd<.02){r=end+.001;continue;}
                    const double want=metal?2.4:grate?.8:1.28,off=metal||grate?0:(row%2)*.5;const int n=std::max(2,int(arc*m/want));const double middle=std::abs(m-q);
                    for(int k=0;k<n;++k){const double a=arc*(k+.5+off)/n,hw=arc*m/n/2-.005;const int mat=metal?Slate:grate?Cable:middle<1.2?(d.odds(.8)?Deck:Dust):d.odds(.55)?Dust:d.odds(.7)?Deck:Bone;paving(e,d,m,hd,a,hw,mat,-.05+(metal?.001:d.of(-.004,.002)));}
                    r=end;++row;}
                kind[&id-kind]=f.add(e.take());}
            b.ring(0,0,y-.35,y-.022,r1+.03,r1+.03,r1-r0+.05,Rib);for(int k=0;k<Parts;++k)b.place(kind[k*7%3==0],{0,y,0},T*k/Parts,1,1,1,unsigned(d.next()));
            if(!i)continue;
            // the canal, on the ground of the street below
            const double c0=q-6.75,c1=q-3.35,Y=y-3.6;b.ring(0,0,Y-.3,Y+.62,c0,c0,.32,Bone);b.ring(0,0,Y-.3,Y+.62,c1+.32,c1+.32,.32,Bone);b.ring(0,0,Y-.2,Y+.44,c1+.01,c1+.01,c1-c0+.02,Water);b.ring(0,0,Y+.62,Y+.68,c0+.05,c0+.05,.42,Slate);b.ring(0,0,Y-.2,y-.05,q-3.0,q-3.0,.24,Rib);
            // the edge of the street: a part from stair to stair, eight times
            Build e;const double arc=T/8,gap=1.75/q,ro=q-2.88,mid=arc/2,look=2.6/q;const auto at=[](double r,double a,double h){return P{r*std::cos(a),h,r*std::sin(a)};};
            const auto rail=[&](double a0,double a1,double r){const int n=std::max(1,int((a1-a0)*r/1.55+.5));for(int k=0;k<=n;++k){const double a=a0+(a1-a0)*k/n;e.rod(at(r,a,-.06),at(r,a,1.08),k%4?.018:.032,Slate);if(k<n){const double c=a0+(a1-a0)*(k+1)/n;e.rod(at(r,a,1.09),at(r,c,1.09),.030,Ochre_);for(double h:{.30,.56,.82})e.rod(at(r,a,h),at(r,c,h),.009,Slate);}}};
            rail(gap,mid-look,ro);rail(mid+look,arc-gap,ro);
            {const P o{std::cos(mid),0,std::sin(mid)},l{-o.z,0,o.x};const double w=2.6,in=q-6.9;Solid& s=e.put(civ::Box,o*((in+q-2.96)/2)+P{0,-.12,0},{w,.12,(q-2.96-in)/2},Bone);s.u=l;s.v={0,1,0};s.w=l.cross({0,1,0});      // a lookout over the canal, on two brackets
                for(int g:{-1,1}){e.rod(o*(in+.4)+l*(g*2.1)+P{0,-.2,0},o*(q-3.05)+l*(g*2.1)+P{0,-2.3,0},.07,Slate);const P a=o*(in+.08)+l*(g*(w-.08)),c=o*(q-2.9)+l*(g*(w-.08));for(double h:{.56,1.09})e.rod(a+P{0,h,0},c+P{0,h,0},h>1?.03:.012,h>1?Ochre_:Slate);for(double t:{0.,.5,1.}){const P m=a+(c-a)*t;e.rod(m-P{0,.05,0},m+P{0,1.09,0},.022,Slate);}}
                const P a=o*(in+.08)-l*(w-.08),c=o*(in+.08)+l*(w-.08);for(double h:{.30,.56,.82,1.09})e.rod(a+P{0,h,0},c+P{0,h,0},h>1?.03:.010,h>1?Ochre_:Slate);for(int k=1;k<4;++k){const P m=a+(c-a)*(k/4.);e.rod(m-P{0,.05,0},m+P{0,1.09,0},.022,Slate);}}
            for(double s:{.27,.73}){const double a=arc*s;const P o{std::cos(a),0,std::sin(a)},l{-o.z,0,o.x},c=o*(q-1.35);const auto box=[&](P m,double hl,double hy,double ho,int mat){Solid& g=e.put(civ::Box,m,{hl,hy,ho},mat);g.u=l;g.v={0,1,0};g.w=l.cross({0,1,0});};
                for(int k=0;k<4;++k)box(c+o*(-.18+.12*k)+P{0,.44,0},1.05,.02,.05,Ochre_);for(int g:{-1,1})box(c+l*(.8*g)+P{0,.21,0},.05,.21,.22,Rib);for(int k=0;k<2;++k)box(c+o*.27+P{0,.66+.16*k,0},1.05,.055,.018,Ochre_);for(int g:{-1,1})box(c+o*.27+l*(.8*g)+P{0,.62,0},.03,.22,.02,Slate);}
            const int edge=f.add(e.take());for(int g=0;g<8;++g)b.place(edge,{0,y,0},-T*(g+.5*((i-1)%2))/8,1,1,1,unsigned(d.next()));}
#include "moon-roofs.inc"
        // Bridges between the roofs: 1.5 m wide, 14 m free, .12 m thick; a cable under the deck carries it. Three steps lead over each parapet.
        for(const auto& k:link){const P o{std::cos(k[0]),0,std::sin(k[0])},l{-o.z,0,o.x};const bool arcade=k[4]-3.6*std::round((k[2]-47)/23)>8;const double r0=k[1]-.9,r1=k[2]-(arcade?1.9:.9)+.9,y0=k[3]+1.12,y1=k[4]+1.12;(void)arcade;const P a=o*r0+P{0,y0,0},c=o*r1+P{0,y1,0},e=c-a;const P w=e.unit();
            Solid& s=b.put(civ::Box,(a+c)*.5-P{0,.06,0},{.75,.06,e.size()/2},Bone);s.u=l;s.w=w;s.v=w.cross(l);if(s.v.y<0)s.v=s.v*-1;for(int g:{-1,1}){const P q=l*(.70*g);for(double h:{.36,.70,1.05})b.rod(a+q+P{0,h,0},c+q+P{0,h,0},h>1?.024:.008,h>1?Ochre_:Slate);const int m=8;for(int i=0;i<=m;++i){const P z=a+e*(double(i)/m)+q;b.rod(z-P{0,.1,0},z+P{0,1.05,0},.014,Slate);}
                P was=a+q-P{0,.1,0};for(int i=1;i<=8;++i){const double t_=i/8.;const P z=a+e*t_+q*(1-.6*4*t_*(1-t_))-P{0,.1+1.5*4*t_*(1-t_),0};b.rod(was,z,.018,Slate);if(i%2==0&&i<8)b.rod(z,a+e*t_+q-P{0,.08,0},.014,Slate);was=z;}}
            for(int g:{0,1}){const P q=g?c:a,in=g?w:w*-1;for(int i=0;i<3;++i){Solid& z=b.put(civ::Box,q+P{in.x,0,in.z}*(.15+.30*i)-P{0,.15+.30*i+.06,0},{.75,.06,.17},Deck);z.u=l;z.v={0,1,0};z.w=l.cross({0,1,0});}for(int f:{-1,1})b.rod(q+l*(.7*f)-P{0,.06,0},q+l*(.7*f)+P{in.x,0,in.z}*1.0-P{0,1.10,0},.03,Slate);}}
        // White plates for one question: where does the light in the shade come from? Only with PERI_MOON_PLATE.
        if(std::getenv("PERI_MOON_PLATE")){b.put(civ::Box,{106.86,10.83,39.77},{.5,.03,.5},Plate_);b.put(civ::Box,{105.9,11.5,42.6},{.5,.5,.03},Plate_);b.put(civ::Box,{-20,.85,7},{.5,.03,.5},Plate_);}
    }
