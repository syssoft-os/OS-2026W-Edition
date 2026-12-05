#define _POSIX_C_SOURCE 200809L

#include "grid_support.h"

enum { MAX_THREADS = 8, REPEATS = 5, BARRIER_ROUNDS = 2000 };

struct barrier_test {
    struct barrier barrier;
    bool uneven;
    unsigned arrival[MAX_THREADS];
    bool failed;
};

static void test_rounds(void *context, unsigned index)
{
    struct barrier_test *test = context;
    for (unsigned round = 1; round <= BARRIER_ROUNDS; ++round) {
        if (test->uneven && index == 0 && round % 20 == 0) {
            struct timespec delay = { .tv_nsec = 1000000 };
            while (nanosleep(&delay, &delay) != 0) {
                if (errno != EINTR) {
                    perror("nanosleep");
                    exit(EXIT_FAILURE);
                }
            }
        }
        test->arrival[index] = round;
        barrier_wait(&test->barrier);
        if (index == 0) {
            for (unsigned peer = 0; peer < test->barrier.participants; ++peer) {
                if (test->arrival[peer] != round) {
                    test->failed = true;
                }
            }
        }
        /* Prevent writes for the next round while the arrivals are inspected. */
        barrier_wait(&test->barrier);
    }
}

static bool verify_barrier(unsigned count, bool uneven)
{
    struct barrier_test test = { .uneven = uneven };
    barrier_init(&test.barrier, count);
    run_team(count, test_rounds, &test);
    bool passed = !test.failed && test.barrier.generation == 2UL * BARRIER_ROUNDS;
    barrier_destroy(&test.barrier);
    printf("Barrier: threads=%u rounds=%d uneven=%s %s\n", count, 2 * BARRIER_ROUNDS,
           uneven ? "yes" : "no", passed ? "PASS" : "FAIL");
    return passed;
}

static void run_blocking_grid(struct grid *grid, unsigned count)
{
    struct grid_job job = {
        .grid = grid, .participants = count, .wait = wait_blocking, .barrier = &grid->barrier
    };
    run_team(count, parallel_grid, &job);
}

static bool verify_small_grid(void)
{
    double first[9], second[9], other_first[9], other_second[9];
    struct grid reference = { .side = 3, .iterations = 3 };
    struct grid candidate = { .side = 3, .iterations = 3 };
    initialize_grids(&reference, first, second);
    initialize_grids(&candidate, other_first, other_second);
    sequential(&reference);
    barrier_init(&candidate.barrier, MAX_THREADS);
    run_blocking_grid(&candidate, MAX_THREADS);
    barrier_destroy(&candidate.barrier);

    /* The four fixed neighbors are 13, 47, 17 and 43. */
    bool passed = compare_grids(&reference, &candidate)
                  && fabs(candidate.current[4] - 30.0) <= tolerance;
    for (size_t i = 0; i < 9; ++i) {
        if (i != 4 && candidate.current[i] != first[i]) {
            passed = false;
        }
    }
    printf("Small grid: side=3 threads=%d iterations=3 %s\n", MAX_THREADS,
           passed ? "PASS" : "FAIL");
    return passed;
}

static bool benchmark(size_t side, unsigned iterations)
{
    size_t cells = side * side;
    double *storage = malloc(4 * cells * sizeof *storage);
    if (storage == NULL) {
        perror("malloc");
        return false;
    }

    struct grid reference = { .side = side, .iterations = iterations };
    struct grid candidate = { .side = side, .iterations = iterations };
    double serial[REPEATS];
    for (size_t i = 0; i < REPEATS; ++i) {
        initialize_grids(&reference, storage, storage + cells);
        double begin = clock_seconds(CLOCK_MONOTONIC);
        sequential(&reference);
        serial[i] = clock_seconds(CLOCK_MONOTONIC) - begin;
    }
    qsort(serial, REPEATS, sizeof serial[0], compare_times);
    double median = serial[REPEATS / 2];
    printf("\n%zux%zu, iterations=%u, sequential %.3f ms [%.3f, %.3f]\n",
           side, side, iterations, 1000 * median, 1000 * serial[0],
           1000 * serial[REPEATS - 1]);

    bool passed = true;
    for (unsigned count = 1; count <= MAX_THREADS; count *= 2) {
        double elapsed[REPEATS];
        bool matches = true;
        for (size_t i = 0; i < REPEATS; ++i) {
            initialize_grids(&candidate, storage + 2 * cells, storage + 3 * cells);
            barrier_init(&candidate.barrier, count);
            double begin = clock_seconds(CLOCK_MONOTONIC);
            run_blocking_grid(&candidate, count);
            elapsed[i] = clock_seconds(CLOCK_MONOTONIC) - begin;
            barrier_destroy(&candidate.barrier);
            if (!compare_grids(&reference, &candidate)) {
                matches = false;
            }
        }
        qsort(elapsed, REPEATS, sizeof elapsed[0], compare_times);
        double parallel_median = elapsed[REPEATS / 2];
        printf("  threads=%u %.3f ms [%.3f, %.3f] speedup=%.2fx %s\n", count,
               1000 * parallel_median, 1000 * elapsed[0], 1000 * elapsed[REPEATS - 1],
               median / parallel_median, matches ? "PASS" : "FAIL");
        passed = passed && matches;
    }
    free(storage);
    return passed;
}

int main(int argc, char **argv)
{
    unsigned iterations = 40;
    if (argc > 2) {
        fprintf(stderr, "Usage: grid [iterations, 1-10000]\n");
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        char *end;
        errno = 0;
        long value = strtol(argv[1], &end, 10);
        if (errno != 0 || end == argv[1] || *end != '\0' || value < 1 || value > 10000) {
            fprintf(stderr, "Iterations must be an integer from 1 to 10000.\n");
            return EXIT_FAILURE;
        }
        iterations = (unsigned)value;
    }

    bool single = verify_barrier(1, false);
    bool balanced = verify_barrier(MAX_THREADS, false);
    bool uneven = verify_barrier(MAX_THREADS, true);
    bool small = verify_small_grid();
    bool passed = single && balanced && uneven && small;
    const size_t sizes[] = { 96, 384, 768 };
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        if (!benchmark(sizes[i], iterations)) {
            passed = false;
        }
    }
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
