// Writing of the gorge city: three scripts, numbers, names, and a picture for each of the 28 trades.
// From worlds/SIGN-RULES.md. Stands alone: no kit, no engine; engine/sign-kit-work.hpp gives the strokes their body.
// Everything is strokes: straight lines and arcs of a circle. Whoever makes the sign gives them their body (tube, cut, brush).
// Text: letter height 1, y 0..1, x from 0 to Text::w. Pictures: inside +-.5. Angles in turns, counterclockwise, 0 = +x.
// Only + - * / and sqrt when strokes are made, every draw in its own statement, so all compilers agree (-ffp-contract=off).
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace civ::n2 {

struct Stroke { float ax, ay, bx, by; bool arc; };   // line: a to b. arc: centre a, radius bx, from by over `sweep`
struct Mark : Stroke { float sweep; };
inline Mark line(float ax, float ay, float bx, float by) { return {{ax, ay, bx, by, false}, 0}; }
inline Mark arc(float cx, float cy, float r, float from, float to) { return {{cx, cy, r, from, true}, to - from}; }
inline Mark ring(float cx, float cy, float r) { return arc(cx, cy, r, 0, 1); }

// Distance from a point to the middle line of a stroke. For drawing and tests.
inline float away(const Mark& m, float x, float y) {
    if (!m.arc) {
        const float dx = m.bx - m.ax, dy = m.by - m.ay, l = dx * dx + dy * dy;
        float t = l > 0 ? ((x - m.ax) * dx + (y - m.ay) * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float ex = x - m.ax - dx * t, ey = y - m.ay - dy * t; return std::sqrt(ex * ex + ey * ey);
    }
    const float ex = x - m.ax, ey = y - m.ay, r = std::sqrt(ex * ex + ey * ey), turn = 6.2831853f;
    float a = std::atan2(ey, ex) / turn - m.by; a -= std::floor(a);
    if (a <= m.sweep) return std::fabs(r - m.bx);
    const float p = m.by * turn, q = (m.by + m.sweep) * turn;
    const float ux = ex - m.bx * std::cos(p), uy = ey - m.bx * std::sin(p), vx = ex - m.bx * std::cos(q), vy = ey - m.bx * std::sin(q);
    const float u = std::sqrt(ux * ux + uy * uy), v = std::sqrt(vx * vx + vy * vy); return u < v ? u : v;
}
inline float length(const Mark& m) {
    if (m.arc) return 6.2831853f * m.bx * m.sweep;
    const float dx = m.bx - m.ax, dy = m.by - m.ay; return std::sqrt(dx * dx + dy * dy);
}

struct Text { std::vector<Mark> marks; float w = 0; };
// Puts marks somewhere else: scaled by s, then moved.
// WHICH SIDE IS THE READER'S RIGHT. The renderer takes right = up x forward in WORLD axes. The chart of a place (x east, y up, z north) is a mirror image of the world's
// axes, so the same formula in chart or sign axes gives the LEFT. Whoever reads a sign that faces +z has its +x on his right; before a house front, which faces -z, he has -x there.
// Checked in n745 pictures of 22 December (anvil and cord words); until then everything written stood back to front.
struct Seat { double e[3], up[3], n[3]; };                          // chart axes of place-row.txt in world axes, for the tests
constexpr Seat SEAT = {{.602178437, -.000010393, .798361528}, {-.798010378, .029648260, .601913962}, {.023676286, .999560394, -.017845249}};
// The reader's right in chart axes, from the renderer's own rule. look, up: chart axes.
inline void readersRight(const double* look, const double* up, double* right) {
    const auto world = [](const double* q, double* w) { for (int i = 0; i < 3; ++i) w[i] = SEAT.e[i] * q[0] + SEAT.up[i] * q[1] + SEAT.n[i] * q[2]; };
    double f[3], u[3]; world(look, f); world(up, u); const double r[3] = {u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0]};
    right[0] = right[1] = right[2] = 0; for (int i = 0; i < 3; ++i) { right[0] += r[i] * SEAT.e[i]; right[1] += r[i] * SEAT.up[i]; right[2] += r[i] * SEAT.n[i]; }
}
inline Mark turned(Mark m) { return m; }                             // writing on something that faces +z: signs, lanterns, stones, posters. Everything written goes through this
inline Mark facingBack(Mark m) {                                     // writing on something that faces -z: the parts of the house kit
    if (!m.arc) { m.ax = -m.ax; m.bx = -m.bx; return m; }
    float from = .5f - m.by - m.sweep; from -= std::floor(from); m.ax = -m.ax; m.by = from; return m;
}
inline void place(std::vector<Mark>& to, const std::vector<Mark>& from, float x, float y, float s) {
    for (Mark m : from) { m.ax = x + m.ax * s; m.ay = y + m.ay * s; if (m.arc) m.bx *= s; else { m.bx = x + m.bx * s; m.by = y + m.by * s; } to.push_back(m); }
}

// ---- words ----------------------------------------------------------------------------------------------
// All peoples speak the same words and write them differently. A syllable: 12 beginnings, 4 vowels, 3 endings.
struct Syllable { uint8_t c, v, e; };
struct Word { Syllable s[6]; int n = 0; };
constexpr char BEGIN[] = "ktpsmnrlhvdg", VOWEL[] = "aiuo", ENDING[] = " nr";

// Reads "ka-lon". Anything it can't read gives an empty word.
inline Word spell(const char* t) {
    Word w;
    while (*t) {
        if (w.n == 6) return {};
        Syllable s{255, 255, 0};
        for (int i = 0; i < 12; ++i) if (BEGIN[i] == *t) s.c = uint8_t(i);
        if (s.c == 255) return {};
        ++t;
        for (int i = 0; i < 4; ++i) if (*t && VOWEL[i] == *t) s.v = uint8_t(i);
        if (s.v == 255) return {};
        ++t;
        if (*t == 'n') { s.e = 1; ++t; } else if (*t == 'r') { s.e = 2; ++t; }
        w.s[w.n++] = s;
        if (*t == '-') { ++t; if (!*t) return {}; } else if (*t) return {};
    }
    return w;
}

struct Draw {
    uint64_t s;
    uint32_t next() { s += 0x9E3779B97F4A7C15ull; uint64_t z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return uint32_t((z ^ (z >> 31)) >> 32); }
    int n(int k) { return int((uint64_t(next()) * uint64_t(k)) >> 32); }
};
inline uint64_t mix(uint64_t a, uint64_t b) { Draw d{a * 0x9E3779B97F4A7C15ull ^ (b + 0x632BE59BD9B4E019ull)}; const uint64_t h = d.next(); return h << 32 | d.next(); }

// INVENTED names: the history records no families. Two to four syllables.
inline Word invent(uint64_t seed) {
    Draw d{seed}; Word w; const int r = d.n(10); w.n = r < 4 ? 2 : r < 9 ? 3 : 4;
    for (int i = 0; i < w.n; ++i) { const int c = d.n(12); const int v = d.n(4); const int e = d.n(6); w.s[i] = {uint8_t(c), uint8_t(v), uint8_t(e < 4 ? 0 : e - 3)}; }
    return w;
}
// The owner's name of a front. One in five belongs to one of the quarter's three larger families, the others to a family of their own.
// `owner` counts owners: 0 today's, 1 the one before (for old paint under the new).
inline Word ownerName(uint64_t quarter, uint64_t street, uint32_t front, int owner = 0) {
    Draw d{mix(mix(street, front), uint64_t(owner) + 77)}; const int big = d.n(5); const int which = d.n(3);
    return invent(big == 0 ? mix(quarter, uint64_t(which) + 1000) : mix(mix(street, front), uint64_t(owner)));
}

// ---- the three scripts ------------------------------------------------------------------------------------
enum class Script : uint8_t { Cord, Frames, Rings };

// Cord (trade). A line that sags a little, tied at its start; from it hangs one cord per syllable.
// Beginning: which knot (bar, loop left, loop right, cross) and how high. Vowel: how the cord ends. Ending: mark at the line.
inline Text writeCord(const Word& w) {
    Text t; const float pitch = .56f, x0 = .34f; t.w = x0 + pitch * float(w.n - 1) + .38f; auto& m = t.marks;
    const auto top = [&](float x) { const float u = x / t.w; return .96f - .24f * u * (1 - u); };
    m.push_back(ring(.05f, .96f, .045f));
    float px = .095f, py = top(px);
    for (int i = 0; i <= w.n; ++i) { const float x = i < w.n ? x0 + pitch * float(i) : t.w; const float y = top(x); m.push_back(line(px, py, x, y)); px = x; py = y; }
    for (int i = 0; i < w.n; ++i) {
        const Syllable s = w.s[i]; const float x = x0 + pitch * float(i), y = top(x), foot = s.v == 0 ? .20f : .10f;
        const int knot = s.c % 4; const float at = .70f - .19f * float(s.c / 4);
        m.push_back(line(x, y, x, foot));
        if (knot == 0) m.push_back(line(x - .13f, at, x + .13f, at));
        if (knot == 1) m.push_back(ring(x - .085f, at, .085f));
        if (knot == 2) m.push_back(ring(x + .085f, at, .085f));
        if (knot == 3) { m.push_back(line(x - .12f, at + .12f, x + .12f, at - .12f)); m.push_back(line(x - .12f, at - .12f, x + .12f, at + .12f)); }
        if (s.v == 1) m.push_back(arc(x - .09f, foot, .09f, .5f, 1.f));
        if (s.v == 2) m.push_back(arc(x + .09f, foot, .09f, .5f, 1.f));
        if (s.v == 3) { m.push_back(line(x, foot + .02f, x - .11f, .0f)); m.push_back(line(x, foot + .02f, x + .11f, .0f)); }
        if (s.e == 1) m.push_back(line(x, y, x, y + .13f));
        if (s.e == 2) { m.push_back(line(x + .24f, top(x + .24f), x + .24f, .52f)); m.push_back(line(x + .18f, .56f, x + .30f, .56f)); }
    }
    return t;
}

// Frames (the old city). One ground beam under the whole word; on it one frame per syllable, read upwards. Every beam rests on a post.
// Beginning: how the lower beam lies on its posts and what stands on it. Vowel: brace in the lower storey. Ending: post head above the roof.
inline Text writeFrames(const Word& w) {
    Text t; const float pitch = .84f, x0 = .16f; t.w = x0 * 2 + pitch * float(w.n - 1) + .62f; auto& m = t.marks;
    m.push_back(line(0, .05f, t.w, .05f));
    for (int i = 0; i < w.n; ++i) {
        const Syllable s = w.s[i]; const float x = x0 + pitch * float(i), low = .44f, high = .80f; const int a = s.c % 3, b = s.c / 3;
        const float post = a == 2 ? .50f : .12f, in = a == 2 ? -1.f : 1.f;
        m.push_back(line(x + post, .05f, x + post, low));
        if (a == 1) m.push_back(line(x + .50f, .05f, x + .50f, low));
        m.push_back(line(x + (a == 0 ? -.02f : a == 1 ? .02f : .20f), low, x + (a == 0 ? .42f : a == 1 ? .60f : .64f), low));
        const float up = b == 1 ? .26f : b == 3 ? .36f : .31f;
        if (b) { m.push_back(line(x + up, low, x + up, high)); m.push_back(line(x + (b == 1 ? .02f : b == 2 ? .0f : .18f), high, x + (b == 1 ? .44f : b == 2 ? .62f : .60f), high)); }
        if (s.v == 1) m.push_back(line(x + post, .22f, x + post + in * .22f, low));
        if (s.v == 2) m.push_back(line(x + post, .27f, x + post + in * .22f, .05f));
        if (s.v == 3) m.push_back(line(x + post - .16f, .25f, x + post + .16f, .25f));
        const float head = b ? high : low, hx = x + (b ? up : post);
        if (s.e) m.push_back(line(hx, head, hx, head + .16f));
        if (s.e == 2) m.push_back(line(hx - .09f, head + .16f, hx + .09f, head + .16f));
    }
    return t;
}

// Rings (station people). One pair of broken rings per syllable, read from the outside in.
// Beginning: where the outer ring is open and how wide. Vowel: where the inner one is open. Ending: what is in the middle.
inline Text writeRings(const Word& w) {
    Text t; const float pitch = 1.08f; t.w = pitch * float(w.n - 1) + 1; auto& m = t.marks;
    for (int i = 0; i < w.n; ++i) {
        const Syllable s = w.s[i]; const float x = .5f + pitch * float(i), wide = s.c / 6 ? .18f : .055f, at = .25f - float(s.c % 6) / 6.f, in = .25f - float(s.v) * .25f;
        m.push_back(arc(x, .5f, .46f, at + wide, at + 1 - wide));
        m.push_back(arc(x, .5f, .28f, in + .11f, in + .89f));
        if (s.e == 1) m.push_back(ring(x, .5f, .07f));
        if (s.e == 2) m.push_back(line(x - .19f, .5f, x + .19f, .5f));
    }
    return t;
}
inline Text write(Script s, const Word& w) {
    if (!w.n) return {};
    return s == Script::Cord ? writeCord(w) : s == Script::Frames ? writeFrames(w) : writeRings(w);
}

// Numbers, the same for all peoples: one cord per digit, base six, highest on the left; as many knots as the digit, a loop for nothing.
// Only for an address, a price, a height, a year or a time.
inline Text writeNumber(uint32_t value) {
    int d[12], n = 0; do { d[n++] = int(value % 6); value /= 6; } while (value);
    Text t; const float pitch = .38f; t.w = pitch * float(n - 1) + .28f;
    for (int i = 0; i < n; ++i) {
        const float x = .14f + pitch * float(i); const int k = d[n - 1 - i];
        if (!k) { t.marks.push_back(line(x, 1, x, .63f)); t.marks.push_back(ring(x, .5f, .13f)); t.marks.push_back(line(x, .37f, x, 0)); continue; }
        t.marks.push_back(line(x, 1, x, 0));
        for (int j = 0; j < k; ++j) t.marks.push_back(line(x - .11f, .84f - .17f * float(j), x + .11f, .84f - .17f * float(j)));
    }
    return t;
}

// The carvers' way for years cut in stone: a post per digit on one ground beam, a short beam towards the reader's right for each unit; an empty doorway for nothing.
inline Text writeNumberFrames(uint32_t value) {
    int d[12], n = 0; do { d[n++] = int(value % 6); value /= 6; } while (value);
    Text t; const float pitch = .50f; t.w = pitch * float(n); t.marks.push_back(line(0, 0, t.w, 0));
    for (int i = 0; i < n; ++i) {
        const float x = .10f + pitch * float(i); const int k = d[n - 1 - i];
        if (!k) { t.marks.push_back(line(x, 0, x, .55f)); t.marks.push_back(line(x + .28f, 0, x + .28f, .55f)); t.marks.push_back(line(x - .05f, .55f, x + .33f, .55f)); continue; }
        t.marks.push_back(line(x, 0, x, 1));
        for (int j = 0; j < k; ++j) t.marks.push_back(line(x, .94f - .17f * float(j), x + .27f, .94f - .17f * float(j)));
    }
    return t;
}

// ---- trades: word and picture, in the order of open_rooms::TRADES --------------------------------------------
constexpr int TRADES_DRAWN = 28;
inline const char* const TRADE_WORD[TRADES_DRAWN] = {
    "pa-ro", "gi-ma", "ti-lun", "ko-dar", "lu-mi", "sa-vo-ti", "ha-ri", "du-pa", "hi-su", "mo-kar",
    "ra-do", "ko-ran", "ti-san", "mo-pi", "go-to-ro", "du-ma", "vi-ku", "no-li-ha",
    "su-pan", "hi-sa", "pa-lin", "ta-ku", "ro-gu", "gu-mur", "do-lon", "si-ro", "ha-kin", "ka-ru-do"};
inline Word tradeWord(int trade) {
    return trade < 0 || trade >= TRADES_DRAWN ? Word{} : spell(TRADE_WORD[trade]);
}

struct Pen {
    std::vector<Mark> m;
    void l(float a, float b, float c, float d) { m.push_back(line(a, b, c, d)); }
    void a(float x, float y, float r, float from, float to) { m.push_back(arc(x, y, r, from, to)); }
    void o(float x, float y, float r) { m.push_back(ring(x, y, r)); }
    void rail() { l(-.46f, .42f, .46f, .42f); }                                   // shop: the goods hang from a line
    void hook() { l(0, .50f, 0, .43f); a(0, .38f, .05f, -.45f, .25f); }            // store: the hoist
    void ground() { l(-.46f, -.44f, .46f, -.44f); }
    void steam(float x, float y) { a(x + .05f, y + .05f, .05f, .25f, .75f); a(x + .05f, y + .15f, .05f, -.25f, .25f); }
    void fish(float x, float y, float s) {                                       // lying, head left
        a(x, y - .17f * s, .30f * s, .10f, .40f); a(x, y + .17f * s, .30f * s, .60f, .90f);
        l(x + .24f * s, y, x + .42f * s, y + .13f * s); l(x + .24f * s, y, x + .42f * s, y - .13f * s); l(x + .42f * s, y + .13f * s, x + .42f * s, y - .13f * s);
    }
    void hammer(float x, float y) { l(x, y, x + .24f, y - .24f); l(x - .09f, y - .07f, x + .07f, y + .09f); }
};

inline std::vector<Mark> picture(int trade) {
    Pen p;
    switch (trade) {
    case 0: p.rail(); for (int i = -1; i < 2; ++i) { const float x = .31f * float(i), y = i ? -.02f : -.24f; p.l(x, .42f, x, y + .13f); p.a(x, y, .13f, 0, .5f); p.l(x - .13f, y, x + .13f, y); } break;
    case 1: p.l(-.36f, .10f, -.20f, -.44f); p.l(-.04f, .10f, -.20f, -.44f); p.a(-.20f, .06f, .165f, .04f, .46f); p.l(-.20f, .22f, -.32f, .44f); p.l(-.20f, .22f, -.20f, .48f); p.l(-.20f, .22f, -.08f, .44f); p.o(.24f, -.26f, .17f); p.o(.24f, .12f, .15f); break;
    case 2: p.o(-.28f, .26f, .16f); p.o(-.28f, .26f, .05f); p.l(-.28f, .42f, .40f, .42f); p.l(.40f, .42f, .40f, -.34f); p.l(-.12f, .24f, -.12f, -.34f); p.a(-.033f, -.34f, .087f, .5f, 1.f); p.a(.14f, -.34f, .087f, 0, .5f); p.a(.313f, -.34f, .087f, .5f, 1.f); p.l(.06f, .28f, .06f, -.20f); p.l(.23f, .28f, .23f, -.12f); break;
    case 3: p.l(-.28f, .12f, -.28f, -.26f); p.l(.28f, .12f, .28f, -.26f); p.a(-.18f, -.26f, .10f, .5f, .75f); p.a(.18f, -.26f, .10f, .75f, 1.f); p.l(-.18f, -.36f, .18f, -.36f); p.l(-.34f, .12f, .34f, .12f); p.a(0, .02f, .27f, .07f, .43f); p.o(0, .36f, .06f); p.a(-.32f, -.04f, .09f, .25f, .75f); p.a(.32f, -.04f, .09f, -.25f, .25f); break;
    case 4: p.l(-.20f, -.44f, .20f, -.44f); p.l(-.20f, -.44f, -.10f, -.26f); p.l(.20f, -.44f, .10f, -.26f); p.l(-.16f, -.26f, .16f, -.26f); p.a(0, -.04f, .20f, .60f, .90f); p.a(0, -.04f, .20f, -.10f, .12f); p.a(0, -.04f, .20f, .38f, .60f); p.l(-.146f, .10f, -.09f, .46f); p.l(.146f, .10f, .09f, .46f); p.l(-.05f, -.10f, 0, .12f); p.l(.05f, -.10f, 0, .12f); p.a(0, -.10f, .05f, .5f, 1.f); break;
    case 5: p.l(0, .20f, 0, -.32f); p.l(0, .20f, -.44f, .32f); p.l(0, .20f, .44f, .32f); p.l(-.44f, .32f, -.44f, -.20f); p.l(.44f, .32f, .44f, -.20f); p.l(-.44f, -.20f, 0, -.32f); p.l(.44f, -.20f, 0, -.32f); p.l(-.34f, .14f, -.10f, .075f); p.l(-.34f, -.01f, -.10f, -.075f); p.l(.34f, .14f, .10f, .075f); p.l(.34f, -.01f, .10f, -.075f); break;
    case 6: p.rail(); for (int i = -1; i < 2; i += 2) { const float x = .22f * float(i); p.l(x, .42f, x, .30f); p.l(x, .30f, x - .13f, .02f); p.l(x, .30f, x + .13f, .02f); p.l(x - .13f, .02f, x, -.26f); p.l(x + .13f, .02f, x, -.26f); p.l(x, -.26f, x - .11f, -.42f); p.l(x, -.26f, x + .11f, -.42f); p.l(x - .07f, .04f, x + .07f, .04f); } break;
    case 7: p.a(-.18f, -.16f, .22f, .32f, 1.18f); p.l(-.275f, .04f, -.26f, .32f); p.l(-.085f, .04f, -.10f, .32f); p.l(-.26f, .32f, -.03f, .36f); p.a(-.34f, .12f, .12f, .20f, .72f); p.l(.12f, -.16f, .46f, -.16f); p.a(.29f, -.16f, .17f, .5f, 1.f); p.l(.21f, -.38f, .37f, -.38f); break;
    case 8: p.l(-.30f, .44f, .06f, -.12f); p.l(-.11f, .48f, .02f, -.12f); p.l(.11f, .48f, -.02f, -.12f); p.l(.30f, .44f, -.06f, -.12f); p.l(-.11f, -.10f, .11f, -.10f); p.l(-.11f, -.18f, .11f, -.18f); p.l(-.05f, -.18f, -.14f, -.44f); p.l(.05f, -.18f, .14f, -.44f); p.a(-.25f, .20f, .12f, .15f, .65f); p.a(.25f, .20f, .12f, -.15f, .35f); break;
    case 9: p.rail(); p.l(-.38f, .30f, -.38f, -.30f); p.l(-.22f, .30f, -.22f, -.10f); p.l(-.38f, .30f, -.22f, .30f); p.a(-.22f, -.24f, .14f, 0, .25f); p.l(-.08f, -.24f, -.08f, -.30f); p.l(-.38f, -.30f, -.08f, -.30f); p.l(-.30f, .42f, -.30f, .30f); p.l(.24f, .42f, .24f, .28f); p.l(.24f, .28f, .06f, .14f); p.l(.24f, .28f, .42f, .14f); p.l(.13f, .195f, .10f, -.34f); p.l(.35f, .195f, .38f, -.34f); p.l(.10f, -.34f, .38f, -.34f); p.l(.24f, .28f, .24f, -.34f); break;
    case 10: p.l(-.42f, -.26f, .34f, -.26f); p.l(-.42f, -.26f, -.42f, -.04f); p.l(-.42f, -.04f, .30f, -.04f); p.l(.30f, -.04f, .34f, -.26f); p.l(-.06f, -.04f, .06f, .20f); p.a(.22f, .02f, .09f, -.05f, .5f); p.a(-.18f, .16f, .15f, -.20f, .55f); p.a(-.18f, .16f, .07f, 0, .8f); p.ground(); break;
    case 11: p.l(-.30f, -.02f, .24f, -.02f); p.a(.24f, .12f, .14f, .75f, .92f); p.l(-.30f, -.02f, -.30f, -.12f); p.l(-.30f, -.12f, -.08f, -.18f); p.l(.20f, -.12f, .08f, -.18f); p.l(.33f, .01f, .20f, -.12f); p.l(-.08f, -.18f, -.08f, -.32f); p.l(.08f, -.18f, .08f, -.32f); p.l(-.24f, -.44f, -.08f, -.32f); p.l(.24f, -.44f, .08f, -.32f); p.l(-.24f, -.44f, .24f, -.44f); p.hammer(-.16f, .36f); break;
    case 12: p.o(-.32f, -.32f, .10f); p.o(-.08f, -.32f, .10f); p.l(-.27f, -.23f, -.06f, .24f); p.l(-.13f, -.23f, -.34f, .24f); p.l(.36f, .40f, .20f, -.40f); p.a(.35f, .44f, .04f, 0, 1); p.a(.24f, .36f, .11f, .20f, .75f); p.a(.24f, .14f, .11f, -.25f, .25f); break;
    case 13: p.l(-.42f, -.34f, .10f, -.34f); p.a(.02f, -.24f, .13f, -.12f, .20f); p.l(.06f, -.11f, -.18f, .02f); p.l(-.18f, .02f, -.18f, .22f); p.l(-.42f, .22f, -.18f, .22f); p.l(-.42f, .22f, -.42f, -.34f); p.o(-.30f, .10f, .04f); p.hammer(.16f, .36f); p.ground(); break;
    case 14: p.o(-.16f, -.10f, .19f); p.o(-.16f, -.10f, .06f); p.l(-.16f, .09f, -.16f, .18f); p.l(-.16f, -.29f, -.16f, -.38f); p.l(-.35f, -.10f, -.44f, -.10f); p.l(.03f, -.10f, .12f, -.10f); p.l(-.026f, .034f, .04f, .10f); p.l(-.294f, .034f, -.36f, .10f); p.l(-.026f, -.234f, .04f, -.30f); p.l(-.294f, -.234f, -.36f, -.30f); p.l(.16f, .20f, .44f, .20f); p.l(.16f, .44f, .44f, .44f); p.l(.16f, .20f, .16f, .44f); p.l(.44f, .20f, .44f, .44f); p.l(.30f, .20f, .30f, -.06f); break;
    case 15: p.l(-.36f, -.14f, .36f, -.14f); p.l(0, -.14f, 0, -.38f); p.l(-.22f, -.38f, .22f, -.38f); p.a(0, .06f, .20f, .52f, .70f); p.a(0, .06f, .20f, .80f, .98f); p.l(-.199f, .035f, -.13f, .26f); p.l(.199f, .035f, .13f, .26f); p.a(-.06f, .28f, .07f, 0, .5f); p.a(.07f, .28f, .06f, .5f, 1.f); p.a(0, -.14f, .42f, .55f, .66f); break;
    case 16: p.l(-.16f, -.44f, .16f, -.44f); p.a(0, .06f, .40f, .5f, .68f); p.a(0, .06f, .40f, .82f, 1.f); p.l(-.40f, .06f, .40f, .06f); p.l(-.37f, -.10f, .37f, -.10f); p.l(-.30f, -.26f, .30f, -.26f); for (int i = -2; i < 3; ++i) p.l(.08f * float(i), -.44f, .20f * float(i), i & 1 ? .48f : .30f); break;
    case 17: p.a(-.20f, -.20f, .23f, .22f, 1.03f); p.a(.02f, .02f, .14f, -.20f, .45f); p.l(.09f, .14f, .34f, .39f); p.l(.14f, .09f, .39f, .34f); p.l(.27f, .46f, .46f, .27f); p.o(-.10f, -.10f, .06f); p.l(-.36f, -.24f, -.24f, -.36f); break;      // at a slant, like every tool
    case 18: p.l(-.42f, -.06f, .42f, -.06f); p.a(0, -.06f, .34f, .5f, 1.f); p.l(-.14f, -.44f, .14f, -.44f); p.l(.10f, -.06f, .36f, .28f); p.o(.39f, .33f, .06f); p.steam(-.26f, .06f); p.steam(-.06f, .10f); break;
    case 19: p.o(-.04f, -.16f, .24f); p.l(.17f, -.22f, .36f, .06f); p.l(.36f, .06f, .44f, .06f); p.a(-.30f, -.12f, .13f, .18f, .78f); p.l(-.16f, .10f, .08f, .10f); p.o(-.04f, .14f, .035f); p.l(-.18f, -.42f, .10f, -.42f); p.steam(.32f, .16f); break;
    case 20: p.l(-.42f, .02f, -.10f, .02f); p.l(-.42f, .02f, -.38f, -.32f); p.l(-.10f, .02f, -.14f, -.32f); p.l(-.38f, -.32f, -.14f, -.32f); p.a(-.10f, -.12f, .08f, -.25f, .22f); p.a(.24f, -.32f, .20f, 0, .5f); p.l(.04f, -.32f, .44f, -.32f); p.l(.17f, -.26f, .21f, -.16f); p.l(.27f, -.26f, .31f, -.16f); p.steam(-.36f, .12f); p.steam(-.22f, .16f); p.ground(); break;
    case 21: p.l(-.46f, -.30f, .46f, -.30f); p.l(-.46f, -.30f, -.34f, -.12f); p.l(.46f, -.30f, .34f, -.12f); p.l(-.34f, -.12f, .34f, -.12f); p.l(-.28f, -.20f, -.08f, -.20f); p.l(-.25f, -.20f, -.18f, .12f); p.l(-.11f, -.20f, -.18f, .12f); p.o(-.18f, .20f, .08f); p.l(.08f, -.20f, .28f, -.20f); p.l(.10f, -.20f, .10f, .20f); p.l(.26f, -.20f, .26f, .20f); p.l(.06f, .20f, .30f, .20f); p.l(.18f, .20f, .18f, .34f); break;
    case 22: p.hook(); p.ground(); for (int i = -1; i < 2; ++i) p.o(.25f * float(i), -.32f, .115f); for (int i = -1; i < 2; i += 2) p.o(.125f * float(i), -.105f, .115f); p.o(0, .11f, .115f); p.l(-.46f, -.44f, -.46f, -.16f); p.l(.46f, -.44f, .46f, -.16f); break;
    case 23: p.hook(); p.ground(); p.l(-.36f, -.44f, -.28f, .06f); p.l(.36f, -.44f, .28f, .06f); p.l(-.28f, .06f, .28f, .06f); p.l(-.28f, .06f, -.38f, .18f); p.l(.28f, .06f, .38f, .18f); p.l(0, -.36f, 0, -.04f); for (int i = 0; i < 3; ++i) { const float y = -.28f + .09f * float(i); p.l(0, y, -.09f, y + .07f); p.l(0, y, .09f, y + .07f); } break;
    case 24: p.hook(); p.ground(); p.a(.623f, -.10f, .883f, .441f, .559f); p.a(-.623f, -.10f, .883f, -.059f, .059f); p.l(-.20f, .22f, .20f, .22f); p.l(-.20f, -.42f, .20f, -.42f); p.l(-.25f, .06f, .25f, .06f); p.l(-.25f, -.26f, .25f, -.26f); p.l(.24f, -.32f, .38f, -.32f); p.l(.31f, -.32f, .31f, -.22f); p.o(.38f, -.385f, .03f); break;      // standing, with a tap
    case 25: p.hook(); for (int i = 1; i < 3; ++i) { const float r = .11f * float(i); p.a(0, .10f, r, 0, .5f); p.a(0, -.22f, r, .5f, 1.f); p.l(-r, .10f, -r, -.22f); p.l(r, .10f, r, -.22f); } for (int i = 0; i < 3; ++i) p.l(-.29f, -.12f + .07f * float(i), .29f, -.09f + .07f * float(i)); p.l(.29f, .05f, .42f, -.16f); p.l(.42f, -.16f, .36f, -.40f); break;      // a hank, bound in the middle
    case 26: p.hook(); p.ground(); p.fish(-.06f, .16f, 1.f); p.l(-.30f, -.06f, .30f, -.06f); p.l(-.30f, -.06f, -.30f, -.44f); p.l(.30f, -.06f, .30f, -.44f); p.l(-.18f, -.14f, -.06f, -.28f); p.l(.02f, -.20f, .16f, -.36f); break;
    case 27: p.hook(); p.ground(); p.l(-.42f, .06f, .42f, .06f); p.l(-.42f, .06f, -.42f, -.44f); p.l(.42f, .06f, .42f, -.44f); p.l(0, .33f, -.30f, .06f); p.l(0, .33f, .30f, .06f); p.l(0, -.36f, 0, -.04f); p.l(0, -.04f, -.12f, -.17f); p.l(0, -.04f, .12f, -.17f); p.l(-.42f, -.34f, -.24f, -.34f); p.l(.24f, -.34f, .42f, -.34f); break;
    default: break;
    }
    return p.m;
}

}  // namespace civ::n2
