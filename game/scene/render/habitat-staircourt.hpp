// An inhabited landing faces two streets. Keep the top turn, clear
// width and outer parapet at their actual travel coordinates. Beneath
// them a recessed cabinet opens to the lower street. The two splayed
// side walls and the back of the cabinet carry the floor above it.
inline void Gallery::landingBase(Kit& out,const Bay& g,double left,double z)const{
    const double l=left-.173,r=g.r()-.079;
    double x=.5*(l+r);
    double width=r-l;
    double high=std::min(deck-.497,2.521+.347*unit(g.seed+320));
    double a=z+.462,f=z+.866;
    bool archive=g.use==domestic||g.use==survey;
    course(out,stone,l,r,grade,deck,z-.866,a,.119);
    course(out,sill,l+.028,r-.028,high-.053,deck-.017,a-.286,f,.27);
    if(!level)return;
    Booth b(out,this->a,q,g.seed+67049,g.use,need);
    int panel=archive?heartwood:role==2?patina:metal;
    int mask=role==2?enameled:archive?residence:g.use==repair?vent:lounge;
    double bottom=grade+.291;
    for(int s:{-1,1}){
        double axis=x+s*(.5*width-.163);
        b.fold(stone,{grade,axis,a+.069,.147,.311,.214},
                     {high+.089,axis-.08*s,a+.057,.231,.341,.198});
    }
    const double opening=width-.647;
    const double y=.5*(bottom+high);
    b.relief(panel,x,y,a+.097,opening+.171,high-bottom+.18,.187,.178,.966);
    b.relief(mask,x,y,a+.139,opening-.066,high-bottom-.061,.084,.162,.951);
    b.fold(sill,{grade,x,a+.046,.413*width,.237,.194},
                {bottom+.027,x,a+.124,.381*width,.247,.233});
    if(level<2)return;
    b.box(panel,{x,high-.089,a+.203},{opening-.176,.133,.244});
    b.box(metal,{x+.163,1.257,a+.151},{.051,high-bottom-.159,.108});
    if(level>=3){
        double h=archive?.163:.43;
        double line=archive?bottom+.827:high-.621;
        b.relief(panel,x,line,a+.221,.869*opening,h,.137,.144,.959);
        if(!archive)b.relief(vent,x,line,a+.239,.721*opening,.221,.053,.217,.913);
        // A closed service cabinet lies under the stair. Its grille
        // vents to the street, separate from the public landing.
        if(role==2){
            double y=high+.294;
            b.relief(metal,x,y,f+.009,.903*opening,.349,.119,.149,.981);
            b.imprint(utility,x,y,f+.028,.767*opening,.203);
        }
        if(level>3&&role!=2)for(int j=0;j<(archive?3:2);++j){
            b.box(bronze,{x-.133,bottom+.289+j*.331,a+.179},
                  {.451,.061,.137});
        }
    }
}

// Ground structure is retained even when the counters and shop
// furniture become subpixel. One party wall reaches the slab above
// without crossing a lateral hatch or the diagonal stair throat.
inline void Gallery::jamb(Booth& b,Room& room,const Bay& g)const{
    int carry=room.hatch?-room.hatch:room.hand<0.?1:-1;
    double side=carry<0?room.left:room.right;
    double x=carry*(.5*g.w-.49*side);
    double low=-.791*g.depth;
    double cut=g.stair?-.226:-.098;
    double high=deck-grade-.342;
    double root=std::min(.417*side,.289);
    double shoulder=std::min(.468*side,.398);
    int face=g.use==repair?iron:g.use==domestic?b.clad:b.primary;
    b.fold(face,{0.,x,.5*(low+cut),root,.5*(cut-low),.173},
                {high,x,.5*(low+cut+.041),shoulder,.5*(cut-low+.041),.14});
    if(level<2)return;
    // The recess on the inner edge is deep enough to reach the wall
    // through the chamfer. The sign and its approach remain untouched.
    double h=std::min(room.soffit-.121,2.217);
    double handle=std::min(.361,1.17*root);
    b.relief(sill,x,.5*h+.155,cut+.048,handle,h,.229,.168,.952);
    if(level>2){
        b.relief(g.use==repair?vent:metal,x,1.383,cut+.067,.836*handle,
                 g.use==repair?1.233:.381,.087,.113,.947);
        if(level>3)
            b.box(bronze,{x,1.391,cut+.072},{.431*handle,.051,.041});
    }
}

// Shorten the planted balcony at the stair throat. The entrance above
// the turn has an occupied return wall of its own. Its rear face
// actually penetrates the projection of the inhabited landing.
inline void Gallery::vestibule(Kit& out,const Bay& g,double x)const{
    if(landing(g).n)return;
    double top=std::min(cap-.094,deck+2.647);
    double rear=Z-2.783-.217*(2*Z-2.104);
    double front=Z-2.183;
    course(out,stone,x-.817,x+.784,deck-.113,top,rear,front,.139);
    if(level){
        double centre=.5*(deck+top);
        Booth wall(out,a,q,g.seed+8922,domestic,need);
        wall.a=a.shift({x+.777,centre,.5*(rear+front)}).yaw(.5*pi);
        wall.relief(office,0,0,.038,.739*(front-rear),.709*(top-deck),.297,.214,.963);
    }
}
