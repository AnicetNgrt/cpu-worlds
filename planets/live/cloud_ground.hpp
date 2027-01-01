#pragma once
namespace cw::live {
struct Surface {
    float height,temperature,rain,evaporation,cover; // m above sea, C at sea level, mm/year, mm/year, fraction
};
static_assert(sizeof(Surface)==20);
}
