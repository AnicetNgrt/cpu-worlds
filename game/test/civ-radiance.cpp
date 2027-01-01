// Build with -std=c++17 -pthread -ffp-contract=off.
#include "../scene/render/civ-radiance.hpp"
#include "../scene/render/civ-scatter.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace civ::radiance;

struct V {
    double x,y,z;
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    double size()const{return std::sqrt(dot(*this));}
};
static constexpr V eye{1234567890.125,-1509876543.875,567890123.625},up{0,0,1};
static V plane(int x,int y,double h){return {eye.x+x*.25,eye.y+y*.25,eye.z+h};}

// A sample returns one unit of energy in its own angular channel. No
// direction may disappear or gain energy as the filter slides by a pixel.
template<int Radius,class T> static void uniform(){
    Field<64> f(69,63);
    const auto at=[&](int i,int j)->const Point<64>&{
        return sample(f,i,j,[&](Point<64>& point){point.hit(eye,plane(i,j,10),up);});
    };
    const auto light=[](V p,V n,int index,float* v){
        const int x=int((p.x-eye.x)*4),y=int((p.y-eye.y)*4);
        assert(index==(64|(x&7)|((y&7)<<3)));
        assert(p.z==eye.z+10&&n.z==1);
        std::fill_n(v,64,0.f);v[index&63]=1;
    };
    for(int j=16;j<32;++j)for(int i=16;i<32;++i){
        T q[64]{};
        const double mass=filter<Radius>(f,i,j,plane(i,j,10)-eye,up,100.,q,at,light);
        assert(mass==64);
        for(T k:q)assert(k==1);
    }
}

struct Face {
    V at,n;
    static Face make(int i,int j){
        // A one-pixel railing over a wall, a return at right angles to
        // the wall and a gap where no ray reaches a structure.
        const V p=plane(i,j,i==11?10:300);
        return {p,i>20?V{0,1,0}:up};
    }
};
static void edges(int w,int h){
    struct Pixel { double value[13]{}; };
    const int count=w*h;
    std::vector<Pixel> reference(count);
    for(int pass=0;pass<2;++pass){
        Field<13> f(w,h);
        std::vector<std::atomic<int>> traces(count),shades(count);
        for(int i=0;i<count;++i)traces[i]=shades[i]=0;
        const auto at=[&](int i,int j)->const Point<13>&{
            assert(i>=0&&j>=0&&i<w&&j<h);
            return sample(f,i,j,[&](Point<13>& point){
                assert(++traces[j*w+i]==1);
                if(i==6)return;
                const auto a=Face::make(i,j);
                point.hit(eye,a.at,a.n);
            });
        };
        const auto light=[&](V p,V n,int phase,float* dst){
            const int i=int((p.x-eye.x)*4),j=int((p.y-eye.y)*4);
            assert(i!=6&&++shades[j*w+i]==1);
            const auto a=Face::make(i,j);
            assert((a.at-p).size()==0&&(a.n-n).size()==0);
            std::fill_n(dst,13,0.f);
            dst[0]=float(p.z-eye.z);dst[1]=float(n.y);dst[2]=float(phase);
        };
        const auto render=[&](int k){
            const int i=k%w,j=k/w;
            const auto a=Face::make(i,j);
            Pixel p;
            const double mass=filter<8>(f,i,j,a.at-eye,a.n,2000.,p.value,at,light);
            if(i!=6){
                assert(mass>0);
                assert(std::abs(p.value[0]/mass-(a.at.z-eye.z))<1e-4);
                assert(std::abs(p.value[1]/mass-a.n.y)<1e-6);
            }
            if(!pass)reference[k]=p;
            else assert(!std::memcmp(reference[k].value,p.value,sizeof p.value));
        };
        if(!pass){for(int k=0;k<count;++k)render(k);}
        else{
            std::vector<std::thread> threads;
            for(int t=0;t<12;++t)threads.emplace_back([&,t]{
                for(int k=count-1-t;k>=0;k-=12)render(k);
            });
            for(auto& t:threads)t.join();
        }
    }
}

// An occluding wall fills the footprint. Its radiance must stay untraced
// until a receiver on that same surface needs it. A page may be recycled
// after the view drops its last reader.
static void deferred(){
    Field<13> f(35,35);
    int visits=0,lights=0;
    bool empty=false;
    const auto at=[&](int i,int j)->const Point<13>&{
        return sample(f,i,j,[&](Point<13>& point){
            ++visits;
            if(!empty)point.hit(eye,plane(i,j,10),up);
        });
    };
    const auto light=[&](V p,V n,int index,float* dst){
        assert(p.z-eye.z==10&&n.z==1&&index>=64&&index<128);
        ++lights;
        std::fill_n(dst,13,1.f);
    };
    const auto query=[&](double z){
        double q[13]{};
        const auto mass=filter<8>(f,16,16,plane(16,16,z)-eye,up,1000.,q,at,light);
        for(double k:q)assert(k==mass);
        return mass;
    };
    assert(query(400)==0&&visits>0&&lights==0);
    assert(query(10)==64&&lights>0);
    const int saved=lights;
    assert(query(10)==64&&lights==saved);
    for(std::size_t i=0;i<f.count;++i){
        if(auto a=f.smalls[i].load())a->reset();
        if(auto a=f.rows[i].load())a->reset();
    }
    empty=true;
    assert(query(10)==0&&lights==saved);
}

// A narrow railing has sky on either side. Its own samples must be
// sufficient. No page should be visited for a distant, unrelated wall.
static void railing(){
    Field<13> f(55,41);
    int widest=0;
    const auto at=[&](int i,int j)->const Point<13>&{
        return sample(f,i,j,[&](Point<13>& point){
            const int d=std::abs(i-24);
            widest=std::max(widest,d);
            if(d<=1||d>=10)point.hit(eye,plane(i,j,10),up);
        });
    };
    const auto light=[](V p,V,int,float* dst){
        assert(std::abs(p.x-plane(24,16,10).x)<=.25);
        std::fill_n(dst,13,1.f);
    };
    double q[13]{};
    const double mass=filter<8>(f,24,16,plane(24,16,10)-eye,up,1000.,q,at,light);
    assert(widest<=8&&mass>0);
    for(double k:q)assert(k==mass);
}

// Compare every prefix of the repair rule against the 64-direction
// integral of max(0, dot(H, direction)), averaged over all starting
// pixels. Normals cover both hemispheres, including backlit receivers.
static void directions(){
    constexpr int n=64;
    double gram[n][n]{};
    for(int j=-7;j<=7;++j)for(int i=0;i<53;++i){
        const double z=j/7.,a=i*2*std::acos(-1.)/53;
        const double l=std::sqrt(1-z*z);
        const V axis{l*std::cos(a),l*std::sin(a),z};
        double signal[n]{},mean=0;
        for(int k=0;k<n;++k){
            double u,v;
            civ::scatter::offsets(64|k,true,true,u,v);
            const auto s=civ::scatter::start(u,v,0,1);
            signal[k]=std::max(0.,axis.dot({s.x,s.y,s.z}));mean+=signal[k]/n;
        }
        for(int p=0;p<n;++p)for(int q=0;q<n;++q)
            gram[p][q]+=(signal[p]-mean)*(signal[q]-mean);
    }
    for(int count=1;count<=16;++count){
        double error=0,previous=0;
        int visits[n]{};
        for(int k=0;k<n;++k){
            int phase[17]{k};
            int made=0;
            double sum[1]{1},mass=1;
            complete(sum,mass,k&7,k>>3,count,[&](int p,float* v){
                assert(p>=64&&p<128);
                for(int i=0;i<=made;++i)assert((p&63)!=phase[i]);
                phase[++made]=p&63;
                ++visits[p&63];
                v[0]=1;
            });
            assert(made==count&&mass==sum[0]);
            for(int i=0;i<=count;++i)for(int j=0;j<=count;++j){
                error+=gram[phase[i]][phase[j]];
                previous+=gram[(k+29*i)&63][(k+29*j)&63];
            }
        }
        assert(error<.5*previous);
        for(int m:visits)assert(m==count);
    }
    for(int i=0;i<=64;++i){
        double mass=i,light[2]={i*.5,i*.25};
        int calls=0;
        complete(light,mass,5,3,8,[&](int,float* o){++calls;o[0]=.5f;o[1]=.25f;});
        assert(calls==std::max(0,(17-i)/2));
        assert(light[0]==mass*.5&&light[1]==mass*.25);
    }
}

int main(){
    uniform<5,float>();
    uniform<8,double>();
    edges(1,1);edges(13,3);edges(33,17);edges(71,53);
    deferred();
    railing();
    directions();
    std::puts("radiance phases, disjoint surfaces, lazy light, partial pages and parallel tiles passed");
}
