// The surveyed point at frame.level can lie well off camera while the
// actual root on the same planet radius appears inside it. Intersect
// the whole interval of permissible root heights with the angular
// planes. Retain the nearby off-axis pollinators and shadow casters.
struct SeedView {
    Vec l,r,t,b,west,east,north,south,back,top,bottom;
    float fullT,fullB,clear,capL,capR,capT,capB,frameX,frameY;
    bool clipped,usable,cast;
    SeedView(const Garden& frame,const Frame& field):clear(field.chart.empty){
        auto& v=frame.view;
        usable=v.tanHalf<3.f;
        clipped=frame.columnsClipped;
        cast=frame.brush.active;
        float x=v.tanHalf*float(v.w)/v.h;
        float y=v.tanHalf;
        frameX=std::sqrt(1.f+x*x);frameY=std::sqrt(1.f+y*y);
        back=scale(v.forward,-1.f);
        west=step(scale(v.right,-1.f),v.forward,-x);
        east=step(v.right,v.forward,-x);
        north=step(v.up,v.forward,-y);
        south=step(scale(v.up,-1.f),v.forward,-y);
        t=frame.upperPlane;b=frame.lowerPlane;
        capT=frame.topCap;capB=frame.bottomCap;
        // The same two edges for the whole picture, as clipTo() sets them.
        const float upper=(v.h+5.f)*v.tanHalf/v.h;
        top=step(v.up,v.forward,-upper);bottom=step(scale(v.up,-1.f),v.forward,-upper);
        fullT=fullB=std::sqrt(1.f+upper*upper);
        if(clipped){
            l=frame.leftPlane;r=frame.rightPlane;
            capL=frame.leftCap;capR=frame.rightCap;
        }
    }
    inline bool lost(Vec near,const double *dir,float level,int layer,float range,float pad,Dice seed={0})const{
        float r2=dot3(near,near);
        if(!(r2<600.f*600.f&&usable))return false;
        Vec axis{float(dir[0]),float(dir[1]),float(dir[2])};
        float at=-dot3(near,axis);
        Vec foot=step(near,axis,at);
        float close=dot3(foot,foot);
        float left=(range+.016f)*(range+.016f)-close;
        if(left<0.f)return true;
        bool mobile=layer==1||layer==2;
        // A stand beside this share stays on the list also while the sun is
        // down. The list outlives the dawn when the camera stands, and what
        // it lacks then would throw no shadow. Unseen it costs one look.
        if(close<9.827f*9.827f&&((cast&&mobile)||(layer==5&&Sward::fibre())))return false;
        float extent=std::sqrt(left)+.016f;
        float lo=std::max(at-extent,7789.98f-level);
        float hi=std::min(at+extent,17800.02f-level);
        if(lo>hi)return true;
        auto clip=[&](Vec plane,float radius){
            float delta=dot3(plane,axis);
            float room=radius+.021f-dot3(near,plane);
            float& far=delta>0.f?hi:lo;
            if(delta*far<=room)return true;
            if(delta*(delta>0.f?lo:hi)>room)return false;
            far=room/delta;
            return true;
        };
        // The channel atlas supplies a dry radius in metres. Only
        // surveyed outflow can produce spray. Its launch support is
        // wider than a plant, including the uncropped horizontal path.
        bool spray=(layer==4&&clear<39.f)||(layer==5&&clear<86.f&&close<84.027f*84.027f);
        // Local spray is carried by the solved wind after its
        // launch. Keep the range and altitude tests above. A tile
        // cuts its transported packets, never the launching root.
        if(spray)return false;
        // Only the four pressure-adapted habits survive beyond the
        // old layer support. At those distances a vertical line from
        // the eye cannot approach within the moving shadow domain.
        // Project onto the planet radius first, then bound recruitment
        // before opening the expensive soil profile. Never memoize a
        // negative from this test: the observer can return to this bed.
        float original=layer==1?18.f:34.f;
        if(mobile&&seed.h&&range>original&&close>(original+.018f)*(original+.018f)){
            float width=herbRadius(layer);
            if(!clip(t,width*capT)||!clip(b,width*capB)||
               (clipped&&(!clip(l,width*capL)||!clip(r,width*capR))))return true;
            Dice dice=seed;
            dice(); // soil acceptance
            dice(); // organ size
            return !Colony::possible(dir,dice.h,layer);
        }
        // Screen-level admission in shoot also bounds flowers and
        // small insects which can leave the plant's local rendering cut.
        if(mobile&&range>original){
            float radius=herbRadius(layer);
            float x=std::max(2.f*pad,radius*frameX);
            float y=std::max(1.6f*pad,radius*frameY);
            return !clip(back,radius)||!clip(west,x)||!clip(east,x)||!clip(north,y)||!clip(south,y);
        }
        if(!clip(back,pad*1.3f)||!clip(west,2.f*pad)||!clip(east,2.f*pad)||
           !clip(north,1.6f*pad)||!clip(south,1.6f*pad))return true;
        if(mobile)return false;
        float radius=layer==3?.97f:layer==4?4.99f:layer==5?2.12f:3.64f;
        const float from=lo,to=hi;
        if(!((clipped&&(!clip(l,radius*capL)||!clip(r,radius*capR)))||
             !clip(t,radius*capT)||!clip(b,radius*capB)))return false;
        // Near grass beside this share still throws its shadow into it, far
        // when the sun is low. Close to the eye the whole picture decides,
        // so that neighbouring shares agree. Neither sun nor time is asked:
        // the list outlives both while the camera stands.
        if((layer!=3&&layer!=4)||close>=9.827f*9.827f)return true;
        lo=from;hi=to;
        return !clip(top,radius*fullT)||!clip(bottom,radius*fullB);
    }
};
