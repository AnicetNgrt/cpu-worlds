#pragma once
// WHICH PLACE IS BEING LOADED. The makers, the forms and the lava light of our places need files of the place: its measured ground, the map of the lava's light, its EXTRA file.
// A picture program has one place and names them in the environment (PERI_ROCK_RECORD, PERI_ROCK_GLOW, PERI_CIV_EXTRA). The game has several in one process: it calls enter() before it loads
// one, and everything kept in memory is kept under the name of its ground file, so no place ever stands on the ground of another.
#include <cstdlib>
#include <mutex>
#include <string>
namespace civ::rock {
struct SiteFiles {std::string ground,glow,extra;bool live=false;};      // live: named by the game; a missing file is then reported and does without, instead of ending the program
namespace site_ {inline std::mutex lock;inline SiteFiles& now(){static SiteFiles q=[]{const auto e=[](const char* n){const char* v=std::getenv(n);return std::string(v?v:"");};return SiteFiles{e("PERI_ROCK_RECORD"),e("PERI_ROCK_GLOW"),e("PERI_CIV_EXTRA"),false};}();return q;}}      // read at the first use, never while the program is still being set up
inline SiteFiles site(){std::lock_guard<std::mutex> hold(site_::lock);return site_::now();}
inline void enter(SiteFiles f){f.live=true;std::lock_guard<std::mutex> hold(site_::lock);site_::now()=std::move(f);}
inline std::string siteKey(unsigned seed){return site().ground+"|"+std::to_string(seed);}
}
