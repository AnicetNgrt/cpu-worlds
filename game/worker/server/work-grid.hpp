#pragma once
#include <algorithm>
#include <vector>
#include <cstdlib>

namespace work_grid {
// Unsplit tasks keep the existing packed patch index and offset. A
// rectangle uses absolute screen columns and an ordinary row offset.
struct Task {
    int first,second;
    unsigned x0=0,x1=0,band=0,key=0,height=32;
    Task(int tile,int y):first(tile),second(y){}
};

struct Queue {
    static constexpr unsigned dx=128,dy=32;
    std::vector<unsigned> pending;
    static unsigned morton(unsigned x,unsigned y){
        unsigned n=0;
        for(unsigned i=0;i<8;i++)n|=((x>>i)&1u)<<(2*i)|((y>>i)&1u)<<(2*i+1);
        return n;
    }
    void reset(){pending.clear();}
    // Keep the locality of full rectangles through the bulk of a
    // command. Split its last two waves in y, with the same x span,
    // absolute pixel centres and 32-row publication boundary. The last
    // producer of any piece acquires all the preceding RGB writes.
    void finish(std::vector<Task>& jobs,std::size_t first,unsigned rows,unsigned cores){
        static const unsigned step=[](){
            const char* text=std::getenv("PERI_GRID_FINISH");
            if(text&&text[0]&&!text[1]){
                if(text[0]=='1')return dy/2;
                if(text[0]=='2')return dy/4;
            }
            return 0u;
        }();
        if(!step)return;
        const auto end=jobs.size();
        const auto start=end-std::min<std::size_t>(end-first,2u*cores);
        auto extra=[&](const Task& item){
            return (std::min(dy,rows-unsigned(item.second))-1)/step;
        };
        auto count=end;
        for(auto j=start;j<end;++j)count+=extra(jobs[j]);
        if(count==end)return;
        jobs.resize(count,Task(0,0));
        for(auto j=end;j>start;){
            auto part=jobs[--j];
            auto n=extra(part);
            pending[part.band]+=n;
            if(n)part.height=step;
            for(;n;--n){
                auto piece=part;
                piece.second+=n*step;
                jobs[--count]=piece;
            }
            jobs[--count]=part;
        }
    }
    bool append(std::vector<Task>& jobs,int tile,unsigned x0,unsigned x1,unsigned rows,unsigned cores,
                bool adaptive=true){
        const unsigned left=x0/dx,columns=(x1+dx-1)/dx-left;
        if(!columns||columns*((rows+dy-1)/dy)<cores*4)return false;
        const auto first=jobs.size();
        for(unsigned y=0;y<rows;y+=dy){
            const auto band=pending.size();
            pending.push_back(columns);
            for(unsigned k=0;k<columns;k++){
                const auto x=(left+k)*dx;
                auto& job=jobs.emplace_back(tile,y);
                job.x0=std::max(x0,x);
                job.x1=std::min(x1,x+dx);
                job.band=unsigned(band);
                job.key=morton(k,y/dy);
            }
        }
        // Keep the command's original tile order. Group horizontal and
        // vertical neighbors without waiting at the end of a row.
        std::sort(jobs.begin()+first,jobs.end(),[](auto& a,auto& b){return a.key<b.key;});
        if(adaptive)finish(jobs,first,rows,cores);
        return true;
    }
    // PERI_SHARE_FINE=8 or 16 (off by default, only with shared pieces): every 128x32 rectangle in parts of that many rows, so one dear rectangle no longer
    // holds up a strip that several machines draw. Same absolute pixels, same x span, same 32-row publication; only the hand-out unit is smaller.
    static unsigned fine(){
        static const unsigned step=[](){
            const char* on=std::getenv("PERI_SHARE");const char* text=std::getenv("PERI_SHARE_FINE");
            if(!on||on[0]!='1'||on[1]||!text)return 0u;
            const int n=std::atoi(text);return n==8||n==16?unsigned(n):0u;
        }();
        return step;
    }
    // Keeps the order of the whole rectangles: the parts of one stay together, top first.
    void split(std::vector<Task>& jobs,std::size_t first,unsigned rows){
        const unsigned step=fine();if(!step)return;
        std::vector<Task> parts;parts.reserve((jobs.size()-first)*dy/step);
        for(auto k=first;k<jobs.size();++k){
            const auto whole=jobs[k];
            if(!whole.x1||whole.height!=dy){parts.push_back(whole);continue;}
            const unsigned tall=std::min(dy,rows-unsigned(whole.second)),n=(tall+step-1)/step;
            pending[whole.band]+=n-1;
            for(unsigned j=0;j<n;++j){auto part=whole;part.second+=int(j*step);part.height=step;parts.push_back(part);}
        }
        jobs.resize(first,Task(0,0));jobs.insert(jobs.end(),parts.begin(),parts.end());
    }
    bool ready(const Task& job){
        return __atomic_sub_fetch(&pending[job.band],1,__ATOMIC_ACQ_REL)==0;
    }
};
}
