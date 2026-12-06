/*
 * Aufgabe 5, Teil B/C: Spin Barrier (Atomics) gegen blockierende Barriere
 * (Mutex + Bedingungsvariable aus Aufgabe 4), getestet und im Gitter gemessen.
 */
#define _DEFAULT_SOURCE     /* usleep auch mit -std=c11 */
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define TOP_EDGE  100.0
#define TOLERANCE 1e-9

static void must(int rc, const char *call) {
    if (rc == 0)
        return;
    fprintf(stderr, "Fehler bei %s: %d\n", call, rc);
    exit(EXIT_FAILURE);
}

static void *xmalloc(size_t bytes) {
    void *p = malloc(bytes);
    if (!p) {
        fprintf(stderr, "Speicher konnte nicht reserviert werden\n");
        exit(EXIT_FAILURE);
    }
    return p;
}

/* CLOCK_MONOTONIC = Wandzeit, CLOCK_PROCESS_CPUTIME_ID = CPU-Zeit aller Threads */
static double clock_secs(clockid_t which) {
    struct timespec ts;
    if (clock_gettime(which, &ts) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)ts.tv_sec + ts.tv_nsec / 1e9;
}

/* ===== Barrieren ===== */

static int parties;
static bool spinning;           /* true = Spin Barrier, false = blockierend */

/* blockierend, wie in Aufgabe 4 */
static struct {
    int waiting;
    unsigned gen;
    pthread_mutex_t mtx;
    pthread_cond_t released;
} cv_bar = { .mtx = PTHREAD_MUTEX_INITIALIZER, .released = PTHREAD_COND_INITIALIZER };

static void cv_barrier_wait(void) {
    must(pthread_mutex_lock(&cv_bar.mtx), "pthread_mutex_lock");

    const unsigned my_gen = cv_bar.gen;
    if (++cv_bar.waiting == parties) {
        cv_bar.waiting = 0;
        ++cv_bar.gen;
        must(pthread_cond_broadcast(&cv_bar.released), "pthread_cond_broadcast");
    } else {
        while (my_gen == cv_bar.gen)
            must(pthread_cond_wait(&cv_bar.released, &cv_bar.mtx), "pthread_cond_wait");
    }

    must(pthread_mutex_unlock(&cv_bar.mtx), "pthread_mutex_unlock");
}

/* Spin Barrier; atomic_* ohne Suffix = memory_order_seq_cst */
static atomic_int spin_waiting = 0;
static atomic_int spin_gen = 0;

static void spin_barrier_wait(void) {
    /* Generation lesen, bevor man sich anmeldet */
    const int my_gen = atomic_load(&spin_gen);

    /* fetch_add liefert den alten Wert -> +1 = eigene Ankunftsnummer */
    if (atomic_fetch_add(&spin_waiting, 1) + 1 == parties) {
        /* Letzter: erst zurücksetzen, dann die nächste Generation freigeben */
        atomic_store(&spin_waiting, 0);
        atomic_fetch_add(&spin_gen, 1);
    } else {
        while (atomic_load(&spin_gen) == my_gen)
            ;   /* aktiv warten */
    }
}

static void barrier_wait(void) {
    if (spinning)
        spin_barrier_wait();
    else
        cv_barrier_wait();
}

/* ===== Barrierentest (wie Aufgabe 4) ===== */

static int rounds;
static int delay_us;            /* Thread i schläft i * delay_us vor jeder Runde */
static int *arrived;            /* arrived[r] = Threads, die Runde r erreicht haben */
static int early_exits = 0;
static pthread_mutex_t probe_mtx = PTHREAD_MUTEX_INITIALIZER;

static void *probe(void *p) {
    const int id = *(const int *)p;

    for (int r = 0; r < rounds; ++r) {
        const int nap = id * delay_us;
        if (nap > 0 && usleep((useconds_t)nap) != 0) {
            perror("usleep");
            exit(EXIT_FAILURE);
        }

        must(pthread_mutex_lock(&probe_mtx), "pthread_mutex_lock");
        ++arrived[r];
        must(pthread_mutex_unlock(&probe_mtx), "pthread_mutex_unlock");

        barrier_wait();

        must(pthread_mutex_lock(&probe_mtx), "pthread_mutex_lock");
        early_exits += (arrived[r] < parties);
        must(pthread_mutex_unlock(&probe_mtx), "pthread_mutex_unlock");
    }
    return NULL;
}

/* ===== Gitter (wie Aufgabe 4) ===== */

static int dim;
static int steps;
static int n_threads;
static bool skewed;             /* true = Thread 0 bekommt die Hälfte aller Zeilen */
static double *cur, *next;

#define AT(g, row, col) ((g)[(row) * dim + (col)])

static void grid_reset(double *g) {
    memset(g, 0, sizeof *g * (size_t)dim * dim);
    for (int col = 0; col < dim; ++col)
        AT(g, 0, col) = TOP_EDGE;
}

static void relax_rows(const double *src, double *dst, int first, int last) {
    for (int row = first; row < last; ++row)
        for (int col = 1; col < dim - 1; ++col)
            AT(dst, row, col) = 0.25 * (AT(src, row - 1, col) + AT(src, row + 1, col) +
                                        AT(src, row, col - 1) + AT(src, row, col + 1));
}

/* Zeilenbereich [*first, *last) für Thread id bestimmen. */
static void row_range(int id, int *first, int *last) {
    const int inner = dim - 2;

    if (!skewed || n_threads == 1) {
        *first = 1 + id * inner / n_threads;
        *last = 1 + (id + 1) * inner / n_threads;
        return;
    }

    /* Bewusst ungleich: Thread 0 die Hälfte, der Rest wird auf die übrigen verteilt */
    const int half = inner / 2;
    const int rest = inner - half;
    const int others = n_threads - 1;

    if (id == 0) {
        *first = 1;
        *last = 1 + half;
    } else {
        *first = 1 + half + (id - 1) * rest / others;
        *last = 1 + half + id * rest / others;
    }
}

static void *grid_worker(void *p) {
    const int id = *(const int *)p;
    int first, last;
    row_range(id, &first, &last);

    for (int s = 0; s < steps; ++s) {
        relax_rows(cur, next, first, last);
        barrier_wait();
        if (id == 0) {
            double *tmp = cur;
            cur = next;
            next = tmp;
        }
        barrier_wait();
    }
    return NULL;
}

static double *reference_run(void) {
    double *a = xmalloc(sizeof *a * (size_t)dim * dim);
    double *b = xmalloc(sizeof *b * (size_t)dim * dim);
    grid_reset(a);
    grid_reset(b);

    for (int s = 0; s < steps; ++s) {
        relax_rows(a, b, 1, dim - 1);
        double *tmp = a;
        a = b;
        b = tmp;
    }

    free(b);
    return a;
}

static void spawn_all(pthread_t *tids, int *ids, void *(*fn)(void *)) {
    for (int t = 0; t < n_threads; ++t)
        must(pthread_create(&tids[t], NULL, fn, &ids[t]), "pthread_create");
    for (int t = 0; t < n_threads; ++t)
        must(pthread_join(tids[t], NULL), "pthread_join");
}

static int run_test(pthread_t *tids, int *ids, char **argv) {
    rounds = atoi(argv[4]);
    delay_us = atoi(argv[5]);
    if (rounds < 1 || delay_us < 0) {
        fprintf(stderr, "Mindestens 1 Runde, Verzoegerung nicht negativ\n");
        return EXIT_FAILURE;
    }
    arrived = calloc((size_t)rounds, sizeof *arrived);
    if (!arrived) {
        fprintf(stderr, "Kein Speicher\n");
        return EXIT_FAILURE;
    }

    spawn_all(tids, ids, probe);
    free(arrived);

    printf("Zu frueh verlassene Runden: %d\n", early_exits);
    puts(early_exits == 0 ? "Ergebnis: Barriere korrekt" : "Ergebnis: FEHLER in der Barriere");
    return EXIT_SUCCESS;
}

static int run_grid(pthread_t *tids, int *ids, char **argv) {
    dim = atoi(argv[4]);
    steps = atoi(argv[5]);
    skewed = atoi(argv[6]) != 0;
    if (dim < 3 || steps < 1) {
        fprintf(stderr, "n muss mindestens 3 sein, mindestens 1 Iteration\n");
        return EXIT_FAILURE;
    }

    double *expected = reference_run();

    cur = xmalloc(sizeof *cur * (size_t)dim * dim);
    next = xmalloc(sizeof *next * (size_t)dim * dim);
    grid_reset(cur);
    grid_reset(next);

    const double wall0 = clock_secs(CLOCK_MONOTONIC);
    const double cpu0 = clock_secs(CLOCK_PROCESS_CPUTIME_ID);
    spawn_all(tids, ids, grid_worker);
    const double wall = clock_secs(CLOCK_MONOTONIC) - wall0;
    const double cpu = clock_secs(CLOCK_PROCESS_CPUTIME_ID) - cpu0;

    double worst = 0.0;
    for (int i = 0; i < dim * dim; ++i) {
        double d = cur[i] - expected[i];
        d = d < 0 ? -d : d;
        if (d > worst)
            worst = d;
    }

    puts(worst <= TOLERANCE ? "Ergebnis: korrekt (Toleranz 1e-9)"
                            : "Ergebnis: FEHLER, Abweichung zu gross");
    printf("Laufzeit: %.6f Sekunden\n", wall);
    printf("CPU-Zeit: %.6f Sekunden\n", cpu);

    free(expected);
    free(cur);
    free(next);
    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    const bool is_test = argc == 6 && strcmp(argv[1], "test") == 0;
    const bool is_grid = argc == 7 && strcmp(argv[1], "gitter") == 0;
    const bool barrier_ok = (is_test || is_grid) &&
        (strcmp(argv[2], "blockierend") == 0 || strcmp(argv[2], "spin") == 0);

    if (!barrier_ok) {
        fprintf(stderr, "Aufruf: %s test <blockierend|spin> <threads> <runden> <verzoegerung_us>\n", argv[0]);
        fprintf(stderr, "        %s gitter <blockierend|spin> <threads> <n> <iterationen> <ungleich 0|1>\n", argv[0]);
        return EXIT_FAILURE;
    }

    spinning = strcmp(argv[2], "spin") == 0;
    n_threads = atoi(argv[3]);
    if (n_threads < 1) {
        fprintf(stderr, "Es muss mindestens 1 Thread sein\n");
        return EXIT_FAILURE;
    }
    parties = n_threads;

    pthread_t tids[n_threads];
    int ids[n_threads];
    for (int t = 0; t < n_threads; ++t)
        ids[t] = t;

    const int rc = is_test ? run_test(tids, ids, argv) : run_grid(tids, ids, argv);

    must(pthread_mutex_destroy(&cv_bar.mtx), "pthread_mutex_destroy");
    must(pthread_cond_destroy(&cv_bar.released), "pthread_cond_destroy");
    must(pthread_mutex_destroy(&probe_mtx), "pthread_mutex_destroy");
    return rc;
}
