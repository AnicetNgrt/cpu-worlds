# From strips to one video stream

Every picture is drawn in strips by several workers. A worker packs its strip without loss (`strip.hpp`, 0.9 to 1.9 MB per whole picture at 1080p),
the gateway hands it to the joiner (`server/join.mjs`), and the joiner (`join.cpp`, a program of its own on the gateway's machine) puts the strips
together and codes one H.264 stream per player (`video.hpp`). A picture is coded when its last strip is there and leaves at once. There is no frame rate.

    g++ -std=c++20 -O2 -march=x86-64-v4 game/stream/join.cpp -o join -lx264 -pthread

The lights of a picture (for lens glare) travel beside the video, in front of its NAL units.
