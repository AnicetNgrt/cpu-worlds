// The Rattle core cannot be linked into an FTLC program. Its eight functions may all decline a picture, and then the scene
// draws that part with its own C++. So they decline here.
#include <cstddef>
#include <cstdint>
extern "C" {
int peri_rt_assets(const char* const*, const size_t*, size_t) { return 1; }
void* peri_rt_create() { static int one; return &one; }
void peri_rt_drop(void*) {}
int peri_rt_draw(void*, const uint8_t* camera, int, int, int, int, uint8_t*, int) { return camera[0] == 64 && !camera[1]; } // the 64 wide one is peri_warm_sky's trial
int peri_rt_weather(void*, const void*) { return 1; }
int peri_rt_packets(const float*, float, int, int, int, int, int, float*) { return 0; }
int peri_rt_film(const float*, const uint32_t*, const float*, uint8_t*, int) { return 0; }
int peri_rt_j420(const uint8_t*, int, uint8_t*, int, uint8_t*, int, uint8_t*, int, int, int) { return 0; }
// The player's crash report. FTLC cannot walk the stack and does not mark where the program begins and ends, so it says the signal and the address only.
int backtrace(void**, int) { return 0; }
char __executable_start, etext;
}
