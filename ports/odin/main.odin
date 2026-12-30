package engine

import "core:fmt"
import "core:os"
import "core:strings"
import "core:sync"
import "core:sys/info"
import "core:sys/linux"
import "core:thread"
import "core:time"

Rows :: #type proc "contextless" (cam: ^Camera, out: ^[PICTURE_BYTES]u8, pair: int)

// All cores take pairs of rows from one counter until none is left.
Crew :: struct {
	turn, busy: sync.Futex,
	next:       int,
	helpers:    int,
	rows:       Rows,
	cam:        ^Camera,
	out:        ^[PICTURE_BYTES]u8,
}
crew: Crew

work :: proc() {
	for {
		pair := sync.atomic_add(&crew.next, 1)
		if pair >= HEIGHT / 2 {return}
		crew.rows(crew.cam, crew.out, pair)
	}
}

help :: proc() {
	seen: u32
	for {
		sync.futex_wait(&crew.turn, seen)
		turn := u32(sync.atomic_load(&crew.turn))
		if turn == seen {continue}
		seen = turn
		work()
		if sync.atomic_sub(&crew.busy, 1) == 1 {sync.futex_signal(&crew.busy)}
	}
}

draw :: proc(cam: ^Camera, out: ^[PICTURE_BYTES]u8) {
	crew.cam, crew.out = cam, out
	sync.atomic_store(&crew.next, 0)
	sync.atomic_store(&crew.busy, sync.Futex(crew.helpers))
	sync.atomic_add(&crew.turn, 1)
	sync.futex_broadcast(&crew.turn)
	work()
	for {
		left := sync.atomic_load(&crew.busy)
		if left == 0 {return}
		sync.futex_wait(&crew.busy, u32(left))
	}
}

now :: proc(clock: linux.Clock_Id) -> u64 {
	t, _ := linux.clock_gettime(clock)
	return u64(t.time_sec) * 1e9 + u64(t.time_nsec)
}

share :: proc($T: typeid, path: string, write: bool) -> ^T {
	name := strings.clone_to_cstring(path, context.temp_allocator)
	fd, err := linux.open(name, {.RDWR, .CREAT} if write else {}, {.IRUSR, .IWUSR})
	if err != nil {return nil}
	defer linux.close(fd)
	if write && linux.ftruncate(fd, size_of(T)) != nil {return nil}
	at, bad := linux.mmap(0, size_of(T), {.READ, .WRITE} if write else {.READ}, {.SHARED}, fd)
	return nil if bad != nil else (^T)(at)
}

serve :: proc() -> int {
	folder := fmt.tprintf("%s/bench/", os.lookup_env("CPUW_SHM", context.temp_allocator) or_else "/dev/shm/cpuw")
	frame := share(Frame, strings.concatenate({folder, "frame"}), true)
	if frame == nil {return 1}
	shared: ^Camera
	for {
		shared = share(Camera, strings.concatenate({folder, "camera"}), false)
		if shared != nil {break}
		time.sleep(time.Millisecond)
	}
	frame.width, frame.height, frame.slots, frame.version, frame.magic = WIDTH, HEIGHT, SLOTS, VERSION, 0x43505546
	cam := new(Camera)
	seen: u32
	limit := linux.Time_Spec{time_nsec = 100e6}
	number := u64(1)
	for {
		lock := sync.atomic_load(&shared.lock)
		if lock & 1 == 1 {continue}
		if lock == seen {
			// Not core:sync: its futexes are private to one process, and the camera comes from another.
			linux.futex((^linux.Futex)(&shared.lock), linux.FUTEX_WAIT, {}, lock, &limit)
			continue
		}
		cam^ = shared^
		if sync.atomic_load(&shared.lock) != lock {continue}
		seen = lock
		slot := &frame.slot[number % SLOTS]
		sync.atomic_store(&slot.number, 0)
		cpu := now(.PROCESS_CPUTIME_ID)
		draw(cam, &slot.pixels)
		slot.cpu_s = {5 = f32(f64(now(.PROCESS_CPUTIME_ID) - cpu) * 1e-9)}
		slot.camera, slot.input_ns, slot.time, slot.vms, slot.done_ns = cam.number, cam.input_ns, cam.time, 1, now(.MONOTONIC)
		sync.atomic_store(&slot.number, number)
		sync.atomic_store(&frame.newest, number)
		number += 1
		sync.atomic_add(&frame.wake, 1)
		linux.futex((^linux.Futex)(&frame.wake), linux.FUTEX_WAKE, {}, max(i32))
	}
}

main :: proc() {
	narrow := os.get_env("CPUW_LANES", context.temp_allocator) == "8"
	crew.rows = rows16 if .avx512f in info.cpu_features() && !narrow else rows8
	crew.helpers = os.get_processor_core_count() - 1
	for _ in 0 ..< crew.helpers {thread.create_and_start(help)}

	if len(os.args) == 4 && os.args[1] == "draw" {
		data, err := os.read_entire_file(os.args[2], context.allocator)
		if err != nil || len(data) != size_of(Camera) {os.exit(1)}
		picture := new([PICTURE_BYTES]u8)
		best := max(u64)
		for _ in 0 ..< 20 {
			start := now(.MONOTONIC)
			draw((^Camera)(raw_data(data)), picture)
			best = min(best, now(.MONOTONIC) - start)
		}
		fmt.printfln("%.3f ms", f64(best) * 1e-6)
		if os.write_entire_file(os.args[3], picture[:]) != nil {os.exit(1)}
		os.exit(0)
	}
	os.exit(serve() if len(os.args) > 1 && os.args[1] == "serve" else 2)
}
