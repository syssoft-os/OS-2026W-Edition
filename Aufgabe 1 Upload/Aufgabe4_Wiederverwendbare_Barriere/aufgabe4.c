/*
 * Aufgabe 4: Wiederverwendbare Barriere (Mutex + Bedingungsvariable)
 *   Teil A ("test"):   prüft, dass kein Thread eine Runde zu früh verlässt
 *   Teil B ("gitter"): Jacobi-Iteration auf einem n x n Gitter, parallel vs. sequentiell
 */
#define _DEFAULT_SOURCE     /* usleep auch mit -std=c11 */
#include <pthread.h>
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

static double now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)ts.tv_sec + ts.tv_nsec / 1e9;
}

/* ===== Barriere ===== */

static struct {
    int parties;
    int waiting;        /* bereits angekommen in der laufenden Generation */
    unsigned gen;       /* wird beim Freigeben hochgezählt */
    pthread_mutex_t mtx;
    pthread_cond_t released;
} bar = { .mtx = PTHREAD_MUTEX_INITIALIZER, .released = PTHREAD_COND_INITIALIZER };

static void barrier_wait(void) {
    must(pthread_mutex_lock(&bar.mtx), "pthread_mutex_lock");

    const unsigned my_gen = bar.gen;
    if (++bar.waiting == bar.parties) {
        /* Letzter: neue Generation starten und alle wecken */
        bar.waiting = 0;
        ++bar.gen;
        must(pthread_cond_broadcast(&bar.released), "pthread_cond_broadcast");
    } else {
        /* Schleife gegen spurious wakeups */
        while (my_gen == bar.gen)
            must(pthread_cond_wait(&bar.released, &bar.mtx), "pthread_cond_wait");
    }

    must(pthread_mutex_unlock(&bar.mtx), "pthread_mutex_unlock");
}

/* ===== Teil A: Barrierentest ===== */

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

        /* Hinter der Barriere müssen alle diese Runde erreicht haben. */
        must(pthread_mutex_lock(&probe_mtx), "pthread_mutex_lock");
        early_exits += (arrived[r] < bar.parties);
        must(pthread_mutex_unlock(&probe_mtx), "pthread_mutex_unlock");
    }
    return NULL;
}

/* ===== Teil B: Gitter ===== */

static int dim;                 /* Kantenlänge */
static int steps;
static int n_threads;
static double *cur, *next;      /* lesen aus cur, schreiben nach next */

#define AT(g, row, col) ((g)[(row) * dim + (col)])

static void grid_reset(double *g) {
    memset(g, 0, sizeof *g * (size_t)dim * dim);
    for (int col = 0; col < dim; ++col)
        AT(g, 0, col) = TOP_EDGE;
}

/* Zeilen [first, last) neu berechnen: Mittel der vier Nachbarn. */
static void relax_rows(const double *src, double *dst, int first, int last) {
    for (int row = first; row < last; ++row)
        for (int col = 1; col < dim - 1; ++col)
            AT(dst, row, col) = 0.25 * (AT(src, row - 1, col) + AT(src, row + 1, col) +
                                        AT(src, row, col - 1) + AT(src, row, col + 1));
}

static void *grid_worker(void *p) {
    const int id = *(const int *)p;

    /* Innere Zeilen 1 .. dim-2 möglichst gleichmäßig verteilen (evtl. leer) */
    const int inner = dim - 2;
    const int first = 1 + id * inner / n_threads;
    const int last = 1 + (id + 1) * inner / n_threads;

    for (int s = 0; s < steps; ++s) {
        relax_rows(cur, next, first, last);
        barrier_wait();                 /* alle fertig mit Schreiben */
        if (id == 0) {
            double *tmp = cur;
            cur = next;
            next = tmp;
        }
        barrier_wait();                 /* Tausch für alle sichtbar */
    }
    return NULL;
}

/* Sequentielle Referenz; *secs erhält nur die Dauer der Rechenschleife. */
static double *reference_run(double *secs) {
    double *a = xmalloc(sizeof *a * (size_t)dim * dim);
    double *b = xmalloc(sizeof *b * (size_t)dim * dim);
    grid_reset(a);
    grid_reset(b);

    const double t0 = now();
    for (int s = 0; s < steps; ++s) {
        relax_rows(a, b, 1, dim - 1);
        double *tmp = a;
        a = b;
        b = tmp;
    }
    *secs = now() - t0;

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
    rounds = atoi(argv[3]);
    delay_us = atoi(argv[4]);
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
    dim = atoi(argv[3]);
    steps = atoi(argv[4]);
    if (dim < 3 || steps < 1) {
        fprintf(stderr, "n muss mindestens 3 sein, mindestens 1 Iteration\n");
        return EXIT_FAILURE;
    }

    double seq_secs;
    double *expected = reference_run(&seq_secs);

    cur = xmalloc(sizeof *cur * (size_t)dim * dim);
    next = xmalloc(sizeof *next * (size_t)dim * dim);
    grid_reset(cur);
    grid_reset(next);

    /* inklusive Erzeugen und Joinen der Threads */
    const double t0 = now();
    spawn_all(tids, ids, grid_worker);
    const double par_secs = now() - t0;

    double worst = 0.0;
    for (int i = 0; i < dim * dim; ++i) {
        double d = cur[i] - expected[i];
        d = d < 0 ? -d : d;
        if (d > worst)
            worst = d;
    }

    printf("Sequentiell: %.6f Sekunden\n", seq_secs);
    printf("Parallel: %.6f Sekunden\n", par_secs);
    printf("Speedup: %.3f\n", seq_secs / par_secs);
    printf("Maximale Abweichung: %g\n", worst);
    puts(worst <= TOLERANCE ? "Ergebnis: korrekt (Toleranz 1e-9)"
                            : "Ergebnis: FEHLER, Abweichung zu gross");

    free(expected);
    free(cur);
    free(next);
    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    const int is_test = argc == 5 && strcmp(argv[1], "test") == 0;
    const int is_grid = argc == 5 && strcmp(argv[1], "gitter") == 0;
    if (!is_test && !is_grid) {
        fprintf(stderr, "Aufruf: %s test <threads> <runden> <verzoegerung_us>\n", argv[0]);
        fprintf(stderr, "        %s gitter <threads> <n> <iterationen>\n", argv[0]);
        return EXIT_FAILURE;
    }

    n_threads = atoi(argv[2]);
    if (n_threads < 1) {
        fprintf(stderr, "Es muss mindestens 1 Thread sein\n");
        return EXIT_FAILURE;
    }
    bar.parties = n_threads;

    pthread_t tids[n_threads];
    int ids[n_threads];
    for (int t = 0; t < n_threads; ++t)
        ids[t] = t;

    const int rc = is_test ? run_test(tids, ids, argv) : run_grid(tids, ids, argv);

    must(pthread_mutex_destroy(&bar.mtx), "pthread_mutex_destroy");
    must(pthread_cond_destroy(&bar.released), "pthread_cond_destroy");
    must(pthread_mutex_destroy(&probe_mtx), "pthread_mutex_destroy");
    return rc;
}
