#define _POSIX_C_SOURCE 200809L
#include "common.h"

#include <errno.h>
#include <stdarg.h>
#include <unistd.h>

void die(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (p == NULL && n != 0)
        die("malloc(%zu) fehlgeschlagen", n);
    return p;
}

void *xcalloc(size_t count, size_t size)
{
    void *p = calloc(count, size);
    if (p == NULL && count != 0 && size != 0)
        die("calloc(%zu, %zu) fehlgeschlagen", count, size);
    return p;
}

long parse_long(const char *s, long min, const char *name)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0')
        die("Ungültiger Wert für %s: '%s'", name, s);
    if (v < min)
        die("%s muss >= %ld sein (erhalten: %ld)", name, min, v);
    return v;
}

double parse_double(const char *s, const char *name)
{
    char *end;
    errno = 0;
    double v = strtod(s, &end);
    if (errno != 0 || end == s || *end != '\0')
        die("Ungültiger Wert für %s: '%s'", name, s);
    return v;
}

timer_snapshot timer_now(void)
{
    timer_snapshot t;
    SYS_CHECK(clock_gettime(CLOCK_MONOTONIC, &t.wall));
    SYS_CHECK(clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t.cpu));
    return t;
}

static double ts_diff(struct timespec a, struct timespec b)
{
    return (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) * 1e-9;
}

double timer_wall_s(timer_snapshot s, timer_snapshot e) { return ts_diff(s.wall, e.wall); }
double timer_cpu_s(timer_snapshot s, timer_snapshot e) { return ts_diff(s.cpu, e.cpu); }

unsigned long busy_work(unsigned long iterations)
{
    /* einfacher LCG, nicht wegoptimierbar wegen Rückgabewert */
    unsigned long x = 88172645463325252UL;
    for (unsigned long i = 0; i < iterations; i++)
        x = x * 6364136223846793005UL + 1442695040888963407UL;
    return x;
}

void result_begin(void) { fputs("RESULT", stdout); }
void result_kv_str(const char *k, const char *v) { printf(" %s=%s", k, v); }
void result_kv_long(const char *k, long v) { printf(" %s=%ld", k, v); }
void result_kv_double(const char *k, double v) { printf(" %s=%.9f", k, v); }
void result_end(void) { fputc('\n', stdout); fflush(stdout); }

long logical_cpus(void)
{
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? n : 1;
}
