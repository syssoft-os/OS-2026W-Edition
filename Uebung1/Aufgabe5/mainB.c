#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "../common/check.h"
#include <stdatomic.h>
#include <time.h>
#include <math.h>

// Gitterberechnung aus Aufgabe 4 Teil B, aber mit Spin Barrier.
// Zum Vergleich (Teil C) kann mit "block" die blockierende Barriere gewählt werden.
//   ./mainB ROWS COLS THREADS ITERATIONS spin|block
#define NUM_THREADS 4
#define ITERATIONS 5
#define ROWS 100
#define COLS 100
#define TOLERANCE 1e-9

int rows = ROWS;
int cols = COLS;
int num_threads = NUM_THREADS;
int num_iterations = ITERATIONS;
int use_spin = 1;

#define AT(grid, r, c) ((grid)[(size_t)(r) * cols + (c)])


typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;

    int count;
    int generation;
    int participants;
} Barrier;

Barrier blocking_barrier;

void barrier_init(Barrier* barrier, int participants) {
    check(pthread_mutex_init(&barrier->mutex, NULL), "pthread_mutex_init");
    check(pthread_cond_init(&barrier->cond, NULL), "pthread_cond_init");
    barrier->count = 0;
    barrier->generation = 0;
    barrier->participants = participants;
}

void barrier_wait(Barrier* barrier) {
    check(pthread_mutex_lock(&barrier->mutex), "pthread_mutex_lock");
    int my_generation = barrier->generation;
    barrier->count++;
    if (barrier->count == barrier->participants) {
        barrier->count = 0;
        barrier->generation++;
        check(pthread_cond_broadcast(&barrier->cond), "pthread_cond_broadcast");
    } else {
        while (my_generation == barrier->generation) {
            check(pthread_cond_wait(&barrier->cond, &barrier->mutex), "pthread_cond_wait");
        }
    }
    check(pthread_mutex_unlock(&barrier->mutex), "pthread_mutex_unlock");
}



#include <stdatomic.h>

typedef struct {
    atomic_int count;
    atomic_int generation;
    int participants;
} SpinBarrier;

SpinBarrier barrier;

// Initialisieren
void spin_barrier_init(SpinBarrier* barrier, int participants) {

    atomic_init(&barrier->count, 0);
    atomic_init(&barrier->generation, 0);

    barrier->participants = participants;
}

void spin_barrier_wait(SpinBarrier* barrier) {

    // Jeder Thread merkt sich in welcher Runde er gerade ist
    int my_generation = atomic_load(&barrier->generation);

    // In Barrier anmelden
    int count = atomic_fetch_add(&barrier->count, 1) + 1;

    // PRüfen ob alle Threads fertig sind
    if (count == barrier->participants) {
        // Alle ferig dann:
        // Count zurücksetzten und Generation erhöhen
        atomic_store(&barrier->count, 0);
        atomic_fetch_add(&barrier->generation, 1);

    } else {

        // aktives warten bis thread gen nicht mehr zu Barrier gen. passt
        while (atomic_load(&barrier->generation) == my_generation) {

        }
    }
}

// Ruft je nach Modus die Spin- oder die blockierende Barriere auf
void sync_point(void) {
    if (use_spin) {
        spin_barrier_wait(&barrier);
    } else {
        barrier_wait(&blocking_barrier);
    }
}


/* ---------- Gitterberechnung (wie Aufgabe 4 Teil B) ---------- */

double *grid_a, *grid_b, *ref_a, *ref_b;
double *current, *next;

void initialize_grid(double *grid) {
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            if (r == 0 || r == rows - 1 || c == 0 || c == cols - 1) {
                AT(grid, r, c) = 100.0;
            } else {
                AT(grid, r, c) = 0.0;
            }
        }
    }
}

void* thread_function(void* arg) {
    int thread_id = *(int*)arg;

    int inner_rows = rows - 2;
    int start_row = 1 + inner_rows * thread_id / num_threads;
    int end_row = 1 + inner_rows * (thread_id + 1) / num_threads;

    for (int i = 0; i < num_iterations; i++) {

        for (int r = start_row; r < end_row; r++) {
            for (int c = 1; c < cols - 1; c++) {
                AT(next, r, c) = (
                    AT(current, r - 1, c) +
                    AT(current, r + 1, c) +
                    AT(current, r, c - 1) +
                    AT(current, r, c + 1)
                ) / 4.0;
            }
        }

        // Erste Barriere: alle Threads haben ihren Bereich berechnet
        sync_point();

        // Nur Thread 0 tauscht die Puffer
        if (thread_id == 0) {
            double *temp = current;
            current = next;
            next = temp;
        }

        // Zweite Barriere: Puffertausch ist für alle sichtbar
        sync_point();
    }

    return NULL;
}

double *sequential_calculation(void) {
    double *ref_current = ref_a;
    double *ref_next = ref_b;

    for (int k = 0; k < num_iterations; k++) {
        for (int r = 1; r < rows - 1; r++) {
            for (int c = 1; c < cols - 1; c++) {
                AT(ref_next, r, c) = (
                    AT(ref_current, r - 1, c) +
                    AT(ref_current, r + 1, c) +
                    AT(ref_current, r, c - 1) +
                    AT(ref_current, r, c + 1)
                ) / 4.0;
            }
        }
        double *temp = ref_current;
        ref_current = ref_next;
        ref_next = temp;
    }
    return ref_current;
}

double get_time(clockid_t clock_id) {
    struct timespec ts;
    clock_gettime(clock_id, &ts);
    return ts.tv_sec + ts.tv_nsec / 1000000000.0;
}

int main(int argc, char *argv[]) {
    if (argc > 1) rows = atoi(argv[1]);
    if (argc > 2) cols = atoi(argv[2]);
    if (argc > 3) num_threads = atoi(argv[3]);
    if (argc > 4) num_iterations = atoi(argv[4]);
    if (argc > 5) use_spin = strcmp(argv[5], "block") != 0;

    if (rows < 3 || cols < 3 || num_threads < 1 || num_iterations < 1) {
        fprintf(stderr, "Verwendung: %s ROWS COLS THREADS ITERATIONS spin|block\n", argv[0]);
        return 1;
    }

    size_t cells = (size_t)rows * cols;
    grid_a = malloc(cells * sizeof(double));
    grid_b = malloc(cells * sizeof(double));
    ref_a = malloc(cells * sizeof(double));
    ref_b = malloc(cells * sizeof(double));
    pthread_t *threads = malloc(sizeof(pthread_t) * num_threads);
    int *thread_ids = malloc(sizeof(int) * num_threads);

    if (!grid_a || !grid_b || !ref_a || !ref_b || !threads || !thread_ids) {
        perror("malloc");
        return 1;
    }

    initialize_grid(grid_a);
    initialize_grid(grid_b);
    initialize_grid(ref_a);
    initialize_grid(ref_b);
    current = grid_a;
    next = grid_b;

    double *reference = sequential_calculation();

    if (use_spin) {
        spin_barrier_init(&barrier, num_threads);
    } else {
        barrier_init(&blocking_barrier, num_threads);
    }

    double wall_start = get_time(CLOCK_MONOTONIC);
    double cpu_start = get_time(CLOCK_PROCESS_CPUTIME_ID);

    for (int i = 0; i < num_threads; i++) {
        thread_ids[i] = i;
        int rc = pthread_create(&threads[i], NULL, thread_function, &thread_ids[i]);
        if (rc != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(rc));
            return 1;
        }
    }

    for (int i = 0; i < num_threads; i++) {
        int rc = pthread_join(threads[i], NULL);
        if (rc != 0) {
            fprintf(stderr, "pthread_join: %s\n", strerror(rc));
            return 1;
        }
    }

    double cpu_end = get_time(CLOCK_PROCESS_CPUTIME_ID);
    double wall_end = get_time(CLOCK_MONOTONIC);

    double max_difference = 0.0;
    for (size_t i = 0; i < cells; i++) {
        double d = fabs(current[i] - reference[i]);
        if (d > max_difference) max_difference = d;
    }

    // modus,rows,cols,threads,iterationen,wall_s,cpu_s,max_abweichung,korrekt
    printf("%s,%d,%d,%d,%d,%.6f,%.6f,%.3e,%s\n",
           use_spin ? "spin" : "block", rows, cols, num_threads, num_iterations,
           wall_end - wall_start, cpu_end - cpu_start, max_difference,
           max_difference <= TOLERANCE ? "ja" : "nein");

    if (!use_spin) {
        check(pthread_mutex_destroy(&blocking_barrier.mutex), "pthread_mutex_destroy");
        check(pthread_cond_destroy(&blocking_barrier.cond), "pthread_cond_destroy");
    }

    free(grid_a);
    free(grid_b);
    free(ref_a);
    free(ref_b);
    free(threads);
    free(thread_ids);

    return max_difference <= TOLERANCE ? 0 : 1;
}
