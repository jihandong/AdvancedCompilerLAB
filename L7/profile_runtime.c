#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>

// Exclude nested logging time in the single-threaded program.
static uint64_t log_ns;

static uint64_t monotonic_ns(void) {
    struct timespec now;
    int saved_errno = errno;
    int status = clock_gettime(CLOCK_MONOTONIC, &now);
    errno = saved_errno;

    if (status != 0)
        return UINT64_MAX;

    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
}

uint64_t l7_profile_begin(void) {
    uint64_t start_ns = monotonic_ns();
    return start_ns == UINT64_MAX ? UINT64_MAX : start_ns - log_ns;
}

void l7_profile_end(const char* function, uint64_t start_ns, const char* format, ...) {
    uint64_t end_ns = monotonic_ns();
    if (start_ns == UINT64_MAX || end_ns == UINT64_MAX)
        return;

    int saved_errno = errno;
    fprintf(stderr, "%s(", function);
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fprintf(stderr, "),%"PRIu64"\n", (end_ns - start_ns) - log_ns);
    errno = saved_errno;

    uint64_t print_ns = monotonic_ns();
    if (print_ns != UINT64_MAX)
        log_ns += print_ns - end_ns;
}
