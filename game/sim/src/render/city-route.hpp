#pragma once
#include "city-fabric.hpp"

namespace peri::metropolis::plan {
inline const Routes& routes(int id){return fabric(id).network;}
}
