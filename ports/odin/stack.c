// The game's threads need more room for their stacks than Linux gives by itself: 32 MB, as in the C++ program.
#define _GNU_SOURCE
#include <pthread.h>
#include <sys/resource.h>
#include <unistd.h>

__attribute__((constructor)) static void room(void) {
    struct rlimit r;
    if (!getrlimit(RLIMIT_STACK, &r) && r.rlim_cur < 32 << 20) { r.rlim_cur = 32 << 20; setrlimit(RLIMIT_STACK, &r); }
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 32 << 20);
    pthread_setattr_default_np(&a);
    pthread_attr_destroy(&a);
}
