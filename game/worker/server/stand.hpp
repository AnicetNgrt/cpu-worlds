// The dealer can give a slow tile to another VM, but a thread that never
// finishes would keep its own VM from switching pictures. The worker service
// restarts it. Report from the polling thread, without signalling the crew.
#pragma once
#include <cstdio>
#include <cstdlib>

namespace stand {
static void watch(double longest) {
    static thread_local bool reported = false;
    if (longest < 20) { reported = false; return; }
    if (!reported) {
        reported = true;
        std::fprintf(stderr, "A tile or frame change has taken %.0f s\n", longest);
    }
    if (longest < 60) return;
    std::fprintf(stderr, "No progress on the oldest job after %.0f s, restarting the worker\n", longest);
    std::_Exit(3);
}
}
