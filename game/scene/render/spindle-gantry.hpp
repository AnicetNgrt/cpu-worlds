#pragma once
// The same eye, solver knots, clock and physical clamps as the ordinary
// crossing code. A telephoto ray along the line can project 50,000
// stations into a single packet. Keep the 6,300 m reflective scene eager.
// For distant stations discover exact tube lists only on first demand.
struct Truss {
    static constexpr int pitch=8;
    struct Part {
        Tube tube;
        unsigned short x0,y0,x1,y1;
        Part(Tube t,int left,int top,int right,int bottom):tube(t),x0(left),y0(top),x1(right),y1(bottom){}
    };
    struct Batch {
        std::once_flag prepared;
        std::vector<Part> parts;
    };
    struct Band {
        unsigned key,mask;
        int left,right,top,bottom;
        D low,high;
        float x,y,z,rx,ry,rz,least,greatest;
        mutable Batch port,common;
        void bound(D a){
            low.x=std::min(low.x,a.x);low.y=std::min(low.y,a.y);low.z=std::min(low.z,a.z);
            high.x=std::max(high.x,a.x);high.y=std::max(high.y,a.y);high.z=std::max(high.z,a.z);
        }
        void finish(){
            D p=(low+high)*.5,h=(high-low)*.5;
            x=float(p.x);y=float(p.y);z=float(p.z);
            // Material occupies [-19,27.2] m in axial height. Include the
            // projected filter out to the 40 m decline and roundoff in the
            // ten-megametre span. Consecutive station centres differ by 192 m.
            rx=float(h.x);ry=float(h.y)+76.f;rz=float(h.z);
            least=float(std::abs(p.y)-h.y)-84.f;
            greatest=float(std::abs(p.y)+h.y)+84.f;
        }
    };
    std::unique_ptr<Band[]> bands;
    std::vector<std::vector<unsigned short>> cells;
    std::vector<std::vector<unsigned short>> rooms;
    unsigned count=0;
    void reserve(int span){bands=std::make_unique<Band[]>(span/pitch+2);}
    void mark(int k,D a,D brace,D top,int x0,int y0,int x1,int y1){
        unsigned index=unsigned(k)/pitch;
        if(!count||bands[count-1].key!=index){
            Band& q=bands[count++];
            q.key=index;q.mask=0;q.low=q.high=a;
            q.left=x0;q.right=x1;q.top=y0;q.bottom=y1;
        }
        Band& q=bands[count-1];
        q.mask|=1u<<(unsigned(k)%pitch);
        q.left=std::min(q.left,x0);q.right=std::max(q.right,x1);
        q.top=std::min(q.top,y0);q.bottom=std::max(q.bottom,y1);
        q.bound(a);q.bound(a+brace);q.bound(a+top);
    }
    template<class P,class U> void chart(const P& docks,int nx,int ny,U& used){
        if(count){
            cells.resize(nx*ny);
            for(unsigned i=0;i<count;++i){
                auto& q=bands[i];q.finish();
                for(int y=q.top;y<=q.bottom;y++)for(int x=q.left;x<=q.right;x++){
                    cells[y*nx+x].push_back(i);
                    used[y][x>>5]|=uint64_t(3)<<((2*x)&63);
                }
            }
        }
        if(docks.size()<=12)return;
        rooms.resize(nx*ny);
        for(unsigned j=0;j<docks.size();j++){
            auto& r=docks[j];
            for(int y=r.y0;y<=r.y1;++y)for(int x=r.x0;x<=r.x1;++x)rooms[y*nx+x].push_back(j);
        }
    }
    bool covered(int k)const{return count&&!cells[k].empty();}
    template<class Form> inline void scan(int tile,int col,int row,V d,F width,Contact& hit,Form build)const{
        const auto& group=cells[tile];
        const bool ascending=all(d.y>.84f),descending=all(-d.y>.84f);
        const bool axial=ascending||descending;
        F sx(0),sz(0);
        if(axial){sx=d.x/d.y;sz=d.z/d.y;}
        for(unsigned j=0;j<group.size();++j){
            const auto& b=bands[group[descending?group.size()-1-j:j]];
            // A service station, if present, is the first of a
            // group of eight. Traverse it first to preserve material order.
            const unsigned gate=(b.key&1u)?0u:b.mask&1u;
            bool ordinary=true;
            if(axial){
                if(ascending?b.y< -b.ry:b.y>b.ry)continue;
                auto live=hit.t>b.least;
                // All remaining centres ahead are farther along the guide.
                if(!any(live))break;
                F x=absF(sx*b.y-b.x),z=absF(sz*b.y-b.z);
                F pad=.1875f+(.62f*width+4.e-7f)*b.greatest+
                    .000004f*(std::abs(b.x)+std::abs(b.z)+hi(absF(sx),absF(sz))*std::abs(b.y));
                F rx=b.rx+b.ry*absF(sx)+pad,rz=b.rz+b.ry*absF(sz)+pad;
                live=live&(x<31.f+rx)&(z<22.f+rz);
                if(!any(live))continue;
                // The closest outboard connector ends 5.25-2.4 m
                // from the guide centre. The hollow collars have a
                // larger 4.71 m inner radius. Reject only full bores.
                F farthest=sq(absF(x-9.4f)+rx)+sq(z+rz);
                live=live&(farthest>2.8f*2.8f);
                if(!any(live))continue;
                // Ordinary supports fit within |x| <= 15.38, |z| <= 6.19.
                // Keep the crossing, connectors and outboard drums even
                // where every ordinary frame misses the viewing cone.
                ordinary=any(live&(x<16.25f+rx)&(z<6.625f+rz));
                if(!ordinary&&!gate)continue;
            }
            auto visit=[&](Batch& batch,unsigned members){
                std::call_once(batch.prepared,[&](){
                    std::vector<Part> pieces;
                    pieces.reserve(30u*__builtin_popcount(members)+(members==gate?48u:0u));
                    for(unsigned bits=members;bits;bits&=bits-1)
                        build(int(b.key*pitch+__builtin_ctz(bits)),pieces);
                    pieces.swap(batch.parts);
                });
                for(auto& q:batch.parts)if(col>=q.x0&&col<=q.x1&&row>=q.y0&&row<=q.y1)
                    trace(q.tube,d,width,hit);
            };
            if(gate)visit(b.port,gate);
            if(ordinary&&b.mask!=gate)visit(b.common,b.mask^gate);
        }
    }
};
