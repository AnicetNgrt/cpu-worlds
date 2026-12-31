// The list of towns (PERI_CIV_PLACES) as the picture and the server read it: one line `place name folder` for each town, and settings.txt in its folder.
#pragma once
#include <cstdio>
#include <fstream>
#include <map>
#include <string>
namespace peri::civ {
using Settings=std::map<std::string,std::string>;
inline std::string folderOf(const std::string& file){return file.find('/')==std::string::npos?".":file.substr(0,file.rfind('/'));}
inline bool placeLine(const std::string& line,const std::string& base,std::string& name,std::string& folder){
    char a[128]="",b[512]="";if(std::sscanf(line.c_str(),"place %127s %511s",a,b)!=2)return false;name=a;folder=base+"/"+b;return true;
}
// @/ at the start of a path is the town's own folder.
inline bool settingsOf(const std::string& folder,Settings& set){
    std::ifstream s(folder+"/settings.txt");if(!s)return false;
    std::string word;while(std::getline(s,word)){
        while(!word.empty()&&(word.back()=='\r'||word.back()==' '))word.pop_back();
        const size_t e=word.find('=');if(word.empty()||word[0]=='#'||e==std::string::npos)continue;
        std::string v=word.substr(e+1);for(size_t at=0;(at=v.find("@/",at))!=std::string::npos;at+=folder.size()+1)v.replace(at,1,folder);
        set[word.substr(0,e)]=v;
    }
    return true;
}
}
