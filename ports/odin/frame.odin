package engine

// contracts/frame.h, byte for byte. The sizes are checked while compiling.
VERSION :: 2
WIDTH :: 1920
HEIGHT :: 1080
SLOTS :: 4
PICTURE_BYTES :: WIDTH * HEIGHT * 3 / 2

Mover :: struct {
	id, kind: u32,
	pos:      [3]f64,
	rot:      [4]f32,
	vel:      [3]f32,
	flags:    u32,
}

Camera :: struct {
	magic, version, lock, planet:     u32,
	number, input_ns:                 u64,
	time:                             f64,
	pos:                              [3]f64,
	rot:                              [4]f64, // x y z w
	fov_y:                            f64,
	world, heatmap, min_vms, max_vms: u32,
	mover_count, pad:                 u32,
	movers:                           [256]Mover,
}

Slot :: struct {
	number, camera, input_ns, done_ns: u64,
	time:                              f64,
	cpu_s:                             [6]f32,
	vms, pad:                          u32,
	pixels:                            [PICTURE_BYTES]u8,
}

Frame :: struct {
	magic, version, width, height, slots, wake: u32,
	newest:                                     u64,
	slot:                                       [SLOTS]Slot,
}

#assert(size_of(Mover) == 64)
#assert(size_of(Camera) == 16512)
#assert(size_of(Slot) == 72 + PICTURE_BYTES)
#assert(size_of(Frame) == 32 + SLOTS * size_of(Slot))
