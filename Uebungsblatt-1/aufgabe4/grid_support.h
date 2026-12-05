#ifndef GRID_SUPPORT_H
#define GRID_SUPPORT_H

#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { TEAM_MAX_THREADS = 128 };

static const double tolerance = 1e-12;

struct barrier {
    pthread_mutex_t mutex;
    pthread_cond_t changed;
    unsigned participants;
    unsigned arrived;
    unsigned long generation;
};

static void check_pthread(int error, const char *operation)
{
    if (error != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        exit(EXIT_FAILURE);
    }
}

static void barrier_init(struct barrier *barrier, unsigned participants)
{
    barrier->participants = participants;
    barrier->arrived = 0;
    barrier->generation = 0;
    check_pthread(pthread_mutex_init(&barrier->mutex, NULL), "pthread_mutex_init");
    check_pthread(pthread_cond_init(&barrier->changed, NULL), "pthread_cond_init");
}

static void barrier_wait(struct barrier *barrier)
{
    check_pthread(pthread_mutex_lock(&barrier->mutex), "pthread_mutex_lock");
    unsigned long generation = barrier->generation;
    if (++barrier->arrived == barrier->participants) {
        barrier->arrived = 0;
        ++barrier->generation;
        check_pthread(pthread_cond_broadcast(&barrier->changed), "pthread_cond_broadcast");
    } else {
        while (generation == barrier->generation) {
            check_pthread(pthread_cond_wait(&barrier->changed, &barrier->mutex),
                          "pthread_cond_wait");
        }
    }
    check_pthread(pthread_mutex_unlock(&barrier->mutex), "pthread_mutex_unlock");
}

static void barrier_destroy(struct barrier *barrier)
{
    check_pthread(pthread_cond_destroy(&barrier->changed), "pthread_cond_destroy");
    check_pthread(pthread_mutex_destroy(&barrier->mutex), "pthread_mutex_destroy");
}

struct team {
    pthread_mutex_t launch;
    bool ready;
    void (*work)(void *, unsigned);
    void *context;
};

struct worker {
    struct team *team;
    unsigned index;
};

static void *start_worker(void *argument)
{
    struct worker *worker = argument;
    struct team *team = worker->team;
    check_pthread(pthread_mutex_lock(&team->launch), "pthread_mutex_lock");
    bool ready = team->ready;
    check_pthread(pthread_mutex_unlock(&team->launch), "pthread_mutex_unlock");
    if (ready) {
        team->work(team->context, worker->index);
    }
    return NULL;
}

static void run_team(unsigned count, void (*work)(void *, unsigned), void *context)
{
    struct team team = { .work = work, .context = context };
    pthread_t threads[TEAM_MAX_THREADS];
    struct worker workers[TEAM_MAX_THREADS];
    unsigned started = 0;
    int error = 0;

    if (count == 0 || count > TEAM_MAX_THREADS) {
        fputs("Invalid team size\n", stderr);
        exit(EXIT_FAILURE);
    }

    /* Keep workers out of the barrier until the full team has started. */
    check_pthread(pthread_mutex_init(&team.launch, NULL), "pthread_mutex_init");
    check_pthread(pthread_mutex_lock(&team.launch), "pthread_mutex_lock");
    for (; started < count; ++started) {
        workers[started] = (struct worker){ .team = &team, .index = started };
        error = pthread_create(&threads[started], NULL, start_worker, &workers[started]);
        if (error != 0) {
            break;
        }
    }
    team.ready = started == count;
    check_pthread(pthread_mutex_unlock(&team.launch), "pthread_mutex_unlock");
    for (unsigned i = 0; i < started; ++i) {
        check_pthread(pthread_join(threads[i], NULL), "pthread_join");
    }
    check_pthread(pthread_mutex_destroy(&team.launch), "pthread_mutex_destroy");
    check_pthread(error, "pthread_create");
}

struct grid {
    double *current;
    double *next;
    size_t side;
    unsigned iterations;
    struct barrier barrier;
};

static void initialize_grids(struct grid *grid, double *first, double *second)
{
    grid->current = first;
    grid->next = second;
    size_t side = grid->side;
    for (size_t row = 0; row < side; ++row) {
        for (size_t col = 0; col < side; ++col) {
            bool boundary = row == 0 || col == 0 || row == side - 1 || col == side - 1;
            double value = (double)((row * 17 + col * 13) % 101);
            first[row * side + col] = value;
            second[row * side + col] = boundary ? value : 0.0;
        }
    }
}

static void update_rows(const double *current, double *next, size_t side,
                        size_t first, size_t end)
{
    for (size_t row = first; row < end; ++row) {
        for (size_t col = 1; col < side - 1; ++col) {
            size_t cell = row * side + col;
            next[cell] = (current[cell - side] + current[cell + side]
                          + current[cell - 1] + current[cell + 1]) * 0.25;
        }
    }
}

static void swap_grids(struct grid *grid)
{
    double *previous = grid->current;
    grid->current = grid->next;
    grid->next = previous;
}

static void sequential(struct grid *grid)
{
    for (unsigned step = 0; step < grid->iterations; ++step) {
        update_rows(grid->current, grid->next, grid->side, 1, grid->side - 1);
        swap_grids(grid);
    }
}

struct grid_job {
    struct grid *grid;
    unsigned participants;
    bool uneven;
    void (*wait)(void *);
    void *barrier;
};

static void wait_blocking(void *barrier)
{
    barrier_wait(barrier);
}

static void parallel_grid(void *context, unsigned index)
{
    struct grid_job *job = context;
    struct grid *grid = job->grid;
    size_t interior = grid->side - 2;
    unsigned participants = job->participants;
    size_t first = 1 + interior * index / participants;
    size_t end = 1 + interior * (index + 1) / participants;

    if (job->uneven && participants > 1) {
        size_t heavy = (interior + 1) / 2;
        if (index == 0) {
            end = 1 + heavy;
        } else {
            first = 1 + heavy + (interior - heavy) * (index - 1) / (participants - 1);
            end = 1 + heavy + (interior - heavy) * index / (participants - 1);
        }
    }

    for (unsigned step = 0; step < grid->iterations; ++step) {
        update_rows(grid->current, grid->next, grid->side, first, end);
        job->wait(job->barrier);
        if (index == 0) {
            swap_grids(grid);
        }
        job->wait(job->barrier);
    }
}

static double clock_seconds(clockid_t clock_id)
{
    struct timespec time;
    if (clock_gettime(clock_id, &time) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
}

static int compare_times(const void *left, const void *right)
{
    double a = *(const double *)left;
    double b = *(const double *)right;
    return (a > b) - (a < b);
}

static bool compare_grids(const struct grid *reference, const struct grid *candidate)
{
    size_t cells = reference->side * reference->side;
    for (size_t i = 0; i < cells; ++i) {
        double difference = fabs(reference->current[i] - candidate->current[i]);
        if (!isfinite(difference) || difference > tolerance) {
            fprintf(stderr, "Grid mismatch at cell %zu: expected %.17g, actual %.17g\n",
                    i, reference->current[i], candidate->current[i]);
            return false;
        }
    }
    return true;
}

#endif
