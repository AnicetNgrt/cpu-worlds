// Shared memory between the engine and the platform, on the VM that joins the picture.
// Proposed by platform, owned by engine. One folder per player: /dev/shm/cpuw/<player>/{camera,frame}
// Little endian, natural alignment, all atomics are lock-free.
#pragma once
#include <stdint.h>

#define CPUW_WIDTH 1920
#define CPUW_HEIGHT 1080
#define CPUW_SLOTS 4
#define CPUW_MOVERS 256
#define CPUW_PIXEL_BYTES (CPUW_WIDTH * CPUW_HEIGHT * 3 / 2) // I420, BT.709, limited range, Y then U then V, no padding

// Both sides take these from here. Raise a version when its layout changes, and both when CpuwAsk or CpuwAnswer do, which carry none
#define CPUW_CAMERA_MAGIC 0x43505557u // 'CPUW'
#define CPUW_FRAME_MAGIC 0x43505546u  // 'CPUF'
#define CPUW_CAMERA_VERSION 2u
#define CPUW_FRAME_VERSION 2u

enum { CPUW_PELAGOS, CPUW_AURELIA, CPUW_CINDER, CPUW_VESPER, CPUW_GLACIA, CPUW_PLANETS };

typedef struct {
  uint32_t id, kind;
  double pos[3];  // metres from the planet's centre
  float rot[4];   // x y z w
  float vel[3];   // metres per second
  uint32_t flags; // CPUW_NOT_SOLID ...
} CpuwMover;
enum { CPUW_NOT_SOLID = 1 }; // surface answers leave this mover out. Players are such movers, or they would bump into themselves

// Written by the platform. Read it with the sequence lock: odd means being written; read again if `lock` changed.
typedef struct {
  uint32_t magic, version; // CPUW_CAMERA_MAGIC, CPUW_CAMERA_VERSION
  uint32_t lock;           // atomic. Also a futex: woken on every new camera
  uint32_t planet;         // the planet that pos and movers are relative to
  uint64_t number;         // camera number, rises by at least 1
  uint64_t input_ns;       // CLOCK_MONOTONIC when the newest input in this camera arrived
  double time;             // game time in seconds, the same on every VM
  double pos[3];           // metres from the planet's centre
  double rot[4];           // x y z w. Camera looks along -Z, +Y is up, +X is right
  double fov_y;            // radians
  uint32_t world;          // version of the world
  uint32_t heatmap;        // 1: draw cost instead of the picture
  uint32_t min_vms, max_vms;
  uint32_t mover_count, pad;
  CpuwMover movers[CPUW_MOVERS];
} CpuwCamera;

typedef struct {
  uint64_t number;    // atomic. Picture number, 0 while the engine writes this slot
  uint64_t camera;    // CpuwCamera.number it was drawn from
  uint64_t input_ns;  // copied from the camera
  uint64_t done_ns;   // CLOCK_MONOTONIC when finished
  double time;        // copied from the camera
  float cpu_s[6];     // visible, refine, materials, light, air, final. Sum over all VMs
  uint32_t vms, pad;
  uint8_t pixels[CPUW_PIXEL_BYTES];
} CpuwSlot;

// Written by the engine. Picture n goes into slot n % CPUW_SLOTS. The engine draws the newest camera as soon as
// it can start, and never waits for the platform. The platform encodes every picture, in order.
typedef struct {
  uint32_t magic, version; // CPUW_FRAME_MAGIC, CPUW_FRAME_VERSION
  uint32_t width, height, slots, wake; // wake: atomic futex, +1 after each finished picture
  uint64_t newest;         // atomic. Number of the newest finished picture, set after its slot is complete
  CpuwSlot slot[CPUW_SLOTS];
} CpuwFrame;

// Nearest surface. SOCK_SEQPACKET at /dev/shm/cpuw/surface. Up to 64 questions per packet, answers in the same order.
// Water is a surface only from above. A question from under water gets the nearest solid, so that players can dive.
typedef struct { uint32_t planet, id; double time, pos[3]; } CpuwAsk;
typedef struct {
  uint32_t id;
  uint32_t kind;     // 0 unknown yet, 1 ground, 2 water, 3 built, 4 mover
  double distance;   // metres to the nearest surface, negative inside
  double normal[3];  // unit, away from that surface
  float velocity[3]; // metres per second of the surface at that spot, in the planet's frame. Of water: its current
  float bed;         // metres from the asked point straight down to the solid ground below water, 0 when there is no water
} CpuwAnswer;
