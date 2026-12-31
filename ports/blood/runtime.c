#define _GNU_SOURCE
// Where Blood's own checks end the program. The C++ has none of them, so none is ever met.
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/resource.h>
#include <unistd.h>

#define END(NAME) _Noreturn void NAME(const char* where) { fprintf(stderr, "%s %s\n", #NAME, where ? where : ""); abort(); }
END(__blood_trap_requires_violation)
END(__blood_trap_assertion_failed)
END(__blood_trap_bounds_check)
void __blood_blame(const void* a, const void* b, int c) { (void)a, (void)b, (void)c; }

// The game's threads need more room for their stacks than Linux gives by itself: 64 MB, as in the C++ program.
__attribute__((constructor)) static void room(void) {
    struct rlimit r;
    if (!getrlimit(RLIMIT_STACK, &r) && r.rlim_cur < 64 << 20) { r.rlim_cur = 64 << 20; setrlimit(RLIMIT_STACK, &r); }
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 64 << 20);
    pthread_setattr_default_np(&a);
    pthread_attr_destroy(&a);
}
