// plat_thread_new_ex's stack size, on the real platform file (runtime/platform/linux.c or win32.c, built with the rest
// of the game left out): a request below PLAT_STACK_MIN gets PLAT_STACK_MIN, 0 gets PLAT_STACK_DEFAULT and a larger
// request is kept. Each thread asks the system how much stack it was given. Each thread also formats a long log-style
// line with a %.*s precision, the kind of line that overflowed a 128 KB stack on Linux (glibc's printf puts a work
// buffer that size on the stack); the size check is what guards the fix, the line shows the thread still runs.
// Built and run by tests/thread_stack_test.py.
#ifndef _WIN32
#define _GNU_SOURCE
#else
#define _WIN32_WINNT 0x0A00   // GetCurrentThreadStackLimits
#endif
#include <stdio.h>
#include <string.h>

#include "platform/platform.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <stdbool.h>
// the one SDL call linux.c makes
bool SDL_SetClipboardText(const char *text) { (void)text; return true; }
#endif

// the rest of the game's one call into the platform file's exit path
void rt_mods_shutdown(void) {}

static int failures, checks;
#define CHECK(cond, ...)                                                                                              \
    do {                                                                                                              \
        checks++;                                                                                                     \
        if (!(cond)) {                                                                                                \
            failures++;                                                                                               \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                               \
            printf(__VA_ARGS__);                                                                                      \
            printf("\n");                                                                                             \
        }                                                                                                             \
    } while (0)

#define LONG_LINE (60u << 10)

typedef struct {
    size_t stack;   // what the thread was given, as the system reports it
    int printed;    // characters the long %.*s produced
} Probe;

static size_t own_stack_size(void) {
#ifdef _WIN32
    ULONG_PTR lo, hi;
    GetCurrentThreadStackLimits(&lo, &hi);
    return (size_t)(hi - lo);
#else
    pthread_attr_t a;
    size_t n = 0;
    if (pthread_getattr_np(pthread_self(), &a)) return 0;
    pthread_attr_getstacksize(&a, &n);
    pthread_attr_destroy(&a);
    return n;
#endif
}

static void probe_main(void *arg) {
    Probe *p = arg;
    p->stack = own_stack_size();
    static char src[LONG_LINE + 1], dst[LONG_LINE + 16];
    memset(src, 'x', LONG_LINE);
    p->printed = snprintf(dst, sizeof dst, "log: %.*s", (int)LONG_LINE, src);
}

static Probe run(size_t request) {
    Probe p = {0};
    PlatThread *t = plat_thread_new_ex(probe_main, &p, "stack check", request);
    CHECK(t != NULL, "thread with %zu bytes did not start", request);
    if (t) plat_thread_join(t);
    return p;
}

int main(void) {
    // Windows reports the committed-plus-reserved range, which rounds to whole pages; Linux gives the size asked for.
    const size_t slack = 64u << 10;
    size_t requests[] = {1, 64u << 10, 128u << 10, 256u << 10, PLAT_STACK_MIN - 1};
    for (unsigned i = 0; i < sizeof requests / sizeof *requests; i++) {
        Probe p = run(requests[i]);
        CHECK(p.stack >= PLAT_STACK_MIN, "asked for %zu bytes, got %zu (minimum %u)", requests[i], p.stack, PLAT_STACK_MIN);
        CHECK(p.stack <= PLAT_STACK_MIN + slack, "asked for %zu bytes, got %zu: more than the minimum", requests[i], p.stack);
        CHECK(p.printed == (int)LONG_LINE + 5, "long line printed %d characters", p.printed);
    }
    Probe d = run(0);
    CHECK(d.stack >= PLAT_STACK_DEFAULT && d.stack <= PLAT_STACK_DEFAULT + slack, "0 gave %zu, not the default %u", d.stack,
          PLAT_STACK_DEFAULT);
    Probe big = run(PLAT_STACK_DEFAULT * 2);
    CHECK(big.stack >= PLAT_STACK_DEFAULT * 2 && big.stack <= PLAT_STACK_DEFAULT * 2 + slack, "a larger request was changed: %zu",
          big.stack);
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
