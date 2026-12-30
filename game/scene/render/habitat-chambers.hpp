// The sealed district has no open balconies. A shop shares the
    // service connections, shielding and heat rejection of its upper
    // rooms. A load-bearing pressure shell bears on the same transfer
    // slab as a shore gallery. Never choose a different lease by LOD.
    enum Cabin { shoreRoom, axial, paired, exchanger, outlook, press, interchange };
    int section()const{
        if(plot.q.world!=2||bay.stair)return shoreRoom;
        const double berth=u(33801);
        const bool roomy=w>=5.87;
        const bool process=berth<.29+.41*b.supply+.18*b.density;
        if(bay.use==station)return interchange;
        if(bay.use==dispatch)return process?press:interchange;
        if(bay.use==survey)return outlook;
        if(bay.use==medicine)return roomy?paired:axial;
        if(bay.use==domestic)return roomy&&berth<.18+.63*b.comfort?paired:axial;
        if(bay.use==repair)return process?press:exchanger;
        // The shipping bay and its upper room use the same inventory.
        Booth tenant(b.kit,plot.a,plot.q,bay.seed,bay.use,plot.need);
        switch(tenant.stock()){
            case Booth::filters:return roomy?paired:exchanger;
            case Booth::coolant:return exchanger;
            case Booth::gas:return axial;
            case Booth::suits:return process?axial:outlook;
            case Booth::tools:return press;
            case Booth::winches:return process?press:interchange;
            case Booth::carriers:return interchange;
        }
        return axial;
    }
    void cladding(int shape){
        const double fired=.64*plot.need.accent(281)+.36*u(33802);
        // Mineral protection on the hottest faces, white enamel around
        // a clean transfer and exposed alloy at a working joint.
        const bool clean=bay.use==medicine||bay.use==survey||bay.use==domestic;
        solid=shape==press?(fired>.47?rust:basalt):
              clean?(fired>.44||weather.sun>.77?enameled:tiles):
              shape==exchanger?(fired>.42?bronze:iron):
              fired>.57?limestone:weather.sun>.6?tiles:gunmetal;
        lip=solid==bronze?enameled:shape==press?iron:fired>.295?bronze:gunmetal;
        joint=clean||solid==tiles?gunmetal:solid==basalt?bronze:iron;
    }

    void pressureFloor(int shape,double y,double h,int level){
        const double s=hand*w,end=y+h;
        // Allow both inspection-lens corners plus their first 161 mm
        // of travel, even on the narrowest 2.4 m cross street.
        const double reach=std::min(.455*d,.5*d-.272);
        const double face=z+reach;
        const double rise=.413+u(33806)*.217;
        const double shift=(u(33803)-.5)*.083*s;
        const int room=level?residence:pane;
        const unsigned course=771u+53u*unsigned(level);
        switch(shape){
        case axial:{
            // A long hard cylinder projects its axis into the street.
            // Enter from the short service side. The inspection lens
            // stays in the end casting, inside the rim of the barrel.
            const double c=x-.043*s+shift,a=y+.494*h;
            const double r=.31*d;
            b.ovalFace(solid,c,a,z+r,.807*w,1.083*h,.759*d,.894);
            b.fold(joint,{y-.037,x+.286*s,z-.026*d,.173*w,.339*d,.37},
                         {end+.049,x+.294*s,z-.061*d,.112*w,.301*d,.48});
            b.relief(room,c,a,z+.371*d,.663*w,.847*h,.129*d,.642,.946);
            if(!b.level)break;
            b.ovalFace(lip,c,a,z+.344*d,.767*w,1.047*h,.077*d,.967);
            // Joint to the supply shaft, visible along an exposed return.
            b.fold(solid,{y+.051,x+.304*s,z+.051*d,.142*w,.278*d,.461},
                         {y+rise*h,x+.367*s,z+.047*d,.104*w,.296*d,.376});
            if(b.level<2)break;
            b.relief(vent,x+.361*s,y+.329*h,z+.357*d,.123*w,.282*h,.109*d,.13,.93);
            b.ovalFace(joint,c,a,z-.282*d,.801*w,1.093*h,.144*d,.917);
            if(b.level<3)break;
            b.relief(lip,c,y+.134*h,face,.327*w,.059*h,face-z-.337*d,.49,.927);
            b.relief(vent,c,y+.133*h,face+.007,.243*w,.031*h,.049,.22,.93);
            break;
        }
        case paired:{
            // Two independently sealed cells share a narrow lock.
            // The high-load cell has a broad lower shoulder. The other
            // receives the returning line in its raised collar.
            const double c=x+.026*s+shift*.46;
            b.fold(solid,{y-.063,c,z-.033*d,.169*w,.392*d,.268},
                         {end+.057,c-.041*s,z,.119*w,.361*d,.336});
            for(int side:{-1,1}){
                const bool large=side<0;
                const double foot=c+side*(large?.242:.216)*s;
                const double head=c+side*(large?.189:.243)*s;
                const double rw=(large?.242:.192)*w;
                const double depth=(large?.378:.321)*d;
                const double ridge=y+(large?.824:.697)*h;
                b.neck(large?room:residence,{foot,y-.027,z-.019*d},
                           {head,end+.037,z-.033*d},rw,depth,.693,.623,.639);
                if(!large)b.board(311+course);
                if(!b.level)continue;
                b.neck(large?lip:solid,{head,ridge,z-.018*d},{foot,end+.097,z-.044*d},
                       rw+.014*w,depth+.029*d,.968,.733,.259);
                if(b.level<2)continue;
                b.neck(joint,{foot,y-.079,z-.014*d},{foot,y+(large?.19:.283)*h,z-.032*d},
                        rw+.013*w,depth+.023*d,.784,.923,.283);
                if(b.level<3)continue;
                double ring=y+(large?.783:.672)*h;
                b.neck(lip,{head,ring,z-.021*d},{head,ring+.138,z-.021*d},
                       rw+.017*w,depth+.026*d,.933,.969,.068);
            }
            if(b.level>=2)b.relief(vent,c-.024*s,y+.491*h,face,.114*w,.674*h,
                                    face-z-.305*d,.254,.871);
            break;
        }
        case exchanger:{
            // A broad, continuous, curved chamber beside a smaller
            // insulated return. The metal heat receiver faces the same
            // service shaft at each height, including the final riser.
            const double a=x-.118*s;
            const double c=x+.249*s;
            b.neck(room,{a,y-.051,z-.018*d},{a+shift,end+.041,z-.041*d},
                          .334*w,.396*d,.638,.847,.492);
            b.neck(solid,{c,y-.089,z-.044*d},{c-.113*s,end+.083,z-.028*d},
                         .226*w,.394*d,.918,.697,.493);
            b.neck(lip,{x,y+.782*h,z-.023*d},{x-.076*s,end+.047,z-.067*d},
                          .449*w,.411*d,.961,.703,.147);
            if(!b.level)break;
            b.neck(joint,{a,y-.043,z-.024*d},{a,y+.173*h,z-.032*d},
                        .362*w,.401*d,.889,.944,.237);
            b.fold(joint,{y+.084*h,c+.028*s,z+.236*d,.154*w,.112*d,.247},
                         {y+.806*h,c-.049*s,z+.253*d,.107*w,.103*d,.301});
            if(b.level<2)break;
            const double edge=z+.365*d;
            b.relief(vent,c-.019*s,y+.432*h,edge,.158*w,.617*h,.096*d,.271,.883);
            b.neck(solid,{a-.101*s,y+.072*h,z+.238*d},{a-.157*s,y+.827*h,z+.198*d},
                        .043*w,.112*d,.681,.502,.221);
            if(b.level<3)break;
            for(int i=0;i<3;i++){
                double v=y+(.239+i*.192)*h;
                b.relief(lip,c-.019*s,v,edge+.027,.15*w,.074*h,.057,.214,.84);
                b.board(course+i);
            }
            break;
        }
        case outlook:{
            // Observation suites open under a deep inclined shield.
            // A broad shielded cheek is continuous on the hot side,
            // leaving an asymmetric, shallow cone of sky on the other.
            const double eye=x-.077*s;
            b.fold(room,{y-.042,eye,z-.069*d,.318*w,.318*d,.385},
                        {y+.913*h,eye+shift,z-.004*d,.367*w,.371*d,.172});
            b.fold(solid,{y-.081,x+.223*s,z-.016*d,.196*w,.346*d,.246},
                         {end+.049,x+.358*s,z-.043*d,.126*w,.389*d,.38});
            b.fold(solid,{y+.801*h,x,z-.023*d,.479*w,.403*d,.257},
                         {end+.038,x+.112*s,z-.054*d,.337*w,.331*d,.282});
            if(!b.level)break;
            b.fold(joint,{y-.043,x,z-.039*d,.469*w,.369*d,.298},
                         {y+.131*h,x-.084*s,z-.071*d,.302*w,.343*d,.44});
            b.fold(lip,{y+.748*h,x,z-.023*d,.449*w,.378*d,.272},
                       {y+.834*h,x,z-.021*d,.486*w,.402*d,.206});
            if(b.level<2)break;
            b.fold(lip,{y+.043*h,eye-.101*s,z+.217*d,.029*w,.044*d,.372},
                       {y+.826*h,eye-.125*s,z+.329*d,.014*w,.048*d,.374});
            b.relief(joint,x+.297*s,y+.421*h,z+.352*d,.098*w,.384*h,.129*d,.427,.79);
            if(b.level<3)break;
            b.relief(vent,x+.297*s,y+.421*h,z+.357*d,.054*w,.301*h,.069,.32,.94);
            b.neck(joint,{eye,y+.082*h,z-.301*d},{eye-.112*s,end+.029,z-.308*d},
                   .088*w,.139*d,.612,.823,.377);
            break;
        }
        case press:{
            // A deep, mineral-jacketed shop protects the apparatus.
            // A lower observation cell overlooks it under a skirt of
            // alloy, offset from the reinforced hoist.
            const double c=x-.071*s;
            b.fold(solid,{y-.081,x,z-.047*d,.471*w,.393*d,.319},
                         {end+.047,x+.088*s,z-.069*d,.348*w,.318*d,.148});
            b.neck(joint,{x+.264*s,y-.083,z+.093*d},
                         {x+.302*s,end+.021,z+.144*d},.174*w,.211*d,.721,.936,.431);
            b.relief(room,c,y+.567*h,z+.366*d,.639*w,.668*h,.213*d,.297,.839);
            if(!b.level)break;
            b.relief(lip,c,y+.573*h,z+.323*d,.69*w,.747*h,.131*d,.394,.907);
            b.relief(vent,x+.306*s,y+.473*h,z+.362*d,.119*w,.483*h,.17*d,.19,.947);
            if(b.level<2)break;
            b.fold(joint,{y+.188*h,c,z+.283*d,.303*w,.101*d,.284},
                         {y+.317*h,c,z+.287*d,.251*w,.094*d,.397});
            b.fold(lip,{y+.792*h,c,z+.311*d,.317*w,.056*d,.161},
                       {y+.917*h,c,z+.247*d,.301*w,.107*d,.228});
            if(b.level<3)break;
            b.relief(lip,x+.303*s,y+.157*h,z+.36*d,.117*w,.097*h,.121*d,.364,.786);
            for(int j:{-1,1}){
                b.relief(joint,c+j*.153*w,y+.561*h,z+.371*d,.023*w,.511*h,.091*d,.18,.701);
                b.board(course+(j==1?7:4));
            }
            break;
        }
        case interchange:{
            // The common stair eye and pressure trunk run uninterrupted
            // from reception to the cap. The galleries reach the trunk
            // across a shorter chord at every level.
            const double c=x-.147*s,axis=x+.228*s;
            if(!level){
                b.fold(atrium,{y-.066,c,z-.053*d,.282*w,.371*d,.238},
                                {cap+.037,c+shift,z-.022*d,.246*w,.39*d,.431});
                b.neck(solid,{axis,y-.08,z-.031*d},{axis-.048*s,cap+.103,z-.043*d},
                             .241*w,.416*d,.791,.657,.519);
            }
            b.fold(joint,{y+.789*h,x,z-.032*d,.394*w,.317*d,.246},
                         {end+.029,x-.033*s,z-.038*d,.439*w,.364*d,.389});
            b.fold(level?residence:lounge,{y+.056*h,axis-.037*s,z+.201*d,.143*w,.106*d,.44},
                                         {y+.811*h,axis-.094*s,z+.251*d,.153*w,.118*d,.255});
            if(!b.level)break;
            b.fold(lip,{y+.11*h,axis-.054*s,z+.188*d,.227*w,.184*d,.342},
                       {y+.192*h,axis-.06*s,z+.197*d,.209*w,.173*d,.361});
            if(!level)b.fold(joint,{y-.046,c-.129*s,z+.239*d,.069*w,.12*d,.221},
                                   {cap+.107,c-.055*s,z+.299*d,.038*w,.093*d,.309});
            if(b.level<2)break;
            b.neck(lip,{axis,y+.791*h,z-.04*d},{axis-.034*s,y+.957*h,z-.051*d},
                    .253*w,.419*d,.875,.961,.168);
            b.relief(vent,axis+.085*s,y+.466*h,z+.317*d,.069*w,.431*h,.238*d,.178,.887);
            if(b.level<3)break;
            b.fold(joint,{y+.165*h,axis+.023*s,z+.301*d,.017*w,.033*d,.149},
                         {y+.813*h,axis-.018*s,z+.341*d,.022*w,.038*d,.174});
            b.relief(lip,axis-.091*s,y+.783*h,z+.383*d,.277*w,.052*h,.084*d,.18,.913);
            break;
        }
        }
    }

    void pressureCrown(int shape){
        // Align the head of the lift or the thermal return with the
        // bearing core. There is no planted roof in an unsealed yard.
        double top=std::min(plot.H-.057,cap+.397+.627*weather.head+.269*u(33811));
        double t=top-cap;
        double c=x+hand*w*(shape==paired?.029:shape==outlook?.243:
                           shape==axial?.216:shape==interchange?.186:.149);
        if(shape==paired||shape==exchanger||shape==interchange){
            double r=w*(shape==paired?.174:.214);
            b.neck(solid,{c,cap-.139,z-.023*d},{c-.061*hand*w,top,z-.066*d},
                   r,.357*d,.958,.393,.147);
            if(b.level)b.neck(lip,{c,cap+.209*t,z-.043*d},
                           {c-.024*hand*w,cap+.33*t,z-.069*d},r+.016*w,.338*d,.991,.901,.051);
            if(b.level>=2)b.neck(vent,{c-.047*hand*w,top-.084,z-.067*d},
                          {c-.061*hand*w,top+.033,z-.066*d},r*.55,.181*d,.968,.812,.117);
        }else{
            b.fold(solid,{cap-.121,x,z-.057*d,.407*w,.321*d,.306},
                         {top,c,z-.187*d,.201*w,.181*d,.34});
            if(b.level)b.fold(lip,{cap-.047,x,z-.047*d,.418*w,.374*d,.37},
                               {cap+.176*t,x,z-.067*d,.384*w,.304*d,.327});
            if(b.level>=2)b.fold(vent,{top-.134,c,z-.195*d,.176*w,.17*d,.151},
                             {top+.027,c,z-.187*d,.138*w,.093*d,.21});
        }
    }
