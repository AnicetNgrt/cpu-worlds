#pragma once
#include "ephemeris.hpp"
#include <cstdlib>

namespace peri::meter {
inline int stock(){
    static constexpr int selected=7;
    return selected;
}
inline bool linear(){
    return stock()==7&&ephemeris::enabled();
}
}
