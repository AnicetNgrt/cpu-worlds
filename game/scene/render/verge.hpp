// Static support for low wild plants against masonry. The accepted seed,
// root attachment and wind remain those of the open ground. A supple
// blade can bend along the wall. A rigid rosette needs room on all sides.
struct Verge {
    struct Side { Vec normal;float room; };
    static constexpr int limit=12;
    Side side[limit]{};
    Vec zenith{};
    float radius=9.f,outer=9.f,corner=9.f;
    int count=0;

    // Be conservative near a suspended slab but allow a blade to pass
    // over a low kerb. A positive combination of the outer and top
    // separating planes leaves the stone entirely on the covered side.
    void reserve(Vec n,float d,float height,float headroom,float reach){
        d-=.009f;
        headroom-=.009f;
        radius=std::min(radius,std::max(headroom*.336f,d*.75f));
        if(d>reach||height<-.15f*reach||headroom>reach)return;
        if(headroom>d&&headroom>.014f){
            outer=std::min(outer,headroom*.456f);
            n=scale(zenith,-1.f);
            d=headroom;
            height=0.f;
        }
        const float k=height==0.f?0.f:std::min(1.3f,.53f*d/std::max(.02f,height));
        const float norm=1.f/std::sqrt(1.f+k*k);
        n=scale(step(n,zenith,k),norm);
        d=(d-k*height)*norm;
        for(int i=0;i<count;++i){
            if(dot3(n,side[i].normal)>.999999f){
                side[i].room=std::min(side[i].room,d-.002f);
                return;
            }
        }
        // A tight corner with more independent constraints than stored
        // still limits every side of the crown.
        if(count==limit){
            outer=std::min(outer,std::max(headroom*.336f,d*.419f));
            corner=std::min(corner,d);
            return;
        }
        side[count++]={n,d};
    }
    // A compact, smooth approach to the free side of the same plane.
    // Blossoms and visiting gliders use this for both the target and
    // the actual supporting frame, in metres relative to the same heel.
    Vec free(Vec p,float pad)const{
        for(int i=0;i<count;++i){
            const auto& w=side[i];
            const float d=pad-w.room-dot3(p,w.normal);
            if(d>-.064f)p=step(p,w.normal,d>=.064f?d:(d+.064f)*(d+.064f)/.256f);
        }
        // A junction can be enclosed by many short pieces of kerb.
        // Inside the smallest remaining room all of them are clear.
        if(corner<8.f){
            float r=std::max(.01f,corner-pad);
            float d=dot3(p,p);
            if(d>r*r)p=scale(p,r/std::sqrt(d));
        }
        return p;
    }
    void bend(Vec d,Vec& knee,Vec& tip,float width)const{
        auto flex=[&](Vec p){
            const Vec v=diff(p,d);
            const float lift=dot3(v,zenith);
            const Vec strip=step(v,zenith,-lift);
            Vec bent=strip;
            // Keep the motion parallel to a wall. Scale along the entire
            // blade would arrest that motion at the instant a tip grazes it.
            // Each active face defines a line in the shoot's tangent plane.
            Side heap[limit];int n=0;
            for(int i=0;i<count;++i){
                const auto& w=side[i];
                float grade=dot3(zenith,w.normal);
                if(grade<-.8f)continue; // ceiling already limits the height
                Vec a=step(w.normal,zenith,-grade);
                float r=1.f/std::sqrt(dot3(a,a));
                float room=std::max(.003f,w.room-width-std::max(0.f,-grade)*.85f);
                float free=std::max(.001f,room+std::max(0.f,grade)*lift)*r;
                a=scale(a,r);
                heap[n++]={a,free};
                float pressure=-dot3(bent,a)-free;
                float band=std::min(.026f,.72f*free);
                if(pressure>-band){
                    float move=pressure>=band?pressure:(pressure+band)*(pressure+band)/(4.f*band);
                    bent=step(bent,a,move);
                }
            }
            // In a corner one reaction may push the blade into a second
            // wall. Intersect the earlier constraints on each active line.
            // The heel is already in the permitted region.
            // The final soft reaction may face the first wall, so
            // begin with that wall even when another touched last.
            for(int i=0;i<n;++i){
                auto& w=heap[i];
                float intrusion=-w.room-dot3(w.normal,bent);
                if(intrusion<.00001f)continue;
                Vec base=scale(w.normal,-w.room),along=cross3(zenith,w.normal);
                float lo=-4.f,hi=4.f;
                for(int j=0;j<i;++j){
                    float t=dot3(along,heap[j].normal);
                    float v=-heap[j].room-dot3(base,heap[j].normal);
                    if(t>1.e-6f)lo=std::max(lo,v/t);
                    if(t<-1.e-6f)hi=std::min(hi,v/t);
                }
                bent=step(base,along,std::clamp(dot3(bent,along),lo,std::max(lo,hi)));
            }
            // The elastic blade straightens under compression. A little
            // length can be retained as curvature near horizontal contact.
            float sq=std::max(0.f,dot3(strip,strip)-dot3(bent,bent));
            if(sq<=0.f)return p;
            float rising=lift+sq/(std::sqrt(lift*lift+sq)+std::abs(lift)+.048f);
            return step(add(d,bent),zenith,rising);
        };
        knee=flex(knee);
        tip=flex(tip);
    }
};
