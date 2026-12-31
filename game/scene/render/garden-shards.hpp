#include "parts.hpp"
// A 16 x 8 bin is the smallest area common to the crown, leaf and
// undergrowth lists. Record which construction shards have a non-empty
// list. The individual masks, transparent layers and depth tests still run
// in their original order. This index only skips provably empty lists.
struct Activity {
    uint8_t support,crowns,branches,shade,solid,leaves;
    static Activity all(int n){
        const auto m=uint8_t((1u<<n)-1);
        return {m,m,m,m,m,m};
    }
};
static_assert(partsPerView*2<=8);
std::vector<Activity> chart;
int chartX=0,chartY=0,chartWidth=0,chartHeight=0;
unsigned droplets=0,branchLeaves=0;
const Garden& part(int k)const{return nParts==1?*this:*parts[k];}
inline Activity activity(int x,int y)const{
    const unsigned i=unsigned((x>>4)-chartX),j=unsigned((y>>3)-chartY);
    if(i<unsigned(chartWidth)&&j<unsigned(chartHeight)){
        openRow((y>>4)-(band.first>>4));
        return chart[j*chartWidth+i];
    }
    return Activity::all(nParts);
}
// A row of tiles is put together and entered in the chart when the first
// packet asks for it. The parts of a row are shared among those who come
// meanwhile. A row that nobody draws here costs nothing.
struct RowGate {
    std::atomic<bool> ready{false};
    std::mutex guard;std::condition_variable done;
    int next=0,finished=0;
};
std::unique_ptr<RowGate[]> gates;
int gateCount=0,gateRoom=0;
inline void openRow(int row)const{
    if(unsigned(row)<unsigned(gateCount)&&!gates[row].ready.load(std::memory_order_acquire))makeRow(row);
}
// For those who read the lists without asking for the activity.
inline void openAt(int y)const{if(chartWidth)openRow((y>>4)-(band.first>>4));}
IN_PLANTING void makeRow(int row)const
#ifdef PART_PLANTING
{
    auto& g=gates[row];
    std::unique_lock<std::mutex> hold(g.guard);
    while(g.next<nParts){
        const int k=g.next++;
        hold.unlock();
        // The parts belong to the view that made them. Only this row is written.
        auto& p=const_cast<Garden&>(part(k));
        if(p.packed)p.joinRow(row);
        hold.lock();
        if(++g.finished==nParts){
            const int line=2*(row+(band.first>>4))-(band.first>>3);
            const_cast<Garden*>(this)->inventory(std::max(0,line),std::min(chartHeight,line+2));
            g.ready.store(true,std::memory_order_release);
            g.done.notify_all();
        }
    }
    g.done.wait(hold,[&]{return g.ready.load(std::memory_order_relaxed);});
}
#else
;
#endif
void openInventory(){
    chartX=band.left>>4;chartY=band.first>>3;
    chartWidth=((band.right+15)>>4)-chartX;chartHeight=((band.last+7)>>3)-chartY;
    chart.assign(size_t(chartWidth)*chartHeight,{});
    gateCount=((band.last+15)>>4)-(band.first>>4);
    if(gateCount>gateRoom){gates.reset(new RowGate[gateCount]);gateRoom=gateCount;}
    for(int i=0;i<gateCount;i++){gates[i].ready.store(false,std::memory_order_relaxed);gates[i].next=gates[i].finished=0;}
    droplets=0;branchLeaves=0;
    for(int k=0;k<nParts;k++){
        const auto& g=part(k);
        if(!g.spray.empty()||!g.plumes.empty())droplets|=1u<<k;
        if(g.stands.active&&g.stands.noted)branchLeaves|=1u<<k;      // made when their block is drawn
    }
}
void inventory(int from,int to){
    for(int k=0;k<nParts;k++){
        const auto& g=part(k);
        const auto& s=g.stands;
        const unsigned bit=1u<<k;
        const bool far=s.active&&s.noted;           // made when their block is drawn
        const bool ground=leafColumns&&!(g.list.empty()&&g.sprigs.empty()&&g.sheds.empty()),leaf=leafColumns&&!(g.leaves.empty()&&g.sprigs.empty()&&g.fans.empty()&&g.sheds.empty());
        if(!(far||ground||leaf))continue;
        for(int y=from;y<to;y++)for(int x=0;x<chartWidth;x++){
            const int cx=chartX+x,cy=chartY+y;
            const int bin=tileAt(cx>>1,cy>>1);
            auto& m=chart[y*chartWidth+x];
            if(far&&s.notedAt(cx*16,cy*8)){m.support|=bit;m.crowns|=bit;m.branches|=bit;}
            if(ground){
                if(g.shadows[bin])m.shade|=bit;
                if(g.tiles[bin].size()>size_t(g.shadows[bin])||g.twigsAt(cx,cy))m.solid|=bit;
            }
            if(leaf&&(!g.leafBin[leafAt(cx,cy)].empty()||g.sprigsAt(cx,cy)))m.leaves|=bit;
        }
    }
}
