package engine

import "base:intrinsics"
import "core:math"
import "core:simd"

// The picture of ports/cpp/warmup.cpp. Every procedure takes the number of lanes as a compile-time parameter.

Vec :: struct($N: int) {
	x, y, z: #simd[N]f32,
}

@(private = "file")
all :: #force_inline proc "contextless" ($N: int, a: f32) -> #simd[N]f32 {
	return (#simd[N]f32)(a)
}

@(private = "file")
clamp01 :: #force_inline proc "contextless" (a: #simd[$N]f32) -> #simd[N]f32 {
	return simd.clamp(a, (#simd[N]f32)(0), (#simd[N]f32)(1))
}

@(private = "file")
dot :: #force_inline proc "contextless" (a, b: Vec($N)) -> #simd[N]f32 {
	return simd.fma(a.x, b.x, simd.fma(a.y, b.y, a.z * b.z))
}

// Value at a lattice corner, 0 to 1.
@(private = "file")
corner :: #force_inline proc "contextless" (x, y, z: #simd[$N]u32) -> #simd[N]f32 {
	U :: #simd[N]u32
	h := (x * U(0x8da6b343)) ~ (y * U(0xd8163841)) ~ (z * U(0xcb1ab31f))
	h = (h ~ simd.shr(h, U(15))) * U(0x2c1b3c6d)
	h ~= simd.shr(h, U(12))
	return (#simd[N]f32)((#simd[N]i32)(simd.shr(h, U(9)))) * (#simd[N]f32)(1.0 / 8388608.0)
}

// Value noise with its slope.
@(private = "file")
noise :: #force_inline proc "contextless" (p: Vec($N)) -> (value: #simd[N]f32, slope: Vec(N)) {
	F :: #simd[N]f32
	U :: #simd[N]u32
	fx, fy, fz := simd.floor(p.x), simd.floor(p.y), simd.floor(p.z)
	x, y, z := p.x - fx, p.y - fy, p.z - fz
	X, Y, Z := U((#simd[N]i32)(fx)), U((#simd[N]i32)(fy)), U((#simd[N]i32)(fz))
	u, v, w := x * x * (F(3) - F(2) * x), y * y * (F(3) - F(2) * y), z * z * (F(3) - F(2) * z)
	one := U(1)
	a, b := corner(X, Y, Z), corner(X + one, Y, Z)
	c, d := corner(X, Y + one, Z), corner(X + one, Y + one, Z)
	e, f := corner(X, Y, Z + one), corner(X + one, Y, Z + one)
	g, h := corner(X, Y + one, Z + one), corner(X + one, Y + one, Z + one)
	k1, k2, k3 := b - a, c - a, e - a
	k4, k5, k6 := a - b - c + d, a - c - e + g, a - b - e + f
	k7 := b - a + c - d + e - f - g + h
	slope.x = F(6) * x * (F(1) - x) * (k1 + k4 * v + k6 * w + k7 * v * w)
	slope.y = F(6) * y * (F(1) - y) * (k2 + k5 * w + k4 * u + k7 * w * u)
	slope.z = F(6) * z * (F(1) - z) * (k3 + k6 * u + k5 * v + k7 * u * v)
	value = a + k1 * u + k2 * v + k3 * w + k4 * u * v + k5 * v * w + k6 * w * u + k7 * u * v * w
	return
}

@(private = "file")
radius := [5]f64{10000e3, 16000e3, 1420e3, 14000e3, 11000e3}

@(private = "file")
draw_rows :: #force_inline proc "contextless" ($N: int, cam: ^Camera, out: ^[PICTURE_BYTES]u8, pair: int) #no_bounds_check {
	F :: #simd[N]f32
	q := cam.rot
	place := cam.pos / radius[cam.planet % 5]
	m := [9]f32 {
		f32(1 - 2 * (q.y * q.y + q.z * q.z)), f32(2 * (q.x * q.y + q.z * q.w)), f32(2 * (q.x * q.z - q.y * q.w)),
		f32(2 * (q.x * q.y - q.z * q.w)), f32(1 - 2 * (q.x * q.x + q.z * q.z)), f32(2 * (q.y * q.z + q.x * q.w)),
		f32(2 * (q.x * q.z + q.y * q.w)), f32(2 * (q.y * q.z - q.x * q.w)), f32(1 - 2 * (q.x * q.x + q.y * q.y)),
	}
	c := f32(place.x * place.x + place.y * place.y + place.z * place.z - 1)
	step := F(f32(math.tan(cam.fov_y / 2) * 2 / HEIGHT))
	o := Vec(N){F(f32(place.x)), F(f32(place.y)), F(f32(place.z))}
	sun := Vec(N){F(0.48), F(0.36), F(0.8)}
	lane := F(simd.indices(#simd[N]i32))
	none, one := F(0), F(1)

	red, green, blue: [2][WIDTH]f32 = ---, ---, ---
	for row in 0 ..< 2 {
		for left := 0; left < WIDTH; left += N {
			sum: Vec(N)
			for s in 0 ..< 16 {
				px := (lane + F(f32(left) + (f32(s % 4) + 0.5) * 0.25 - WIDTH / 2)) * step
				py := F(HEIGHT / 2 - f32(pair * 2 + row) - (f32(s / 4) + 0.5) * 0.25) * step
				d := Vec(N){F(m[0]) * px + F(m[3]) * py - F(m[6]), F(m[1]) * px + F(m[4]) * py - F(m[7]), F(m[2]) * px + F(m[5]) * py - F(m[8])}
				inv := one / simd.sqrt(dot(d, d))
				d = {d.x * inv, d.y * inv, d.z * inv}
				b := dot(o, d)
				under := b * b - F(c)
				ahead := simd.lanes_lt(b, none)
				hit := simd.lanes_gt(under, none) & ahead
				near := clamp01(one + under * F(6)) // glow of the air beside the planet
				near = simd.select(ahead, near * near * near, none)
				colour := Vec(N){near * F(0.10), near * F(0.22), near * F(0.45)}
				if simd.reduce_or(hit) != 0 {
					t := -b - simd.sqrt(simd.select(hit, under, none))
					p := Vec(N){o.x + d.x * t, o.y + d.y * t, o.z + d.z * t}
					tilt: Vec(N)
					height, size, often := none, F(0.5), F(3)
					#unroll for _ in 0 ..< 8 {
						n, slope := noise(Vec(N){p.x * often + F(17.5), p.y * often + F(31.25), p.z * often + F(5.75)})
						height += n * size
						tilt = {tilt.x + slope.x, tilt.y + slope.y, tilt.z + slope.z}
						size *= F(0.5)
						often *= F(2)
					}
					land := simd.lanes_gt(height, F(0.5))
					rough := simd.select(land, F(0.09), F(0.01))
					n := Vec(N){p.x - tilt.x * rough, p.y - tilt.y * rough, p.z - tilt.z * rough}
					light := clamp01(dot(n, sun) / simd.sqrt(dot(n, n))) * F(1.1) + F(0.01)
					high := clamp01((height - F(0.5)) * F(5))
					air := one + dot(p, d) // 0 looking straight down, 1 at the edge
					air = air * air * clamp01(dot(p, sun) * F(2) + F(0.2)) * F(0.6)
					colour.x = simd.select(hit, simd.select(land, F(0.10) + F(0.55) * high, F(0.02)) * light + air * F(0.35), colour.x)
					colour.y = simd.select(hit, simd.select(land, F(0.22) + F(0.38) * high, F(0.07)) * light + air * F(0.55), colour.y)
					colour.z = simd.select(hit, simd.select(land, F(0.05) + F(0.50) * high, F(0.20)) * light + air * F(0.95), colour.z)
				}
				sum = {sum.x + colour.x, sum.y + colour.y, sum.z + colour.z}
			}
			intrinsics.unaligned_store((^F)(&red[row][left]), simd.sqrt(clamp01(sum.x * F(0.0625))))
			intrinsics.unaligned_store((^F)(&green[row][left]), simd.sqrt(clamp01(sum.y * F(0.0625))))
			intrinsics.unaligned_store((^F)(&blue[row][left]), simd.sqrt(clamp01(sum.z * F(0.0625))))
		}
	}

	// BT.709, limited range.
	for row in 0 ..< 2 {
		y := out[(pair * 2 + row) * WIDTH:]
		for x in 0 ..< WIDTH {
			y[x] = u8(16.5 + 46.5594 * red[row][x] + 156.6288 * green[row][x] + 15.8118 * blue[row][x])
		}
	}
	cb := out[WIDTH * HEIGHT + pair * (WIDTH / 2):]
	cr := out[WIDTH * HEIGHT * 5 / 4 + pair * (WIDTH / 2):]
	mean :: #force_inline proc "contextless" (a: ^[2][WIDTH]f32, x: int) -> f32 #no_bounds_check {
		return 0.25 * (a[0][2 * x] + a[0][2 * x + 1] + a[1][2 * x] + a[1][2 * x + 1])
	}
	for x in 0 ..< WIDTH / 2 {
		R, G, B := mean(&red, x), mean(&green, x), mean(&blue, x)
		cb[x] = u8(128.5 - 25.6642 * R - 86.3358 * G + 112.0 * B)
		cr[x] = u8(128.5 + 112.0 * R - 101.7303 * G - 10.2697 * B)
	}
}

rows8 :: proc "contextless" (cam: ^Camera, out: ^[PICTURE_BYTES]u8, pair: int) {
	draw_rows(8, cam, out, pair)
}

@(enable_target_feature = "avx512f,avx512bw,avx512dq,avx512vl")
rows16 :: proc "contextless" (cam: ^Camera, out: ^[PICTURE_BYTES]u8, pair: int) {
	draw_rows(16, cam, out, pair)
}
