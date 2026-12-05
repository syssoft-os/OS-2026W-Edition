#define _POSIX_C_SOURCE 200809L

#include <stdatomic.h>

#include "../aufgabe4/grid_support.h"

enum { INCREMENTS = 100000, ITERATIONS = 20, REPEATS = 5 };

struct spin_barrier {
    unsigned participants;
    atomic_uint arrived;
    atomic_ulong generation;
};

static void spin_barrier_init(struct spin_barrier *barrier, unsigned count)
{
    barrier->participants = count;
    atomic_init(&barrier->arrived, 0);
    atomic_init(&barrier->generation, 0);
}

static void wait_spinning(void *context)
{
    struct spin_barrier *barrier = context;
    unsigned long generation = atomic_load(&barrier->generation);
    if (atomic_fetch_add(&barrier->arrived, 1) + 1 == barrier->participants) {
        atomic_store(&barrier->arrived, 0);
        atomic_fetch_add(&barrier->generation, 1);
    } else {
        while (atomic_load(&barrier->generation) == generation) {
            /* Poll until the last arrival advances the generation. */
        }
    }
}

struct counter_job {
    pthread_mutex_t mutex;
    atomic_flag spin;
    unsigned long value;
    unsigned participants;
    bool spinning;
    bool uneven;
};

static void increment_counter(void *context, unsigned index)
{
    struct counter_job *job = context;
    unsigned long increments = INCREMENTS;
    if (job->uneven && job->participants > 1) {
        unsigned long total = (unsigned long)job->participants * INCREMENTS;
        unsigned long heavy = total / 2;
        unsigned long remaining = total - heavy;
        unsigned peers = job->participants - 1;
        increments = index == 0 ? heavy
                     : remaining * index / peers - remaining * (index - 1) / peers;
    }

    if (job->spinning) {
        for (unsigned long i = 0; i < increments; ++i) {
            while (atomic_flag_test_and_set(&job->spin)) {
                /* Retry until the previous owner clears the flag. */
            }
            ++job->value;
            atomic_flag_clear(&job->spin);
        }
    } else {
        for (unsigned long i = 0; i < increments; ++i) {
            check_pthread(pthread_mutex_lock(&job->mutex), "pthread_mutex_lock");
            ++job->value;
            check_pthread(pthread_mutex_unlock(&job->mutex), "pthread_mutex_unlock");
        }
    }
}

struct timing {
    double elapsed;
    double cpu;
};

static struct timing read_clocks(void)
{
    return (struct timing){
        .elapsed = clock_seconds(CLOCK_MONOTONIC),
        .cpu = clock_seconds(CLOCK_PROCESS_CPUTIME_ID)
    };
}

static struct timing timed_team(unsigned count, void (*work)(void *, unsigned), void *job)
{
    struct timing start = read_clocks();
    run_team(count, work, job);
    struct timing end = read_clocks();
    return (struct timing){ end.elapsed - start.elapsed, end.cpu - start.cpu };
}

static bool counter_trial(unsigned count, bool uneven, bool spinning, struct timing *timing)
{
    struct counter_job job = {
        .spin = ATOMIC_FLAG_INIT, .participants = count, .spinning = spinning, .uneven = uneven
    };
    if (!spinning) {
        check_pthread(pthread_mutex_init(&job.mutex, NULL), "pthread_mutex_init");
    }
    *timing = timed_team(count, increment_counter, &job);
    if (!spinning) {
        check_pthread(pthread_mutex_destroy(&job.mutex), "pthread_mutex_destroy");
    }
    unsigned long expected = (unsigned long)count * INCREMENTS;
    if (job.value != expected) {
        fprintf(stderr, "Counter mismatch: expected %lu, actual %lu\n", expected, job.value);
        return false;
    }
    return true;
}

static bool grid_trial(const struct grid *reference, double *first, double *second,
                       unsigned count, bool uneven, bool spinning, struct timing *timing)
{
    struct grid candidate = { .side = reference->side, .iterations = reference->iterations };
    initialize_grids(&candidate, first, second);
    struct spin_barrier spinning_barrier;
    struct grid_job job = {
        .grid = &candidate, .participants = count, .uneven = uneven
    };
    if (spinning) {
        spin_barrier_init(&spinning_barrier, count);
        job.wait = wait_spinning;
        job.barrier = &spinning_barrier;
    } else {
        barrier_init(&candidate.barrier, count);
        job.wait = wait_blocking;
        job.barrier = &candidate.barrier;
    }
    *timing = timed_team(count, parallel_grid, &job);
    if (!spinning) {
        barrier_destroy(&candidate.barrier);
    }
    return compare_grids(reference, &candidate);
}

static void print_timings(const char *name, const struct timing samples[REPEATS])
{
    double elapsed[REPEATS];
    double cpu[REPEATS];
    for (unsigned i = 0; i < REPEATS; ++i) {
        elapsed[i] = samples[i].elapsed * 1000;
        cpu[i] = samples[i].cpu * 1000;
    }
    qsort(elapsed, REPEATS, sizeof elapsed[0], compare_times);
    qsort(cpu, REPEATS, sizeof cpu[0], compare_times);
    printf("  %-8s elapsed %8.3f [%8.3f, %8.3f]  CPU %8.3f [%8.3f, %8.3f] ms\n",
           name, elapsed[REPEATS / 2], elapsed[0], elapsed[REPEATS - 1],
           cpu[REPEATS / 2], cpu[0], cpu[REPEATS - 1]);
}

static bool verify_mechanisms(void)
{
    struct timing ignored;
    bool passed = counter_trial(4, false, false, &ignored);
    if (!counter_trial(4, false, true, &ignored)) {
        passed = false;
    }

    double first[9], second[9], other_first[9], other_second[9];
    struct grid reference = { .side = 3, .iterations = 2000 };
    initialize_grids(&reference, first, second);
    sequential(&reference);
    for (unsigned count = 1; count <= 8; count *= 8) {
        for (unsigned method = 0; method < 2; ++method) {
            if (!grid_trial(&reference, other_first, other_second, count, false,
                            method == 1, &ignored)) {
                passed = false;
            }
        }
    }
    printf("Counter and reusable barriers with 1 or 8 grid workers: %s\n",
           passed ? "PASS" : "FAIL");
    return passed;
}

static bool compare_counters(unsigned count, bool uneven)
{
    struct timing samples[2][REPEATS];
    for (unsigned i = 0; i < REPEATS; ++i) {
        for (unsigned run = 0; run < 2; ++run) {
            unsigned method = (i + run) % 2;
            if (!counter_trial(count, uneven, method == 1, &samples[method][i])) {
                return false;
            }
        }
    }
    printf("\nCounter: threads=%u work=%s increments=%lu PASS\n", count,
           uneven ? "uneven" : "even", (unsigned long)count * INCREMENTS);
    print_timings("mutex", samples[0]);
    print_timings("spinlock", samples[1]);
    return true;
}

static bool compare_barriers(size_t side, unsigned count, bool uneven)
{
    size_t cells = side * side;
    double *storage = malloc(4 * cells * sizeof *storage);
    if (storage == NULL) {
        perror("malloc");
        return false;
    }
    struct grid reference = { .side = side, .iterations = ITERATIONS };
    initialize_grids(&reference, storage, storage + cells);
    sequential(&reference);

    struct timing samples[2][REPEATS];
    for (unsigned i = 0; i < REPEATS; ++i) {
        for (unsigned run = 0; run < 2; ++run) {
            unsigned method = (i + run) % 2;
            if (!grid_trial(&reference, storage + 2 * cells, storage + 3 * cells, count,
                            uneven, method == 1, &samples[method][i])) {
                free(storage);
                return false;
            }
        }
    }
    free(storage);
    printf("\nGrid: %zux%zu threads=%u work=%s iterations=%d PASS\n",
           side, side, count, uneven ? "uneven" : "even", ITERATIONS);
    print_timings("blocking", samples[0]);
    print_timings("spin", samples[1]);
    return true;
}

int main(int argc, char **argv)
{
    unsigned logical = 8;
    if (argc == 2) {
        char *end;
        errno = 0;
        long parsed = strtol(argv[1], &end, 10);
        if (errno != 0 || end == argv[1] || *end != '\0' || parsed < 1
            || parsed >= TEAM_MAX_THREADS) {
            fprintf(stderr, "Logical processor count must be an integer from 1 to %d.\n",
                    TEAM_MAX_THREADS - 1);
            return EXIT_FAILURE;
        }
        logical = (unsigned)parsed;
    } else if (argc != 1) {
        fputs("Usage: sync [logical-processors]\n", stderr);
        return EXIT_FAILURE;
    }

    if (!verify_mechanisms()) {
        return EXIT_FAILURE;
    }
    unsigned below = logical > 1 ? logical / 2 : 1;
    unsigned above = logical + (logical > 1 ? logical / 2 : 1);
    if (above > TEAM_MAX_THREADS) {
        above = TEAM_MAX_THREADS;
    }
    const unsigned counts[] = { below, logical, above };
    printf("Logical processors: %u. Times are medians [min, max] over %d trials.\n",
           logical, REPEATS);

    for (unsigned i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        if (i > 0 && counts[i] == counts[i - 1]) {
            continue;
        }
        for (unsigned distribution = 0; distribution < 2; ++distribution) {
            bool uneven = distribution == 1;
            if (!compare_counters(counts[i], uneven)
                || !compare_barriers(64, counts[i], uneven)
                || !compare_barriers(512, counts[i], uneven)) {
                return EXIT_FAILURE;
            }
        }
    }
    return EXIT_SUCCESS;
}
