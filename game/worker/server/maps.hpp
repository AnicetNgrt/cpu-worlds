#pragma once
// A renderer without one of its maps would draw an older world, and nobody would notice. So every program that draws looks
// for all of them before anything else, even before the scene's static objects, which already read maps. game/build.py writes
// maps.inc from game/data.json and game/settings/worker.json: mapFiles, the name and size of each file that this version
// needs, and mapSettings, the settings that lead to them.
#include "maps.inc"
#include <sys/stat.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

__attribute__((constructor(101))) static void needMaps() {
    int missing = 0;
    const auto lacks = [&](const char* what, const char* name) { if (++missing <= 20) fprintf(stderr, "MAP MISSING %s %s\n", what, name); };
    std::string root;
    for (const char* name : mapSettings) {
        const char* value = getenv(name);
        if (!value || !*value) { lacks("setting", name); continue; }
        for (const char* at = value; *at;) { // files, one after another with ':' between them. '@' begins what a file is for
            const size_t whole = strcspn(at, ":"), length = strcspn(at, ":@");
            const std::string path(at, length);
            struct stat s;
            if (length && stat(path.c_str(), &s)) lacks(name, path.c_str());
            const size_t folder = path.find("/maps/");
            if (folder != std::string::npos) { // a trial may use its own map, but whoever compares pictures must know
                bool ours = false; // the map itself, or a folder with maps in it
                const std::string own = path.substr(folder + 1);
                for (const auto& f : mapFiles) ours = ours || (!strncmp(f.name, own.c_str(), own.size()) && (!f.name[own.size()] || f.name[own.size()] == '/' || own.back() == '/'));
                if (!ours) fprintf(stderr, "MAP OF ANOTHER VERSION %s %s\n", name, path.c_str());
            }
            if (root.empty() && folder != std::string::npos) root = path.substr(0, folder + 1);
            at += whole + (at[whole] == ':');
        }
    }
    for (const auto& f : mapFiles) {
        struct stat s;
        if (stat((root + f.name).c_str(), &s)) lacks("file", f.name);
        else if (s.st_size != f.size) lacks("another size", f.name);
    }
    if (!missing) return;
    fprintf(stderr, "%d maps are missing or not those of this version, so it does not start\n", missing);
    _exit(1);
}
