// THE LOOK AT WHAT HANGS ON A STRAND: the ray walks through the cells of the strand's wall; each asks the real piece. Down to a pixel of 3 m the pieces and their shadows stand alone, up to 6 m they give way to their own mean on the strand's wall.
inline double worksShare(double foot){const double t=std::clamp((6-foot)/3,0.,1.);return t*t*(3-2*t);}
// What a settlement was built of: painted steel, copper and bronze, brick and clay, blue enamel, green enamel, red lead.
inline int workMat(int m,unsigned built,int turn){using namespace civ;static constexpr int from[4]={Rust,SheetOchre,Bone,Indigo},to[6][4]={{Rust,SheetOchre,Bone,Indigo},{Copper,Bronze,Plaster,SheetSlate},{Brick,Clay,Concrete,SheetSlate},{Indigo,White,Plate,Rust},{Sage,Olive,Pale,Copper},{SheetRed,Ochre,Bone,SheetSlate}};const int k=int(chance(built,701)*5.999);for(int i=0;i<4;++i)if(m==from[i])return to[k][(i+turn)&3];return m;}
// Age: paint goes chalky, copper turns green, rust and dirt run down from edges in streaks. at: place in the piece.
inline void workAge(civ::Surface& s,int m,civ::P at,unsigned built,double px){using namespace civ;const double age=chance(built,703);if(m==Pane||m==Workpane||m==Wheel::Leafy||m==Wheel::Crop||m==Wheel::Straw||m==Wheel::Soil||m==Saffron||m==White)return;const auto mix=[](P a,P b,double t){return P{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};};
    const double fine=std::clamp(1.4-px/.5,0.,1.),spot=fine>0?.5+(WorkPlan::wave(built+5,at.x*.45+at.z*.3,at.y*.4)-.5)*fine:.5,run=fine>0?.45+(WorkPlan::wave(built+7,(at.x+at.z*.7)*2.3,at.y*.13)-.45)*fine:.45;
    if(m==Copper||m==Bronze)s.colour=mix(s.colour,{.20,.40,.33},std::clamp(1.7*age-.35+.7*(spot-.5),0.,.9)),s.metal*=1-.8*age,s.rough+=(.8-s.rough)*age;
    else{const double l=(s.colour.x+s.colour.y+s.colour.z)/3;s.colour=mix(s.colour,{.5*l+.22,.5*l+.21,.5*l+.20},.34*age*(.4+1.2*spot));if(m!=Brick&&m!=Clay&&m!=Concrete&&m!=Plaster)s.colour=mix(s.colour,{.21,.095,.045},std::clamp((run-.62+.28*age)*2.6,0.,.75)*age);else s.colour=mix(s.colour,{.10,.09,.08},std::clamp((run-.55)*2,0.,.5)*age);}}
inline bool within(double ww,double mw,double m0,double r0,double rr,double& a,double& e);
inline thread_local double worksFoot=0;      // how wide a pixel is where the works are being asked
inline bool pieceHit(const Wheel& w,const WorkPlan& p,const Body& b,const WorkPlan::Cell& row,int k,int piece,const P3& o,double mx,double mz,double wx,double wz,double dy,double ro,double ry,double rs,double from,double to,civ::Found& out,DeckSeen& seen,bool any=false){
    using civ::P;const auto& g=p.middle[size_t(k)];const double c=g[0],s=g[1],yc=row.y0+Wheel::workHigh/2,R=b.r0-workDeep+rs*(yc-b.y0),sx=(p.flip(row,k)?-1.:1.)*2*pi*R/p.n/Wheel::workWide;const auto& q=w.workPiece[size_t(piece)+(worksFoot>.45+.35*chance(p.key(row,k),711)?size_t(Wheel::workMany):0)];
    const P m{(mx*s-mz*c)/sx,o.y-yc,mx*c+mz*s-ro},v{(wx*s-wz*c)/sx,dy,wx*c+wz*s-ry};civ::Found f;f.t=to;
    if(!w.kit.lib.f.trace(q.part,m,v,from,f,any,p.key(row,k)))return false;if(any)return true;      // a shadow only asks whether
    seen.piece=&q;seen.i=k;seen.j=int(p.built(row)&0x7fffffffu);const int turn_=row.piece>=Wheel::Homes0&&row.piece<=Wheel::Homes13?int(chance(p.key(row,k),709)*3.999):0;seen.turn=-1;f.mat=workMat(f.mat,p.built(row),turn_);seen.beside=0;seen.local=m+v*f.t;seen.ln=f.n.unit();const double sg=sx<0?-1:1;
    out=f;out.n=P{f.n.x/sx*s+f.n.z*c,f.n.y,-f.n.x/sx*c+f.n.z*s};for(P& u:out.ax)u=P{u.x*sg*s+u.z*c,u.y,-u.x*sg*c+u.z*s};return true;}
inline bool workHit(const Body& b,P3 o,P3 d,double from,double far,civ::Found& out,DeckSeen& seen,bool* touched=nullptr,bool any=false){
    const Wheel& w=great();const WorkPlan& p=workPlans()[size_t(b.work-1)];const int joint=int(b.lift);const double H=b.y1-b.y0,cx=(b.x1-b.x0)/H,cz=(b.z1-b.z0)/H,rs=(b.r1-b.r0)/H,k0=o.y-b.y0;
    const double mx=o.x-b.x0-k0*cx,mz=o.z-b.z0-k0*cz,wx=d.x-cx*d.y,wz=d.z-cz*d.y,ro=b.r0-workDeep+k0*rs,ry=rs*d.y,ww=wx*wx+wz*wz,mw=mx*wx+mz*wz,m0=mx*mx+mz*mz;
    double a=from,e=far,t0,t1;if(std::abs(d.y)>1e-12){double q=(b.y0-o.y)/d.y,z=(b.y1-o.y)/d.y;if(q>z)std::swap(q,z);a=std::max(a,q);e=std::min(e,z);}else if(k0<0||k0>H)return false;
    if(!within(ww,mw,m0,ro+workDeep,ry,t0,t1))return false;a=std::max(a,t0);e=std::min(e,t1);if(within(ww,mw,m0,ro,ry,t0,t1)){if(t0>a)e=std::min(e,t0+.02);else if(t1>a)a=t1;}if(!(a<e))return false;
    const double step=2*pi/p.n;double t=a;const double eps=1e-7*std::max(1.,a);const double x_=mx+wx*(a+eps),z_=mz+wz*(a+eps);int k=std::clamp(int(std::floor((std::atan2(z_,x_)+pi)/step)),0,p.n-1);WorkPlan::Cell row=p.cell(o.y+d.y*(a+eps),k);
    const int si=mx*wz-mz*wx>0?1:-1,sj=d.y>0?1:-1;
    const auto side=[&]{const auto& g=p.edge[size_t(k+(si>0?1:0))];const double c=g[0],s=g[1],n=wx*s-wz*c;if(std::abs(n)<1e-15)return 1e30;const double q=(mz*c-mx*s)/n;return q>t-1e-9?q:1e30;};
    const auto level=[&]{return std::abs(d.y)<1e-12?1e30:((sj>0?row.y1:row.y0)-o.y)/d.y;};double tu=side(),tv=level();
    for(int n=0;n<600&&t<e;++n){const double next=std::min(tu,tv);const int piece=row.piece>=0&&p.open(row,k,joint)?row.piece:-1;
        if(piece>=0){if(touched)*touched=true;if(pieceHit(w,p,b,row,k,piece,o,mx,mz,wx,wz,d.y,ro,ry,rs,std::max(from,t-.02),std::min(e,next+.02),out,seen,any))return true;}
        t=next;if(tu<tv){k=(k+si+p.n)%p.n;tu=side();row=p.cell(o.y+d.y*(t+1e-9*std::max(1.,t)),k);tv=level();}else{row=p.cell(sj>0?row.y1+1e-4:row.y0-1e-4,k);tv=level();}}
    return false;
}
// The cells with pieces in them that a pixel can reach at all, noted once for all its samples.
struct NearCells {struct One {WorkPlan::Cell c;int k;};int n=0;bool whole=true;One at[24];};
// IS ANYTHING NEAR AT ALL? One cautious look at the cells which a ray `wide` metres thick passes in the shell: only if one of them carries a piece do the samples begin.
inline bool worksNear(const Body& b,P3 o,P3 d,double far,double wide,NearCells* list=nullptr){if(list)list->n=0,list->whole=true;const auto many=[&]{if(list)list->whole=false;return true;};
    const WorkPlan& p=workPlans()[size_t(b.work-1)];const int joint=int(b.lift);const double H=b.y1-b.y0,cx=(b.x1-b.x0)/H,cz=(b.z1-b.z0)/H,rs=(b.r1-b.r0)/H,k0=o.y-b.y0,mx=o.x-b.x0-k0*cx,mz=o.z-b.z0-k0*cz,wx=d.x-cx*d.y,wz=d.z-cz*d.y,ro=b.r0-workDeep+k0*rs,ry=rs*d.y,ww=wx*wx+wz*wz,mw=mx*wx+mz*wz,m0=mx*mx+mz*mz;
    double a=0,e=far,t0,t1;if(std::abs(d.y)>1e-12){double q=(b.y0-wide-o.y)/d.y,z=(b.y1+wide-o.y)/d.y;if(q>z)std::swap(q,z);a=std::max(a,q);e=std::min(e,z);}
    if(ww<1e-18)return many();if(!within(ww,mw,m0,ro+workDeep+wide,ry,t0,t1))return false;a=std::max(a,t0);e=std::min(e,t1);if(ro-wide>1&&within(ww,mw,m0,ro-wide,ry,t0,t1)){if(t0>a)e=std::min(e,t0);else if(t1>a)a=t1;}if(!(a<e))return false;
    const double step=2*pi/p.n,f0=std::atan2(mz+wz*a,mx+wx*a),turn=std::remainder(std::atan2(mz+wz*e,mx+wx*e)-f0,2*pi),m=1.3*wide/std::max(1.,ro)+1e-6;const int k1=int(std::floor((std::min(f0,f0+turn)-m+pi)/step)),k2=int(std::floor((std::max(f0,f0+turn)+m+pi)/step));if(k2-k1>7||k2-k1>=p.n)return many();
    const double ya=o.y+d.y*a,yb=o.y+d.y*e,lo=std::max(b.y0,std::min(ya,yb)-2*wide),hi=std::min(b.y1,std::max(ya,yb)+2*wide);if(hi-lo>400)return many();
    for(int q=k1;q<=k2;++q){const int k=((q%p.n)+p.n)%p.n;double y=lo;for(int n=0;n<40;++n){const auto c=p.cell(y,k);if(c.piece>=0&&p.open(c,k,joint)){if(!list)return true;if(list->n>=24)return many();list->at[list->n++]={c,k};}if(c.y1>=hi)break;y=c.y1+1e-4;}}
    return list&&list->n>0;}
// The same look as workHit, but only at the noted cells: no walk.
inline bool nearHit(const Body& b,const NearCells& list,P3 o,P3 d,double from,double far,civ::Found& out,DeckSeen& seen,bool* touched=nullptr,bool any=false){
    if(!list.whole)return workHit(b,o,d,from,far,out,seen,touched,any);
    const Wheel& w=great();const WorkPlan& p=workPlans()[size_t(b.work-1)];const double H=b.y1-b.y0,cx=(b.x1-b.x0)/H,cz=(b.z1-b.z0)/H,rs=(b.r1-b.r0)/H,k0=o.y-b.y0,mx=o.x-b.x0-k0*cx,mz=o.z-b.z0-k0*cz,wx=d.x-cx*d.y,wz=d.z-cz*d.y,ro=b.r0-workDeep+k0*rs,ry=rs*d.y,ww=wx*wx+wz*wz,mw=mx*wx+mz*wz,m0=mx*mx+mz*mz;
    double a=from,e=far,t0,t1;if(std::abs(d.y)>1e-12){double q=(b.y0-o.y)/d.y,z=(b.y1-o.y)/d.y;if(q>z)std::swap(q,z);a=std::max(a,q);e=std::min(e,z);}else if(k0<0||k0>H)return false;
    if(!within(ww,mw,m0,ro+workDeep,ry,t0,t1))return false;a=std::max(a,t0);e=std::min(e,t1);if(within(ww,mw,m0,ro,ry,t0,t1)){if(t0>a)e=std::min(e,t0+.02);else if(t1>a)a=t1;}if(!(a<e))return false;
    int n=0,who[24];double in[24],to[24];
    for(int i=0;i<list.n;++i){const auto& q=list.at[i];double u=a,v=e;const auto keep=[&](double at0,double slope){if(std::abs(slope)<1e-15){if(at0<0)v=-1;}else{const double t=-at0/slope;if(slope>0)u=std::max(u,t);else v=std::min(v,t);}};
        const auto& g=p.edge[size_t(q.k)];const auto& h=p.edge[size_t(q.k+1)];keep(mz*g[0]-mx*g[1],wz*g[0]-wx*g[1]);if(!(u<v))continue;keep(mx*h[1]-mz*h[0],wx*h[1]-wz*h[0]);if(!(u<v))continue;keep(o.y-q.c.y0,d.y);keep(q.c.y1-o.y,-d.y);if(!(u<v))continue;
        int j=n++;while(j>0&&in[j-1]>u){in[j]=in[j-1];to[j]=to[j-1];who[j]=who[j-1];--j;}in[j]=u;to[j]=v;who[j]=i;}
    for(int i=0;i<n;++i){if(touched)*touched=true;const auto& cell=list.at[who[i]];if(pieceHit(w,p,b,cell.c,cell.k,cell.c.piece,o,mx,mz,wx,wz,d.y,ro,ry,rs,std::max(from,in[i]-.02),std::min(e,to[i]+.02),out,seen,any))return true;}
    return false;}
// WHAT HANGS ON A STRAND IS ASKED LAST. The search through the tree only notes which strands' shells a ray crosses; when it is known what stands in front, the noted ones are asked, the nearest first, and those behind not at all.
struct Hanging {int n=0;int at[64];double t[64];void add(int i,double t_){if(n>=64)return;int k=n++;while(k>0&&t[k-1]>t_){t[k]=t[k-1];at[k]=at[k-1];--k;}t[k]=t_;at[k]=i;}};
// CORNERS AND LAMPLIGHT OF THE PIECES, KEPT. For pixels wider than half a metre: how open a place on a flat face is, and how much lamplight falls on it, belong to the piece and not to the strand it hangs on. One value for each square metre of a face, from a full look of seven rays at the middle of that square;
// worked out when first asked for, always at the same point, so it does not matter who asks first.
struct CornerStore {static constexpr size_t many=1u<<20;std::vector<std::atomic<uint64_t>> at=std::vector<std::atomic<uint64_t>>(many);};
inline CornerStore& cornerStore(){static CornerStore s;return s;}
inline bool keptCorner(const Wheel& w,const DeckSeen& seen,const civ::Found& f,const civ::P& ln,double& open,double& lamp){using civ::P;
    if(!f.what)return false;const auto& part=w.kit.lib.f.part[size_t(seen.piece->part)];const ptrdiff_t no=f.what-part.solid.data();if(no<0||size_t(no)>=part.solid.size()||no>4095||f.what->kind!=civ::Box)return false;
    const civ::Solid& s=*f.what;const double way[3]={ln.dot(s.u),ln.dot(s.v),ln.dot(s.w)};int ax=-1;for(int i=0;i<3;++i)if(std::abs(way[i])>.9995)ax=i;if(ax<0)return false;const P axis[3]={s.u,s.v,s.w};const double H[3]={s.h.x,s.h.y,s.h.z};const int a=(ax+1)%3,b=(ax+2)%3;const P q=seen.local-s.c;
    const int i=std::clamp(int(std::floor(q.dot(axis[a]))),-32,31),j=std::clamp(int(std::floor(q.dot(axis[b]))),-32,31);const uint64_t key=1ull|uint64_t(seen.piece-w.workPiece.data())<<1|uint64_t(no)<<8|uint64_t(ax*2+(way[ax]>0?1:0))<<20|uint64_t(i+32)<<23|uint64_t(j+32)<<29;      // 35 bits
    auto& store=cornerStore();const size_t home=size_t((key*0x9E3779B97F4A7C15ull)>>44);for(size_t t=0;t<4;++t){const uint64_t v=store.at[(home+t)&(CornerStore::many-1)].load(std::memory_order_relaxed);if(v==0)break;if((v&0x7ffffffffull)==key){open=double((v>>35)&1023)/1023;const double l=double(v>>45)/524287;lamp=l*l*40;return true;}}
    const auto mid=[&](int k,double h){return std::clamp(k+.5,-std::max(0.,h-.05),std::max(0.,h-.05));};const P n=axis[ax]*(way[ax]>0?1.:-1.),o=s.c+n*(H[ax]+.03)+axis[a]*mid(i,H[a])+axis[b]*mid(j,H[b]);const P u=std::abs(n.y)<.9?P{n.z,0,-n.x}.unit():P{1,0,0},t{n.y*u.z-n.z*u.y,n.z*u.x-n.x*u.z,n.x*u.y-n.y*u.x};open=0;
    for(int k=0;k<7;++k){const double g=k*2.39996,z=std::sqrt((k+.5)/7),l=std::sqrt(1-z*z);const P e=u*(l*std::cos(g))+t*(l*std::sin(g))+n*z;civ::Found h;h.t=e.z<0?std::min(40.,std::max(.03,-o.z/e.z)):40;const bool wall=h.t<40;open+=w.kit.lib.f.trace(seen.piece->part,o,e,.02,h)||wall?.18+.5*h.t/40:1;}open/=7;lamp=Wheel::deckLight(*seen.piece,o,n);
    const uint64_t O=uint64_t(std::lround(std::clamp(open,0.,1.)*1023)),L=uint64_t(std::lround(std::sqrt(std::clamp(lamp/40,0.,1.))*524287)),v=key|O<<35|L<<45;open=double(O)/1023;const double l=double(L)/524287;lamp=l*l*40;
    for(size_t t=0;t<4;++t){uint64_t none=0;if(store.at[(home+t)&(CornerStore::many-1)].compare_exchange_strong(none,v,std::memory_order_relaxed)||(none&0x7ffffffffull)==key)break;}
    return true;}
