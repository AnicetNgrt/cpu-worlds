#pragma once
// Shared by the wide renderer and the native piece owner. A Grid covers
// global pixels [x,x+w) x [y,y+h), with cells fixed to the camera origin.
// A GLW1 block is part of the very same ticket as the accompanying pixels.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace peri_glow {
struct Sum {
    double r=0,g=0,b=0,u=0,v=0;
    double light()const{return r*.2126+g*.7152+b*.0722;}
    void sample(double red,double green,double blue,int x,int y){
        const double l=red*.2126+green*.7152+blue*.0722;
        r+=red;g+=green;b+=blue;
        u+=l*((x&7)+.5)*.125;v+=l*((y&7)+.5)*.125;
    }
};
class Grid {
    using Byte=std::uint8_t;
    struct Cell {
        Sum s{};
        Byte busy=0;
        // Two disjoint subrows may meet in the same camera cell. No lock
        // is taken on dark packets or while evaluating the optical model.
        void commit(const Sum& a,bool replace){
            if(!replace&&!(a.r+a.g+a.b>0.))return;
            while(__atomic_test_and_set(&busy,__ATOMIC_ACQUIRE)){
                while(__atomic_load_n(&busy,__ATOMIC_RELAXED)){}
            }
            if(replace)s=a;
            else {s.r+=a.r;s.g+=a.g;s.b+=a.b;s.u+=a.u;s.v+=a.v;}
            __atomic_clear(&busy,__ATOMIC_RELEASE);
        }
    };
    int left=0,top=0,right=0,bottom=0,pitch=0;
    std::vector<Cell> cells;
    bool touched=false;
    static unsigned word(const Byte* p){return unsigned(p[0])|(unsigned(p[1])<<8);}
    static void word(Byte* p,unsigned v){p[0]=Byte(v);p[1]=Byte(v>>8);}
    static unsigned maskBytes(unsigned size){return (size+7u)/8u;}
    int index(int x,int y)const{return (y-top/8)*pitch+x-left/8;}
    void touch(){
        if(!__atomic_load_n(&touched,__ATOMIC_RELAXED))__atomic_store_n(&touched,true,__ATOMIC_RELAXED);
    }
    void merge(const Grid& source,bool replace){
        if(!replace&&!source.touched)return;
        const int x0=std::max(left,source.left),x1=std::min(right,source.right);
        const int y0=std::max(top,source.top),y1=std::min(bottom,source.bottom);
        if(x0>=x1||y0>=y1)return;
        for(int y=y0/8;y<(y1+7)/8;++y)for(int x=x0/8;x<(x1+7)/8;++x)
            cells[index(x,y)].commit(source.cells[source.index(x,y)].s,replace);
        if(source.touched)touch();
    }
    static bool lit(const Sum& s){return s.r+s.g+s.b>0.;}
    static void put6(Byte* p,const Sum& s){
        int exp=0;
        const double peak=std::max({s.r,s.g,s.b});
        const double fraction=std::frexp(peak,&exp);
        // Rounding just below a power of two can carry into the exponent.
        // The first moments of a uniform cell are exact half-code ties.
        // Keep roundoff from reordering up to 128 positive subpixel sums
        // on the same side of each tie, within 1e-10 of a code value.
        constexpr double tie=1.e-10;
        exp+=fraction>=(255.5-tie)/256.;
        const double factor=std::ldexp(1.,8-exp);
        auto quant=[](double v){return Byte(std::clamp(v+.5+tie,0.,255.));};
        p[0]=quant(s.r*factor);p[1]=quant(s.g*factor);p[2]=quant(s.b*factor);
        p[3]=Byte(exp+128);
        const double uv=255./s.light();
        p[4]=quant(s.u*uv);p[5]=quant(s.v*uv);
    }
public:
    Grid()=default;
    Grid(int x,int y,int w,int h){reset(x,y,w,h);}
    bool reset(int x,int y,int w,int h){
        left=top=right=bottom=pitch=0;cells.clear();touched=false;
        if(x<0||y<0||w<1||h<1||w>65535-x||h>65535-y)return false;
        int cols=(x+w+7)/8-x/8,rows=(y+h+7)/8-y/8;
        if(cols*rows>65535)return false;
        left=x;top=y;right=x+w;bottom=y+h;pitch=cols;
        cells.resize(std::size_t(cols)*rows);
        return true;
    }
    void clear(){std::fill(cells.begin(),cells.end(),Cell{});touched=false;}
    bool empty()const{return cells.empty()||!touched;}
    int x0()const{return left;} int x1()const{return right;}
    int y0()const{return top;} int y1()const{return bottom;}
    unsigned capacity()const{return unsigned(cells.size());}
    std::size_t bytesBound()const{return cells.empty()?0:16u+maskBytes(capacity())+6u*capacity();}
    void deposit(int cx,int cy,const Sum& part){
        if(cx<left/8||cy<top/8||cx>=(right+7)/8||cy>=(bottom+7)/8)return;
        cells[index(cx,cy)].commit(part,false);touch();
    }
    const Sum& at(int cx,int cy)const{return cells.at(index(cx,cy)).s;}
    // put replaces complete owned cells (including darkness). add is for
    // disjoint subcell fragments only, after the pixel winner is known.
    void put(const Grid& source){merge(source,true);}
    void add(const Grid& source){merge(source,false);}
    std::vector<Byte> encode()const{
        if(empty())return {};
        unsigned count=0;
        for(const auto& a:cells)count+=lit(a.s);
        if(!count)return {};
        const unsigned mask=maskBytes(capacity()),map=std::min(mask,2*count);
        const bool sparse=map<mask;
        std::vector<Byte> b(16+map+6*count);
        b[0]='G';b[1]='L';b[2]='W';b[3]='1';
        word(b.data()+4,left);word(b.data()+6,top);
        word(b.data()+8,right-left);word(b.data()+10,bottom-top);
        word(b.data()+12,count);b[14]=Byte(sparse);
        unsigned n=0;
        for(unsigned i=0;i<capacity();++i)if(lit(cells[i].s)){
            if(sparse)word(b.data()+16+2*n,i);else b[16+i/8]|=Byte(1u<<(i&7));
            put6(b.data()+16+map+6*n,cells[i].s);
            ++n;
        }
        return b;
    }
    // Decode against the complete rectangle expected by this ticket. An
    // invalid header, map or record must leave the previous grid intact.
    bool decode(const Byte* p,std::size_t size){
        if(!size){clear();return true;}
        if(!p||size<16||p[0]!='G'||p[1]!='L'||p[2]!='W'||p[3]!='1'||p[15]||
           int(word(p+4))!=left||int(word(p+6))!=top||
           int(word(p+8))!=right-left||int(word(p+10))!=bottom-top)return false;
        const unsigned count=word(p+12),cap=capacity();
        if(!count||count>cap)return false;
        const unsigned mask=maskBytes(cap),map=std::min(mask,2*count);
        const bool sparse=map<mask;
        if(p[14]!=unsigned(sparse)||size!=16+map+6*count)return false;
        const Byte* bits=p+16;
        if(sparse){
            for(unsigned k=0;k<count;++k){
                const unsigned i=word(bits+2*k);
                if(i>=cap||(k&&i<=word(bits+2*k-2)))return false;
            }
        }else{
            if((cap&7u)&&(bits[mask-1]>>(cap&7u)))return false;
            unsigned sum=0;
            for(unsigned j=0;j<mask;++j)sum+=unsigned(__builtin_popcount(unsigned(bits[j])));
            if(sum!=count)return false;
        }
        for(unsigned k=0;k<count;++k){
            const auto v=bits+map+6*k;
            if(v[3]<64||v[3]>160||(v[0]|v[1]|v[2])<128)return false;
        }
        clear();
        unsigned i=0;
        for(unsigned k=0;k<count;++k){
            if(sparse)i=word(bits+2*k);
            else while(!(bits[i/8]&(1u<<(i&7))))++i;
            const auto v=bits+map+6*k;
            const double scale=std::ldexp(1.,int(v[3])-136);
            auto& s=cells[i++].s;
            s.r=v[0]*scale;s.g=v[1]*scale;s.b=v[2]*scale;
            s.u=s.light()*(v[4]/255.);s.v=s.light()*(v[5]/255.);
        }
        touched=true;
        return true;
    }
};
} // namespace peri_glow
extern "C" peri_glow::Grid* peri_glow_bind(peri_glow::Grid*) noexcept;
namespace peri_glow {
class Scope {
    Grid* prior;
public:
    explicit Scope(Grid* target) noexcept:prior(peri_glow_bind(target)){}
    explicit Scope(Grid& target) noexcept:Scope(&target){}
    ~Scope(){peri_glow_bind(prior);}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
} // namespace peri_glow
