    // Production is organised around the movement of goods. Long parcels
    // admit a drying court between working rooms, and broader leases collect
    // deliveries below a common inspection hall. The northlight, wash water
    // and planted filter occupy different parts of the section. Each hall
    // has a wall to grade and its own daylight opening.
    bool manufactory(){
        if(sealed||span<2.87||X<8.19||Z<7.38)return false;
        double water=.44*wet+.31*use.service+.25*district(351);
        double day=.19+.53*std::abs(b.a.x.z)+.28*use.exposed;
        double chance=u(25281);
        // Some streets still need the old series of parallel long bays.
        // The local work programme selects a second or third section only
        // where it fits, with a higher share of wash houses near the water.
        if(chance<.074+.128*district(337))return false;
        bool wetShop=chance<.39+.191*water+.137*double(Z>.88*X);
        // Doors facing the loading lane receive long stock. The separate
        // goods entrance sometimes opens off the lee service street.
        double s=u(25134)<.34?-hand:hand;
        double ore=.38*district(342)+.489*u(25136)+.131*water;
        int chalk=ore<.27?patina:ore<.501?limestone:ore<.68?enameled:tiles;
        int skin=use.shift>.49?vertical:galleria;
        int coat=ore<.29?limestone:ore<.58?patina:clay==brick?enameled:clay;
        // At a shallow site preserve one full, usable working floor.
        // The light monitors can flatten into the remaining roof depth.
        // A monitor gets roof glass or a louvre, never an occupied room
        // texture at a fraction of a storey's proper clear height.
        constexpr double clear=2.482;
        constexpr double toe=.297;
        double threshold=std::max(clear,toe*span);
        auto rise=[&](double k){return blend(base+threshold,H,(k-toe)/(1.-toe));};
        auto upper=[&](int mat,C a,C c,int low=skylight){
            return c.y-a.y>=2.427?mat:low;
        };
        // A real high light sits above a single deep room. Its tall
        // glazed face is stopped inside the broad root and upper lip.
        auto lantern=[&](C seat,double high,double sense,int finish,unsigned key){
            C rim=seat;
            rim.rx*=.906;rim.rz*=.876;
            rim.y-=.151;
            double climb=high-rim.y;
            double cant=(.114+.172*day+.191*u(key))*sense;
            C crown{rim.x+cant*rim.rx,rim.z+.261*vary(key+1)*rim.rz,
                    high-.109,(.283+.282*u(key+2))*rim.rx,(.51+.271*u(key+3))*rim.rz};
            cut(finish,rim,crown,.217);
            C window=rim,light=crown;
            window.rx*=.47;light.rx*=.47;
            window.rz*=.792;light.rz*=.816;
            window.x+=.582*sense*rim.rx;
            light.x+=.67*sense*crown.rx;
            cut(skylight,window,light,.098,.067,.039);
            C lip=at(crown,high);
            lip.rx*=1.078;lip.rz*=1.13;
            cut(trim,at(lip,high-.183),lip,.153);
            if(b.level<2)return;
            // A shaded intake at the low edge follows the light slope.
            double low=std::min(.341*climb,.671);
            C start=rim;
            start.x-=sense*.71*rim.rx;
            start.rx*=.181;start.rz*=.634;
            start.y=seat.y-.086;
            cut(shade,start,at(start,start.y+low),.193);
            int k=std::clamp(int(1.47*window.rz/(2.746+u(key+7))),2,7);
            for(int i=1;i<k;++i){
                double t=1.664*(double(i)/k-.5);
                C a=window,c=light;
                a.z+=t*window.rz;c.z+=t*light.rz;
                a.x+=sense*.94*a.rx;
                c.x+=sense*.94*c.rx;
                a.rx=c.rx=.087;
                a.rz=c.rz=.059;
                cut(trim,a,c,.17,.041,.028);
            }
        };
        // Short, wide premises dry salt and fibre on stepped courts.
        // Leave an open run between the floors for circulation, make a
        // separate high room for tools and lead water into the low end.
        double aspect=std::min(X,Z)/std::max(X,Z);
        double cross=.44*use.exchange+.33*day+.23*aspect;
        double route=u(25141);
        if(route<.13+.259*cross){
            const double a=.417+.143*u(25143);
            const double z=.247+.167*u(25148);
            const double e=.36+.23*u(25160);
            // The tall workshop is a closed U on three sides. A short
            // street shed terminates the open end of the courts.
            C baseBay=lot(.048*s,-.578,base-.037,.851,.331);
            C roof=lot(.137*s,-.621,rise(a),.73,.251);
            cut(office,baseBay,roof,.291);
            C ridge=at(roof,roof.y+.079);
            ridge.rx*=1.057;ridge.rz*=1.102;
            cut(coat,at(ridge,roof.y-.129),ridge,.244);
            C side=lot(-s*.616,.043,base-.052,.307,.769);
            C slope=lot(-s*.587,.133,rise(.732),.297,.697);
            cut(meeting,side,slope,.26);
            C end=at(slope,slope.y+.076);
            end.rx*=1.095;end.rz*=1.024;
            cut(chalk,at(end,slope.y-.138),end,.237);
            C top=lot(-s*.576,z,slope.y+.063,.281,.733-z);
            lantern(top,H,s,coat,25169);
            // The intake runs on the short side of the slope.
            C receiving=lot(s*.523,.131,base-.039,.371,.689);
            C sill=lot(s*(.636-.271*e),.037,rise(.32+.233*e),.341,.562);
            cut(galleria,receiving,sill,.234);
            C lip=at(sill,sill.y+.087);
            lip.rx*=1.091;lip.rz*=1.074;
            cut(coat,at(lip,sill.y-.124),lip,.206);
            garden(lip.x,.29*Z,sill.y+.056,.259*X,.176*Z,
                   std::min(H-sill.y-.209,5.761),25173);
            double east=.264+.149*u(25177);
            double axis=.426-east*.237;
            C hood=lot(s*axis,-.333,sill.y+.042,east,.233);
            C crown=lot(s*(axis-.05),-.417,rise(.638+.156*u(25180)),east*.887,.187);
            cut(upper(waterglass,hood,crown),hood,crown,.237);
            crown.y-=.147;
            C hip=at(crown,crown.y+.071+.159*span);
            hip.rx*=.537;hip.rz*=.419;
            cut(chalk,crown,hip,.319);
            // Quiet end of the court at the waist between the light well
            // and service door. The porch roofs the low cross-passage.
            C low=lot(-s*.176,.548,base-.026,.379,.313);
            C high=lot(-s*.168,.619,rise(.297),.351,.212);
            cut(vertical,low,high,.223);
            cut(chalk,at(high,high.y-.108),at(high,high.y+.121),.184);
            if(b.level){
                C station=lot(-s*.191,.564,high.y+.073,.281,.132);
                C gate=lot(-s*.207,.554,rise(.459),.169,.083);
                cut(vent,station,gate,.131);
                // Salt beds with capillary drains above the rear office.
                int n=std::clamp(int(1.131*X/6.11),2,7);
                for(int i=0;i<n;++i){
                    double f=(i+.5)/n;
                    C trough=lot(s*(.693-f*.876),roof.z/Z,roof.y+.038,.373/n,.169);
                    C cap=at(trough,roof.y+std::min(.412,.097*span));
                    cap.z-=.013*Z;cap.rx*=.943;cap.rz*=.881;
                    cut(i%3?skylight:bronze,trough,cap,.179);
                }
            }
            return true;
        }
        if(route>.79-.159*use.service){
            // A receiving hall needs one broad aisle and a clear turn at
            // the court, independent of the width available for a kiln.
            // Transfer between floor and sorting loft faces the glass end.
            double balance=.413+.19*u(25213);
            double height=rise(balance);
            C intake=lot(s*.213,-.181,base-.036,.713,.674);
            C room=lot(s*.23,-.241,height,.614,.601);
            cut(waterglass,intake,room,.391);
            C lip=at(room,height+.153);
            lip.rx*=1.051;lip.rz*=1.064;
            cut(chalk,at(lip,height-.112),lip,.341);
            double dx=.13+.179*u(25215);
            double sign=day>.523?-1.:1.;
            double t=(.093+.223*u(25226))*sign;
            C lobby=lot(-s*.376,.381,base-.06,.557,.501);
            C mid=lot(-s*.471,.421,rise(.647+.074*water),.473,.413);
            bulb(galleria,lobby,mid,.989,.804,.159);
            C hem=mid;hem.y-=.122;hem.rx*=1.073;hem.rz*=1.087;
            C cap=at(mid,mid.y+.171);
            bulb(coat,hem,cap,.911,.941,.103);
            C head=lot(-s*(.473-.194*dx),.491,cap.y-.103,.319,.247);
            C tower=lot(-s*.483,.511,rise(.881),.297,.151);
            cut(skylight,head,tower,.319);
            double carry=.483+.106*u(25228);
            C heel=lot(s*.421,-.406+dx*.17,height+.09,.361,carry*.607);
            C crest=lot(s*(.372+t*.217),-.297,rise(.881),.223,carry*.429);
            cut(upper(skin,heel,crest),heel,crest,.273);
            C crestCap=at(crest,crest.y+.093);
            crestCap.rx*=1.108;crestCap.rz*=1.132;
            cut(trim,at(crestCap,crest.y-.113),crestCap,.257);
            C spire=at(crest,crest.y+.048);
            spire.rx*=.639;spire.rz*=.874;
            bulb(skylight,spire,at(spire,H),.923,.651,.133);
            // The opposite bench is the long edge left clear by the kiln.
            C bins=lot(-s*.634,-.417,base-.074,.276,.463);
            C glass=lot(-s*.639,-.426,rise(.314),.231,.399);
            cut(vertical,bins,glass,.17);
            C box=at(glass,glass.y+.084);
            box.rx*=1.077;box.rz*=1.097;
            cut(coat,at(box,glass.y-.133),box,.174);
            garden(glass.x,glass.z,box.y-.027,.149*X,.306*Z,
                   std::min(H-box.y-.216,5.913),25233);
            if(b.level){
                // Room for the hoist return on the low side of the turn.
                C rail=lot(s*.304,.041,height+.076,.274,.087);
                // Leave a distinct bearing for the hood. A shallow roof
                // must not crop both upper faces to the same plane.
                double rebate=std::min(.102,.31*(H-rail.y));
                C stack=at(rail,std::min(H-rebate,height+std::min(.241*span,2.139)));
                stack.x-=.056*X*s;stack.rx*=.837;stack.rz*=.917;
                cut(upper(office,rail,stack,vent),rail,stack,.149);
                if(b.level>1){
                    stack.y-=.037;
                    cut(chalk,stack,at(stack,stack.y+.139),.144);
                }
            }
            return true;
        }
        if(wetShop){
            // Wet goods move through the outer room. Washed material
            // crosses a planted trough to the kiln and dry upper gallery.
            // Two separate volumes expose the walk from above.
            double table=rise(.341+.116*u(25282));
            double arch=rise(.671+.193*water);
            C dock=lot(-s*.318,.013,base-.071,.597,.791);
            C turning=lot(-s*.354,.109,table,.523,.751);
            cut(skin,dock,turning,.192);
            C cap=at(turning,table+.078);
            cap.rx*=1.047;cap.rz*=1.051;
            cut(chalk,at(cap,table-.16),cap,.16);
            // A bowed dry-room corner overlooks the entrance. The upper
            // dome is a glazed oculus over the occupied volume.
            double cx=-s*(.437+.093*u(25284));
            double z=.297+.093*vary(25287);
            C heel=lot(cx,z,table-.117,.331,.422);
            C crest=lot(cx+s*.051,z-.093,arch,.0,.0);
            bulb(upper(office,heel,crest),heel,crest,.893,.839,.298);
            C shoulder=crest;
            shoulder.rx=.303*X;shoulder.rz=.384*Z;
            shoulder.y-=.094;
            C hat=at(crest,arch+.281*(H-arch));
            bulb(coat,shoulder,hat,.994,.777,.094);
            C iris=at(hat,hat.y-.064);
            iris.rx=.213*X;iris.rz=.264*Z;
            bulb(skylight,iris,at(iris,arch+.764*(H-arch)),.913,.276,.436);
            // The drying floor has a broad horizontal rear span. Its
            // vertical seam is the actual bearing for the intake.
            C foot=lot(s*.499,-.124,base-.036,.413,.791);
            C ledge=lot(s*.527,-.181,rise(.673),.337,.674);
            cut(waterglass,foot,ledge,.132);
            C pier=lot(s*.622,-.779,base-.013,.252,.161);
            C pierTop=lot(s*.677,-.601,rise(.727),.187,.213);
            cut(chalk,pier,pierTop,.173);
            lantern(ledge,H,-s,coat,25295);
            // A planted strip sits in the open between the wet room
            // and the kiln. Its box is carried by the handling table.
            garden(-.038*s*X,.428*Z,table+.066,.102*X,.206*Z,
                   std::min(H-table-.172,4.418),25291);
            {
                double rear=rise(.572);
                C high=lot(-s*.247,-.458,rear,.407,.163);
                C baseBay=lot(-s*.292,-.402,table-.053,.469,.246);
                cut(upper(meeting,baseBay,high,vent),baseBay,high,.167);
                if(b.level>=2){
                    C rail=at(high,high.y+.083);
                    rail.rx+=.141;rail.rz+=.163;
                    cut(coat,at(rail,rear-.101),rail,.167);
                }
            }
        }else{
            // Two assembly floors offset along the street. The inspection
            // room looks over both and a cross-light runs across the long
            // face. Varying the span changes the working hall itself.
            double measure=rise(.531+.171*u(25302));
            C foot=lot(.037*s,-.327,base-.049,.884,.534);
            C top=lot(-.074*s,-.394,measure,.807,.432);
            cut(skin,foot,top,.157);
            C rim=at(top,measure+.092);
            rim.rx*=1.071;rim.rz*=1.088;
            cut(chalk,at(rim,measure-.233),rim,.174);
            double x=.241+.111*u(25313);
            double length=.772-x;
            C seat=lot(-s*x,-.39,measure+.071,length,.357);
            lantern(seat,H,s,chalk,25321);
            // Entrance and broad curved returns. The long curtain wall
            // remains attached at the corner by the return and the jamb.
            double y=rise(.371+.081*water);
            C entry=lot(s*.041,.479,base-.087,.751,.382);
            C brow=lot(s*.136,.543,y,.677,.331);
            cut(galleria,entry,brow,.249);
            C fascia=at(brow,y+.093);
            fascia.rx*=1.088;fascia.rz*=1.047;
            cut(coat,at(fascia,y-.287),fascia,.263);
            double rot=-s*(.553+.106*u(25314));
            C waist=lot(rot,.269,base-.019,.301,.469);
            C end=lot(rot+.071*s,.223,rise(.616),0.,0.);
            bulb(meeting,waist,end,.917,.734,.318);
            C shellTop=at(end,end.y-.184);
            shellTop.rx=.261*X;shellTop.rz=.401*Z;
            bulb(chalk,shellTop,at(end,rise(.687)),.922,.573,.149);
            C lens=at(end,rise(.687)-.071);
            lens.rx=.136*X;lens.rz=.221*Z;
            bulb(skylight,lens,at(end,rise(.732)),1.,.839,.089);
            // Separate the accessible planted walk from the rooftop plant.
            garden(.24*s*X,.711*Z,y+.062,.331*X,.113*Z,
                   std::min(5.89,H-y-.211),25316,std::min(.719,y-base));
            double centre=.458*s;
            C store=lot(centre,-.393,measure+.012,.226,.261);
            C cap=lot(centre+.046*s,-.437,rise(.82),.181,.193);
            cut(upper(office,store,cap),store,cap,.119);
            if(b.level){
                C crimp=cap;crimp.rx+=.16;crimp.rz+=.167;
                cut(coat,at(crimp,cap.y-.073),at(crimp,cap.y+.086),.192);
                int n=std::clamp(int(1.4*foot.rx/8.14),2,8);
                for(int i=0;i<n;++i){
                    double k=((i+.5)/n-.5)*1.63;
                    C lo=foot,hi=top;
                    lo.x+=lo.rx*k;hi.x+=hi.rx*k;
                    lo.z-=.969*lo.rz;hi.z-=.969*hi.rz;
                    lo.rx=hi.rx=std::min(.314,.023*X);
                    lo.rz=hi.rz=std::min(.643,.067*Z);
                    cut(i%3?trim:chalk,lo,hi,.123,.103,.057);
                }
            }
        }
        return true;
    }
