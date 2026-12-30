#pragma once
// The search in the rock of crag.hpp: Crag::trace() and Crag::blocks(). A ray goes through the squares of a height map, and the surface is asked
// at a few places in each. One answer needs up to nine lattices of hashed corners, and 32 numbers of the maps. So the places of several squares
// wait until there are 16, and the surface is asked for all of them at once. Points are f32, in metres from the rock's middle; places along the ray f64.
// Whether a place lies in the rock decides a whole pixel, so wherever the 16 lanes are not sure, and for everything that a picture shows,
// one place is worked out in f64 by the very steps of base(), and every bit of the picture stays the same.
// The same program in Blood: ports/blood/by-hand/crag.blood. Included at the end of crag.hpp.
#include <immintrin.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#if defined(__clang__)
#pragma clang attribute push(__attribute__((target("avx512f,avx512bw,avx512dq,avx512vl"))),apply_to=function)
#else
#pragma GCC push_options
#pragma GCC target("avx512f,avx512bw,avx512dq,avx512vl")
#endif
namespace civ::rock::wide {
#define LANE static inline __attribute__((always_inline))
#define APART __attribute__((noinline)) static
#define LANES(name,type,n) typedef type name __attribute__((vector_size(n*sizeof(type))));
LANES(f32x4,float,4) LANES(f32x8,float,8) LANES(f32x16,float,16) LANES(f64x4,double,4) LANES(f64x8,double,8) LANES(u32x4,uint32_t,4) LANES(u32x8,uint32_t,8) LANES(u32x16,uint32_t,16) LANES(M16,int32_t,16)
#undef LANES
#define LOAD(t,c) LANE t load_##c(uint64_t p){t x;std::memcpy(&x,reinterpret_cast<const void*>(p),sizeof x);return x;}
LOAD(float,f32) LOAD(double,f64) LOAD(uint32_t,u32) LOAD(uint64_t,u64) LOAD(f32x4,f32x4) LOAD(f32x8,f32x8)
#undef LOAD
LANE f32x16 splat_f32x16(float x){return (f32x16)_mm512_set1_ps(x);}
LANE f64x4 splat_f64x4(double x){return (f64x4)_mm256_set1_pd(x);} LANE f64x8 splat_f64x8(double x){return (f64x8)_mm512_set1_pd(x);}
LANE u32x8 splat_u32x8(uint32_t x){return (u32x8)_mm256_set1_epi32(int(x));} LANE u32x16 splat_u32x16(uint32_t x){return (u32x16)_mm512_set1_epi32(int(x));}
#define JOIN(small,big,...) LANE big join_##small##_##big(small a,small b){return __builtin_shufflevector(a,b,__VA_ARGS__);}
JOIN(f32x4,f32x8,0,1,2,3,4,5,6,7) JOIN(u32x4,u32x8,0,1,2,3,4,5,6,7) JOIN(f64x4,f64x8,0,1,2,3,4,5,6,7) JOIN(f32x8,f32x16,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15)
#undef JOIN
LANE f64x4 low_f64x8_f64x4(f64x8 a){return __builtin_shufflevector(a,a,0,1,2,3);} LANE f64x4 high_f64x8_f64x4(f64x8 a){return __builtin_shufflevector(a,a,4,5,6,7);}
LANE f64x4 wide_f32x4_f64x4(f32x4 a){return (f64x4)_mm256_cvtps_pd((__m128)a);} LANE f64x8 wide_f32x8_f64x8(f32x8 a){return (f64x8)_mm512_cvtps_pd((__m256)a);} LANE f32x8 narrow_f64x8_f32x8(f64x8 a){return (f32x8)_mm512_cvtpd_ps((__m512d)a);}
LANE f64x8 count_u32x8_f64x8(u32x8 a){return (f64x8)_mm512_cvtepu32_pd((__m256i)a);} LANE f32x16 count_u32x16_f32x16(u32x16 a){return (f32x16)_mm512_cvtepu32_ps((__m512i)a);}
LANE u32x16 cut_f32x16_u32x16(f32x16 a){return (u32x16)_mm512_cvttps_epi32((__m512)a);} LANE u32x4 cut_f64x4_u32x4(f64x4 a){return (u32x4)_mm256_cvttpd_epi32((__m256d)a);}
LANE f32x16 floor_f32x16(f32x16 a){return (f32x16)_mm512_roundscale_ps((__m512)a,9);} LANE f64x4 floor_f64x4(f64x4 a){return (f64x4)_mm256_floor_pd((__m256d)a);}
LANE f32x16 sqrt_f32x16(f32x16 a){return (f32x16)_mm512_sqrt_ps((__m512)a);} LANE f32x16 fabs_f32x16(f32x16 a){return (f32x16)_mm512_abs_ps((__m512)a);}
LANE f32x16 fma_f32x16(f32x16 a,f32x16 b,f32x16 c){return (f32x16)_mm512_fmadd_ps((__m512)a,(__m512)b,(__m512)c);} LANE f32x16 same_u32x16_f32x16(u32x16 a){return (f32x16)a;}
LANE uint32_t bits_f32x16(M16 m){return uint32_t(_mm512_movepi32_mask((__m512i)m));} LANE f32x16 select_f32x16(M16 m,f32x16 a,f32x16 b){return (f32x16)_mm512_mask_blend_ps(_mm512_movepi32_mask((__m512i)m),(__m512)b,(__m512)a);}
template<class M> LANE f64x4 select_f64x4(M m,f64x4 a,f64x4 b){return (f64x4)_mm256_blendv_pd((__m256d)b,(__m256d)a,(__m256d)m);}
LANE f32x16 gather_f32x16(uint64_t p,u32x16 i){return (f32x16)_mm512_i32gather_ps((__m512i)i,reinterpret_cast<const void*>(p),4);}
template<class T> LANE uint64_t first(const std::vector<T>& v){return reinterpret_cast<uint64_t>(v.data());}
static_assert(sizeof(Crag::Hole)==120&&sizeof(Crag::Loose)==12&&sizeof(Crag::Range)==8&&sizeof(Crag::Lie)==32,"read below number by number");

struct Rock { uint64_t h; uint64_t loose; uint64_t jut; float last; float jut0; float inv; uint32_t seed; float dipx; float dipz; uint64_t lie; };
struct Four { f32x16 a; f32x16 b; f32x16 c; f32x16 d; };
struct Ray { double ox; double oy; double oz; double dx; double dy; double dz; };
struct Slope { double y; double x; double z; };
struct Bent { f64x4 a; f64x4 b; };
struct Boxes { const std::vector<Crag::Range>* level; double cell; double half; uint64_t holes; uint64_t end; };
struct Way { double t; uint64_t wall; double side; };
struct Part { double a; double b; };
struct End { double t; double px; double to; bool hit; bool open; };

LANE f32x16 f(float x);
LANE u32x16 u(uint32_t x);
LANE f32x16 min(f32x16 a, f32x16 b);
LANE f32x16 max(f32x16 a, f32x16 b);
LANE f32x16 clamp(f32x16 x, float low, float high);
LANE f32x16 mix(f32x16 from, f32x16 to, f32x16 part);
LANE uint32_t bits(M16 m);
LANE u32x16 scramble(u32x16 x);
LANE uint32_t scramble1(uint32_t x);
LANE double chance(uint32_t i, uint32_t j, uint32_t k, uint32_t seed);
LANE f32x16 unit(u32x16 x);
LANE f32x16 lattice(u32x16 i, u32x16 j, u32x16 k, f32x16 x, f32x16 y, f32x16 z, uint32_t seed);
LANE f32x16 soft(f32x16 t);
LANE f32x16 noise(f32x16 x, f32x16 y, f32x16 z, uint32_t seed);
LANE Four four(uint64_t table, u32x16 at);
LANE f32x4 row(uint64_t table, uint32_t at);
LANE f32x16 front(f32x16 a, f32x16 b);
LANE f32x16 back(f32x16 a, f32x16 b);
LANE f32x16 grid(Rock r, f32x16 x, f32x16 z);
LANE f32x16 ledged(Rock r, f32x16 x, f32x16 y, f32x16 z, float size, uint32_t k);
LANE f32x16 joint(f32x16 x);
LANE f32x16 cracked(Rock r, f32x16 x, f32x16 y, f32x16 z);
APART f32x16 base(Rock r, f32x16 x, f32x16 y, f32x16 z);
APART f32x16 rough(Rock r, f32x16 x, f32x16 y, f32x16 z, f32x16 px, f32x16 over, bool sign);
LANE f32x16 gap(Rock r, f32x16 x, f32x16 y, f32x16 z, f32x16 px, bool sign);
LANE f32x16 along(Rock r, Ray q, f64x8 t, f64x8 s, f32x16 px, bool sign);
LANE f32x16 place(double o, double d, f64x8 t, f64x8 s);
LANE u32x8 scramble8(u32x8 x);
LANE f64x8 corners(u32x4 at, uint32_t seed);
LANE double cube(u32x4 at, f64x4 t, uint32_t seed);
LANE double noise1(double x, double y, double z, uint32_t seed);
LANE double ledged1(const Crag& c, double x, double y, double z, double size, uint32_t k);
LANE double cracked1(const Crag& c, double x, double y, double z);
LANE Bent bend(double t);
LANE double added(f64x4 v);
LANE f64x4 along4(f64x8 p, f64x8 q, f64x4 by);
LANE Slope grid1(const Crag& c, double x, double z);
LANE f64x4 beside(uint64_t q, double u);
APART double base1(const Crag& c, double x, double y, double z);
APART double rough1(const Crag& c, double x, double y, double z, double px);
LANE double over1(const Crag& c, Ray q, double t, double px);
LANE float unsure();
APART double refine(const Crag& c, Ray q, double from, double to, double px, uint32_t steps);
LANE double tilted(double x);
LANE double inverse(double x);
LANE double least(double a, double b);
LANE double most(double a, double b);
LANE double dot3(uint64_t p, double x, double y, double z);
LANE bool open(Boxes b, double x, double y, double z);
APART Way leave(Boxes b, Ray q, double from);
LANE Part inside(Boxes b, Ray q, uint32_t i, uint32_t j, double from, double far);
APART End enter(const Crag& c, Rock r, Boxes b, Ray q, double from, double far, double pixel, bool above, bool seen, double after);
LANE Rock rock(const Crag& c);
LANE Boxes boxes(const Crag& c);
LANE Ray ray(const P& eye, const P& dir);
LANE bool deep(const Crag& c, Rock r, Boxes b, Ray q, double t, double px);
APART bool blocks(const Crag& c, const P& eye, const P& dir, double from, double far, double pixel);
APART bool trace(const Crag& c, const P& eye, const P& dir, double from, double far, double pixel, Crag::Hit& hit, bool place);
LANE double hold(double x, double low, double high);
LANE double facing(uint64_t axis, double side);
APART void fill(const Crag& c, Rock r, Boxes b, Ray q, double t, double px, uint64_t wall, double side, Crag::Hit& hit, bool place);


LANE f32x16 f(float x) {
    return splat_f32x16(x);
}

LANE u32x16 u(uint32_t x) {
    return splat_u32x16(x);
}

LANE f32x16 min(f32x16 a, f32x16 b) {
    return select_f32x16(a < b, a, b);
}

LANE f32x16 max(f32x16 a, f32x16 b) {
    return select_f32x16(a > b, a, b);
}

LANE f32x16 clamp(f32x16 x, float low, float high) {
    return min(max(x, f(low)), f(high));
}

LANE f32x16 mix(f32x16 from, f32x16 to, f32x16 part) {
    return fma_f32x16(to - from, part, from);
}

LANE uint32_t bits(M16 m) {
    return bits_f32x16(m);
}

LANE u32x16 scramble(u32x16 x) {
    auto a = (x ^ (x >> u(16u))) * u(0x7feb352du);
    auto b = (a ^ (a >> u(15u))) * u(0x846ca68bu);
    return b ^ (b >> u(16u));
}

LANE uint32_t scramble1(uint32_t x) {
    auto a = (x ^ (x >> 16u)) * 0x7feb352du;
    auto b = (a ^ (a >> 15u)) * 0x846ca68bu;
    return b ^ (b >> 16u);
}

LANE double chance(uint32_t i, uint32_t j, uint32_t k, uint32_t seed) {
    return double(scramble1((i * 0x9e3779b1u) ^ scramble1((j * 0x85ebca6bu) ^ scramble1((k * 0xc2b2ae35u) ^ seed)))) / 4294967296.0;
}

LANE f32x16 unit(u32x16 x) {
    return count_u32x16_f32x16(x) * f(0.00000000023283064365386963);
}

// Between the eight hashed corners of a cube.
LANE f32x16 lattice(u32x16 i, u32x16 j, u32x16 k, f32x16 x, f32x16 y, f32x16 z, uint32_t seed) {
    auto i0 = i * u(0x9e3779b1u);
    auto j0 = j * u(0x85ebca6bu);
    auto k0 = k * u(0xc2b2ae35u);
    auto i1 = i0 + u(0x9e3779b1u);
    auto j1 = j0 + u(0x85ebca6bu);
    auto low = scramble(k0 ^ u(seed));
    auto high = scramble((k0 + u(0xc2b2ae35u)) ^ u(seed));
    auto a = scramble(j0 ^ low);
    auto b = scramble(j1 ^ low);
    auto c = scramble(j0 ^ high);
    auto d = scramble(j1 ^ high);
    auto e = mix(unit(scramble(i0 ^ a)), unit(scramble(i1 ^ a)), x);
    auto g = mix(unit(scramble(i0 ^ b)), unit(scramble(i1 ^ b)), x);
    auto h = mix(unit(scramble(i0 ^ c)), unit(scramble(i1 ^ c)), x);
    auto l = mix(unit(scramble(i0 ^ d)), unit(scramble(i1 ^ d)), x);
    return mix(mix(e, g, y), mix(h, l, y), z);
}

LANE f32x16 soft(f32x16 t) {
    return t * t * t * (t * (t * f(6.0) - f(15.0)) + f(10.0));
}

LANE f32x16 noise(f32x16 x, f32x16 y, f32x16 z, uint32_t seed) {
    auto a = floor_f32x16(x);
    auto b = floor_f32x16(y);
    auto c = floor_f32x16(z);
    return lattice(cut_f32x16_u32x16(a), cut_f32x16_u32x16(b), cut_f32x16_u32x16(c), soft(x - a), soft(y - b), soft(z - c), seed);
}

// Four numbers in a row for each lane.
LANE Four four(uint64_t table, u32x16 at) {
    auto o = (at);
    auto p = join_f32x8_f32x16(join_f32x4_f32x8(row(table, o[0]), row(table, o[1])), join_f32x4_f32x8(row(table, o[2]), row(table, o[3])));
    auto q = join_f32x8_f32x16(join_f32x4_f32x8(row(table, o[4]), row(table, o[5])), join_f32x4_f32x8(row(table, o[6]), row(table, o[7])));
    auto r = join_f32x8_f32x16(join_f32x4_f32x8(row(table, o[8]), row(table, o[9])), join_f32x4_f32x8(row(table, o[10]), row(table, o[11])));
    auto s = join_f32x8_f32x16(join_f32x4_f32x8(row(table, o[12]), row(table, o[13])), join_f32x4_f32x8(row(table, o[14]), row(table, o[15])));
    auto ab = __builtin_shufflevector(p, q, 0, 4, 8, 12, 16, 20, 24, 28, 1, 5, 9, 13, 17, 21, 25, 29);
    auto cd = __builtin_shufflevector(p, q, 2, 6, 10, 14, 18, 22, 26, 30, 3, 7, 11, 15, 19, 23, 27, 31);
    auto ef = __builtin_shufflevector(r, s, 0, 4, 8, 12, 16, 20, 24, 28, 1, 5, 9, 13, 17, 21, 25, 29);
    auto gh = __builtin_shufflevector(r, s, 2, 6, 10, 14, 18, 22, 26, 30, 3, 7, 11, 15, 19, 23, 27, 31);
    return Four{.a = front(ab, ef), .b = back(ab, ef), .c = front(cd, gh), .d = back(cd, gh)};
}

LANE f32x4 row(uint64_t table, uint32_t at) {
    return load_f32x4(table + uint64_t(at) * 4ull);
}

LANE f32x16 front(f32x16 a, f32x16 b) {
    return __builtin_shufflevector(a, b, 0, 1, 2, 3, 4, 5, 6, 7, 16, 17, 18, 19, 20, 21, 22, 23);
}

LANE f32x16 back(f32x16 a, f32x16 b) {
    return __builtin_shufflevector(a, b, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 26, 27, 28, 29, 30, 31);
}

// The height map, smooth through its points (Catmull-Rom).
LANE f32x16 grid(Rock r, f32x16 x, f32x16 z) {
    auto a = clamp(fma_f32x16(x, f(r.inv), f(512.0)), 1.0, 1021.999);
    auto b = clamp(fma_f32x16(z, f(r.inv), f(512.0)), 1.0, 1021.999);
    auto i = floor_f32x16(a);
    auto j = floor_f32x16(b);
    auto s = a - i;
    auto t = b - j;
    auto at = cut_f32x16_u32x16(j) * u(1024u) + cut_f32x16_u32x16(i) - u(1025u);
    auto half = f(0.5);
    auto two = f(2.0);
    auto one = f(1.0);
    auto w0 = ((two - s) * s - one) * s * half;
    auto w1 = ((f(3.0) * s - f(5.0)) * s * s + two) * half;
    auto w2 = ((f(4.0) - f(3.0) * s) * s + one) * s * half;
    auto w3 = (s - one) * s * s * half;
    auto v0 = ((two - t) * t - one) * t * half;
    auto v1 = ((f(3.0) * t - f(5.0)) * t * t + two) * half;
    auto v2 = ((f(4.0) - f(3.0) * t) * t + one) * t * half;
    auto v3 = (t - one) * t * t * half;
    auto p = four(r.h, at);
    auto y = (p.a * w0 + p.b * w1 + p.c * w2 + p.d * w3) * v0;
    p = four(r.h, at + u(1024u));
    y = y + (p.a * w0 + p.b * w1 + p.c * w2 + p.d * w3) * v1;
    p = four(r.h, at + u(2048u));
    y = y + (p.a * w0 + p.b * w1 + p.c * w2 + p.d * w3) * v2;
    p = four(r.h, at + u(3072u));
    return y + (p.a * w0 + p.b * w1 + p.c * w2 + p.d * w3) * v3;
}

// Blocks between three sets of joints, each a little out or back. The step from one to the next runs over a fifteenth of a block.
LANE f32x16 ledged(Rock r, f32x16 x, f32x16 y, f32x16 z, float size, uint32_t k) {
    auto lie = r.lie + uint64_t((k - 7u)) * 32ull;
    auto ca = f(float(load_f64(lie)));
    auto sa = f(float(load_f64(lie + 8ull)));
    auto cb = f(float(load_f64(lie + 16ull)));
    auto sb = f(float(load_f64(lie + 24ull)));
    auto i3 = f(1.0 / (3.0 * size));
    auto w = (noise(x * i3, y * i3 + f(float(k)), z * i3, r.seed) - f(0.5)) * f(0.7);
    auto a = (x * ca + z * sa + f(0.45) * y) * f(1.0 / size) + w;
    auto b = (x * cb + z * sb - f(0.65) * y) * f(1.0 / (1.35 * size)) - w;
    auto c = (y + f(0.5) * (x * sa - z * ca)) * f(1.0 / (0.8 * size)) + w;
    auto i = floor_f32x16(a);
    auto j = floor_f32x16(b);
    auto l = floor_f32x16(c);
    return lattice(cut_f32x16_u32x16(i), cut_f32x16_u32x16(j) + u(k * 31u), cut_f32x16_u32x16(l), joint(a - i), joint(b - j), joint(c - l), r.seed) - f(0.5);
}

LANE f32x16 joint(f32x16 x) {
    auto t = clamp((x - f(0.93)) * f(14.285714), 0.0, 1.0);
    return t * t * (f(3.0) - f(2.0) * t);
}

LANE f32x16 cracked(Rock r, f32x16 x, f32x16 y, f32x16 z) {
    auto half = f(0.5);
    auto a = f(9.0) * (noise(x * f(0.032258064), y * f(0.037037037) + f(7.0), z * f(0.032258064), r.seed) - half);
    auto b = f(9.0) * (noise(x * f(0.034482758) + f(5.0), y * f(0.030303031), z * f(0.034482758), r.seed) - half);
    auto some = noise(x * f(0.041666668), y * f(0.052631579), z * f(0.041666668), r.seed);
    auto p = x + a;
    auto q = y + f(0.6) * b;
    auto s = z + b;
    auto out = f(3.6) * ledged(r, p, q, s, 23.0, 7u);
    if (bits(some > f(0.35)) != 0u) {
        out = out + f(2.2) * clamp((some - f(0.35)) * f(4.0), 0.0, 1.0) * ledged(r, p, q, s, 9.0, 8u);
    }
    if (bits(some > f(0.52)) != 0u) {
        out = out + clamp((some - f(0.52)) * f(5.0), 0.0, 1.0) * ledged(r, p, q, s, 3.4, 9u);
    }
    return out;
}

// The height of the rock over x, z as it is seen from height y: its beds stand out or are worn back.
// Where that begins the height jumps, and a hair decides on which side of the jump a place lies: there the answer is no number.
APART f32x16 base(Rock r, f32x16 x, f32x16 y, f32x16 z) {
    if (r.loose == 0ull || bits(y >= f(3.0)) == 0u) {
        return grid(r, x, z);
    }
    auto a = clamp(fma_f32x16(x, f(r.inv), f(512.0)), 0.0, 1022.999);
    auto b = clamp(fma_f32x16(z, f(r.inv), f(512.0)), 0.0, 1022.999);
    auto i = floor_f32x16(a);
    auto j = floor_f32x16(b);
    auto s = a - i;
    auto t = b - j;
    // How much, wave, step of a point, and of the next one behind it.
    auto at = (cut_f32x16_u32x16(j) * u(1024u) + cut_f32x16_u32x16(i)) * u(3u);
    auto p = four(r.loose, at);
    auto q = four(r.loose, at + u(2u));
    auto v = four(r.loose, at + u(3072u));
    auto w = four(r.loose, at + u(3074u));
    auto much = mix(mix(p.a, p.d, s), mix(v.a, v.d, s), t);
    auto wave = mix(mix(p.b, q.c, s), mix(v.b, w.c, s), t);
    auto step = mix(mix(p.c, q.d, s), mix(v.c, w.d, s), t);
    auto moves = (much >= f(0.01)) & (y >= f(3.0));
    auto jump = (fabs_f32x16(much - f(0.01)) < f(0.0005)) & (y > f(2.99));
    if (bits(moves | jump) == 0u) {
        return grid(r, x, z);
    }
    auto bed = clamp((y - f(r.dipx) * x - f(r.dipz) * z + wave - f(r.jut0)) * f(4.0), 0.0, r.last);
    auto k = floor_f32x16(bed);
    auto n = cut_f32x16_u32x16(k);
    auto out = mix(gather_f32x16(r.jut, n), gather_f32x16(r.jut + 4ull, n), bed - k) * much;
    if (bits(moves & (step > f(0.000001))) != 0u) {
        out = out + cracked(r, x, y, z) * select_f32x16(step > f(0.000001), step, f(0.0));
    }
    out = clamp(out, -3.4, 3.4) * min(f(1.0), (y - f(3.0)) * f(0.1));
    auto m = f(1.0) - select_f32x16(moves, out, f(0.0)) / max(f(20.0), sqrt_f32x16(x * x + z * z));
    return select_f32x16(jump, same_u32x16_f32x16(u(0x7fc00000u)), grid(r, x * m, z * m));
}

// Blocks and cracks smaller than the map. Each size goes once it is finer than the pixel. y: height over the map, or 0 for the whole
// roughness. Where it is given, only the points that the sizes still missing could turn round are asked further.
APART f32x16 rough(Rock r, f32x16 x, f32x16 y, f32x16 z, f32x16 px, f32x16 over, bool sign) {
    auto sum = f(0.0);
    auto size = 2.6;
    auto part = 0.62;
    auto i = 0u;
    auto rest = 0.5704;
    while (i < 6u) {
        auto keep = clamp(f(1.6) - px * f(2.2 / size), 0.0, 1.0);
        auto ask = keep > f(0.0);
        if (sign) { ask = ask & (fabs_f32x16(over - sum) <= f(rest)); }
        if (bits(ask) == 0u) { return sum; }
        auto inv = 1.0 / size;
        auto n = noise(x * f(inv) + f(float(i) * 13.7), y * f(inv / 0.62), z * f(inv), r.seed);
        auto v = (i < 3u ? f(0.5) - fabs_f32x16(n + n - f(1.0)) : n - f(0.5));
        sum = sum + keep * f(part) * v;
        rest = rest - part * 0.5;
        size = size * 0.44;
        part = part * 0.46;
        i = i + 1u;
    }
    return sum;
}

// How far 16 points lie over the rock.
LANE f32x16 gap(Rock r, f32x16 x, f32x16 y, f32x16 z, f32x16 px, bool sign) {
    auto over = y - base(r, x, y, z);
    auto near = fabs_f32x16(over) <= f(1.3);
    if (bits(near) == 0u) { return over; }
    return select_f32x16(near, over - rough(r, x, y, z, px, select_f32x16(near, over, f(9.0)), sign), over);
}


// The same for 16 places along the ray.
LANE f32x16 along(Rock r, Ray q, f64x8 t, f64x8 s, f32x16 px, bool sign) {
    return gap(r, place(q.ox, q.dx, t, s), place(q.oy, q.dy, t, s), place(q.oz, q.dz, t, s), px, sign);
}

LANE f32x16 place(double o, double d, f64x8 t, f64x8 s) {
    return join_f32x8_f32x16(narrow_f64x8_f32x8(splat_f64x8(o) + splat_f64x8(d) * t), narrow_f64x8_f32x8(splat_f64x8(o) + splat_f64x8(d) * s));
}

// The same surface for one place in f64, by the steps of C++. The 16 lanes above find out where to look. Wherever they are not sure, and for
// everything that a picture shows, this one decides, so that the picture is the one of C++.

LANE u32x8 scramble8(u32x8 x) {
    auto a = (x ^ (x >> splat_u32x8(16u))) * splat_u32x8(0x7feb352du);
    auto b = (a ^ (a >> splat_u32x8(15u))) * splat_u32x8(0x846ca68bu);
    return b ^ (b >> splat_u32x8(16u));
}

// The eight hashed corners of the cube at i, j, k: four at i, then four at i + 1.
LANE f64x8 corners(u32x4 at, uint32_t seed) {
    auto one = (u32x4{0x9e3779b1u, 0x85ebca6bu, 0xc2b2ae35u, 0u});
    auto low = at * one;
    auto v = join_u32x4_u32x8(low, low + one);
    auto k = scramble8(__builtin_shufflevector(v, v, 2, 2, 6, 6, 2, 2, 6, 6) ^ splat_u32x8(seed));
    auto j = scramble8(__builtin_shufflevector(v, v, 1, 5, 1, 5, 1, 5, 1, 5) ^ k);
    return count_u32x8_f64x8(scramble8(__builtin_shufflevector(v, v, 0, 0, 0, 0, 4, 4, 4, 4) ^ j)) * splat_f64x8(0.00000000023283064365386963);
}

// Between them. at: i, j, k, t: how far on, 0 to 1.
LANE double cube(u32x4 at, f64x4 t, uint32_t seed) {
    auto g = corners(at, seed);
    auto part = (t);
    auto e = (low_f64x8_f64x4(g) * splat_f64x4(1.0 - part[0]) + high_f64x8_f64x4(g) * splat_f64x4(part[0]));
    return (e[0] * (1.0 - part[1]) + e[1] * part[1]) * (1.0 - part[2]) + (e[2] * (1.0 - part[1]) + e[3] * part[1]) * part[2];
}

LANE double noise1(double x, double y, double z, uint32_t seed) {
    auto p = (f64x4{x, y, z, 0.0});
    auto a = floor_f64x4(p);
    auto t = p - a;
    return cube(cut_f64x4_u32x4(a), t * t * t * (t * (t * splat_f64x4(6.0) - splat_f64x4(15.0)) + splat_f64x4(10.0)), seed);
}

LANE double ledged1(const Crag& c, double x, double y, double z, double size, uint32_t k) {
    auto lie = uint64_t(&c.lie_[0]) + uint64_t((k - 7u)) * 32ull;
    auto ca = load_f64(lie);
    auto sa = load_f64(lie + 8ull);
    auto seed = c.seed;
    auto w = 0.35 * (noise1(x / (3.0 * size), y / (3.0 * size) + double(k), z / (3.0 * size), seed) - 0.5) * 2.0;
    auto p = (f64x4{(x * ca + z * sa + 0.45 * y) / size + w, (x * load_f64(lie + 16ull) + z * load_f64(lie + 24ull) - 0.65 * y) / (1.35 * size) - w, (y + 0.5 * (x * sa - z * ca)) / (0.8 * size) + w, 0.0});
    auto a = floor_f64x4(p);
    auto t = (p - a - splat_f64x4(0.93)) / splat_f64x4(0.07);
    auto u = select_f64x4(t < splat_f64x4(0.0), splat_f64x4(0.0), select_f64x4(t > splat_f64x4(1.0), splat_f64x4(1.0), t));
    auto f = u * u * (splat_f64x4(3.0) - splat_f64x4(2.0) * u);
    auto g = corners(cut_f64x4_u32x4(a) + (u32x4{0u, k * 31u, 0u, 0u}), seed);
    // C++ adds the corners one after another here, each times its share.
    auto e = join_f64x4_f64x8(splat_f64x4(1.0) - f, f);
    auto s = (__builtin_shufflevector(e, e, 0, 4, 0, 4, 0, 4, 0, 4) * __builtin_shufflevector(e, e, 1, 1, 5, 5, 1, 1, 5, 5) * __builtin_shufflevector(e, e, 2, 2, 2, 2, 6, 6, 6, 6) * __builtin_shufflevector(g, g, 0, 4, 1, 5, 2, 6, 3, 7));
    return s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + s[7] - 0.5;
}

LANE double cracked1(const Crag& c, double x, double y, double z) {
    auto seed = c.seed;
    auto a = 9.0 * (noise1(x / 31.0, y / 27.0 + 7.0, z / 31.0, seed) - 0.5);
    auto b = 9.0 * (noise1(x / 29.0 + 5.0, y / 33.0, z / 29.0, seed) - 0.5);
    auto some = noise1(x / 24.0, y / 19.0, z / 24.0, seed);
    auto p = x + a;
    auto q = y + 0.6 * b;
    auto s = z + b;
    auto out = 3.6 * ledged1(c, p, q, s, 23.0, 7u);
    if (some > 0.35) { out = out + 2.2 * hold((some - 0.35) * 4.0, 0.0, 1.0) * ledged1(c, p, q, s, 9.0, 8u); }
    if (some > 0.52) { out = out + hold((some - 0.52) * 5.0, 0.0, 1.0) * ledged1(c, p, q, s, 3.4, 9u); }
    return out;
}

LANE Bent bend(double t) {
    return Bent{
        .a = (f64x4{((2.0 - t) * t - 1.0) * t / 2.0, ((3.0 * t - 5.0) * t * t + 2.0) / 2.0, ((4.0 - 3.0 * t) * t + 1.0) * t / 2.0, (t - 1.0) * t * t / 2.0}),
        .b = (f64x4{(4.0 * t - 3.0 * t * t - 1.0) / 2.0, (9.0 * t * t - 10.0 * t) / 2.0, (8.0 * t - 9.0 * t * t + 1.0) / 2.0, (3.0 * t * t - 2.0 * t) / 2.0}),
    };
}

LANE double added(f64x4 v) {
    auto a = (v);
    return a[0] + a[1] + a[2] + a[3];
}

LANE f64x4 along4(f64x8 p, f64x8 q, f64x4 by) {
    auto w = (by);
    return low_f64x8_f64x4(p) * splat_f64x4(w[0]) + high_f64x8_f64x4(p) * splat_f64x4(w[1]) + low_f64x8_f64x4(q) * splat_f64x4(w[2]) + high_f64x8_f64x4(q) * splat_f64x4(w[3]);
}

// The height map and its slope.
LANE Slope grid1(const Crag& c, double x, double z) {
    auto cell = c.cell;
    auto a = hold(x / cell + 512.0, 1.0, 1024.0 - 2.001);
    auto b = hold(z / cell + 512.0, 1.0, 1024.0 - 2.001);
    auto i = uint64_t(a);
    auto j = uint64_t(b);
    auto u = bend(a - double(i));
    auto v = bend(b - double(j));
    auto h = first(c.h) + ((j - 1ull) * 1024ull + i - 1ull) * 4ull;
    // First along the rows, then across them, in the order of C++: four columns, so that the four rows are added side by side.
    auto r = join_f32x4_f32x8(load_f32x4(h), load_f32x4(h + 4096ull));
    auto s = join_f32x4_f32x8(load_f32x4(h + 8192ull), load_f32x4(h + 12288ull));
    auto p = wide_f32x8_f64x8(__builtin_shufflevector(r, s, 0, 4, 8, 12, 1, 5, 9, 13));
    auto q = wide_f32x8_f64x8(__builtin_shufflevector(r, s, 2, 6, 10, 14, 3, 7, 11, 15));
    auto row = along4(p, q, u.a);
    return Slope{.y = added(row * v.a), .x = added(along4(p, q, u.b) * v.a) / cell, .z = added(row * v.b) / cell};
}

// Three numbers of a square and the three of the next, u on the way between them.
LANE f64x4 beside(uint64_t q, double u) {
    auto next = wide_f32x4_f64x4(load_f32x4(q + 8ull));
    return wide_f32x4_f64x4(load_f32x4(q)) * splat_f64x4(1.0 - u) + __builtin_shufflevector(next, next, 1, 2, 3, 3) * splat_f64x4(u);
}

APART double base1(const Crag& c, double x, double y, double z) {
    auto loose = (c.loose.empty() ? 0ull : first(c.loose));
    if (loose == 0ull || y < 3.0) { return grid1(c, x, z).y; }
    auto cell = c.cell;
    auto a = hold(x / cell + 512.0, 0.0, 1024.0 - 1.001);
    auto b = hold(z / cell + 512.0, 0.0, 1024.0 - 1.001);
    auto i = uint64_t(a);
    auto j = uint64_t(b);
    auto u = a - double(i);
    auto v = b - double(j);
    auto q = loose + (j * 1024ull + i) * 12ull;
    auto p = (beside(q, u) * splat_f64x4(1.0 - v) + beside(q + 12288ull, u) * splat_f64x4(v));
    auto much = p[0];
    if (much < 0.01) { return grid1(c, x, z).y; }
    auto wave = p[1];
    auto step = p[2];
    auto jut = first(c.jut);
    auto bed = hold((y - c.dipX * x - c.dipZ * z + wave - c.jut0) / 0.25, 0.0, double(c.jut.size()) - 1.001);
    auto k = uint64_t(bed);
    auto from = load_f32(jut + k * 4ull);
    auto out = (double(from) + double((load_f32(jut + k * 4ull + 4ull) - from)) * (bed - double(k))) * much;
    if (step > 0.000001) { out = out + cracked1(c, x, y, z) * step; }
    out = hold(out, -3.4, 3.4) * least(1.0, (y - 3.0) / 10.0);
    auto m = 1.0 - out / most(20.0, std::hypot(x, z));
    return grid1(c, x * m, z * m).y;
}

APART double rough1(const Crag& c, double x, double y, double z, double px) {
    auto seed = c.seed;
    auto sum = 0.0;
    auto size = 2.6;
    auto part = 0.62;
    auto i = 0u;
    while (i < 6u) {
        auto keep = hold(1.6 - 2.2 * px / size, 0.0, 1.0);
        if (keep <= 0.0) { return sum; }
        auto n = noise1(x / size + double(i) * 13.7, y / (size * 0.62), z / size, seed);
        sum = sum + keep * part * ((i < 3u ? 0.5 - std::abs((2.0 * n - 1.0)) : n - 0.5));
        size = size * 0.44;
        part = part * 0.46;
        i = i + 1u;
    }
    return sum;
}

// How far the place t of the ray lies over the rock.
LANE double over1(const Crag& c, Ray q, double t, double px) {
    auto x = q.ox + q.dx * t;
    auto y = q.oy + q.dy * t;
    auto z = q.oz + q.dz * t;
    auto over = y - base1(c, x, y, z);
    return (std::abs(over) > 1.3 ? over : over - rough1(c, x, y, z, px));
}

// Sums in f32 are off by less than this, in metres: far less in most places, but a joint of the rock is steep.
LANE float unsure() { return 0.05; }

// Between a place in the air and one in the rock: the surface, by the same steps as C++.
APART double refine(const Crag& c, Ray q, double from, double to, double px, uint32_t steps) {
    auto p = from;
    auto r = to;
    auto gp = over1(c, q, p, px);
    auto gr = over1(c, q, r, px);
    auto m = 0u;
    while (m < steps) {
        auto t = p + (r - p) * hold(gp / (gp - gr), 0.08, 0.92);
        auto g = over1(c, q, t, px);
        if (g > 0.0) {
            p = t;
            gp = g;
        } else {
            r = t;
            gr = g;
        }
        m = m + 1u;
    }
    return r;
}


LANE double tilted(double x) {
    return (std::abs(x) < 0.000000000001 ? (x < 0.0 ? -0.000000000001 : 0.000000000001) : x);
}

LANE double inverse(double x) {
    return 1.0 / tilted(x);
}

LANE double least(double a, double b) {
    return (a < b ? a : b);
}

LANE double most(double a, double b) {
    return (a > b ? a : b);
}

LANE double dot3(uint64_t p, double x, double y, double z) {
    return load_f64(p) * x + load_f64(p + 8ull) * y + load_f64(p + 16ull) * z;
}

// Is this place in a street or hall that is cut out of the rock? A hole is its middle, three axes and half its size.
LANE bool open(Boxes b, double x, double y, double z) {
    auto h = b.holes;
    while (h < b.end) {
        auto ex = x - load_f64(h);
        auto ey = y - load_f64(h + 8ull);
        auto ez = z - load_f64(h + 16ull);
        if (std::abs(dot3(h + 24ull, ex, ey, ez)) < load_f64(h + 96ull) && std::abs(dot3(h + 48ull, ex, ey, ez)) < load_f64(h + 104ull) && std::abs(dot3(h + 72ull, ex, ey, ez)) < load_f64(h + 112ull)) {
            return true;
        }
        h = h + 120ull;
    }
    return false;
}


// From a place inside such a hole: where the ray leaves the last of them, and through which wall.
APART Way leave(Boxes b, Ray q, double from) {
    auto out = Way{.t = from, .wall = b.holes + 24ull, .side = 0.0};      // C++ gives a place at the very edge of a hole no direction
    auto turn = 0u;
    while (turn < 64u) {
        auto t = out.t + 0.002;
        auto far = -1.0;
        auto h = b.holes;
        while (h < b.end) {
            auto ex = q.ox + q.dx * t - load_f64(h);
            auto ey = q.oy + q.dy * t - load_f64(h + 8ull);
            auto ez = q.oz + q.dz * t - load_f64(h + 16ull);
            auto inside = true;
            auto way = 1000000000000000000000000000000.0;
            auto wall = 0ull;
            auto side = 1.0;
            auto k = 0ull;
            while (k < 3ull) {
                auto a = dot3(h + 24ull + k * 24ull, ex, ey, ez);
                auto v = dot3(h + 24ull + k * 24ull, q.dx, q.dy, q.dz);
                auto s = load_f64(h + 96ull + k * 8ull);
                if (std::abs(a) >= s) { inside = false; }
                if (std::abs(v) > 0.000000000001) {
                    auto x = (((v > 0.0 ? s : -s)) - a) / v;
                    if (x < way) {
                        way = x;
                        wall = h + 24ull + k * 24ull;
                        side = (v > 0.0 ? -1.0 : 1.0);
                    }
                }
                k = k + 1ull;
            }
            if (inside && way > far) {
                far = way;
                out.wall = wall;
                out.side = side;
            }
            h = h + 120ull;
        }
        if (far < 0.0) { return out; }
        out.t = out.t + (0.002 + far);
        turn = turn + 1u;
    }
    return out;
}


// Where the ray is inside the box over one square of the map. a > b: nowhere.
LANE Part inside(Boxes b, Ray q, uint32_t i, uint32_t j, double from, double far) {
    auto at = first(b.level[0]) + (uint64_t(j) * 1024ull + uint64_t(i)) * 8ull;
    // Divided, not times the inverse: the same place as in C++ to the last bit.
    auto vx = tilted(q.dx);
    auto vy = tilted(q.dy);
    auto vz = tilted(q.dz);
    auto x0 = (double(i) * b.cell - b.half - q.ox) / vx;
    auto x1 = (double((i + 1u)) * b.cell - b.half - q.ox) / vx;
    auto z0 = (double(j) * b.cell - b.half - q.oz) / vz;
    auto z1 = (double((j + 1u)) * b.cell - b.half - q.oz) / vz;
    auto y0 = (double(load_f32(at)) - q.oy) / vy;
    auto y1 = (double(load_f32(at + 4ull)) - q.oy) / vy;
    return Part{.a = most(most(least(x0, x1), least(z0, z1)), most(least(y0, y1), from)), .b = least(least(most(x0, x1), most(z0, z1)), least(most(y0, y1), far))};
}

// to: where the ray leaves the square with the hit.

// The first place behind `from` where the ray enters the rock, in a square that it reaches at `after` or later. seen: for the eye, with fine steps near by; or a light ray, coarse.
APART End enter(const Crag& c, Rock r, Boxes b, Ray q, double from, double far, double pixel, bool above, bool seen, double after) {
    auto ix = inverse(q.dx);
    auto iy = inverse(q.dy);
    auto iz = inverse(q.dz);
    auto none = End{.t = 0.0, .px = 0.0, .to = 0.0, .hit = false, .open = false};
    // Squares that wait, the nearest on top: how far, and level, row and column in one number.
    float when[128];
    uint32_t what[128];
    auto n = 1ull;
    what[0] = 10u << 24u;
    // Numbers of the search count from where the ray enters the box of the whole rock.
    auto top = first(b.level[10]);
    auto x0 = (-b.half - q.ox) * ix;
    auto x1 = (b.half - q.ox) * ix;
    auto z0 = (-b.half - q.oz) * iz;
    auto z1 = (b.half - q.oz) * iz;
    auto y0 = (double(load_f32(top)) - q.oy) * iy;
    auto y1 = (double(load_f32(top + 4ull)) - q.oy) * iy;
    auto zero = most(most(least(x0, x1), least(z0, z1)), most(least(y0, y1), from));
    auto end = least(least(most(x0, x1), most(z0, z1)), least(most(y0, y1), far));
    if (zero > end) { return none; }
    auto sx = f(float((q.ox + q.dx * zero + b.half)));
    auto sy = f(float((q.oy + q.dy * zero)));
    auto sz = f(float((q.oz + q.dz * zero + b.half)));
    auto jx = f(float(ix));
    auto jy = f(float(iy));
    auto jz = f(float(iz));
    auto reach = f(float((end - zero)) * 1.000001 + 0.0005);
    auto column = (f32x16{0.0, 1.0, 2.0, 3.0, 0.0, 1.0, 2.0, 3.0, 0.0, 1.0, 2.0, 3.0, 0.0, 1.0, 2.0, 3.0});
    auto line = (f32x16{0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0, 2.0, 3.0, 3.0, 3.0, 3.0});
    auto pad = f(0.0005);
    auto roomx = pad * fabs_f32x16(jx);
    auto roomy = pad * fabs_f32x16(jy);
    auto roomz = pad * fabs_f32x16(jz);

    // Places that wait for the surface: the first of a square, or the next of one.
    double ts[64];
    double ps[64];
    // Where the next square begins at the end of this one: its first place and its pixel. Both can differ by a hair from those of this square.
    double heads[64];
    double next[64];
    double ends[64];
    auto close = false;
    auto starts = 0ull;
    auto joins = 0ull;           // where another square begins at once
    auto m = 0ull;
    auto last = -1.0;         // the end of the square before
    auto fine = 0.0;          // and its pixel
    auto was = 0.0;           // the place before the first one that waits,
    auto was_under = true;    // and whether it is in the rock
    while (true) {
        // Fill up to 16 places.
        while (m < 16ull && n > 0ull) {
            n = n - 1ull;
            auto item = what[(n) & 127ull];
            auto l = item >> 24u;
            auto j = (item >> 12u) & 4095u;
            auto i = item & 4095u;
            if (l > 0u) {
                auto s = l - 2u;
                auto width = 1024ull >> uint64_t(s);
                auto at = first(b.level[s]) + (uint64_t(j) * 4ull * width + uint64_t(i) * 4ull) * 8ull;
                auto p = join_f32x8_f32x16(load_f32x8(at), load_f32x8(at + width * 8ull));
                auto w = join_f32x8_f32x16(load_f32x8(at + width * 16ull), load_f32x8(at + width * 24ull));
                auto low = __builtin_shufflevector(p, w, 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30);
                auto high = __builtin_shufflevector(p, w, 1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31);
                auto size = float((b.cell * double((1u << s))));
                auto left = (f(float((i * 4u))) + column) * f(size) - sx;
                auto front = (f(float((j * 4u))) + line) * f(size) - sz;
                auto xa = (left - pad) * jx;
                auto xb = (left + f(size) + pad) * jx;
                auto za = (front - pad) * jz;
                auto zb = (front + f(size) + pad) * jz;
                auto ya = (low - sy - pad) * jy;
                auto yb = (high - sy + pad) * jy;
                auto a = max(max(min(xa, xb), min(za, zb)), max(min(ya, yb), f(0.0)));
                auto c = min(min(max(xa, xb), max(za, zb)), min(max(ya, yb), reach));
                auto met = bits(a <= c);
                // The room at the borders must not change the order of two squares that touch.
                auto away = (max(max(min(xa, xb) + roomx, min(za, zb) + roomz), max(min(ya, yb) + roomy, f(0.0))));
                auto first = n;
                while (met != 0u) {
                    auto k = __builtin_ctz(met);
                    met = met & (met - 1u);
                    auto t = away[uint64_t((k & 15u))];
                    auto to = n;
                    while (to > first && when[(to - 1ull) & 127ull] < t) {
                        when[(to) & 127ull] = when[(to - 1ull) & 127ull];
                        what[(to) & 127ull] = what[(to - 1ull) & 127ull];
                        to = to - 1ull;
                    }
                    when[(to) & 127ull] = t;
                    what[(to) & 127ull] = (s << 24u) | ((j * 4u + (k >> 2u)) << 12u) | (i * 4u + (k & 3u));
                    n = n + 1ull;
                }
            } else {
                auto e = inside(b, q, i, j, from, far);
                if (e.a <= e.b && e.a >= after - 0.000000001) {
                    auto px = most((seen ? 0.002 : 0.16), pixel * e.a);
                    auto steps = (!seen ? 5u : (px > 0.6 ? 3u : (px > 0.12 ? 6u : 14u)));
                    // Where the last square ended the answer is known, unless a pixel is so wide that the rock looks different from one square to the next.
                    auto known = last >= 0.0 && std::abs((e.a - last)) <= 0.000001 && std::abs((px - fine)) < 0.003;
                    fine = px;
                    if (known && m > 0ull) {
                        heads[(m - 1ull) & 63ull] = e.a;
                        next[(m - 1ull) & 63ull] = px;
                        joins = joins | (1ull << (m - 1ull));
                    }
                    if (known && m == 0ull) { was = e.a; }
                    if (!known || (m == 0ull && (close || was_under))) {
                        starts = starts | (1ull << m);
                        ts[(m) & 63ull] = e.a;
                        heads[(m) & 63ull] = e.a;
                        ps[(m) & 63ull] = px;
                        next[(m) & 63ull] = px;
                        ends[(m) & 63ull] = e.b;
                        m = m + 1ull;
                    }
                    auto k = 1u;
                    while (k <= steps) {
                        auto t = e.a + (e.b - e.a) * double(k) / double(steps);
                        ts[(m) & 63ull] = t;
                        heads[(m) & 63ull] = t;
                        ps[(m) & 63ull] = px;
                        next[(m) & 63ull] = px;
                        ends[(m) & 63ull] = e.b;
                        m = m + 1ull;
                        k = k + 1u;
                    }
                    last = e.b;
                }
            }
        }
        if (m == 0ull) { return none; }
        auto here = (m < 16ull ? m : 16ull);
        auto k = here;
        while (k < 16ull) {
            ts[(k) & 63ull] = ts[0];
            ps[(k) & 63ull] = ps[0];
            k = k + 1ull;
        }
        auto g = along(r, q, (f64x8{ts[0], ts[1], ts[2], ts[3], ts[4], ts[5], ts[6], ts[7]}), (f64x8{ts[8], ts[9], ts[10], ts[11], ts[12], ts[13], ts[14], ts[15]}),
            join_f32x8_f32x16(narrow_f64x8_f32x8((f64x8{ps[0], ps[1], ps[2], ps[3], ps[4], ps[5], ps[6], ps[7]})), narrow_f64x8_f32x8((f64x8{ps[8], ps[9], ps[10], ps[11], ps[12], ps[13], ps[14], ps[15]}))), true);
        auto under = bits(g <= f(0.0));
        auto some = (1u << uint32_t(here)) - 1u;
        auto near = bits(fabs_f32x16(g) >= f(unsure())) ^ 0xffffu;      // no number: not sure either
        auto ask = near & some;
        auto met = uint32_t(joins) & some;
        auto ahead = under;          // the same, as the next square sees it
        while (ask != 0u) {
            auto e = __builtin_ctz(ask);
            auto bit = 1u << e;
            ask = ask & (ask - 1u);
            auto i = uint64_t(e) & 63ull;
            under = (over1(c, q, ts[i], ps[i]) <= 0.0 ? under | bit : under & (bit ^ 0xffffffffu));
            auto there = ((met & bit) != 0u ? over1(c, q, heads[i], next[i]) <= 0.0 : (under & bit) != 0u);
            ahead = (there ? ahead | bit : ahead & (bit ^ 0xffffffffu));
        }
        auto begins = uint32_t(starts) & some;
        auto before = (ahead << 1u) | ((was_under ? 1u : 0u));
        // In the air before, now in the rock. Or a square begins in the rock: the ray came in between two squares.
        auto crossed = under & some & (before ^ 0xffffffffu) & (begins ^ 0xffffffffu);
        auto turned = (above ? met & ahead & (crossed ^ 0xffffffffu) : 0u);
        auto events = crossed | turned | ((above ? begins & under : 0u));
        while (events != 0u) {
            auto e = uint64_t(__builtin_ctz(events));
            events = events & (events - 1u);
            auto t = ts[(e) & 63ull];
            if (((turned >> uint32_t(e)) & 1u) != 0u) {
                t = heads[(e) & 63ull];
                ps[(e) & 63ull] = next[(e) & 63ull];
            }
            if ((((begins | turned) >> uint32_t(e)) & 1u) != 0u) {
                if (t > from + 0.000001) {
                    return End{.t = t, .px = ps[(e) & 63ull], .to = ends[(e) & 63ull], .hit = true, .open = open(b, q.ox + q.dx * t, q.oy + q.dy * t, q.oz + q.dz * t)};
                }
            } else {
                auto p = (e > 0ull ? heads[(e - 1ull) & 63ull] : was);
                // Without halls a shadow needs no place.
                if (!seen && b.holes >= b.end) { return End{.t = t, .px = 0.0, .to = 0.0, .hit = true, .open = false}; }
                auto s = refine(c, q, p, t, ps[(e) & 63ull], (seen ? 7u : 2u));
                return End{.t = s, .px = ps[(e) & 63ull], .to = ends[(e) & 63ull], .hit = true, .open = open(b, q.ox + q.dx * s, q.oy + q.dy * s, q.oz + q.dz * s)};
            }
        }
        was = heads[(here - 1ull) & 63ull];
        close = ((near >> (uint32_t(here) - 1u)) & 1u) != 0u;
        was_under = ((ahead >> (uint32_t(here) - 1u)) & 1u) != 0u;
        starts = starts >> here;
        joins = joins >> here;
        k = here;
        while (k < m) {
            ts[(k - here) & 63ull] = ts[(k) & 63ull];
            ps[(k - here) & 63ull] = ps[(k) & 63ull];
            heads[(k - here) & 63ull] = heads[(k) & 63ull];
            next[(k - here) & 63ull] = next[(k) & 63ull];
            ends[(k - here) & 63ull] = ends[(k) & 63ull];
            k = k + 1ull;
        }
        m = m - here;
    }
    return none;
}

LANE Rock rock(const Crag& c) {
    return Rock { .h = first(c.h), .loose = (c.loose.empty() ? 0ull : first(c.loose)), .jut = first(c.jut), .last = float(c.jut.size()) - 1.001f, .jut0 = float(c.jut0),
        .inv = float((1.0 / c.cell)), .seed = c.seed, .dipx = float(c.dipX), .dipz = float(c.dipZ), .lie = uint64_t(&c.lie_[0]) };
}

LANE Boxes boxes(const Crag& c) {
    return Boxes{.level = c.level.data(), .cell = c.cell, .half = c.half, .holes = first(c.holes), .end = first(c.holes) + c.holes.size() * 120ull};
}

LANE Ray ray(const P& eye, const P& dir) {
    return Ray{.ox = eye.x, .oy = eye.y, .oz = eye.z, .dx = dir.x, .dy = dir.y, .dz = dir.z};
}

// Is this place in the rock? The boxes know it nearly everywhere: solid below them, air above.
LANE bool deep(const Crag& c, Rock r, Boxes b, Ray q, double t, double px) {
    auto x = q.ox + q.dx * t;
    auto y = q.oy + q.dy * t;
    auto z = q.oz + q.dz * t;
    if (std::abs(x) < b.half - 4.0 && std::abs(z) < b.half - 4.0) {
        auto i = uint64_t(((x + b.half) / b.cell));
        auto j = uint64_t(((z + b.half) / b.cell));
        auto at = first(b.level[0]) + (j * 1024ull + i) * 8ull;
        if (y > double(load_f32(at + 4ull))) { return false; }
        if (y < double(load_f32(at))) { return true; }
    }
    return over1(c, q, t, px) <= 0.0;
}

// Does the rock shut out this light?
APART bool blocks(const Crag& c, const P& eye, const P& dir, double from, double far, double pixel) {
    auto r = rock(c);
    auto b = boxes(c);
    auto q = ray(eye, dir);
    auto start = from;
    auto above = !deep(c, r, b, q, start, pixel * start);
    auto turn = 0u;
    while (turn < 64u) {
        auto cut = start;
        auto halls = b.holes < b.end;
        if (above || !halls || !open(b, q.ox + q.dx * start, q.oy + q.dy * start, q.oz + q.dz * start)) {
            // Where it comes in through a street or hall, the rock behind may still shut it out. Only if none does, the way goes on from there.
            auto way = -1.0;
            auto after = -1.0;
            while (true) {
                auto e = enter(c, r, b, q, start, far, pixel, above, false, after);
                if (!e.hit) { break; }
                if (!e.open) { return true; }
                if (way < 0.0) { way = e.t; }
                after = e.to;
            }
            if (way < 0.0) { return false; }
            cut = way;
        }
        auto w = leave(b, q, cut);
        if (w.t >= far) { return false; }
        if (deep(c, r, b, q, w.t, most(0.16, pixel * w.t))) { return true; }
        start = w.t + 0.001;
        above = !deep(c, r, b, q, start, pixel * start);
        turn = turn + 1u;
    }
    return false;
}

// The nearest rock for the eye, with all that its colour is made of.
// place: only where it is and which way the rock faces there.
APART bool trace(const Crag& c, const P& eye, const P& dir, double from, double far, double pixel, Crag::Hit& hit, bool place) {
    auto r = rock(c);
    auto b = boxes(c);
    auto q = ray(eye, dir);
    auto start = from;
    auto above = !deep(c, r, b, q, start, pixel * start);
    auto turn = 0u;
    while (turn < 64u) {
        auto cut = start;
        auto halls = b.holes < b.end;
        auto within = std::abs((q.ox + q.dx * start)) < b.half && std::abs((q.oz + q.dz * start)) < b.half;
        if (above || !halls || !within || !open(b, q.ox + q.dx * start, q.oy + q.dy * start, q.oz + q.dz * start)) {
            auto e = enter(c, r, b, q, start, far, pixel, above, true, -1.0);
            if (!e.hit) { return false; }
            if (!e.open) {
                fill(c, r, b, q, e.t, e.px, 0ull, 1.0, hit, place);
                return true;
            }
            cut = e.t;
        }
        auto w = leave(b, q, cut);
        if (w.t >= far) { return false; }
        auto px = most(0.002, pixel * w.t);
        if (deep(c, r, b, q, w.t, px)) {
            fill(c, r, b, q, w.t, px, w.wall, w.side, hit, place);
            return true;
        }
        start = w.t + 0.001;
        above = !deep(c, r, b, q, start, pixel * start);
        turn = turn + 1u;
    }
    return false;
}

LANE double hold(double x, double low, double high) {
    return least(most(x, low), high);
}

// Where a wall faces. No direction is a true zero: light rays are made from it, and those turn round at a zero with a minus.
LANE double facing(uint64_t axis, double side) { return (side == 0.0 ? 0.0 : load_f64(axis) * side); }

// What is seen there: slope, roughness, snow, bed, ice. wall: the axis of a hall's wall, hewn and without snow, or 0.
APART void fill(const Crag& c, Rock r, Boxes b, Ray q, double t, double px, uint64_t wall, double side, Crag::Hit& hit, bool place) {
    auto ax = q.ox + q.dx * t;
    auto ay = q.oy + q.dy * t;
    auto az = q.oz + q.dz * t;
    auto gx = 0.0;
    auto gy = 0.0;
    auto gz = 0.0;
    if (r.loose == 0ull) {
        auto g = grid1(c, ax, az);
        gx = g.x;
        gz = g.z;
    } else {
        auto w = most(0.12, px * 0.7);
        auto h = base1(c, ax, ay, az);
        gx = (base1(c, ax + w, ay, az) - h) / w;
        gz = (base1(c, ax, ay, az + w) - h) / w;
        gy = (base1(c, ax, ay + w, az) - h) / w;
    }
    auto fl = 1.0 / most(0.000000000000000001, std::sqrt((gx * gx + (1.0 - gy) * (1.0 - gy) + gz * gz)));
    auto fx = -gx * fl;
    auto fy = (1.0 - gy) * fl;
    auto fz = -gz * fl;
    if (place) {
        if (wall != 0ull) {
            fx = facing(wall, side);
            fy = facing(wall + 8ull, side);
            fz = facing(wall + 16ull, side);
        }
        hit.t = t;
        hit.flat = hit.normal = {fx, fy, fz};
        hit.at = {ax, ay, az};
        return;
    }
    // The fine relief.
    auto e = most((wall == 0ull ? 0.012 : 0.02), px * 0.6);
    auto s = rough1(c, ax, ay, az, px);
    auto rx = (rough1(c, ax + e, ay, az, px) - s) / e;
    auto ry = (rough1(c, ax, ay + e, az, px) - s) / e;
    auto rz = (rough1(c, ax, ay, az + e, px) - s) / e;
    auto nx = -gx - rx;
    auto ny = 1.0 - gy - ry;
    auto nz = -gz - rz;
    auto nl = 1.0 / most(0.000000000000000001, std::sqrt((nx * nx + ny * ny + nz * nz)));
    nx = nx * nl;
    ny = ny * nl;
    nz = nz * nl;
    // The bed: hard or soft, and its joint with the next.
    auto height = ay - c.dipX * ax - c.dipZ * az + 7.0 * (noise1(ax / 90.0, 3.0, az / 90.0, r.seed) - 0.5) + 4.0 * (noise1(ax / 17.0, 29.0, az / 17.0, r.seed) - 0.5)
        + 5.0 * (noise1(ax / 19.0, ay / 19.0, az / 19.0, r.seed) - 0.5) + 1.6 * (noise1(ax / 4.3, ay / 4.3, az / 4.3, r.seed) - 0.5);
    auto bed = first(c.bed);
    auto beds = c.bed.size();
    auto hard = first(c.hard);
    auto n = 1ull;
    while (n < beds - 1ull && load_f64(bed + n * 8ull) <= height) { n = n + 1ull; }
    auto below = load_f64(bed + n * 8ull - 8ull);
    auto over = load_f64(bed + n * 8ull);
    auto low = height - below;
    auto high = over - height;
    auto edge = least(low, high);
    auto blur = least(3.0, 0.3 * (over - below));
    auto hards = c.hard.size();
    auto by = (low < high ? (n >= 2ull ? n - 2ull : n - 1ull) : (n < hards - 1ull ? n : hards - 1ull));
    auto m = 0.5 * hold(1.0 - edge / blur, 0.0, 1.0);
    auto tone = (1.0 - m) * load_f64(hard + n * 8ull - 8ull) + m * load_f64(hard + by * 8ull);
    auto hue = (1.0 - m) * chance(uint32_t((n - 1ull)), 91u, 1u, r.seed) + m * chance(uint32_t(by), 91u, 1u, r.seed);
    auto crack = hold(1.0 - edge / most(0.18, px), 0.0, 1.0) * hold(1.2 - px / 0.5, 0.0, 1.0);
    // Ice and loose stones.
    auto i = uint64_t(hold(ax / b.cell + 512.5, 0.0, 1023.0));
    auto j = uint64_t(hold(az / b.cell + 512.5, 0.0, 1023.0));
    auto cover = double(load_f32(first(c.cover) + (j * 1024ull + i) * 4ull));
    auto ice = most(0.0, cover);
    auto rubble = most(0.0, -cover);
    auto rest = (c.rest.empty() ? 0ull : first(c.rest));
    if (rest != 0ull) { rubble = most(rubble, hold(double(load_f32(rest + (j * 1024ull + i) * 4ull)) / 0.8, 0.0, 1.0)); }
    // Snow lies where the ground is flat enough over a metre and a half, and out of the wind.
    auto level = fy;
    if (r.loose != 0ull) {
        auto ga = (base1(c, ax + 1.5, ay, az) - base1(c, ax - 1.5, ay, az)) / 3.0;
        auto gb = (base1(c, ax, ay, az + 1.5) - base1(c, ax, ay, az - 1.5)) / 3.0;
        level = least(level, 1.0 / std::sqrt((1.0 + ga * ga + gb * gb)) + 0.06);
    }
    auto fine = 0.45 * hold(1.3 - px / 0.25, 0.0, 1.0);
    auto lie = level * (1.0 - fine) + least(ny, level + 0.1) * fine;
    auto flow = c.flow;
    auto lee = 0.16 * hold(-(fx * std::cos(flow) + fz * std::sin(flow)), -0.3, 1.0);
    auto hollow = hold((grid1(c, ax + 6.0, az).y + grid1(c, ax - 6.0, az).y + grid1(c, ax, az + 6.0).y + grid1(c, ax, az - 6.0).y - 4.0 * grid1(c, ax, az).y) / 14.0, -0.3, 1.0) * 0.30;
    auto snow = hold((lie - 0.60 + lee + hollow + 0.16 * (noise1(ax / 7.0, 2.0, az / 7.0, r.seed) - 0.5) + 0.10 * (noise1(ax / 0.9, 5.0, az / 0.9, r.seed) - 0.5) * hold(1.5 - px / 0.5, 0.0, 1.0)) / (0.10 + 0.10 * hold(px / 0.4, 0.0, 1.0)), 0.0, 1.0);
    if (wall != 0ull) {
        auto ux = facing(wall, side);
        auto uy = facing(wall + 8ull, side);
        auto uz = facing(wall + 16ull, side);
        auto d = rx * ux + ry * uy + rz * uz;
        fx = ux;
        fy = uy;
        fz = uz;
        nx = ux - (rx - ux * d) * 0.7;
        ny = uy - (ry - uy * d) * 0.7;
        nz = uz - (rz - uz * d) * 0.7;
        auto l = 1.0 / most(0.000000000000000001, std::sqrt((nx * nx + ny * ny + nz * nz)));      // a wall without direction stays without
        nx = nx * l;
        ny = ny * l;
        nz = nz * l;
        snow = 0.0;
        ice = 0.0;
        rubble = 0.0;
    }
    hit = {t, {fx, fy, fz}, {nx, ny, nz}, {ax, ay, az}, snow, crack, tone, ice, rubble, hue};
}
#undef LANE
#undef APART
}
#if defined(__clang__)
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif
namespace civ::rock {
inline bool Crag::blocks(P o,P d,double from,double far,double pixel)const{return wide::blocks(*this,o,d,from,far,pixel);}
inline bool Crag::trace(P o,P d,double from,double far,double pixel,Hit* out)const{return out?wide::trace(*this,o,d,from,far,pixel,*out,placeOnly):blocks(o,d,from,far,pixel);}
}
