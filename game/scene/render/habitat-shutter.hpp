#pragma once
#include <cstdlib>

namespace peri::yard {
// A deck at an 837 m radius advances 1.46 m per tick at 60 Hz. At
// five days a float world clock already loses alternate ticks. Read
// the shared camera residue for the same pose on both stellar charts,
// rotating or moving geometry, light fixtures and actor interpolation.
// Camera::preciseTime also handles old captures and a full pilot list.
inline double shutter(const Camera& c){
    static const bool fine=[](){
        const char* p="1";
        return !p||(p[0]=='1'&&!p[1]);
    }();
    return fine?c.preciseTime():double(c.time);
}
}
