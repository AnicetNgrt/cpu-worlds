#pragma once
// Each cloud has its own atmospheric path. The endpoint must remain
// local to a single participating segment. Different plumes on the same
// line of sight can lie hundreds of kilometres apart.
    struct Segment {
        V value;
        F position,variance,alpha,weight;
    };
    struct Accumulator {
        V source{0},sparks{0};
        F tau=0,range=0,moment=0;
        void add(F mass,F center,F width){
            range=range+mass*center;
            moment=moment+mass*(sq(center)+sq(width)*(1.f/7.f));
            tau=tau+mass;
        }
    };
    struct Layers {
        std::vector<Segment> hits;
        F pass;
        void clear(){hits.clear();pass=1;}
        void accept(Accumulator& group){
            // What dims the view by less than a thirtieth is not worth its way through the weather. Sparks shine however thin they are.
            F tau=sel(hi(group.sparks.x,hi(group.sparks.y,group.sparks.z))>0.f,group.tau,hi(0.f,group.tau-.030f));
            if(!any(tau>0.f))return;
            F tr=sq(transmit(.5f*tau));
            F alpha=1.f-tr;
            F inverse=1.f/hi(.0000001f,group.tau);
            F center=group.range*inverse;
            F variance=hi(.0001f,group.moment*inverse-sq(center));
            V color=group.source*inverse+group.sparks*((.52f+.48f*tr)/hi(.000001f,alpha));
            // For disjoint supports these pair factors give ordinary
            // front-to-back compositing in any order. For intersecting
            // volumes, smooth the order probability by their ray widths.
            F weight=alpha;
            for(auto& hit:hits){
                F q=(center-hit.position)/sqrtF(variance+hit.variance);
                F behind=smooth(-1.88f,1.88f,q);
                weight=weight*(1-behind*hit.alpha);
                hit.weight=hit.weight*(1-(1-behind)*alpha);
            }
            hits.push_back({color,center,variance,alpha,weight});
            pass=pass*tr;
        }
        void finish(V& color,F depth,V d,F width,const Weather& medium,pelagic::Beam& beams,const Camera& camera,int x,int y){
            if(hits.empty())return;
            V result(0);
            F norm=0;
            beams.soft=true;
            for(const auto& hit:hits){
                if(!any(hit.weight>0.f))continue;
                V local=hit.value;
                F front=lo(depth,hit.position*1.e-6f);
                medium.apply(d,front,width,local,F(1),&beams,&camera,x,y);
                result=result+local*hit.weight;
                norm=norm+hit.weight;
            }
            beams.soft=false;
            color=color*pass+result*((1-pass)/hi(.000001f,norm));
        }
    };
