#pragma once
#include <cstdint>
#include <memory>
#include <mutex>

namespace peri::geo {
// A strip is a row of 32 cells in the planet's seed grid. Its name
// encodes the signed row and column, chart axis and hemisphere. Include
// the layer and the exact progression of columns visited in this pass.
struct GroundRowKey {
    int64_t name;
    int layer,first,step;
    bool operator==(const GroundRowKey& b)const{
        return name==b.name&&layer==b.layer&&first==b.first&&step==b.step;
    }
    uint64_t hash()const{
        uint64_t a=uint64_t(name)^((uint64_t(layer)*37+first)*31+step)*0x9e3779b97f4a7c15ull;
        a=(a^(a>>30))*0xbf58476d1ce4e5b9ull;
        return a^(a>>27);
    }
};

// The row owns its ground surveys. A view can fill previously unseen
// cells without racing another view. If both need a row at once they
// may each build it. Publish only after the visitor has finished.
template<class Row,unsigned sets=4096>
struct GroundRows {
    static_assert(sets&&!(sets&(sets-1)));
    struct Entry {GroundRowKey key{};std::unique_ptr<Row> row;};
    struct Set {std::mutex guard;Entry entries[4];unsigned next=0;};
    static Set& bucket(const GroundRowKey& key){
        static Set all[sets];
        return all[key.hash()&(sets-1)];
    }
    template<class Build,class Visit>
    static void visit(GroundRowKey key,Build build,Visit use){
        auto& set=bucket(key);
        std::unique_ptr<Row> row;
        {
            std::lock_guard<std::mutex> hold(set.guard);
            for(auto& q:set.entries)if(q.row&&q.key==key){row=std::move(q.row);break;}
        }
        if(!row){
            row=std::make_unique<Row>();
            build(*row);
        }
        use(*row);
        std::lock_guard<std::mutex> hold(set.guard);
        Entry* empty=nullptr;
        for(auto& q:set.entries){
            if(!q.row)empty=&q;
            else if(q.key==key)return;
        }
        auto& slot=empty?*empty:set.entries[set.next++%4];
        slot.key=key;
        slot.row.swap(row);
    }
};
}
