#include "air-stream.hpp"
namespace storm {
struct Circulation {
    static constexpr unsigned channel=3;
    Air ocean,volcanic,ice;
    Circulation(const Mesh& mesh,unsigned seed):ocean(mesh,0,seed),volcanic(mesh,3,seed),ice(mesh,4,seed){}
    void advance(unsigned previous){ocean.advance(previous);volcanic.advance(previous);ice.advance(previous);}
    void pack(uint32_t* dst){ocean.pack(dst);volcanic.pack(dst+2*plane);ice.pack(dst+4*plane);}
    void budget(unsigned i)const{ocean.budget(i);volcanic.budget(i);ice.budget(i);}
    bool read(std::FILE* file){return ocean.read(file)&&volcanic.read(file)&&ice.read(file);}
    bool write(std::FILE* file)const{return ocean.write(file)&&volcanic.write(file)&&ice.write(file);}
};
}
int main(int argc,char** argv){return storm::mainModel<storm::Circulation>(argc,argv);}
