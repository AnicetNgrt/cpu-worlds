// What years of use and repair leave on a wall that nothing else breaks up. No trace without a cause that can be seen or named: a crack from the ground where the house has settled, and its repair;
// the clean field and the rusty fixings of a sign that was taken down; soot round the head of a chimney; the band polished by those who pass, scrapes of cart hubs, the splashed foot,
// round and pale free corners. Rain streaks below ledges are in wall.hpp (runs, track). Included by wall.hpp inside civ::wall, after struct Wall.
// Each trace fades into its own mean once finer than a pixel. The means at a distance are sampled from this same look.
struct Used {
    static bool on(Kind k){return k==Stones||k==Bricks||k==Render;}
    // A settlement crack: metres beside its line, and how open it is (1 at the ground, 0 where it ends). At most one in 13 m of wall, on every second old wall at most.
    struct Crack {double d=1e9,open=0;int key=0;};
    static Crack crack(const Wall& m,double a,double b){
        const double g=m.foot+(b-m.foot0);Crack c;if(m.foot>1e8||g>6.5||m.level)return c;const int i=int(std::floor(a/13.));const unsigned h=m.house%89+600;
        if(rnd(i,3,h)>=.14+.38*m.age)return c;const double top=2.2+3.6*rnd(i,5,h),x0=(i+.25+.5*rnd(i,7,h))*13.,lean=.34*(rnd(i,9,h)-.5),G=std::max(0.,g);
        if(G>=top)return c;c.key=i;c.open=1-soft((G/top-.45)/.55);c.d=a-(x0+lean*G+.62*(noise(G/1.15,i*3.7,h+1)-.5)+.17*(noise(G/.24,i*5.1,h+2)-.5)+.035*(noise(G/.05,i*2.9,h+3)-.5)*keep(.05,m.px));return c;
    }
    static double strip(const Wall& m,double a,double b,const Crack& c){      // the mended strip: as wide as a trowel, ragged at its edges
        if(c.open<=0)return 0;const double wide=(.045+.055*c.open)*(1+.8*(noise(b/.16,c.key*1.7,620)-.5));return cover(c.d+.018*(noise(b/.045,a/.045,621)-.5)*keep(.05,m.px),2*wide,m.px)*std::min(1.,c.open*6);}
    struct Stone {double fresh=0,body=1,tone=0;};
    static Piece piece(const Wall& m,double a,double b){const bool r=m.mat==Granite;return m.k==Bricks?course(a,b,Wall::brickW,Wall::brickH,.035,.5,m.house%97+3):course(a,b,r?.62:.95,r?.31:.42,r?.42:.14,.5,m.house%97+5);}
    // The mason who closed the crack put new stones where it had split the old ones. Asked at the stone's middle, so a stone is new as a whole or not at all.
    static Stone stone(const Wall& m,double a,double b){
        Stone r;const Piece p=piece(m,a,b);const double s=keep(p.h,m.px);if(s<=0)return r;const Crack c=crack(m,a-p.u+p.w/2,b-p.v+p.h/2);
        if(c.open<=0||std::abs(c.d)>p.w*.5||rnd(p.i,p.j,502)>.45)return r;r.fresh=s;r.tone=s*(rnd(p.j,p.i,504)-.5);r.body=soft((std::min(std::abs(p.du),std::abs(p.dv))-.006)/.012);return r;
    }
    // Added to the height of the material: h is the height without it.
    static double raise(const Wall& m,double a,double b,double h){
        const Crack c=crack(m,a,b);if(c.open<=0||std::abs(c.d)>1.2)return h;
        if(m.k==Render){const double in=strip(m,a,b,c);return h*(1-.6*in)+.0028*in-.004*line(c,m.px)*reopened(b,c);}
        const Stone s=stone(m,a,b);return h+.0045*s.fresh*s.body;
    }
    static double line(const Crack& c,double px){return line_(c.d,.0035,px);}
    static double reopened(double b,const Crack& c){return soft((noise(b/.7,c.key*4.3,630)-.52)*6)*c.open;}      // the ground went on moving: a hair line in the repair, in places
    // q.edge: metres to a free upright corner, 1e9 if none near. q.ground: metres above the ground. q.signW, q.soot: set by the engine, which knows the bodies.
    static void look(const Wall& m,const Cause& q,double a,double b,P base,P& col,double& rough){
        if(m.level)return;const double px=m.px;
        if(const Crack c=crack(m,a,b);c.open>0&&std::abs(c.d)<1.2){
            const double tone=.9+.2*rnd(c.key,11,m.house%89+600);const P mortar=P{.47,.435,.37}*tone;
            if(m.k==Render){const double in=strip(m,a,b,c);col=mix(col,mix(mortar,base*1.12,.45)*(1+.14*(m.cloud_(a,b,.12,.09,0,622)-.5)*keep(.12,px)),.80*in);rough=std::min(1.,rough+.05*in);col=mix(col,P{.05,.045,.04},.85*reopened(b,c)*line(c,px));}
            else {const Piece p=piece(m,a,b);const Stone s=stone(m,a,b);col=mix(col,base*(1.20+.16*s.tone),.75*s.fresh*s.body);
                const double near_=soft((.30*c.open+.06-std::abs(c.d))/.10),g=m.k==Bricks?.013:.022,n=keep(p.h,px);col=mix(col,mortar,.88*near_*(n*seam(p,g,px)+(1-n)*std::min(1.,g*(1/p.w+1/p.h))));}      // joints filled again along the crack
        }
        // A sign was taken down: the wall behind it was not rained on and not dusted. Its rim holds the dirt that gathered against the board, its fixings left holes that bleed rust.
        if(q.signW>0){const double x=q.signX,y=q.signY,e=std::max(.012,px),in=std::clamp((q.signW-std::abs(x))/e+.5,0.,1.)*std::clamp((q.signH-std::abs(y))/e+.5,0.,1.),f=fade(.05,.5,px)*q.seen;
            col=mix(col,base*1.17,.50*in*f*(.8+.4*(m.cloud_(a,b,.3,.2,0,640)-.5)*keep(.3,px)));
            const double off=std::max(std::abs(x)-q.signW,std::abs(y)-q.signH),rim=off>-.01?std::exp(-std::max(0.,off)/.018)*(1-in):0;col=col*(1-.30*rim*f*(y>0?1.:.55));
            for(int i:{-1,1})for(int j:{-1,1}){const double u=x-i*(q.signW-.07),v=y-j*(q.signH-.06),r=std::hypot(u,v);col=mix(col,P{.03,.027,.025},.9*f*dot_(.008,r,px));
                if(v<0&&v>-.45){const double w=.006+.012*std::min(1.,-v/.2),s=std::max(w,.6*px);col=mix(col,P{.17,.075,.03},.55*f*(w/s)*std::exp(-sq_((u+.006*(noise(v/.05,i*3.+j,641)-.5))/s))*(1-soft(-v/.45)));}}
        }
        if(q.soot>0){const double k=fade(.05,.6,px),s=q.soot*(.75+.6*(m.cloud_(a,b,.13,.30,0,650)-.5)*k);col=mix(col,P{.022,.020,.019},std::clamp(s,0.,.85));rough=std::min(1.,rough+.05*s);}
        if(q.ground<2.4){const double g=std::max(0.,q.ground),k=fade(.4,5,px),k1=fade(.03,.5,px);
            // Shoulders and hips, only along the stretches where people keep close to the wall.
            const double way=soft((noise(a/3.7,house_(m.house)+.4,540)*k+.5*(1-k)-.40)*4),band=std::exp(-sq_((g-1.02)/.34)),rub=q.seen*way*band*(.55+.9*(m.cloud_(a,b,.24,.10,0,541)-.5)*k1);
            col=mix(col,P{col.x*.70,col.y*.655,col.z*.59},.78*std::clamp(rub,0.,1.));rough=rough-(rough-.62)*.55*std::clamp(rub,0.,1.);
            // Hubs of carts: pale level scrapes a hand long or two, at the height of an axle.
            const double line=noise(a/.55,b/.011,546)*fade(.004,.05,px)+.5*(1-fade(.004,.05,px)),where=soft((noise(a/1.3,3.7,547)*k+.5*(1-k)-.60)*7),at=q.seen*where*std::exp(-sq_((g-.64)/.10));
            col=mix(col,base*1.22,.70*at*share(line-.52,.18,gone_(1,fade(.004,.05,px))));
            // Foot: dust and splashed dirt with an uneven upper edge.
            const double top=.15+.42*noise(a/.8,6.1,550)*k1+.21*(1-k1),dirt=q.seen*lowExp(g,top,px);col=mix(col,P{.115,.095,.070},.60*dirt*(.75+.5*(m.cloud_(a,b,.07,.05,0,551)-.5)*k1));
        }
        if(q.edge<.4&&q.ground<2.3){const double k=fade(.03,.4,px),high=soft((2.15-q.ground)/.8),wide=.030+.035*noise(b/.31,1.9,560),at=q.seen*high*std::exp(-std::max(0.,q.edge)/std::hypot(wide,.5*px))*(.45+1.1*(noise(b/.09,q.edge/.05,561)*k+.5*(1-k)))*wide/std::hypot(wide,.5*px);
            const double grease=q.seen*high*std::exp(-q.edge/.16)*.22;col=col*(1-grease);col=mix(col,base*1.18,.68*std::clamp(at,0.,1.));}
    }
};
