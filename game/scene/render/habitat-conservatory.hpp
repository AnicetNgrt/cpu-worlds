// Included in Promontory. An occupied room widens from the circulation
// core into each garden. The same shaft supplies the cistern on every
// storey, so an upper room need not repeat the plan of the lower one.
using Survey=yard::planting::Survey;
using Landing=yard::planting::Landing;
void conservatory(const Survey& s){
    auto& top=s.floor[s.count-1];
    double depth=std::min({.24*Z,3.8,.72*s.setback});
    double extent=std::min(.369*top.w,2.77);
    double head=top.y+std::min(2.94,top.top-top.y-.24);
    // The lift sleeve is embedded through the roof of the shops. The
    // glazed reveal and both water mains stay behind the public way.
    C heel{s.channel,s.back-.49*depth,s.grade-.303,extent,.596*depth};
    C crown{s.channel,s.back-.417*depth,head,.873*extent,.537*depth};
    cut(vertical,heel,crown,.257);
    // At tall transfers the shaft broadens into stacked occupied wings.
    // Their leading edge never crosses the start of the public aisles.
    // Carry the shoulders all the way to the podium. A thin glazed lift
    // alone was visually inadequate to support the larger courts.
    if(s.count>1||head-s.grade>10.23){
        double mass=std::min(.39*Z,3.8+.156*Z);
        C joint{s.floor[0].x,s.back-.833*mass,s.grade-.126,.638*s.floor[0].w,mass};
        for(unsigned j=0;j<s.count;++j){
            const auto& p=s.floor[j];
            double radius=p.w*(.478+.269*u(p.key+81));
            double y=j+1==s.count?p.y+std::min(2.89,p.top-p.y-.28):p.y;
            C tip{p.x,s.back-.833*mass,y,radius,mass};
            // Use the physical setback as a clipping plane. The rising
            // core can lean sideways as the next terrace turns.
            // The shallower upper sections leave a narrow reveal at
            // each joint. Keep the two window charts on separate planes.
            joint.z=tip.z=s.back-.833*mass-.039*j;
            joint.rz=tip.rz=.833*mass+.183;
            cut(j%2?meeting:residence,joint,tip,.193+.263*fold);
            if(b.level){
                // The weather side wraps the occupied lift bank. A
                // two-storey change of use cuts the return at the
                // transfer, exposing the glazed room behind. The
                // bounding clearance remains 84 mm on every side.
                constexpr double facing=.084;
                auto cheek=[&](C p,double reach){
                    double h=p.rx*(.19+.108*fold)*reach;
                    return C{p.x-s.side*(p.rx-h+.5*facing),p.z,p.y,
                             h+.5*facing,p.rz+facing};
                };
                double height=tip.y-joint.y;
                double border=.5*facing;
                auto at=[&](double y,double scale){return cheek(mix(joint,tip,y/height),scale);};
                int levels=std::max(1,int(std::round(height/b.storey)));
                int groups=std::clamp(int(levels/(9.51+4.41*district(127))+.787),1,5);
                double rise=height/levels;
                for(int i=0;i<groups;++i){
                    unsigned key=p.key+761+79*i;
                    int floor=int(std::round(double(levels*i)/groups));
                    int next=int(std::round(double(levels*(i+1))/groups));
                    double low=i?rise*floor+.107:border;
                    double high=i+1==groups?height-border:(next-2)*rise-.084;
                    double reach=.613+.387*u(key);
                    cut(i%2?clay:shell,at(low,reach),at(high,.73+.27*u(key+1)),.299);
                    if(i+1==groups)continue;
                    // Project only onto the closed return of the lift
                    // bank. Its fire separation and front doors remain
                    // inside the surveyed line of the public landings.
                    C l=at(high+.296,.847),r=at(next*rise+.036,.731);
                    cut(galleria,l,r,.279);
                    if(b.level>1){
                        C edge=at(high+.241,.918);
                        cut(trim,at(high+.126,.823),edge,.202);
                    }
                }
            }
            joint=tip;joint.y-=.151;
        }
    }
    if(b.level){
        double side=s.channel+s.side*.693*extent;
        box(trim,side,s.back+.279,s.grade-.173,.198,.151,head-.117);
        if(b.level>1){
            box(enameled,side,s.back+.387,s.grade-.157,.127,.064,head-.203);
            box(shade,side,s.back+.45,s.grade-.121,.037,.017,head-.258);
        }
    }
    // A tall block can carry its landing on an inclined wing rising from
    // the previous transfer. Leave both public floor surveys untouched.
    // The vacant air between their protected sections sets the usable lift.
    double rise=u(27191)+.226*use.accent(775)+.138*use.residents;
    for(unsigned j=0;j<s.count;++j){
        auto p=s.floor[j];
        double free=j?s.floor[j-1].top+.273:s.grade-.091;
        double span=p.y-free;
        bool linked=span>13.7&&p.w>5.3&&s.setback>5.71&&
                    ((j&&rise>.457)||(!j&&rise>.813&&s.count>1));
        if(linked&&j){
            double h=span*(.667+.318*u(p.key+156));
            p.under=std::min(p.under,std::max(free,p.y-h));
        }
        landing(s,p,extent,linked);
    }
}
// The long return has its own bearing at the rear shaft. A workroom,
// a cistern nose and the spillway share the same oblique section. Their
// horizontal positions are cut from its installed face, so no return
// or leaf frame can remain in space after its supporting wing moves.
void outgrowth(const Survey& s,const Landing& p,double ceiling){
    double span=ceiling-p.under,w=p.w,depth=p.end-s.back;
    double hand=u(p.key+112)<.426?-s.side:s.side;
    double sweep=.131+.357*u(p.key+113);
    double root=std::min(.973*w,X-std::abs(s.channel)-.267);
    double wing=s.channel+(p.x-s.channel)*.61;
    double apex=p.x+hand*w*(.113+.237*u(p.key+114));
    double base=wing-hand*root*sweep;
    double width=std::min({w*(.671+.237*u(p.key+115)),X-std::abs(apex)-.193,
                           X-std::abs(base)-.203});
    if(width<2.13){
        apex=p.x;
        base=s.channel;
        width=std::min(w*.781,X-std::abs(base)-.14);
    }
    const double rear=s.back-.529;
    double aim=s.back+depth*(.472+.126*u(p.key+116));
    double reach=aim-rear;
    double z=.5*(aim+rear),r=.5*reach;
    C a{base,z,p.under,width,r};
    C c{apex,z,ceiling,width*(.717+.283*u(p.key+117)),r};
    // A lower jamb spreads to meet both the wet side and the vertical
    // gallery. Reverse the taper on more sheltered, occupied elevations.
    if(u(p.key+118)<.41)std::swap(a.rx,c.rx);
    cut(use.shift>.43?meeting:residence,a,c,.174+.158*fold);
    // The pier folds towards the wider half of the transfer slab. It
    // meets the rear edge of the room along the full installed run.
    C low=a,high=c;
    low.x+=hand*.513*a.rx;high.x+=hand*.604*c.rx;
    low.rx=.287*a.rx;high.rx=.194*c.rx;
    low.rz+=.174;high.rz+=.144;
    cut(u(p.key+125)<.532?shell:clay,mix(low,high,.064/span),at(high,ceiling+.017),.259);
    int tiers=span>44.7&&u(p.key+161)<.634?2:1;
    double pitch=span/tiers;
    for(int j=0;j<tiers;++j){
        unsigned key=p.key+2791+137*j;
        double h=p.under+pitch*(j+.427+.194*u(key));
        double t=(h-p.under)/span;
        C front=mix(a,c,t);
        double h0=std::max(p.under+.217,h-pitch*(.244+.163*u(key+1)));
        auto bearing=mix(a,c,(h0-p.under)/span);
        double side=(j==0?-1.:1.)*hand;
        double x=front.x+side*.176*front.rx;
        double rx=std::min(front.rx*(.613+.263*u(key+2)),X-std::abs(x)-.212);
        double z1=p.end-.283*depth,z0=aim-.697;
        double floor=std::min(1.11,.43+.174*depth);
        double ground=h+floor;
        double radius=.5*(z1-z0),mid=z1-radius;
        C sill{x,mid,h,rx,radius};
        C foot{bearing.x,aim-.486,h0,.677*bearing.rx,.821};
        cut(u(key+8)>.449?pane:vertical,foot,sill,.254);
        C upper=at(sill,ground);
        cut(j?trim:clay,at(sill,h-.061),upper,.179);
        double gap=pitch*(j+1)+p.under-ground;
        double green=.5*(z1-aim-.089);
        if(gap<.941||green<.147||rx<.66)continue;
        if(sealed){
            C collector{x,z1-green,ground-.047,.823*rx,.961*green};
            bulb(skylight,collector,at(collector,ground+std::min(.341*gap,2.4)),1.,.317,.133);
            continue;
        }
        auto zone=yard::arboretum::RootZone::section(floor,depth/(2.*green),
                                                    use.service,s.air,s.water);
        if(b.level){
            b.out.profile(b.a,moss,{x,ground-.047,z1-green},{x,ground+.019,z1-green},
                          .904*rx,.947*green,.923,1.,.037);
            b.out.parts.back().origin=yard::arboretum::RootZone::ground(key,zone.supply);
        }
        auto bed=b.a.shift({x,ground,z1-green});
        double height=std::min(gap-.248,(2.14+4.83*zone.supply)*(.37+.627*green));
        auto cluster=yard::arboretum::Copse{b.out,bed,rx*.841,height,.881*green,
                            b.pick(key),std::max(0,int(b.level)-1),zone.supply,s.air,0.};
        if(green>.64&&height>2.16)
            cluster.fork(0.,cluster.X,height,zone.supply,.236*side,37,u(key+5)<.51?2:1);
        else cluster.orchard(zone.medium);
        double inner=z1-.171,end=p.end-.133;
        double fall=std::min(ground-h0+.057,.61*pitch);
        auto arc=b.a.shift({x,ground,.5*(inner+end)});
        auto cover=yard::arboretum::Copse{b.out,arc,rx*.814,.48,.5*(end-inner),
                         b.pick(key+4),int(b.level),zone.supply,s.air,fall};
        cover.curtain(z1+.092-.5*(inner+end));
    }
}
void landing(const Survey& s,const Landing& p,double extent,bool linked){
    const double x=p.x,w=p.w,back=s.back,lip=p.lip,edge=p.end;
    const double side=s.side,y=p.aisle(),soffit=y-std::min(.467,.243+.009*w);
    const double z=.5*(edge+back-.647),d=.5*(edge-back+.647);
    const double wall=sealed?p.top-.203:std::min(p.top-.22,y+3.173);
    // At a shallow upper transfer keep the full width of the door,
    // but set its head below the first roof rib or projecting hood.
    // The survey reserves a fixed clear walk and service shaft.
    const double drip=sealed?wall-.097:std::max(wall-.241,std::min(p.top-.126,y+2.146));
    const double lintel=std::min(y+2.397,drip-.046);
    double depth=.5*(edge-back);
    // A transfer can step sideways from the lift shaft. At a narrow
    // landing keep the opening at full width and return its jamb behind
    // the side panel, including both the casing and the pressure seal.
    double door=std::min(1.217,.693*extent);
    double margin=std::max(0.,w-door-.273);
    double core=std::clamp(s.channel,x-margin,x+margin);
    // The low section actually intersects the core. The ledge is one
    // continuous floor at the surveyed pedestrian datum. The structural
    // reveal cuts back far enough for the plants to fall past its face.
    double anchor=x+.517*(s.channel-x);
    double heel=std::min(.774*w,1.46+(.331+.287*u(p.key+17))*w);
    C seat{anchor,back-.287,p.under,heel,std::min(.54*depth,2.77)};
    C crest{x,z-.116*d,soffit+.038,.976*w,.921*d};
    // Stagger the heels of paired returns. The long edges retain
    // their taper and meet the slab, while the undersides of adjacent
    // rooms form a step instead of two surfaces at identical depth.
    auto returnFoot=[](C a,C c,double inset){
        return mix(a,c,inset/(c.y-a.y));
    };
    double type=u(p.key+82);
    if(linked)outgrowth(s,p,soffit+.039);
    else if(type<.217&&w>4.25){
        // A rounded winter room closes against a thin bearing plate.
        // Its waist tapers to the sleeved vertical circulation core.
        double reach=.5*(edge-back);
        C low{x,back+.271*reach,p.under,.984*w,1.181*reach};
        C high{x,z,soffit-.161,.984*w,1.181*reach};
        bulb(meeting,low,high,.463+.291*fold,1.,.112);
        cut(clay,{x,z-.127*d,soffit-.478,.807*w,.723*d},crest,.231);
    }else if(type<.416){
        // Close to the service wing a deep room stands almost upright.
        // A shallow return wraps one corner on the heavily loaded side.
        C foot{x,back+.493*d,p.under,.879*w,1.06*d};
        cut(residence,foot,crest,.316);
        C a=foot,c=crest;
        a.x+=side*.571*w;
        c.x+=side*.643*w;
        a.rx=.25*w;c.rx=.319*w;
        a.rz+=.089*d;c.rz+=.114*d;
        cut(shell,returnFoot(a,c,.052),c,.42);
    }else if(type>.828&&w>5.33){
        // Two habitable bays branch from a common heel. The passage
        // between them exposes the continuous, recessed central wing.
        for(double sign:{-1.,1.}){
            double h=sign==side?.465:.364;
            C a{anchor+sign*.319*heel,back+.121*d,p.under,.587*heel,.637*d};
            C c{x+sign*(.986-h)*w,z-.082*d,soffit+.042,h*w,.924*d};
            // The shallower room meets the opposite bay at the heel.
            // Recess both its front window and its return by 63 mm.
            if(sign!=side){a.rz-=.063;c.rz-=.063;}
            cut(sign==side?meeting:pane,sign>0?returnFoot(a,c,.034):a,c,.371);
            if(!b.level)continue;
            a.x-=sign*.271*heel;c.x-=sign*h*.592*w;
            a.rx*=.343;c.rx*=.264;
            a.rz+=.061*d;c.rz+=.078*d;
            cut(sign==side?clay:trim,returnFoot(a,c,sign>0?.096:.064),c,.291);
        }
    }else if(type>=.417&&type<.62&&w>6.83){
        // A diagonal pair of piers carries the cistern side. A smaller
        // glazed workroom closes behind, leaving the opposite lookout open.
        C heelRoom=seat,room=crest;
        room.x-=.167*side*w;
        room.rx=.713*w;
        room.z-=.243*d;
        room.rz=.649*d;
        heelRoom.x-=.174*side*heel;
        heelRoom.rx=.706*heel;
        cut(meeting,heelRoom,room,.274);
        double yoke=.43+.267*u(p.key+37);
        for(double sign:{-1.,1.}){
            C lower=seat,upper=crest;
            lower.x+=side*(.13+.271*sign)*heel;
            lower.rx=.367*heel;
            upper.x=x+side*(.411+yoke*.597*sign)*w;
            upper.rx=(sign>0?.142:.269)*w;
            upper.z+=.123*d;
            upper.rz=.871*d;
            lower.rz*=.731;
            // Both piers follow the same rake through the heel. Rebate
            // the inner pair of faces along that entire rake so the
            // exposed planes cannot coincide at a shared shoulder.
            if(sign<0.){lower.rz-=.057;upper.rz-=.057;}
            cut(sign>0?clay:trim,returnFoot(lower,upper,sign>0?.064:.093),upper,.137);
        }
    }else if(type>.62&&w>6.36){
        // Paired arches meet the slab on either side of the glazed
        // room. An asymmetric reveal opens towards the free end.
        cut(pane,seat,crest,.31);
        for(double sign:{-1.,1.}){
            C l=seat,h=crest;
            l.rx=.29*seat.rx;
            h.rx=(sign==side?.276:.141)*w;
            l.x+=sign*.636*seat.rx;
            h.x+=sign*(w-h.rx)*.916;
            h.rz+=.066*d;
            cut(sign==side?shell:clay,returnFoot(l,h,sign>0?.067:.034),h,.268);
        }
    }else cut(use.shift>.41?vertical:meeting,seat,crest,.129+.317*fold);
    box(shell,x,z,soffit,w,d,y);
    // The inside wall seals the pressure chamber against the rear wing.
    // The return projects just far enough for a pair of full-height doors.
    box(sealed?tiles:clay,x,back+.096,y-.136,w-.027,.292,std::max(wall,drip+.045));
    if(!sealed&&b.level<2&&p.w>6.36)
        cabinets(s,p,core,door,wall);
    if(b.level>1){
        box(vertical,core,back+.416,y-.011,door,.09,lintel+.089);
        box(trim,core,back+.51,y-.007,.045,.019,lintel+.079);
        // The meeting stile reaches 529 mm from the pressure wall.
        // Leave the entire diffuser outboard of the latch and shelter
        // both edges of its 96 mm face under the projecting lintel.
        box(trim,core,back+.4785,lintel,door+.193,.1735,std::min(lintel+.186,p.top-.024));
        downlight(core,back+.589,lintel+.002,.918*door);
        cabinets(s,p,core,door,wall);
        if(b.level>=2){
            double fascia=std::min(.194,.032*depth+.068);
            box(trim,x,edge-.071,soffit+.013,.973*w,.092,soffit+fascia);
            double hinge=s.channel+side*.693*extent;
            // A transfer main from the riser runs in the soffit, across
            // the room, then turns up into the base of its irrigation bed.
            double q=x+side*(w-.384);
            double at=back+.414;
            double level=soffit+.058;
            box(patina,.5*(q+hinge),at,level-.136,.5*std::abs(q-hinge)+.072,.094,level+.029);
            box(patina,q,.5*(at+edge-.186),level-.147,.108,.5*(edge-at-.139),level+.049);
            box(bronze,q,edge-.176,level-.132,.123,.119,y+p.bed+.012);
            if(b.level>2){
                box(trim,hinge,at,y-.224,.243,.118,y+.151);
                box(saffron,hinge,at+.117,y-.012,.116,.039,y+.093);
                // Actual landing lights share the city's lamp shadow
                // tests. The underside housing is in the slab.
                if(type<.217&&w>4.25){
                    // The round room reaches the middle of the soffit.
                    // Split the same feed between its open corners,
                    // keeping clear of the main on the cistern side.
                    double half=std::min(.143*w,1.99);
                    for(double sign:{-1.,1.})
                        downlight(x+sign*.731*w,edge-.110,soffit,half);
                }else downlight(x-side*.39*w,edge-.110,soffit,.286*w);
                box(tiles,core,back+.493,y+.032,door+.133,.173,y+.053);
            }
        }
    }
    bank(s,p);
    double opening=x-side*(w-.5*p.open);
    double shoulder=p.open*.5;
    if(p.activity==0){
        double width=std::min(1.35,shoulder-.16);
        double seat=p.front()+.376;
        // The entire seat surface exists before visitors are emitted.
        box(sealed?tiles:heartwood,opening,seat,y-.049,width,.259,y+p.riseSeat());
        if(b.level){
            box(shade,opening,seat-.228,y+.41,width-.057,.047,y+.86);
            for(double direction:{-1.,1.})
                box(trim,opening+direction*(width-.043),seat,y+.419,.039,.209,y+.649);
            if(b.level>1){
                // The reading shade grows out of the outboard armrest.
                // Keep its face forward of the reader, clear of the
                // shared pedestrian corridor and the planted rim.
                double foot=opening-side*(width-.046),at=seat+.26;
                double cap=y+2.097;
                double span=std::min(width,.982+.297*u(p.key+560));
                double mid=foot+side*(span-.074);
                box(trim,foot,seat+.112,y+.481,.049,.063,cap+.043);
                box(shade,mid,at,cap,span,.226,cap+.089);
                box(warm,mid,at+.047,cap-.042,.91*span,.147,cap+.021);
                b.out.parts.back().origin=5925363.f;
            }
        }
    }
    if(b.level>1&&s.water>.34)channel(p,side,opening,shoulder);
    if(sealed)greenhouse(s,p,wall);
    else if(b.level)lookout(p,side,opening,shoulder,drip);
}
// The root table and the return channel share a slab. The large rooms
// can use a stepped bank or a freestanding espalier beside an orchard.
// A low island receives overflow first, below the dry raised root bed.
void bank(const Survey& s,const Landing& p){
    double x=p.gardenX(s.side),r=p.gardenRadius(),d=p.reach();
    const double hand=s.side,y=p.aisle(),lip=p.lip,back=p.bank();
    double vote=u(p.key+753)+.197*s.water-.163*s.air;
    bool split=vote>.248&&r>2.91&&d>.593;
    auto bed=[&](double dx,double width,double z0,double z1,double rise,unsigned rank){
        double soil=y+rise,az=.5*(z0+z1),dz=.5*(z1-z0);
        unsigned key=p.key+1137*rank;
        double reveal=.696+.221*u(key+497);
        cut(rank==1?trim:clay,{dx,az,y-.124,.954*width,reveal*dz},
                             {dx,az,soil,width,dz},rank?.248:.11);
        if(b.level){
            // A rounded patch of real substrate occupies the basin. It
            // uses the same shallow soil chart as the public tree wells.
            b.out.profile(b.a,moss,{dx,soil-.029,az},{dx,soil+.026,az},
                          .936*width,.962*dz,1.,.927,.036);
            b.out.parts.back().origin=yard::arboretum::RootZone::ground(key,s.water);
            box(trim,dx,z1-.052,soil-.114,.899*width,.083,soil-.031);
            if(b.level>=2){
                box(trim,dx,z0+.057,soil-.096,.95*width,.097,soil+.053);
                // Folded shoes carry the raised coping into the slab.
                // Keep the entire return outside the circulation strip.
                if(b.level>2)for(double sign:{-1.,1.}){
                    double foot=dx+sign*.822*width;
                    double w=std::min(.081,.096*width);
                    cut(iron,{foot,z0+.137,y-.047,w,.143},
                             {foot,z0+.048,soil-.073,w*.831,.12},.136);
                }
                if(!rank)box(iron,dx,z1-.093,soil-.201,.916*width,.107,soil-.108);
            }
        }
        double free=std::max(.08,p.top-soil-(sealed?.382:.061));
        double height=std::min(free,(sealed?1.57:2.79)+dz*(1.71+1.153*s.water)+2.4*s.water);
        double reach=dz-.063;
        auto ground=b.a.shift({dx,soil,az});
        if(!sealed&&z1==lip&&width>1.327){
            // The rounded occupied room can extend beyond the floor
            // diaphragm. Its upper chord gives the outermost possible
            // approach to the hanging irrigation line.
            double forward=p.end+.093;
            if(u(p.key+82)<.217&&p.w>4.25){
                double limit=.5*(p.end+s.back-.647)+.5905*(p.end-s.back)+.083;
                forward=std::max(forward,limit);
            }
            double outer=std::min(s.back+s.setback-.107,forward+1.417);
            double inner=lip-.219;
            double air=.5*(outer-inner),z=.5*(outer+inner);
            double fall=rise+std::min(p.rise,p.y-p.under-.172);
            if(outer-forward>.236&&fall>.529){
                auto frame=b.a.shift({dx,soil,z});
                yard::arboretum::Copse screen{b.out,frame,width*.763,std::min(.479,height),air,
                                              key+551,int(b.level),s.water,s.air,fall};
                screen.curtain(forward-z);
            }
        }
        if(!rank){
            if(sealed||height<1.486||u(key+238)<.361)
                yard::arboretum::plant(b.out,ground,{2.*(width-.091),height,2.*reach},
                                       key,int(b.level),s.water,sealed?.073:s.air);
            else{
                auto zone=yard::arboretum::RootZone::section(rise,p.walk/(2.*dz),
                                    use.service,s.air,s.water);
                yard::arboretum::Copse orchard{b.out,ground,width-.147,height,reach,key,
                                               int(b.level),zone.supply,s.air,0.};
                orchard.orchard(zone.medium);
            }
            return;
        }
        // The narrow shelf can support one espalier or a colony of
        // flood-tolerant rosettes. Give it its own root and seed, never
        // a clipped copy of the large crown next door.
        double radius=width-.067;
        double h=std::min({height*.786,2.38+1.19*s.water,3.8*reach,3.6*radius});
        yard::arboretum::Copse crop{b.out,ground,radius,h,reach,key,
            b.level?1:0,s.water,sealed?.073:s.air,0.};
        if(rank==2&&h>1.3){
            // A raised fruit tree retains its cuticle, roots and the
            // sheltered side of each whorl even beside a narrow pool.
            auto tree=crop;
            if(b.level>2)tree.level=b.level==4?4:2;
            tree.train(0,radius,h,s.water,.146*hand,57,true);
        }
        else{
            double a=std::min(.341,.349*h);
            crop.crown({0,a,0},{.873*radius,a,.689*reach},13,.539+.18*u(key+61),0.,0.,true);
        }
        if(!b.level)return;
        int n=std::clamp(int(2.84*radius),3,6);
        for(int i=0;i<n;++i){
            if(b.level<3&&i%3)continue;
            unsigned k=67+7*i;
            double size=std::min({1.12,.876*reach,2.74*radius/n});
            double x=radius*((2.*i+.43+1.03*u(key+k))/n-1.);
            // Alternate between the wet run and the sheltered inner
            // edge instead of converging on the trunk at the centre.
            double bank=rank==2&&reach>.71&&radius>.861&&((i+key)&1)?
                -.393-.221*u(key+k+1):.441-.834*u(key+k+1);
            double z=reach*bank;
            auto foot=colonies::Pt{x,0,z},bud=foot+colonies::Pt{0,.211*size,0};
            crop.stem(foot,bud,.014,.77,k);
            double leaves=std::min(h,size*(.862+.788*u(key+k+2)));
            crop.shoot(bud,size,leaves,(k+key)%3,k,.218*(2*u(key+k+3)-1.));
            if(b.level>2&&i%3==0){
                // A flower spike reaches diagonally through the open
                // centre of the trough, clear of the arch of its own
                // green blades. The short lateral stem is load-bearing.
                double along=x>0?-1.:1.,across=z>0?-1.:1.;
                double rise=(.216+.091*u(key+k+5))*size;
                auto top=bud+colonies::Pt{along*.344*size,rise,across*.435*size};
                auto start=b.out.parts.size();
                crop.stem(bud,top,.0096,.673,k+6);
                if(start!=b.out.parts.size())crop.shoot(top,size*.581,.642*size,3,k+4,-.461);
            }
        }
    };
    if(!split){bed(x,r,back,lip,p.bed,0);return;}
    // Rise away from the pool on fertile sites. In dry districts a
    // shaded circulation return favours a high fruit tree near the pool.
    bool high=vote>.726;
    double near=r*(.224+.188*u(p.key+754));
    double far=r-near;
    double h=std::min(.943,p.bed*(.497+.173*s.water));
    double bump=std::min({.384+.734*u(p.key+755),.247*(p.top-y),.764*d});
    double end=back+(high?.0:.287*d);
    double turn=high?lip-.279*d:lip;
    bed(x-hand*far,near,end,turn,high?p.bed+bump:h,high?2:1);
    bed(x+hand*near,far,back,lip,high?p.bed:p.bed+bump,0);
    if(!b.level)return;
    // The overlap is a ceramic weir feeding the lower trough. It meets
    // both actual walls and doubles as an edge stiffener at the joint.
    double join=x+hand*(near-far);
    box(trim,join,.5*(end+turn),y-.029,.086,.403*(turn-end),y+p.bed+.547*bump);
}
// Use the protected inner wall for propagating plants. In a dry
// district only the seedling sill is irrigated. In a wet one a hanging
// crop under each window drinks from the main greenhouse return.
void cabinets(const Survey& s,const Landing& p,double core,double door,double wall){
    double y=p.aisle(),z=s.back;
    for(double sign:{-1.,1.}){
        double end=p.x+sign*(p.w-.26);
        double begin=core+sign*(door+.264);
        double w=.5*sign*(end-begin);
        if(w<.734)continue;
        double x=.5*(end+begin);
        double brow=std::min(y+2.55,wall-.313);
        double h=.627+.278*u(p.key+(sign>0?908:911));
        // Long return walls look over the service street. The glazing
        // belongs to the propagation room on the other side. Carry the
        // same room through the wall, keeping its cabinet face, task
        // light and aisle at exactly the existing interior datum.
        int room=sign==s.side?meeting:residence;
        bool outlook=!sealed&&p.w>6.36&&w>2.13;
        if(outlook){
            double reveal=.294+.103*u(p.key+(sign>0?462:468));
            box(room,x,z+.5*(.497-reveal),y+.227,w,.5*(.497+reveal),brow);
            if(b.level){
                // The stone stool is a deepening of the original wall.
                // Its rear nose stays above the landing's bearing plate.
                double apron=z-reveal;
                box(sign==s.side?tiles:shell,x,apron+.037,y+.123,w+.069,.119,y+h-.056);
                box(trim,x,apron-.032,brow-.036,w+.041,.156,brow+.089);
                if(b.level>=2){
                    int count=std::clamp(int(1.81*w/(2.43+fold)+.61),2,8);
                    for(int i=1;i<count;++i){
                        double axis=x+1.94*w*(double(i)/count-.5);
                        box(i==count/2?clay:trim,axis,apron-.013,y+h-.097,
                            i==count/2?.107:.041,.083,brow+.046);
                    }
                }
            }
        }
        if(b.level<2)continue;
        if(!outlook)box(room,x,z+.384,y+.227,w,.113,brow);
        box(sealed?enameled:heartwood,x,z+.431,y+.023,w+.047,.147,y+h);
        box(trim,x,z+.493,y+h-.078,w+.018,.196,y+h+.021);
        box(trim,x,z+.496,brow,w+.067,.284,brow+.171);
        // A wide, warm task light sits directly under the working brow.
        if(w>.971){
            double r=std::min(2.3,.916*w);
            box(warm,x,z+.639,brow-.037,r,.113,brow+.018);
            b.out.parts.back().origin=5925363.f;
        }
        // On tall pressure walls, a removable stack of narrow channels
        // hangs above the seedling sill. Both ends are bolted to a feed
        // rail that reaches the cabinet below. Keep all foliage inside
        // the protected 830 mm strip against the rear wall.
        if(sealed&&w>1.17&&wall-brow>1.693&&
           (sign==-s.side||u(p.key+608)>.843))wallFarm(s,p,x,z,w,brow,wall,sign);
        if(b.level<3||w<1.17||(!sealed&&sign!=s.side&&s.water<.51))continue;
        double band=std::min(w-.088,2.39);
        double offset=sign*.678*(w-band-.054);
        unsigned seed=p.key+(sign>0?933u:938u);
        yard::arboretum::plant(b.out,b.a.shift({x+offset,y+h+.021,z+.604}),
                 {2*band,brow-y-h-.171,.321},seed,1,s.water,.189,h-.057);
    }
}
void wallFarm(const Survey& s,const Landing& p,double x,double z,double w,
              double foot,double cap,double sign){
    unsigned key=p.key+(sign>0?1093u:1153u);
    double half=std::min(w-.084,3.763);
    double dx=x+sign*(w-half-.083);
    double bottom=foot+.247;
    double height=std::min(cap-bottom-.234,4.573);
    int tiers=std::clamp(int(height/1.69+.561),1,2);
    double rise=height/tiers;
    for(double side:{-1.,1.})
        box(trim,dx+side*.754*half,z+.472,foot+.051,.063,.133,bottom+height);
    for(int j=0;j<tiers;++j){
        double soil=bottom+(j+.53)*rise;
        double r=half*(.897+.103*u(key+j));
        box(clay,dx,z+.504,soil-.293,r,.134,soil);
        box(trim,dx,z+.624,soil-.07,r-.057,.044,soil+.021);
        if(b.level<3)continue;
        yard::arboretum::Copse crop{b.out,b.a.shift({dx,soil,z+.551}),
            .974*r,.45*rise,.244,key+117*j,1,s.water,.08,.512*rise};
        int n=std::clamp(int(r/1.134+.371),1,3);
        for(int i=0;i<n;++i){
            unsigned k=150+311*i;
            double x=.89*r*((2.*i+1.)/n-1.);
            crop.runner(x,.968*r/n,.489*rise,s.water,k);
            if(b.level>3||i%2==0)crop.shoot({x,0,-.041},.391,.441*rise,(i+j)%3,k+181,.334*sign);
        }
    }
}
void channel(const Landing& p,double side,double opening,double shoulder){
    double back=p.front()+(p.activity==0?1.438:.313);
    double lip=p.lip-.238;
    double depth=.5*(lip-back);
    double width=shoulder-.19;
    if(depth<.427||width<.584)return;
    double at=.5*(lip+back);
    double low=p.aisle(),surface=low+.309;
    // The filter plinth, clear return and feed slot abut the bed.
    // Keep an unobstructed view from the actual seat behind the pool.
    bool round=std::min(width,depth)>.753&&u(p.key+622)>.486;
    if(round){
        // A turned basin has a flattened water surface inset from its
        // rounded rim. The filter spills into it on its long centreline.
        C base{opening,at,low-.071,width,depth};
        bulb(clay,base,BlockPlan::at(base,surface-.046),.812,1.,.04);
        C water{opening,at,surface-.066,width-.117,depth-.104};
        bulb(obsidian,water,BlockPlan::at(water,surface),.988,1.,0.);
        b.out.parts.back().origin=float(0x560000u|(p.key&65535u))+.5f;
    }else{
        box(tiles,opening,at,low-.087,width,depth,surface-.084);
        box(obsidian,opening,at,surface-.101,width-.053,depth-.053,surface);
        b.out.parts.back().origin=float(0x560000u|(p.key&65535u))+.5f;
        for(double sign:{-1.,1.}){
            box(trim,opening+sign*(width-.021),at,surface-.12,.039,depth-.046,surface+.04);
            box(clay,opening,at+sign*(depth-.022),surface-.11,width-.048,.036,surface+.03);
        }
    }
    double tap=opening+side*(width+.193);
    box(clay,tap,at,low-.067,.237,.52*depth,surface+.093);
    if(b.level<2)return;
    box(bronze,tap-side*.118,at,surface+.064,.236,.227,surface+.156);
    box(obsidian,tap-side*.332,at,surface-.011,.021,.174,surface+.081);
    b.out.parts.back().origin=float(0x560000u|(p.key&65535u))+.5f;
    if(b.level>2&&!round){
        for(int i=-2;i<=2;++i)
            box(trim,opening-side*(width-.113),at+i*.096,surface-.018,.056,.018,surface+.018);
    }
}
void greenhouse(const Survey& s,const Landing& p,double wall){
    double x=p.x,w=p.w,y=p.aisle(),back=s.back;
    double end=p.end-.037;
    double z=.5*(back+end),d=.5*(end-back);
    // Four actual transmissive panels. The frame, lamps, crops and
    // people inside remain visible to primary and reflected queries.
    auto clear=[&](double x,double z,double low,double w,double d,double top){
        box(skylight,x,z,low,w,d,top);
        b.out.parts.back().origin=colonies::pressureTag;
    };
    clear(x,end,y-.015,w-.017,.018,wall+.017);
    clear(x,z,wall-.018,w,d,.018+wall);
    for(double sign:{-1.,1.})
        clear(x+sign*(w-.036),z,y-.015,.018,d,wall+.017);
    box(shell,x,back+.036,wall-.091,w,.393,wall+.171);
    box(trim,x,end,wall-.119,w,.083,wall+.157);
    // The front lintel bears on corner piers, including the distant
    // shell. The pressure membrane carries no structural loads.
    for(double sign:{-1.,1.}){
        double u=x+sign*(w-.058);
        box(trim,u,end,y-.12,.078,.099,wall+.099);
        if(b.level)box(trim,u,z,wall-.07,.087,d,wall+.116);
    }
    if(!b.level)return;
    int cells=std::clamp(int(2.*w/(2.76+1.473*fold)+.79),2,11);
    for(int j=1;j<cells;++j){
        double u=x+w*(2.*j/cells-1.);
        box(trim,u,end,y-.071,.036,.087,wall+.109);
        box(enameled,u,z,wall-.089,.068,d,wall+.086);
        if(b.level>1&&((j+p.key)&1)){
            double at=z+.446*d;
            double reach=std::min(1.6,w/cells);
            // Recess the driver in the roof rib. A mature crown can
            // reach p.top-.382. Leave 31 mm below the diffuser while
            // maintaining its 24 mm overlap with the iron carrier.
            box(iron,u,at,wall-.095,reach+.049,.214,wall);
            box((j%3)?cool:warm,u,at,wall-.148,reach,.18,wall-.071);
            b.out.parts.back().origin=(j%3)?5925362.f:5925363.f;
        }
    }
    if(b.level>1){
        box(trim,x,end-.043,y+.972,w,.089,y+1.084);
        box(iron,x,end-.011,y-.017,w-.031,.072,y+.231);
    }
}
void lookout(const Landing& p,double side,double opening,double shoulder,double drip){
    const double end=p.end-.067,y=p.aisle();
    // The planters form the main parapet. The clear side of the
    // landing has its own guard and return, without a bar through a tree.
    double post=opening-side*(shoulder-.094);
    double joint=opening+side*(shoulder+.128);
    box(trim,opening,end,y+.974,shoulder+.109,.051,y+1.042);
    for(double u:{post,joint})box(trim,u,end,y-.06,.063,.071,y+1.018);
    double rear=p.path-.5*p.walk-.54,z=.5*(end+rear),d=.5*(end-rear);
    for(double sign:{-1.,1.}){
        double u=p.x+sign*(p.w-.073);
        box(trim,u,z,y+.969,.064,d,y+1.046);
        if(sign==side)box(trim,u,end,y-.06,.066,.071,y+1.018);
    }
    if(!b.level)return;
    box(shade,opening,end-.035,y-.016,shoulder-.029,.072,y+.143);
    box(trim,opening,end,y+.477,shoulder,.031,y+.526);
    for(double sign:{-1.,1.}){
        double u=p.x+sign*(p.w-.073);
        box(trim,u,z,y+.488,.036,d,y+.531);
        if(b.level>1){
            int n=std::clamp(int(2*d/1.53),1,8);
            for(int j=1;j<=n;++j)
                box(trim,u,end-double(j)/(n+1)*2.*d,y-.048,.033,.031,y+1.);
        }
    }
    // A thin projecting eave sheds rain clear of the door. Its short
    // tapered cheek returns sit on the wall even in the outer bays.
    double wallZ=rear-.2;
    double width=.694*p.w;
    double x=p.x-side*.127*p.w;
    double brow=std::min(drip+.173,p.top-.013);
    cut(clay,{x,wallZ+.372,drip,width*.832,.573},
             {x,wallZ+.653,brow,width,.954},.214);
    if(b.level>2){
        box(trim,x,wallZ+1.559,brow-.069,.78*width,.061,brow-.002);
        // Read the underside of the splayed eave at its foot. The
        // flashing at the outer edge is higher than this bearing.
        downlight(x,wallZ+.736,drip,.51*width);
    }
}
