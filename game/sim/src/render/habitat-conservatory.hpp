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
            joint.rz=tip.rz=.833*mass+.183;
            cut(j%2?meeting:residence,joint,tip,.193+.263*fold);
            if(b.level){
                auto cheek=[&](C p){
                    double h=p.rx*(.19+.108*fold);
                    return C{p.x-s.side*(p.rx-h),p.z,p.y,h,p.rz+.084};
                };
                cut(shell,cheek(joint),cheek(tip),.299);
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
    for(unsigned j=0;j<s.count;++j)landing(s,s.floor[j],extent);
}
void landing(const Survey& s,const Landing& p,double extent){
    const double x=p.x,w=p.w,back=s.back,lip=p.lip,edge=p.end;
    const double side=s.side,y=p.aisle(),soffit=y-std::min(.467,.243+.009*w);
    const double z=.5*(edge+back-.647),d=.5*(edge-back+.647);
    const double wall=sealed?p.top-.203:std::min(p.top-.22,y+3.173);
    double depth=.5*(edge-back);
    double core=s.channel;
    // The low section actually intersects the core. The ledge is one
    // continuous floor at the surveyed pedestrian datum. The structural
    // reveal cuts back far enough for the plants to fall past its face.
    double anchor=x+.517*(core-x);
    double heel=std::min(.774*w,1.46+(.331+.287*u(p.key+17))*w);
    C seat{anchor,back-.287,p.under,heel,std::min(.54*depth,2.77)};
    C crest{x,z-.116*d,soffit+.038,.976*w,.921*d};
    double type=u(p.key+82);
    if(type<.217&&w>4.25){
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
        cut(shell,a,c,.42);
    }else if(type>.828&&w>5.33){
        // Two habitable bays branch from a common heel. The passage
        // between them exposes the continuous, recessed central wing.
        for(double sign:{-1.,1.}){
            double h=sign==side?.465:.364;
            C a{anchor+sign*.319*heel,back+.121*d,p.under,.587*heel,.637*d};
            C c{x+sign*(.986-h)*w,z-.082*d,soffit+.042,h*w,.924*d};
            cut(sign==side?meeting:pane,a,c,.371);
            if(!b.level)continue;
            a.x-=sign*.271*heel;c.x-=sign*h*.592*w;
            a.rx*=.343;c.rx*=.264;
            a.rz+=.061*d;c.rz+=.078*d;
            cut(sign==side?clay:trim,a,c,.291);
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
            cut(sign==side?shell:clay,l,h,.268);
        }
    }else cut(use.shift>.41?vertical:meeting,seat,crest,.129+.317*fold);
    box(shell,x,z,soffit,w,d,y);
    // The inside wall seals the pressure chamber against the rear wing.
    // The return projects just far enough for a pair of full-height doors.
    box(sealed?tiles:clay,x,back+.096,y-.136,w,.292,wall);
    if(b.level>1){
        double door=std::min(1.217,.693*extent);
        box(vertical,core,back+.416,y-.011,door,.09,y+2.486);
        box(trim,core,back+.51,y-.007,.045,.019,y+2.476);
        box(trim,core,back+.447,y+2.397,door+.193,.142,y+2.583);
        downlight(core,back+.531,y+2.399,.918*door);
        cabinets(s,p,door,wall);
        if(b.level>=2){
            double fascia=std::min(.194,.032*depth+.068);
            box(trim,x,edge-.071,soffit+.013,.973*w,.092,soffit+fascia);
            double hinge=core+side*.693*extent;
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
                downlight(x-side*.39*w,edge-.251,soffit,.286*w);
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
            box(shade,opening,seat-.213,y+.41,width,.046,y+.86);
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
    else if(b.level)lookout(p,side,opening,shoulder,wall);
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
            b.out.parts.back().origin=float(0x550000u|(key&65535u));
            box(trim,dx,z1-.052,soil-.114,.899*width,.083,soil-.031);
            if(b.level>=2){
                box(trim,dx,z0+.057,soil-.096,.95*width,.097,soil+.053);
                if(!rank)box(iron,dx,z1-.093,soil-.201,.916*width,.107,soil-.108);
            }
        }
        double free=std::max(.08,p.top-soil-(sealed?.382:.061));
        double height=std::min(free,(sealed?1.57:2.79)+dz*(1.71+1.153*s.water)+2.4*s.water);
        bool spills=!sealed&&z1==lip;
        double reach=spills?dz/.85:dz-.063;
        double centre=spills?lip-.7*reach:az;
        double trail=spills?std::min(p.rise,p.y-p.under-.172):0.;
        auto ground=b.a.shift({dx,soil,centre});
        if(!rank){
            yard::arboretum::plant(b.out,ground,{2.*(width-.091),height,2.*reach},
                                   key,int(b.level),s.water,sealed?.073:s.air,trail);
            return;
        }
        // The narrow shelf can support one espalier or a colony of
        // flood-tolerant rosettes. Give it its own root and seed, never
        // a clipped copy of the large crown next door.
        double radius=width-.067;
        double h=std::min({height*.786,2.38+1.19*s.water,3.8*reach,3.6*radius});
        yard::arboretum::Copse crop{b.out,ground,radius,h,reach,key,
            b.level?1:0,s.water,sealed?.073:s.air,trail};
        if(rank==2&&h>1.3)crop.train(0,radius,h,s.water,.146*hand,57,true);
        else{
            double a=std::min(.341,.349*h);
            crop.crown({0,a,0},{.873*radius,a,.689*reach},13,.539+.18*u(key+61),0.,0.,true);
        }
        if(!b.level)return;
        if(trail>.176)crop.runner(0,.847*radius,trail*.818,s.water,272);
        int n=std::clamp(int(2.84*radius),3,6);
        for(int i=0;i<n;++i){
            if(b.level<3&&i%3)continue;
            unsigned k=67+7*i;
            double size=std::min({1.12,.876*reach,2.74*radius/n});
            double x=radius*((2.*i+.43+1.03*u(key+k))/n-1.);
            double z=reach*(.441-.834*u(key+k+1));
            auto foot=colonies::Pt{x,0,z},bud=foot+colonies::Pt{0,.211*size,0};
            crop.stem(foot,bud,.014,.77,k);
            crop.shoot(bud,size,std::min(h,size*(.862+.788*u(key+k+2))),
                       (k+key)%3,k,.218*(2*u(key+k+3)-1.));
            if(b.level>2&&i%3==0)
                crop.shoot(bud,size*.591,std::min(h,.794*size),3,k+4,-.426);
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
void cabinets(const Survey& s,const Landing& p,double door,double wall){
    double y=p.aisle(),z=s.back;
    for(double sign:{-1.,1.}){
        double end=p.x+sign*(p.w-.26);
        double begin=s.channel+sign*(door+.264);
        double w=.5*sign*(end-begin);
        if(w<.734)continue;
        double x=.5*(end+begin);
        double brow=std::min(y+2.55,wall-.313);
        double h=.627+.278*u(p.key+(sign>0?908:911));
        box(sign==s.side?meeting:residence,x,z+.384,y+.227,w,.113,brow);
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
        box(trim,dx+side*.868*half,z+.472,foot+.051,.063,.133,bottom+height);
    for(int j=0;j<tiers;++j){
        double soil=bottom+(j+.53)*rise;
        double r=half*(.897+.103*u(key+j));
        box(clay,dx,z+.504,soil-.293,r,.134,soil);
        box(trim,dx,z+.624,soil-.07,r,.044,soil+.021);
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
            box(trim,opening+sign*(width-.039),at,surface-.12,.039,depth,surface+.04);
            box(clay,opening,at+sign*(depth-.036),surface-.11,width-.048,.036,surface+.03);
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
    if(!b.level)return;
    for(double sign:{-1.,1.}){
        double u=x+sign*(w-.058);
        box(trim,u,end,y-.12,.078,.099,wall+.099);
        box(trim,u,z,wall-.07,.087,d,wall+.116);
    }
    int cells=std::clamp(int(2.*w/(2.76+1.473*fold)+.79),2,11);
    for(int j=1;j<cells;++j){
        double u=x+w*(2.*j/cells-1.);
        box(trim,u,end,y-.071,.036,.087,wall+.109);
        box(enameled,u,z,wall-.089,.068,d,wall+.086);
        if(b.level>1&&((j+p.key)&1)){
            double at=z+.446*d;
            double reach=std::min(1.6,w/cells);
            box(iron,u,at,wall-.185,reach+.049,.214,wall);
            box((j%3)?cool:warm,u,at,wall-.238,reach,.18,wall-.161);
            b.out.parts.back().origin=(j%3)?5925362.f:5925363.f;
        }
    }
    if(b.level>1){
        box(trim,x,end-.043,y+.972,w,.089,y+1.084);
        box(iron,x,end-.011,y-.017,w,.072,y+.231);
    }
}
void lookout(const Landing& p,double side,double opening,double shoulder,double wall){
    const double end=p.end-.067,y=p.aisle();
    // The planters form the main parapet. The clear side of the
    // landing has its own guard and return, without a bar through a tree.
    double post=opening-side*(shoulder-.074);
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
    box(shade,opening,end-.035,y-.016,shoulder,.072,y+.143);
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
    cut(clay,{x,wallZ+.372,wall-.241,width*.832,.573},
             {x,wallZ+.653,wall-.068,width,.954},.214);
    if(b.level>2){
        box(trim,x,wallZ+1.559,wall-.137,.78*width,.061,wall-.07);
        downlight(x,wallZ+.927,wall-.142,.51*width);
    }
}
