/*
 * Aufgabe 4 - Wiederverwendbare Barriere und parallele Gitterberechnung
 *
 * Modus Barriere-Test:
 *   a4_barrier -m barrier -t <Teilnehmer> -r <Runden> [-u]
 *     -u  ungleich schnelle Teilnehmer (simulierte Verzögerung)
 *
 * Modus Gitter:
 *   a4_barrier -m grid -t <Threads> -R <Zeilen> -C <Spalten> -i <Iterationen> [-e <Toleranz>]
 *   Gibt Zeiten für sequenziell und parallel sowie den Speedup aus.
 */
#define _POSIX_C_SOURCE 200809L
#include "barrier.h"
#include "common/common.h"
#include "grid.h"

#include <pthread.h>
#include <stdbool.h>
#include <unistd.h>

/* ---- Barriere-Test ---------------------------------------------------- */

typedef struct{
    long id, rounds, threads;
    bool uneven;
    barrier_t *bar;
    pthread_mutex_t *lock;
    long *counter;
    long errors;
} bt_arg;

static void *bt_worker(void *p)
{
    bt_arg *a = p;
    for(long r = 0; r < a->rounds; r++){
        if(a->uneven)
            busy_work((unsigned long)((a->id + 1) * 1000));
        PT_CHECK(pthread_mutex_lock(a->lock));
        (*a->counter) +=1;
        PT_CHECK(pthread_mutex_unlock(a->lock));

        barrier_wait(a->bar);
        PT_CHECK(pthread_mutex_lock(a->lock));
        if(*a->counter != (r+1) * a->threads)
            a->errors += 1;
        PT_CHECK(pthread_mutex_unlock(a->lock));
        barrier_wait(a->bar);
    }
    return NULL;
}

static int run_barrier_test(long threads, long rounds, bool uneven)
{
    /* gemeinsame Objekte anlegen */
    barrier_t bar;
    barrier_init(&bar, threads);
    pthread_mutex_t lock;
    PT_CHECK(pthread_mutex_init(&lock, NULL));
    long counter = 0;

    pthread_t *tid = xmalloc((size_t)threads * sizeof *tid);
    bt_arg *args = xcalloc((size_t)threads, sizeof *args);

    /* Threads starten */
    for (long i = 0; i < threads; i++) {
        args[i] = (bt_arg){ .id = i, .rounds = rounds, .threads = threads, .uneven = uneven,
                            .bar = &bar, .lock = &lock, .counter = &counter };
        PT_CHECK(pthread_create(&tid[i], NULL, bt_worker, &args[i]));
    }
    
    long errors = 0;
    for(long i = 0; i< threads; i++){
        PT_CHECK(pthread_join(tid[i], NULL));
        errors += args[i].errors;
    }
    barrier_destroy(&bar);
    PT_CHECK(pthread_mutex_destroy(&lock));
    free(tid);
    free(args);


    result_begin();
    result_kv_str("task", "a4");
    result_kv_str("mode", "barrier");
    result_kv_long("threads", threads);
    result_kv_long("rounds", rounds);
    result_kv_long("uneven", uneven);
    result_kv_long("errors", errors);
    result_kv_long("ok", errors == 0);
    result_end();
    return errors == 0 ? EXIT_SUCCESS : 2;
}

/* ---- Gitter ----------------------------------------------------------- */

static void blocking_wait(void *impl) { barrier_wait(impl); }

static int run_grid(long threads, long rows, long cols, long iters, double tol)
{
    grid_t ref, par;
    grid_init(&ref, rows, cols);
    grid_init(&par, rows, cols);

    timer_snapshot s0 = timer_now();
    int kref = grid_run_sequential(&ref, iters);
    timer_snapshot s1 = timer_now();

    barrier_t bar;
    barrier_init(&bar, threads);
    barrier_ops ops = { .impl = &bar, .wait = blocking_wait };
    grid_params gp = { .threads = threads, .iterations = iters, .extra_work = 0, .imbalance = 0.0 };

    timer_snapshot p0 = timer_now();
    int kpar = grid_run_parallel(&par, &gp, &ops);
    timer_snapshot p1 = timer_now();
    barrier_destroy(&bar);

    double diff = grid_max_diff(&ref, kref, &par, kpar);
    double seq_s = timer_wall_s(s0, s1), par_s = timer_wall_s(p0, p1);
    int ok = diff <= tol;

    grid_free(&ref);
    grid_free(&par);

    result_begin();
    result_kv_str("task", "a4");
    result_kv_str("mode", "grid");
    result_kv_long("threads", threads);
    result_kv_long("rows", rows);
    result_kv_long("cols", cols);
    result_kv_long("iters", iters);
    result_kv_double("max_diff", diff);
    result_kv_long("ok", ok);
    result_kv_double("seq_wall_s", seq_s);
    result_kv_double("wall_s", par_s);
    result_kv_double("cpu_s", timer_cpu_s(p0, p1));
    result_kv_double("speedup", par_s > 0 ? seq_s / par_s : 0.0);
    result_end();
    return ok ? EXIT_SUCCESS : 2;
}

int main(int argc, char **argv)
{
    const char *mode = "grid";
    long threads = 4, rounds = 100000, rows = 512, cols = 512, iters = 200;
    double tol = 1e-9;
    bool uneven = false;

    int opt;
    while ((opt = getopt(argc, argv, "m:t:r:R:C:i:e:u")) != -1) {
        switch (opt) {
        case 'm': mode = optarg; break;
        case 't': threads = parse_long(optarg, 1, "threads"); break;
        case 'r': rounds = parse_long(optarg, 1, "Runden"); break;
        case 'R': rows = parse_long(optarg, 3, "Zeilen"); break;
        case 'C': cols = parse_long(optarg, 3, "Spalten"); break;
        case 'i': iters = parse_long(optarg, 0, "Iterationen"); break;
        case 'e': tol = parse_double(optarg, "Toleranz"); break;
        case 'u': uneven = true; break;
        default:
            fprintf(stderr, "Aufruf siehe Kopfkommentar in %s\n", __FILE__);
            return EXIT_FAILURE;
        }
    }

    if (strcmp(mode, "barrier") == 0) return run_barrier_test(threads, rounds, uneven);
    if (strcmp(mode, "grid") == 0) return run_grid(threads, rows, cols, iters, tol);
    die("Unbekannter Modus: %s", mode);
}
