    // Occupied floors in a standing coastal block. A section includes
    // its real sill and roof bearing. Every column, terrace and side
    // light stays inside the tenant's survey line and the stair throat.
    // The stair to a home or studio admits people beside a recessed
    // planting loggia. A passenger landing always keeps its larger aisle.
    double recess(double h)const{
        if(!plot.coastal||!bay.stair||plot.landing(bay).n||h<2.66||d<3.36)return 0.;
        return std::min(.287*d,.956+.813*weather.sun);
    }
    void stairGarden(double front,double pocket,double y,double h,int level){
        double axis=x+.052*w,c=front-.459*pocket;
        double half=.193*w;
        b.fold(solid,{y-.093,axis,c,half*.943,.613*pocket,.235},
                     {y+.213,axis,c,half,.494*pocket,.171});
        if(!b.level)return;
        double soil=y+.542;
        double width=std::min(.338*w,5.6);
        b.cistern(lip,axis,soil,c,width,.776*pocket,std::min(h-.829,1.52+.47*weather.sun),
                  .619,26189+level);
        if(b.level<2)return;
        // The lee end of the sill and its chamfer carry the moving screen.
        // Folding shutters turn on a timber post fixed at both extremities.
        double side=axis+.896*half;
        double high=y+h-.152;
        double z0=front-.839*pocket;
        b.fold(lip,{y+.171,side,z0,.091,.117*pocket,.133},
                   {high,side+.013*w,z0,.082,.141*pocket,.186});
        b.fold(joint,{y+.228,side-.227*half,z0,.271*half,.082*pocket,.139},
                     {high+.034,side-.189*half,z0,.239*half,.061*pocket,.228});
        if(b.level<3)return;
        int rows=std::clamp(int(h/.387),4,9);
        for(int i=1;i<rows;++i){
            double t=double(i)/rows;
            double x0=side-(.227-.038*t)*half;
            b.box(heartwood,{x0,y+.23+(h-.351)*t,z0+.091*pocket},{.453*half,.062,.083*pocket});
        }
    }

    void plate(double y,double h,int level){
        // Use the same bearing as the roof garden. In a loggia the upper
        // shell stops behind the exposed sill. In a working loft it braces
        // the outer tip of the inclined window. The occupied floor above
        // takes load here through its own inward-stepping sill.
        double high=y+h;
        if(sea){
            double axis=x+hand*.017986*w;
            b.fold(solid,{high-.242,x,z,.431*w,.407*d,.13},
                         {high,axis,z,.466*w,.466*d,.096});
        }else{
            double reach=std::min(.39*d,.731+.703*weather.sun+.334*u(73+level));
            if(level>0)reach*=.487;
            double c=.5*(rear+.148+limit-reach);
            double r=std::min(.5*(limit-reach-rear-.148)+.173,.5*d-std::abs(c-z)-.014);
            b.fold(solid,{high-.227,x,c,.439*w,r-.083,.126},
                         {high,x,c,.473*w,r,.115});
        }
    }

    // A stepped cross-ventilated home. The private stair and bath run
    // down one edge. The main window faces into a habitable loggia with
    // a planted windbreak under the folding outside shutters.
    void loggia(double y,double h,int level){
        double high=y+h;
        double s=hand;
        double reach=std::min(.39*d,.731+.703*weather.sun+.334*u(73+level));
        if(level>0)reach*=.487;
        double front=limit-reach,back=rear+.148;
        double span=w*(.615+.067*u(717));
        double edge=x-s*.461*w;
        double axis=edge+s*.5*span;
        double seam=edge+s*span;
        double side=x+s*.465*w;
        double pier=.5*(side+seam),radius=.5*std::abs(side-seam);
        // Keep the walk out of the return street. The tiny joint between
        // units carries the drip edge of the roof above the next entry.
        b.fold(lip,{y-.098,x,z,.436*w,.392*d,.194},
                   {y+.137,x,z,.477*w,.477*d,.154});
        double c=.5*(back+front),r=.5*(front-back);
        b.fold(bay.use==domestic?residence:pane,
               {y+.112,axis,c,.5*span,r,.093},
               {high-.131,axis+s*.013*w,c,.513*span,r,.128});
        double brow=std::max(front+.221,limit-.14-.073*d);
        double outer=.5*(back+brow);
        b.fold(exposed(s)?atrium:solid,
               {y+.069,pier-.047*s*w,outer,radius+.027*w,.49*(brow-back),.22},
               {high-.109,pier,outer+.026*d,radius+.014*w,.5*(brow-back),.164});
        plate(y,h,level);
        if(!b.level)return;
        // The lee end has an operable casement and a solid rain hood.
        double cut=std::min(1.711,radius*1.41);
        double centre=pier-s*.009*w;
        b.relief(exposed(s)?lip:lounge,centre,y+.536*h,brow+.041*d,cut,h*.641,
                 .169*d,.167,.911);
        double rim=limit-.159;
        double length=.904*span;
        double height=std::min(1.01,.324*h);
        double foot=std::min(.089*d,.187);
        b.fold(gunmetal,{y+.091,axis,rim+.051-foot,.458*span,foot,.167},
                       {y+height,axis,rim-.053,.451*span,.059,.11});
        b.box(lip,{axis,y+height,rim-.062},{length+.046,.086,.173});
        if(b.level<2)return;
        // The sheltered side has a sittable, deep return. A movable
        // perforated shutter folds in front of one end of the room.
        double end=edge+s*.171*span;
        double grip=std::min(.59*reach,.636);
        double bend=z+.452*d;
        double rest=front+.143*reach;
        double hit=std::min(.437*span,1.411);
        b.fold(lip,{y+.083,end-s*.049*span,front+.23*reach,.134*span,.214*reach,.119},
                   {y+.444,end,front+.326*reach,.157*span,.297*reach,.127});
        double deck=y+.46;
        double top=high-.183;
        b.fold(heartwood,{deck-.044,end,rest,.061,.084,.173},
                         {top,end+s*.13*hit,rest,.089,.111,.072});
        b.fold(vent,{deck-.047,end-s*.166*hit,rest,.18*hit,.033,.016},
                    {top-.012,end-s*.046*hit,rest,.19*hit,.041,.013});
        // A built-in trough is carried by the projecting slab. The soil
        // box is wholly outside the inside face of the sash.
        if(reach>.784&&span>2.61&&h>2.59){
            double depth=std::min(.82*grip,.21*d);
            double fore=std::min(bend,limit-.13-.5*depth);
            double sw=std::min(2.94,.39*span);
            b.cistern(patina,axis+s*.228*span,y+.469,fore,sw,depth,
                      std::min(h-.829,1.08+weather.open),.572,33982+level);
        }
        if(b.level<3)return;
        double t0=front+.071;
        double threshold=y+.137;
        for(int k=0;k<2;k++){
            double u0=axis+s*(k?.237:-.064)*span;
            b.box(joint,{u0,.5*(top+threshold),t0-.038},{.073,top-threshold+.041,.124});
        }
        if(b.level>=4){
            int n=std::min(6,1+int(length/.69));
            for(int j=1;j<n;j++)
                b.box(lip,{axis+length*(double(j)/n-.5),y+.641*height,rim-.098},
                          {.039,.726*height,.089});
        }
    }

    // A small production loft. The folded outer light is a sequence of
    // two inclined, full-depth rooms divided by a sloped masonry cheek.
    // As the pavement turns towards the equator the hood deepens. The
    // window below it still has a view straight along the return street.
    void workshop(double y,double h,int level){
        double high=y+h;
        double s=hand;
        double skew=.053+.119*u(3201);
        double reach=std::min(.31*d,.271+.739*weather.sun+.281*u(3202));
        double start=x-s*.459*w;
        double middle=x+s*skew*w;
        double stop=x+s*.461*w;
        // Both ends of the canted glass share one conservative bound.
        // Keep the entire back rebate inside that survey, including the
        // half-shift of the deeper end at the opposite ordinate.
        double back=rear+std::max(.088*d,.5*reach+.06);
        double face=limit-.088*d;
        double top=high-.159;
        b.fold(solid,{y-.072,x,z,.433*w,.418*d,.113},
                     {y+.274,x,z,.462*w,.467*d,.112});
        for(int j=0;j<2;++j){
            double a=j?middle-.016*s*w:start;
            double c=j?stop:middle;
            double width=std::abs(c-a);
            double centre=.5*(a+c);
            double low=face-(j?.05:1.)*reach;
            double brow=face-(j?.713:.0)*reach;
            int glass=j?(bay.use==dispatch?vertical:pane):
                        bay.use==survey?atrium:waterglass;
            b.fold(glass,{y+.245,centre,.5*(back+low),.5*width,.5*(low-back),.119},
                         {top,centre-.029*s*w,.5*(back+brow),.491*width,.5*(brow-back),.139});
        }
        plate(y,h,level);
        if(!b.level)return;
        // One cast wall ties the opposed slopes, taking the soil weight
        // through the slab rather than hanging from the two glass faces.
        b.fold(lip,{y+.197,middle,z,.036*w,.443*d,.091},
                   {top+.027,middle-.031*s*w,z,.058*w,.46*d,.152});
        // A shade is stopped short of the end light at the entry.
        double width=std::abs(middle-start);
        double centre=.5*(middle+start);
        double skylightY=y+h*.739;
        double brow=face-.21*reach;
        b.relief(solid,centre-.012*s*w,skylightY,brow+.069*d,
                 width*.955,.194,reach+.18*d,.108,.963);
        if(!bay.stair&&reach>1.08&&weather.sun>.438&&h>2.71){
            // A small sheltered herb bed below the northlight is carried
            // on the deep solid step at the foot of the window.
            double depth=std::min(.613,.32*reach);
            b.cistern(patina,centre,y+.589,face-.146*reach,
                       std::min(.679*width,4.173),depth,std::min(.23*h,1.17),.319,6169+level);
        }
        if(b.level<2)return;
        int n=std::clamp(int(width/1.53+.511),1,4);
        for(int i=1;i<=n;++i){
            double along=centre+width*(i/double(n+1)-.5);
            b.fold(joint,{y+.221,along,face-reach,.033,.098,.074},
                         {top+.027,along-.029*s*w,face,.049,.12,.083});
        }
        if(b.level<3)return;
        // The roll-up equipment hatch sits on the low side of the light.
        double far=.5*(middle+stop);
        double gap=std::min(2.13,.728*std::abs(middle-stop));
        b.relief(joint,far,y+.197*h,face+.046*d,gap,.221*h,
                 .169*d+.412*reach,.112,.944);
        b.relief(vent,far,y+.197*h,face+.046*d+.023,gap-.107,
                 .221*h-.063,.119,.081,.931);
        if(b.level>3)for(int j:{-1,1})
            b.box(bronze,{far+j*.412*gap,y+.197*h,face+.046*d+.037},
                  {.041,.218*h,.071});
    }

    // A projecting oriel overlooking the bend of the street. The first
    // storey steps up from the broad landing. A return wing turns in
    // behind it, leaving the outdoor corner open at the upper sill.
    void corner(double y,double h,int level){
        double high=y+h;
        double s=hand;
        double radius=w*(.216+.068*u(5039));
        double axis=x-s*(.443*w-radius);
        double other=x+s*.204*w;
        double side=exposed(-s)?-.019:.018;
        double rise=.17*h;
        double low=y+rise;
        double top=high-.336;
        double face=limit-.153*d;
        // The dining or work room behind carries the upper plate.
        b.fold(pane,{y-.059,other,z-.079*d,.255*w,.362*d,.119},
                    {high-.146,other-s*.056*w,z-.031*d,.277*w,.394*d,.227});
        b.fold(solid,{y-.073,axis+.063*s*w,z-.032*d,.781*radius,.319*d,.234},
                     {low+.061,axis,z+side*d,radius,.459*d,.328});
        b.fold(bay.use==medicine?office:lounge,
               {low,axis,z+side*d,.977*radius,.437*d,.341},
               {top+.088,axis+s*.033*w,z-.021*d,.939*radius,.45*d,.452});
        plate(y,h,level);
        b.fold(lip,{top,axis+s*.031*w,z-.017*d,.958*radius,.466*d,.318},
                   {high-.128,axis+s*.028*w,z,.793*radius,.416*d,.231});
        if(!b.level)return;
        // The approach face sees the rear of a turned, inhabited bay.
        // Deep ribs finish on the shoulder of the masonry apron.
        double edge=axis+s*.773*radius;
        b.fold(solid,{low-.113,edge,z+.277*d,.122*radius,.169*d,.298},
                     {top+.107,edge+s*.011*w,z+.293*d,.173*radius,.166*d,.257});
        double bed=z-.427*d;
        b.relief(solid,other,y+.168*h,face+.061*d,.434*w,.341*h,
                 .197*d,.217,.962);
        if(b.level<2)return;
        double centre=axis-s*.081*radius;
        double under=std::min(.197,.065*h);
        b.relief(lip,centre,low,z+.473*d,1.489*radius,under,.239*d,.238,.919);
        if(b.level>=3){
            double a=centre-s*.236*radius;
            b.fold(joint,{low-.041,a,z+.417*d,.047,.061*d,.142},
                         {top+.073,a+s*.04*w,z+.421*d,.067,.053*d,.13});
            b.fold(joint,{y+.051,other,bed,.046,.069*d,.123},
                         {high-.133,other-s*.034*w,bed,.066,.059*d,.247});
            if(b.level>=4){
                double panel=std::min(2.71,.314*w);
                b.relief(heartwood,other,y+.566*h,face+.012*d,panel,.112,.165*d,.176,.947);
                b.relief(vent,other,y+.289*h,face+.066*d,panel,.157*h,.19*d,.13,.972);
            }
        }
    }
