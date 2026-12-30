// Rust's compiler makes these when it links a program. Here nothing is linked by it: memory comes from the C library.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

const uint8_t __rust_no_alloc_shim_is_unstable = 0, __rust_alloc_error_handler_should_panic = 0;

void *__rust_alloc(size_t size, size_t align) { return align <= 16 ? malloc(size) : aligned_alloc(align, (size + align - 1) / align * align); }
void *__rust_alloc_zeroed(size_t size, size_t align) {
    void *p = align <= 16 ? calloc(size, 1) : __rust_alloc(size, align);
    return p && align > 16 ? memset(p, 0, size) : p;
}
void __rust_dealloc(void *p, size_t size, size_t align) { free(p); }
void *__rust_realloc(void *p, size_t old, size_t align, size_t size) {
    if (align <= 16) return realloc(p, size);
    void *q = __rust_alloc(size, align);
    if (q) memcpy(q, p, old < size ? old : size), free(p);
    return q;
}
_Noreturn void __rust_alloc_error_handler(size_t size, size_t align) { abort(); }
