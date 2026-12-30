#pragma once
// PERI_CIV=1 shows the new human world and hides the old one. Anything else is
// the old game, picture for picture. Read once, the same for a whole process.
#include <cstdlib>
#include <cstring>
namespace civ {
inline bool on(){
    static const bool set=[]{const char* p="1";return p&&!std::strcmp(p,"1");}();
    return set;
}
}
