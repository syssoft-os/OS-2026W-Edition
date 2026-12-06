/*
 * Aufgabe 1 - Gemeinsamer Zähler
 *
 * Aufruf: a1_counter -t <threads> -n <N> -v <unsafe|mutex|local>
 *
 * Erwartetes Ergebnis: threads * N
 * Hinweis: Die Variante "unsafe" ist absichtlich fehlerhaft. TSan meldet dort
 * einen Data Race, das ist gewollt.
 */
#define _POSIX_C_SOURCE 200809L
#include "common/common.h"

#include <pthread.h>
#include <unistd.h>

typedef enum { V_UNSAFE, V_MUTEX, V_LOCAL } variant_t;

typedef struct {
    long id;
    long n;
    long local_counter;
} worker_arg;

/* ---- Gemeinsame Daten ------------------------------------------------- */
static long counter;
static pthread_mutex_t counter_lock;


/* ---- Varianten -------------------------------------------------------- */

static void *worker_unsafe(void *p)
{
    worker_arg *a = p;
    for(long i=0; i< a->n; i++)
        counter++;

    
    return NULL;
}

static void *worker_mutex(void *p)
{
    worker_arg *a = p;
    for (long i = 0; i < a->n; i++) {
        PT_CHECK(pthread_mutex_lock(&counter_lock));
        counter++;
        PT_CHECK(pthread_mutex_unlock(&counter_lock));
    }
    return NULL;
}

static void *worker_local(void *p)
{
    worker_arg *a = p;
    long mine = 0;
    for(long i=0;i<a->n;i++)
        mine++;
    a->local_counter = mine;
    return NULL;
}

/* ---- main ------------------------------------------------------------- */

static void usage(const char *prog)
{
    fprintf(stderr, "Aufruf: %s -t threads -n N -v unsafe|mutex|local\n", prog);
    exit(EXIT_FAILURE);
}

int main(int argc, char **argv)
{
    long threads = 4, n = 1000000;
    variant_t variant = V_MUTEX;
    const char *vname = "mutex";

    int opt;
    while ((opt = getopt(argc, argv, "t:n:v:h")) != -1) {
        switch (opt) {
        case 't': threads = parse_long(optarg, 1, "threads"); break;
        case 'n': n = parse_long(optarg, 0, "N"); break;
        case 'v':
            vname = optarg;
            if (strcmp(optarg, "unsafe") == 0) variant = V_UNSAFE;
            else if (strcmp(optarg, "mutex") == 0) variant = V_MUTEX;
            else if (strcmp(optarg, "local") == 0) variant = V_LOCAL;
            else usage(argv[0]);
            break;
        default: usage(argv[0]);
        }
    }

    void *(*fn)(void *) = variant == V_UNSAFE ? worker_unsafe
                        : variant == V_MUTEX  ? worker_mutex
                                              : worker_local;

    pthread_t *tid = xmalloc((size_t)threads * sizeof *tid);
    worker_arg *args = xcalloc((size_t)threads, sizeof *args);

   counter = 0;
   PT_CHECK(pthread_mutex_init(&counter_lock, NULL));

    timer_snapshot t0 = timer_now();
    for (long i = 0; i < threads; i++) {
        args[i].id = i;
        args[i].n = n;
        PT_CHECK(pthread_create(&tid[i], NULL, fn, &args[i]));
    }
    for (long i = 0; i < threads; i++)
        PT_CHECK(pthread_join(tid[i], NULL));
    timer_snapshot t1 = timer_now();

    long expected = threads * n;
    long actual = counter;
    if(variant == V_LOCAL){
        actual = 0;
        for(long i = 0; i<threads; i++)
            actual += args[i].local_counter;
    }

    PT_CHECK(pthread_mutex_destroy(&counter_lock));
    free(tid);
    free(args);

    result_begin();
    result_kv_str("task", "a1");
    result_kv_str("variant", vname);
    result_kv_long("threads", threads);
    result_kv_long("n", n);
    result_kv_long("expected", expected);
    result_kv_long("actual", actual);
    result_kv_long("ok", actual == expected);
    result_kv_double("wall_s", timer_wall_s(t0, t1));
    result_kv_double("cpu_s", timer_cpu_s(t0, t1));
    result_end();

    return actual == expected ? EXIT_SUCCESS : 2;
}
