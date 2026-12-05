#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdbool.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_THREADS = 128, DEFAULT_INCREMENTS = 100000, REPEATS = 5 };

enum variant { UNPROTECTED, MUTEX, LOCAL };

struct counter {
    enum variant variant;
    unsigned long value;
    pthread_mutex_t mutex;
};

struct worker {
    struct counter *counter;
    unsigned long subtotal;
    unsigned long increments;
};

static void check_pthread(int error, const char *operation)
{
    if (error != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        exit(EXIT_FAILURE);
    }
}

static void *count(void *argument)
{
    struct worker *worker = argument;
    struct counter *counter = worker->counter;

    switch (counter->variant) {
    case UNPROTECTED:
        /* Intentionally racy when multiple workers increment this value. */
        for (unsigned long i = 0; i < worker->increments; ++i) {
            ++counter->value;
        }
        break;
    case MUTEX:
        for (unsigned long i = 0; i < worker->increments; ++i) {
            check_pthread(pthread_mutex_lock(&counter->mutex), "pthread_mutex_lock");
            ++counter->value;
            check_pthread(pthread_mutex_unlock(&counter->mutex), "pthread_mutex_unlock");
        }
        break;
    case LOCAL: {
        unsigned long local = 0;
        for (unsigned long i = 0; i < worker->increments; ++i) {
            ++local;
        }
        worker->subtotal = local;
        break;
    }
    }

    return NULL;
}

static double clock_seconds(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

static unsigned long run(enum variant variant, unsigned thread_count,
                         unsigned long increments, double *elapsed)
{
    struct counter counter = { .variant = variant };
    pthread_t threads[MAX_THREADS];
    struct worker workers[MAX_THREADS];

    if (variant == MUTEX) {
        check_pthread(pthread_mutex_init(&counter.mutex, NULL), "pthread_mutex_init");
    }

    unsigned started = 0;
    double begin = elapsed ? clock_seconds() : 0;
    int create_error = 0;
    for (; started < thread_count; ++started) {
        workers[started] = (struct worker){ .counter = &counter, .increments = increments };
        create_error = pthread_create(&threads[started], NULL, count, &workers[started]);
        if (create_error != 0) {
            break;
        }
    }

    for (unsigned i = 0; i < started; ++i) {
        check_pthread(pthread_join(threads[i], NULL), "pthread_join");
    }
    unsigned long actual = counter.value;
    if (variant == LOCAL) {
        for (unsigned i = 0; i < started; ++i) {
            actual += workers[i].subtotal;
        }
    }
    if (elapsed) {
        *elapsed = clock_seconds() - begin;
    }
    if (variant == MUTEX) {
        check_pthread(pthread_mutex_destroy(&counter.mutex), "pthread_mutex_destroy");
    }
    check_pthread(create_error, "pthread_create");
    return actual;
}

static bool parse_positive(const char *text, unsigned long *value)
{
    char *end;
    errno = 0;
    *value = strtoul(text, &end, 10);
    return text[0] >= '0' && text[0] <= '9' && *end == '\0'
           && errno == 0 && *value > 0;
}

static int compare_times(const void *left, const void *right)
{
    double a = *(const double *)left;
    double b = *(const double *)right;
    return (a > b) - (a < b);
}

static bool run_case(enum variant variant, const char *name, unsigned threads,
                     unsigned long increments)
{
    unsigned long expected = threads * increments;
    unsigned long actual = run(variant, threads, increments, NULL);
    printf("%-11s threads=%u N=%lu expected=%lu actual=%lu %s\n",
           name, threads, increments, expected, actual,
           actual == expected ? "match" : "mismatch");
    return actual == expected || variant == UNPROTECTED;
}

static bool benchmark(unsigned threads, unsigned long increments)
{
    const enum variant variants[] = { MUTEX, LOCAL };
    const char *names[] = { "mutex", "local" };
    double samples[2][REPEATS];
    unsigned long expected = threads * increments;

    for (unsigned repeat = 0; repeat < REPEATS; ++repeat) {
        for (unsigned offset = 0; offset < 2; ++offset) {
            unsigned method = (repeat + offset) % 2;
            if (run(variants[method], threads, increments, &samples[method][repeat]) != expected) {
                fprintf(stderr, "%s: incorrect result at %u threads\n", names[method], threads);
                return false;
            }
        }
    }
    for (unsigned method = 0; method < 2; ++method) {
        double *times = samples[method];
        qsort(times, REPEATS, sizeof times[0], compare_times);
        printf("%s threads=%u N=%lu %.3f [%.3f, %.3f] ms PASS\n",
               names[method], threads, increments, 1000 * times[REPEATS / 2],
               1000 * times[0], 1000 * times[REPEATS - 1]);
    }
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 4) {
        fprintf(stderr, "Usage: %s {unsafe|mutex|local|bench} [threads increments]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *name = argv[1];
    bool timing = strcmp(name, "bench") == 0;
    enum variant variant = UNPROTECTED;
    if (strcmp(name, "mutex") == 0) {
        variant = MUTEX;
    } else if (strcmp(name, "local") == 0) {
        variant = LOCAL;
    } else if (!timing && strcmp(name, "unsafe") != 0) {
        fprintf(stderr, "Unknown variant: %s\n", name);
        return EXIT_FAILURE;
    }

    unsigned long threads = 0;
    unsigned long increments = DEFAULT_INCREMENTS;
    if (argc == 4 && (!parse_positive(argv[2], &threads) || threads > MAX_THREADS
                      || !parse_positive(argv[3], &increments)
                      || increments > ULONG_MAX / threads)) {
        fprintf(stderr, "Expected 1–%d threads and a positive increment count with no total overflow.\n",
                MAX_THREADS);
        return EXIT_FAILURE;
    }
    if (threads != 0) {
        bool passed = timing ? benchmark((unsigned)threads, increments)
                             : run_case(variant, name, (unsigned)threads, increments);
        return passed ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    bool passed = true;
    for (unsigned count = 1; count <= 8; count *= 2) {
        bool current = timing ? benchmark(count, increments)
                              : run_case(variant, name, count, increments);
        passed = passed && current;
    }
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
