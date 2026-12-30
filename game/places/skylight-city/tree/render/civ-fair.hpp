#pragma once
// A fault in a place file (PERI_CIV_PLACE, PERI_CIV_EXTRA) costs only its own line and never the whole place. The file is looked through once before it is read: every line whose word is
// known here must have its right number of numbers, all of them finite and of a possible size. A file without a fault is then read as it always was, from its first byte. Of a file with faults
// a copy without the bad lines is read. Houses, ways, walls, lots, blocks and aged lines are counted by position in other files, so a bad one leaves a stand-in and its neighbours keep their numbers.
// The log says once per kind of fault what happened, how often and on which line first. Only a place without a readable `origin` or `axes` line cannot stand anywhere: that is said loudly, and it stays away.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
namespace fair {
struct Notes {
    std::map<std::string,std::pair<int,long>> all;
    void add(const std::string& what,long row){auto& q=all[what];if(!q.first++)q.second=row;}
    void say(const char* file)const{for(const auto& q:all)std::fprintf(stderr,"PERI_CIV: FAULT in %s, first on line %ld, %d times: %s\n",file,q.second.second,q.second.first,q.first.c_str());}
};
// For faults that only the reader itself can see: the first of each kind is said at once, the rest are not repeated.
inline void once(const std::string& kind,const std::string& what){static std::map<std::string,int> seen;if(!seen[kind]++)std::fprintf(stderr,"PERI_CIV: FAULT, %s; further ones of this kind are not named\n",what.c_str());}
inline void skipLine(std::FILE* f){for(int c;(c=std::fgetc(f))!=EOF&&c!='\n';);}
// how many numbers follow a word; -1: not known here, the reader decides
inline int count(const std::string& k,bool place){
    static const std::map<std::string,int> inPlace{{"origin",4},{"axes",9},{"house",12},{"way",8},{"wall",10},{"form",5},{"cut",8}};
    static const std::map<std::string,int> inExtra{{"hollow",12},{"piece",6},{"arch",10},{"quay",10},{"clear",1},{"front",10},{"climb",8},{"solid",11},{"thing",6},{"boat",11},{"beached",8},{"boards",5},{"slip",9},{"plot",10},{"gang",3},
        {"light",8},{"yard",8},{"surface",2},{"square",12},{"floor",12},{"slab",12},{"paving",3},{"shorewall",5},{"aged",2},{"old",9},{"wet",7},{"great",4},{"lot",6},{"lamp",7},{"plan",9},{"block",11},{"bare",11},{"kerb",3}};
    const auto& m=place?inPlace:inExtra;const auto q=m.find(k);return q==m.end()?-1:q->second;
}
// how many more numbers the first ones ask for; -1: impossible
inline long more(const std::string& k,const std::vector<double>& v){
    const auto whole=[](double n,double lo,double hi){return n>=lo&&n<=hi;};
    if(k=="yard")return whole(v[7],0,8)?4*long(v[7]):-1;
    if(k=="boards")return whole(v[4],0,4096)?4*long(v[4]):-1;
    if(k=="square")return whole(v[11],0,200)?6*long(v[11]):-1;
    if(k=="floor"){if(!whole(v[11],0,200))return -1;const size_t at=size_t(12+6*long(v[11])+1);if(v.size()<=at||!whole(v[at],3,16))return -1;return 6*long(v[11])+2+2*long(v[at]);}
    return 0;
}
inline bool possible(const std::string& k,const std::vector<double>& v){
    if(k=="lot")return true;                                         // NaN there means: no ground known
    if(k=="house")return true;                                       // the reader looks at the sizes of a house itself and keeps count
    for(double q:v)if(!std::isfinite(q))return false;
    if(k=="axes")for(int i=0;i<3;++i)if(std::abs(std::sqrt(v[3*i]*v[3*i]+v[3*i+1]*v[3*i+1]+v[3*i+2]*v[3*i+2])-1)>.01)return false;
    if(k=="hollow")return v[5]>0&&v[6]>0&&v[7]>0&&v[9]>=0&&!(v[8]>.5&&v[6]<v[5]/2);
    if(k=="arch")return v[3]>v[2]&&v[4]>v[6]&&v[5]>0&&v[6]>0&&v[7]>0;
    if(k=="light")return v[7]>0&&v[5]>0;
    if(k=="yard")return v[3]>0&&v[4]>0;
    if(k=="square"||k=="floor"){const double least=k=="square"?1:0;if(!(v[5]>least&&v[6]>least&&v[7]>=0&&v[7]<=4&&v[8]>=0&&v[8]<=2))return false;for(long i=0;i<long(v[11]);++i)if(!(v[size_t(12+6*i)]>=0))return false;}
    if(k=="slab")return v[9]>0&&v[7]>=0&&v[8]>=0&&(v[4]-v[1])*v[10]+(v[6]-v[3])*v[11]>0;
    if(k=="paving")return v[1]>=0&&v[1]<=4&&v[2]>=0&&v[2]<=1;
    return true;
}
// Returns the file to read: `f` itself from its start, or a copy without the bad lines (then `f` is closed). `known` says whether a form of that name exists. `lost`: origin or axes cannot be read. `quiet`: a second reader of the same file, the faults have been named already.
inline std::FILE* open(std::FILE* f,const char* name,bool place,const std::function<bool(const char*)>& known,bool* lost=nullptr,bool quiet=false){
    std::string text;{char part[65536];size_t n;while((n=std::fread(part,1,sizeof part,f))>0)text.append(part,n);}
    std::string good;good.reserve(text.size()+64);Notes notes;long row=0;int origins=0,axes=0;bool boat=true;
    for(size_t at=0;at<text.size();){
        size_t end=text.find('\n',at);if(end==std::string::npos)end=text.size();const std::string line=text.substr(at,end-at);at=end+1;++row;
        const char* p=line.c_str();const auto word=[&]{p+=std::strspn(p," \t\r\f\v");const size_t n=std::strcspn(p," \t\r\f\v");std::string w(p,n);p+=n;return w;};
        const std::string k=word();if(k.empty())continue;
        const int n=count(k,place);if(n<0||k.size()>31){if(k.size()>31||k[0]=='\0'){notes.add("an unknown word, line left out",row);continue;}good+=line;good+='\n';continue;}
        std::string who,bad;if(k=="form"||k=="piece"||k=="great"){who=word();if(who.empty()||who.size()>31)bad="without a name";}
        std::vector<double> v;bool number=true;for(;;){const std::string w=word();if(w.empty())break;char* e=nullptr;const double q=std::strtod(w.c_str(),&e);if(!e||*e){number=false;break;}v.push_back(q);}
        const long rest=bad.empty()&&number&&v.size()>=size_t(n)?more(k,v):0;
        if(bad.empty()&&(!number||v.size()<size_t(n)||rest<0||v.size()!=size_t(n+rest)))bad="that cannot be read";
        if(bad.empty()&&!possible(k,v))bad="with an impossible number";
        if(bad.empty()&&k=="form"&&!known(who.c_str()))bad="of an unknown name, "+who;
        if(k=="gang"&&!boat&&bad.empty())bad="of a boat that was left out";
        if(k=="boat")boat=bad.empty();
        if(bad.empty()){origins+=k=="origin";axes+=k=="axes";good+=line;good+='\n';continue;}
        std::string instead;
        if(place)instead=k=="house"?"gone 0":k=="way"?"gone 1":k=="wall"?"gone 2":"";
        else instead=k=="lot"?"lot -1 nan nan nan nan 0":k=="aged"?"aged 0 0":k=="block"?"block 0 0 -50 -50 -49.99 -49.99 1 0 .01 .01 1":"";
        if(!instead.empty())good+=instead+'\n';
        notes.add("a `"+k+"` line "+bad+", left out",row);}
    if(lost)*lost=place&&(!origins||!axes);
    if(!quiet)notes.say(name);
    if(place&&(!origins||!axes))std::fprintf(stderr,"PERI_CIV: *** THE WHOLE PLACE IS MISSING *** %s has no readable `%s` line, so nobody knows where it stands\n",name,!origins?"origin":"axes");
    if(notes.all.empty()){std::rewind(f);return f;}
    std::FILE* copy=fmemopen(nullptr,good.size()+1,"w+");if(!copy||std::fwrite(good.data(),1,good.size(),copy)!=good.size()){if(copy)std::fclose(copy);std::rewind(f);return f;}
    std::fflush(copy);std::rewind(copy);std::fclose(f);return copy;
}
}
