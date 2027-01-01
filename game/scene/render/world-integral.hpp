#pragma once
#include <cstdint>
#include <memory>
#include <utility>
#include "footprint.hpp"

namespace peri::footprint {

// Sparse continuation of a dense cell hierarchy. One instance describes one
// source chart. Coordinates always name finest cells, including for a query
// of one of their ancestors. The chart spans [-half, half) on either axis.
// The origin is a cell corner, so -1 belongs to [-2,0), never to [0,2).
//
// Supply the *integral*, including the area of clear cells. A missing area
// and an observation with no surfaces are different. Only a complete node
// represents its whole support. Nothing can publish an independent parent.
// Replacing a leaf re-reduces its ancestors in spatial order, even when a
// large old value is replaced by a small one. No subtraction or update drift.
// Keep outside locks around mutation and any reads that overlap it.
template<class T, int Levels> class WorldIntegral {
    static_assert(Levels>0 && Levels<63);
    using Index=std::int64_t;
    using Stamp=std::uint64_t;
public:
    static constexpr Index half=Index(1)<<(Levels-1);
    struct Entry {
        T sum;
        Stamp revision;
        bool complete;
    };
private:
    struct Node;
    using Slot=std::unique_ptr<Node>;
    struct Node {
        Entry entry;
        Slot child[4];
        explicit Node(const Entry& e):entry(e){}
    };
    Slot root;
    Stamp generation=0;
    static unsigned quadrant(Index u,Index v,int level){
        return unsigned((u>>(level-1))&1) | unsigned((v>>(level-1))&1)*2u;
    }
    static bool in(Index i){return i>=-half && i<half;}
    static T pair(const Slot& a,const Slot& b){
        return a?(b?a->entry.sum+b->entry.sum:a->entry.sum):b->entry.sum;
    }
    static void aggregate(Node& node,Stamp revision){
        const auto& c=node.child;
        const bool bottom=c[0]||c[1],top=c[2]||c[3];
        node.entry.sum=bottom?(top?pair(c[0],c[1])+pair(c[2],c[3]):pair(c[0],c[1]))
                             :pair(c[2],c[3]);
        node.entry.revision=revision;
        node.entry.complete=true;
        for(const auto& child:c)if(!child||!child->entry.complete)node.entry.complete=false;
    }
    static void replace(Slot& at,Index u,Index v,int level,const T& q,Stamp stamp){
        if(!level){
            const Entry e{q,stamp,true};
            if(at)at->entry=e;
            else at=std::make_unique<Node>(e);
            return;
        }
        const unsigned k=quadrant(u,v,level);
        if(!at){
            auto next=std::make_unique<Node>(Entry{q,stamp,false});
            replace(next->child[k],u,v,level-1,q,stamp);
            at=std::move(next);
        }else{
            replace(at->child[k],u,v,level-1,q,stamp);
            aggregate(*at,stamp);
        }
    }
    static bool remove(Slot& at,Index u,Index v,int level,Stamp stamp){
        if(!at)return false;
        if(level){
            if(!remove(at->child[quadrant(u,v,level)],u,v,level-1,stamp))return false;
            for(const auto& c:at->child)if(c){
                aggregate(*at,stamp);
                return true;
            }
        }
        at.reset();
        return true;
    }
public:
    Stamp revision()const{return generation;}
    void clear(){root.reset();++generation;}
    bool put(Index x,Index y,const T& q){
        if(!in(x)||!in(y))return false;
        replace(root,x+half,y+half,Levels,q,generation+1);
        ++generation;
        return true;
    }
    bool erase(Index x,Index y){
        if(!in(x)||!in(y)||!remove(root,x+half,y+half,Levels,generation+1))return false;
        ++generation;
        return true;
    }
    // A pointer is valid until the source tree is changed or destroyed.
    const Entry* at(Index x,Index y,int level)const{
        if(!in(x)||!in(y)||level<0||level>Levels)return nullptr;
        const Node* n=root.get();
        for(int k=Levels;n&&k>level;--k)
            n=n->child[quadrant(x+half,y+half,k)].get();
        return n?&n->entry:nullptr;
    }
};
}
