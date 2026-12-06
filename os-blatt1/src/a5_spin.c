/*
 * Aufgabe 5 - Spinlock, Spin Barrier und experimenteller Vergleich
 *
 * Zähler (Teil A / C):
 *   a5_spin -m counter -s <spin|mutex> -t <Threads> -n <N>
 *
 * Gitter (Teil B / C):
 *   a5_spin -m grid -s <spin|block> -t <Threads> -R <Zeilen> -C <Spalten> -i <Iterationen>
 *           [-x <Zusatzarbeit pro Zelle>] [-w <Ungleichgewicht>] [-e <Toleranz>]
 *
 *   -x  verlängert die Berechnungsphase zwischen den Barrieren (kurz vs. lang)
 *   -w  ungleichmäßig verteilte Arbeit (0 = gleichmäßig)
 *
 * Für den Vergleich gleiche Parameter für beide Varianten verwenden.
 */
#define _POSIX_C_SOURCE 200809L
#include "barrier.h"
#include "common/common.h"
#include "grid.h"
#include "spin.h"

#include <pthread.h>
#include <unistd.h>

/* ---- Zähler ----------------------------------------------------------- */
static long counter;
static spin_lock_t spin;
static pthread_mutex_t mutex;

static void *count_spin(void *p)
{
    long n = *(long *)p;
    for(long i=0;i<n;i++){
        spinlock_lock(&spin);
        counter++;
        spinlock_unlock(&spin);
    }
    return NULL;
}
static void *count_mutex(void *p)
{
    long n = *(long *)p;
    for(long i=0;i<n;i++){
        PT_CHECK(pthread_mutex_lock(&mutex));
        counter++;
        PT_CHECK(pthread_mutex_unlock(&mutex));
    }
    return NULL;
}

static int run_counter(const char *sync, long threads, long n)
{
    counter = 0;
    spinlock_init(&spin);
    PT_CHECK(pthread_mutex_init(&mutex, NULL));
    pthread_t *tid = xmalloc((size_t)threads * sizeof *tid);
    void *(*fn)(void *) = strcmp(sync, "spin") == 0 ? count_spin : count_mutex;

    long expected = threads * n, actual = 0;
    timer_snapshot t0 = timer_now();
    for(long i = 0;i < threads; i++){
        PT_CHECK(pthread_create(&tid[i], NULL, fn, &n));
    }
    for(long i = 0; i<threads; i++){
        PT_CHECK(pthread_join(tid[i], NULL));
    
    }
    timer_snapshot t1 = timer_now();
    actual = counter;
    PT_CHECK(pthread_mutex_destroy(&mutex));
    free(tid);


    result_begin();
    result_kv_str("task", "a5");
    result_kv_str("mode", "counter");
    result_kv_str("sync", sync);
    result_kv_long("threads", threads);
    result_kv_long("n", n);
    result_kv_long("cpus", logical_cpus());
    result_kv_long("ok", actual == expected);
    result_kv_double("wall_s", timer_wall_s(t0, t1));
    result_kv_double("cpu_s", timer_cpu_s(t0, t1));
    result_end();
    return actual == expected ? EXIT_SUCCESS : 2;
}

/* ---- Gitter ----------------------------------------------------------- */

static void blocking_wait(void *impl) { barrier_wait(impl); }
static void spinning_wait(void *impl) { spin_barrier_wait(impl); }

static int run_grid(const char *sync, const grid_params *gp, long rows, long cols, double tol)
{
    grid_t ref, par;
    grid_init(&ref, rows, cols);
    grid_init(&par, rows, cols);
    int kref = grid_run_sequential(&ref, gp->iterations);

    barrier_t bb;
    spin_barrier_t sb;
    barrier_ops ops;
    if (strcmp(sync, "spin") == 0) {
        spin_barrier_init(&sb, gp->threads);
        ops = (barrier_ops){ .impl = &sb, .wait = spinning_wait };
    } else if (strcmp(sync, "block") == 0) {
        barrier_init(&bb, gp->threads);
        ops = (barrier_ops){ .impl = &bb, .wait = blocking_wait };
    } else {
        die("Unbekannte Synchronisation: %s (spin|block)", sync);
    }

    timer_snapshot t0 = timer_now();
    int kpar = grid_run_parallel(&par, gp, &ops);
    timer_snapshot t1 = timer_now();

    if (strcmp(sync, "spin") == 0) spin_barrier_destroy(&sb);
    else barrier_destroy(&bb);

    
    double diff = grid_max_diff(&ref, kref, &par, kpar);
    int ok = diff <= tol;
    grid_free(&ref);
    grid_free(&par);

    result_begin();
    result_kv_str("task", "a5");
    result_kv_str("mode", "grid");
    result_kv_str("sync", sync);
    result_kv_long("threads", gp->threads);
    result_kv_long("cpus", logical_cpus());
    result_kv_long("rows", rows);
    result_kv_long("cols", cols);
    result_kv_long("iters", gp->iterations);
    result_kv_long("extra_work", gp->extra_work);
    result_kv_double("imbalance", gp->imbalance);
    result_kv_double("max_diff", diff);
    result_kv_long("ok", ok);
    result_kv_double("wall_s", timer_wall_s(t0, t1));
    result_kv_double("cpu_s", timer_cpu_s(t0, t1));
    result_end();
    return ok ? EXIT_SUCCESS : 2;
}

int main(int argc, char **argv)
{
    const char *mode = "grid", *sync = "spin";
    long threads = 4, n = 1000000, rows = 512, cols = 512;
    double tol = 1e-9;
    grid_params gp = { .threads = 4, .iterations = 200, .extra_work = 0, .imbalance = 0.0 };

    int opt;
    while ((opt = getopt(argc, argv, "m:s:t:n:R:C:i:x:w:e:")) != -1) {
        switch (opt) {
        case 'm': mode = optarg; break;
        case 's': sync = optarg; break;
        case 't': threads = parse_long(optarg, 1, "threads"); break;
        case 'n': n = parse_long(optarg, 0, "N"); break;
        case 'R': rows = parse_long(optarg, 3, "Zeilen"); break;
        case 'C': cols = parse_long(optarg, 3, "Spalten"); break;
        case 'i': gp.iterations = parse_long(optarg, 0, "Iterationen"); break;
        case 'x': gp.extra_work = parse_long(optarg, 0, "Zusatzarbeit"); break;
        case 'w': gp.imbalance = parse_double(optarg, "Ungleichgewicht"); break;
        case 'e': tol = parse_double(optarg, "Toleranz"); break;
        default:
            fprintf(stderr, "Aufruf siehe Kopfkommentar in %s\n", __FILE__);
            return EXIT_FAILURE;
        }
    }
    gp.threads = threads;

    if (strcmp(mode, "counter") == 0) return run_counter(sync, threads, n);
    if (strcmp(mode, "grid") == 0) return run_grid(sync, &gp, rows, cols, tol);
    die("Unbekannter Modus: %s", mode);
}
