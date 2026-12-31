package by_hand
import "base:intrinsics"

// civ::Forest::trace of the towns whose stored parts have a tree of two: the nearest body on a ray, or any.
// The game tests one box after the other. Here both boxes below a node lie in one register each and are tested together, in the
// same f64 arithmetic and the same order, so every ray finds the same body.

@(private) D :: #simd[8]f64
@(private) D4 :: #simd[4]f64
@(private) P :: [3]f64
@(private) Meet :: #type proc "contextless" (solid: rawptr, o, d: ^P, from, to: f64, t: ^f64, n: ^P) -> bool
@(private) Dressed :: #type proc "contextless" (dress, mat: i32) -> i32
@(private) Trace :: #type proc "contextless" (forest: rawptr, which: i32, o, d: ^P, from: f64, h: ^Found, any: bool, key: u32) -> bool

@(private) List :: struct($T: typeid) {at, end, room: [^]T}
@(private) Forest :: struct($Load, $Gone: typeid) {part: List(Part(Load, Gone))}
@(private) Solid :: struct {c, u, v, w, h: P, kind, mat: i16, name: u32, s: [8]f64}
@(private) Copy :: struct {part: i32, at, u, v, w: P, sx, sy, sz: f64, seed: u32, dress: i32, house, name: u32}
@(private) Node :: struct {lo, hi: [3]f32, a, b: i32}  // a leaf holds -b bodies from a on
@(private) Part :: struct($Load, $Gone: typeid) {solid: List(Solid), copy: List(Copy), bed: List(u8), box: [2]P, load: Load, node: List(Node), order: List(i32), gone: Gone}  // Load: f64, Gone: bool, or None where a town's parts lack it
@(private) None :: struct {}
@(private) Found :: struct {t: f64, n: P, mat: i32, size: f64, key: u32, local, ln: P, ax: [3]P, hit: bool, id: i32, what: ^Solid, ld: P, owner, house: u32}
#assert(size_of(Solid) == 192 && offset_of(Solid, h) == 96 && offset_of(Solid, mat) == 122)
#assert(size_of(Copy) == 144 && offset_of(Copy, sx) == 104 && offset_of(Copy, name) == 140)
#assert(size_of(Node) == 32 && size_of(Part(f64, bool)) == 184 && offset_of(Part(f64, bool), node) == 128 && size_of(Part(None, bool)) == 176 && offset_of(Part(None, bool), order) == 144 && size_of(Part(None, None)) == 168)
#assert(size_of(Found) == 224 && offset_of(Found, ax) == 104 && offset_of(Found, what) == 184 && offset_of(Found, house) == 220)

@(private) most :: #force_inline proc "contextless" (a, b: $T) -> T { return intrinsics.simd_select(intrinsics.simd_lanes_gt(a, b), a, b) }

// A ray against boxes: for each axis the side where it enters and the one where it leaves. The far side is negated: then the
// largest lane is what counts on both sides.
@(private) Ray :: struct {o, i: D, back: #simd[8]u32}
@(private) sides :: #force_inline proc "contextless" (r: ^Ray, n: ^Node) -> D {
	#no_bounds_check {
		b := intrinsics.unaligned_load((^#simd[8]f32)(n))
		ahead := intrinsics.simd_shuffle(b, b, 0, 1, 2, 2, 3, 4, 5, 5)
		behind := intrinsics.simd_shuffle(b, b, 3, 4, 5, 5, 0, 1, 2, 2)
		return ((D)(intrinsics.simd_select(r.back, behind, ahead)) - r.o) * r.i
	}
}
// lanes 0, 1: where the ray enters the boxes x and y; 2, 3: where it leaves them, negated. span: from, from, -to, -to
@(private) enter :: #force_inline proc "contextless" (r: ^Ray, x, y: ^Node, span: D4) -> D4 {
	a, b := sides(r, x), sides(r, y)
	m := most(intrinsics.simd_shuffle(a, b, 0, 8, 2, 10, 4, 12, 6, 14), intrinsics.simd_shuffle(a, b, 1, 9, 3, 11, 5, 13, 7, 15))
	return most(most(intrinsics.simd_shuffle(m, m, 0, 1, 4, 5), intrinsics.simd_shuffle(m, m, 2, 3, 6, 7)), span)
}

@(private) unit :: #force_inline proc "contextless" (a: P) -> P { return a * (1 / max(intrinsics.sqrt((a.x * a.x + a.y * a.y) + a.z * a.z), 1e-18)) }
// a in the axes u, v, w that lie one behind the other from u on, over size
@(private) within_axes :: #force_inline proc "contextless" (u: ^[3]P, size: D4, a: P) -> D4 {
	x, y, z := D4{u[0].x, u[1].x, u[2].x, 0}, D4{u[0].y, u[1].y, u[2].y, 0}, D4{u[0].z, u[1].z, u[2].z, 0}
	return ((x * (D4)(a.x) + y * (D4)(a.y)) + z * (D4)(a.z)) / size
}
// civ::meet for a plain box
@(private) box :: #force_inline proc "contextless" (s: ^Solid, o, d: ^P, from, to: f64, t: ^f64, n: ^P) -> bool {
	size := D4{s.h.x, s.h.y, s.h.z, 1}
	p := within_axes((^[3]P)(&s.u), size, o^ - s.c)
	e := within_axes((^[3]P)(&s.u), size, d^)
	ahead := intrinsics.simd_lanes_gt(e, D4(0))
	e = intrinsics.simd_abs(e)
	p = intrinsics.simd_select(ahead, p, -p)
	along := intrinsics.simd_lanes_lt(e, D4(1e-15))  // to this side of the box: it is always or never between the two faces
	enter := intrinsics.simd_select(along, D4(-1e30), -((D4(1) + p) / e))
	leave := (D4(1) - p) / e
	leave = intrinsics.simd_select(along, intrinsics.simd_select(intrinsics.simd_lanes_gt(intrinsics.simd_abs(p), D4(1)), D4(-1e30), D4(1e30)), leave)
	x, y, z := intrinsics.simd_extract(enter, 0), intrinsics.simd_extract(enter, 1), intrinsics.simd_extract(enter, 2)
	b := min(1e30, intrinsics.simd_extract(leave, 0), intrinsics.simd_extract(leave, 1), intrinsics.simd_extract(leave, 2))
	k, a := 0, x
	if y > a { k, a = 1, y }
	if z > a { k, a = 2, z }
	if !(b > a) || a <= from || a >= to { return false }
	face: P
	face[k] = intrinsics.simd_extract((#simd[4]u64)(ahead), k) != 0 ? -1 : 1
	t^, n^ = a, unit((s.u * (face.x / s.h.x) + s.v * (face.y / s.h.y)) + s.w * (face.z / s.h.z))
	return true
}

@(private) turned :: #force_inline proc "contextless" (e: ^Copy, a: P) -> P { return (e.u * a.x + e.v * a.y) + e.w * a.z }

@(private) trace :: #force_inline proc "contextless" (forest: ^Forest($Load, $Gone), which: i32, o, d: ^P, from: f64, h: ^Found, any: bool, key: u32, self: Trace, meet: Meet, dressed: Dressed) -> bool #no_bounds_check {
	q := &forest.part.at[which]
	if q.node.at == q.node.end { return false }
	inv: P = ---
	for k in 0 ..< 3 { inv[k] = 1 / (abs(d[k]) < 1e-14 ? 1e-14 : d[k]) }
	r := Ray{D{o.x, o.y, o.z, o.z, o.x, o.y, o.z, o.z}, D{inv.x, inv.y, inv.z, inv.z, -inv.x, -inv.y, -inv.z, -inv.z}, {}}
	back: [3]u32 = {inv.x < 0 ? 0xffffffff : 0, inv.y < 0 ? 0xffffffff : 0, inv.z < 0 ? 0xffffffff : 0}
	r.back = {back.x, back.y, back.z, back.z, back.x, back.y, back.z, back.z}
	node := q.node.at
	span := D4{from, from, -h.t, -h.t}
	first := enter(&r, node, node, span)
	if intrinsics.simd_extract(first, 0) > -intrinsics.simd_extract(first, 2) { return false }

	Wait :: struct {t: f64, i: i32}
	wait: [65]Wait = ---
	n, i, found := 0, i32(0), false
	walk: for {
		c := &node[i]
		if c.b >= 0 {
			e := enter(&r, &node[c.a], &node[c.b], span)
			ta, tb := intrinsics.simd_extract(e, 0), intrinsics.simd_extract(e, 1)
			x, y := ta <= -intrinsics.simd_extract(e, 2), tb <= -intrinsics.simd_extract(e, 3)
			// the nearer box first. By branches: the processor guesses them and fetches the next boxes long before the numbers are there
			if x {
				if y {
					if ta <= tb { wait[n], i = {tb, c.b}, c.a } else { wait[n], i = {ta, c.a}, c.b }
					n += 1
				} else { i = c.a }
				continue walk
			}
			if y { i = c.b; continue walk }
		} else {
			for j in c.a ..< c.a - c.b {
				k := q.order.at[j]
				if k >= 0 {
					s, t, m, o1, d1 := &q.solid.at[k], f64(0), P{}, o^, d^
					if s.kind == 0 {
						if !box(s, o, d, from, h.t, &t, &m) { continue }
					} else if !meet(s, &o1, &d1, from, h.t, &t, &m) { continue }
					h.t, h.n, h.mat = t, m, i32(s.mat)
					h.size = max(s.h.x, s.h.y, s.h.z)
					h.key = s.mat == 45 || s.mat == 14 || s.mat == 0 ? key : key * 31 + s.name  // sheet, ashlar, lime
					h.local, h.what, h.ld, h.owner, h.ln = o^ + d^ * t, s, d^, key, m
					h.ax = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}
					h.hit, found = true, true
				} else {
					e, was := &q.copy.at[~k], h.t
					a := o^ - e.at
					size := D4{e.sx, e.sy, e.sz, 1}
					o1 := within_axes((^[3]P)(&e.u), size, a)
					d1 := within_axes((^[3]P)(&e.u), size, d^)
					if !self(forest, e.part, (^P)(&o1), (^P)(&d1), from, h, any, (key ~ e.seed) * 2654435761 + e.name) || !(h.t <= was) { continue }
					for &b in h.ax { b = turned(e, b) }
					h.n = unit(turned(e, {h.n.x / e.sx, h.n.y / e.sy, h.n.z / e.sz}))
					if e.dress != 0 { h.mat = dressed(e.dress, h.mat) }
					if e.house != 0 { h.house = e.house }
					found = true
				}
				if any { return true }
			}
			span = D4{from, from, -h.t, -h.t}
		}
		for {
			if n == 0 { return found }
			n -= 1
			if !(wait[n].t > h.t) { break }
		}
		i = wait[n].i
	}
}

// Each town has its own copy of the functions around it.
// uses meet_monostreet monostreet _ZN3civ4meetERKNS_5SolidENS_1PES3_ddRdRS3_
// uses dressed_monostreet monostreet _ZN3civ7dressedEii
// uses meet_hamlet hamlet _ZN3civ4meetERKNS_5SolidENS_1PES3_ddRdRS3_
// uses dressed_hamlet hamlet _ZN3civ7dressedEii
// uses meet_lights lights _ZN3civ4meetERKNS_5SolidENS_1PES3_ddRdRS3_
// uses dressed_lights lights _ZN3civ7dressedEii
// uses meet_cloud_ring cloud-ring _ZN3civ4meetERKNS_5SolidENS_1PES3_ddRdRS3_
// uses dressed_cloud_ring cloud-ring _ZN3civ7dressedEii
foreign {
	meet_monostreet :: proc "contextless" (solid: rawptr, o, d: ^P, from, to: f64, t: ^f64, n: ^P) -> bool ---
	dressed_monostreet :: proc "contextless" (dress, mat: i32) -> i32 ---
	meet_hamlet :: proc "contextless" (solid: rawptr, o, d: ^P, from, to: f64, t: ^f64, n: ^P) -> bool ---
	dressed_hamlet :: proc "contextless" (dress, mat: i32) -> i32 ---
	meet_lights :: proc "contextless" (solid: rawptr, o, d: ^P, from, to: f64, t: ^f64, n: ^P) -> bool ---
	dressed_lights :: proc "contextless" (dress, mat: i32) -> i32 ---
	meet_cloud_ring :: proc "contextless" (solid: rawptr, o, d: ^P, from, to: f64, t: ^f64, n: ^P) -> bool ---
	dressed_cloud_ring :: proc "contextless" (dress, mat: i32) -> i32 ---
}
@(export) trace_monostreet :: proc "contextless" (forest: rawptr, which: i32, o, d: ^P, from: f64, h: ^Found, any: bool, key: u32) -> bool { return trace((^Forest(f64, bool))(forest), which, o, d, from, h, any, key, trace_monostreet, meet_monostreet, dressed_monostreet) }
@(export) trace_hamlet :: proc "contextless" (forest: rawptr, which: i32, o, d: ^P, from: f64, h: ^Found, any: bool, key: u32) -> bool { return trace((^Forest(None, bool))(forest), which, o, d, from, h, any, key, trace_hamlet, meet_hamlet, dressed_hamlet) }
@(export) trace_lights :: proc "contextless" (forest: rawptr, which: i32, o, d: ^P, from: f64, h: ^Found, any: bool, key: u32) -> bool { return trace((^Forest(None, bool))(forest), which, o, d, from, h, any, key, trace_lights, meet_lights, dressed_lights) }
@(export) trace_cloud_ring :: proc "contextless" (forest: rawptr, which: i32, o, d: ^P, from: f64, h: ^Found, any: bool, key: u32) -> bool { return trace((^Forest(None, None))(forest), which, o, d, from, h, any, key, trace_cloud_ring, meet_cloud_ring, dressed_cloud_ring) }
