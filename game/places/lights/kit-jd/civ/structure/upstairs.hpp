// Real rooms behind some windows of the kit's upper storeys: a hollow bay with furniture of home-rooms.hpp, a door, things on the walls, curtains, one or more lamps.
// The other windows keep the kit's rooms of rooms.hpp. put-shops.py wires it in: the bay's solid filling is left out, its panes are marked as clear glass (civ-glass.hpp).
// Room frame: x across (3 m between the walls), z = 0 its middle, window wall at z = -1.75, back wall at z = 1.55, 2.9 m high.
#ifndef CIV_UPSTAIRS      // a guard by name: the same file may lie in the kit and beside the homes
#define CIV_UPSTAIRS
#include "home-rooms.hpp"
#include "civ-glass.hpp"
#include <map>
namespace civ {
struct Upstairs {
    static constexpr int VERSIONS = 6, CLOTHS = 5; enum Use { Living, Sleep, Kitchen, USES };
    std::vector<int> room[USES]; int veil[CLOTHS][4]; std::map<int, int> known;      // known: part -> use; the engine finds the rooms by it and gives them their hours
    static bool wanted(uint64_t house, int storey, int bay) { return dice(house, storey, bay).odds(.42f); }      // with the hours of civ-shops.hpp about one window in three is lit two hours after sunset
    static open_rooms::Dice dice(uint64_t house, int storey, int bay) { open_rooms::Dice d{house * 0x9E3779B97F4A7C15ull ^ (uint64_t(storey) << 32) ^ (uint64_t(bay) << 20) ^ 0x0B57ull}; d.next(); return d; }
    int at(uint64_t house, int storey, int bay, int use) const { open_rooms::Dice d = dice(house, storey, 99); const std::vector<int>& q = room[use == 1 ? Sleep : use == 2 ? Kitchen : Living]; return q.empty() ? -1 : q[size_t(d.n(int(q.size())) + bay) % q.size()]; }      // neighbours never the same
    int curtain(uint64_t house, int storey, int bay, int use) const { open_rooms::Dice d = dice(house, storey, bay); d.next(); d.next(); const int cloth = d.n(CLOTHS); const float q = d.u(); return veil[cloth][use == 1 ? (q < .5f ? 3 : q < .8f ? 1 : 0) : q < .12f ? 3 : q < .45f ? 1 : q < .8f ? 0 : 2]; }
    static bool washing(uint64_t house, int storey, int bay) { open_rooms::Dice d = dice(house, storey, bay); for (int i = 0; i < 5; ++i) d.next(); return d.odds(.35f); }

    template <class Lib, class CopyRoom> void make(Lib& lib, CopyRoom copy) {
        namespace h = home_rooms; Build b;
        for (uint32_t place = 0; place < 400; ++place) {
            bool full = true; for (const auto& q : room) full = full && int(q.size()) >= VERSIONS; if (full) break;
            h::Life c; c.street = 4713; c.place = place; c.mean = 3; c.dry = .4f; open_rooms::Dice d{c.street * 131 + place * 7}; d.next(); c.wealth = d.r(.15f, .9f); c.tidy = d.r(.2f, .95f); c.adults = 1 + d.n(2); c.children = d.n(3); c.old = d.odds(.3f) ? 1 : 0;
            std::vector<h::Floor> floors; const char* const USE[4] = {"living", "sleeping", "kitchen", "back_room"}; const int side = d.odds(.5f) ? 1 : 3; const float along = d.r(-.6f, .8f); for (int i = 0; i < 4; ++i) { h::Floor f; f.use = USE[i]; f.hx = 1.42f; f.hz = 1.48f; f.high = 2.9f; f.door = 2; f.window = 0; f.x = 20.f * float(i); if (i == 0 || i == 2) { f.stoveSide = side; f.su = side == 1 ? f.hx : -f.hx; f.sv = along; f.flueTop = 2.9f; } floors.push_back(f); }
            const h::Home home = h::make(c, floors);
            for (int i = 0; i < 3; ++i) { const h::Room& r = home.rooms[size_t(i)]; int beds = 0, cook = 0, wash = 0; for (const h::Piece& p : r.pieces) { wash += p.kind >= h::Kind::Washstand && p.kind <= h::Kind::Privy; beds += p.kind <= h::Kind::Bedroll; cook += p.kind >= h::Kind::Range && p.kind <= h::Kind::Worktop; }
                const int use = cook ? Kitchen : beds ? Sleep : Living; if (int(room[use].size()) >= VERSIONS || r.pieces.size() < 3 || r.lamps.empty() || wash) continue;      // bath and privy lie at the back of the house, not at the street
               
                open_rooms::Room o; for (const open_rooms::Body& q : r.bodies) if (q.shown != h::NIGHT) { o.bodies.push_back(q); o.bodies.back().shown = open_rooms::Shown::Always; }      // as it stands before bedtime
                walls(o, d, c.wealth, use); copy(b, o); const int part = lib.f.add(b.take()); room[use].push_back(part); known[part] = use; }
        }
        static constexpr int CLOTH[CLOTHS] = {Wool, Saffron, Clay, Olive, Bone};
        for (int k = 0; k < CLOTHS; ++k) for (int s = 0; s < 4; ++s) { veils(b, CLOTH[k], s); veil[k][s] = lib.f.add(b.take()); }
    }
    // Door in the middle of the back wall, pictures, a high shelf, hooks: seen from the lane the upper half of this wall is most of the room.
    static void walls(open_rooms::Room& r, open_rooms::Dice& d, float wealth, int use) {
        using open_rooms::Shape; using open_rooms::Stuff; using open_rooms::V3; const size_t furniture = r.bodies.size();
        const auto clear = [&](V3 c, V3 h) { for (size_t i = 0; i < furniture; ++i) { const V3 q = open_rooms::reach(r.bodies[i]), &p = r.bodies[i].c; if (std::abs(p.x - c.x) < q.x + h.x && std::abs(p.y - c.y) < q.y + h.y && std::abs(p.z - c.z) < q.z + h.z) return false; } return true; };
        const auto box = [&](Stuff m, V3 c, V3 h, float t) { r.bodies.push_back({c, h, 0, t, Shape::Box, m, open_rooms::Shown::Always, 0}); }; const float B = 1.55f, k = d.u(), k2 = d.u(); const Stuff wood = d.odds(.5f) ? Stuff::Wood : Stuff::DarkWood;
        box(wood, {0, 1.03f, B - .015f}, {.46f, 1.03f, .015f}, k); box(wood, {0, 1.02f, B - .035f}, {.40f, .98f, .008f}, k * .7f); r.bodies.push_back({{.33f, 1.02f, B - .06f}, {.026f, .026f, .026f}, 0, .5f, Shape::Ball, Stuff::Brass, open_rooms::Shown::Always, 0});
        for (int e : {-1, 1}) { const float x = float(e) * .98f, u = d.u(), t = d.u(), h = d.r(.14f, .24f), y = d.r(1.55f, 1.72f);
            if (u < .5f + .3f * wealth && clear({x, y, B - .02f}, {h * 1.2f, h, .02f})) { box(wood, {x, y, B - .010f}, {h * 1.25f, h, .010f}, k); box(t < .5f ? Stuff::Paper : Stuff::Cloth, {x, y, B - .022f}, {h * 1.25f - .03f, h - .03f, .003f}, t); }
            if ((use == Kitchen || d.odds(.6f)) && clear({x, 2.35f, B - .13f}, {.44f, .27f, .13f})) { box(wood, {x, 2.14f, B - .12f}, {.43f, .014f, .12f}, k2); for (int i = 0; i < 4; ++i) { const float a = d.r(.05f, .085f), hy = d.r(.06f, .15f), w = d.u(), px = x - .32f + .21f * float(i); const int what = d.n(4);
                if (what == 0) box(Stuff::Paper, {px, 2.154f + hy, B - .12f}, {a, hy, .08f}, w); else r.bodies.push_back({{px, 2.154f + hy, B - .12f}, {a, hy, a}, 0, w, Shape::CylY, what == 1 ? Stuff::Straw : what == 2 ? Stuff::Ceramic : Stuff::Brass, open_rooms::Shown::Always, 0}); } } }
        for (int e : {-1, 1}) { const float z = d.r(-.5f, .5f), t = d.u(), u = d.u(); const V3 c{float(e) * 1.485f, 1.62f, z}; if (u < .6f && clear(c, {.012f, .42f, .52f})) box(Stuff::Wool, c, {.010f, .40f, .50f}, t); }      // a woven hanging on a side wall
    }
    // Curtains before a window 1.5 m wide and 1.5 m high, x middle, y from its sill; style 0 pushed aside, 1 half drawn, 2 one side only, 3 drawn.
    static void veils(Build& b, int cloth, int style) {
        b.rod({-.86, 1.56, 0}, {.86, 1.56, 0}, .011, Dark); constexpr int FOLDS = 30;
        for (int i = 0; i < FOLDS; ++i) { const double u = (i + .5) / FOLDS, x = -.84 + 1.68 * u; const bool hangs = style == 3 || (style == 0 ? u < .15 || u > .85 : style == 1 ? u < .32 || u > .70 : u < .30); if (hangs) b.put(Cylinder, {x, .76, i & 1 ? .014 : -.014}, {.033, .79, .026}, cloth); }
    }
};
}  // namespace civ
#endif
