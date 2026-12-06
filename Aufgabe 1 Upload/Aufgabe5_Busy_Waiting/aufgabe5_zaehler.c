/*
 * Aufgabe 5, Teil A: gemeinsamer Zähler, geschützt entweder durch
 * einen pthread-Mutex oder einen eigenen Spinlock (atomic_flag).
 */
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static long counter = 0;
static long per_thread;
static bool use_spin;

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static atomic_flag spin = ATOMIC_FLAG_INIT;     /* clear = frei */

static void must(int rc, const char *call) {
    if (rc == 0)
        return;
    fprintf(stderr, "Fehler bei %s: %d\n", call, rc);
    exit(EXIT_FAILURE);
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

/* test_and_set liefert den alten Wert: true heißt, jemand anders hält die Sperre. */
static void spin_acquire(void) {
    while (atomic_flag_test_and_set(&spin))
        ;   /* aktiv warten */
}

static void spin_release(void) {
    atomic_flag_clear(&spin);
}

static void bump(void) {
    if (use_spin) {
        spin_acquire();
        ++counter;
        spin_release();
    } else {
        must(pthread_mutex_lock(&mtx), "pthread_mutex_lock");
        ++counter;
        must(pthread_mutex_unlock(&mtx), "pthread_mutex_unlock");
    }
}

static void *worker(void *unused) {
    (void)unused;
    for (long k = 0; k < per_thread; ++k)
        bump();
    return NULL;
}

int main(int argc, char **argv) {
    if (argc != 4 || (strcmp(argv[1], "mutex") != 0 && strcmp(argv[1], "spin") != 0)) {
        fprintf(stderr, "Aufruf: %s <mutex|spin> <threads> <n>\n", argv[0]);
        return EXIT_FAILURE;
    }

    use_spin = strcmp(argv[1], "spin") == 0;
    const int n_threads = atoi(argv[2]);
    per_thread = atol(argv[3]);

    if (n_threads < 1 || per_thread < 1) {
        fprintf(stderr, "Mindestens 1 Thread und n mindestens 1\n");
        return EXIT_FAILURE;
    }

    pthread_t tids[n_threads];

    const double wall0 = clock_secs(CLOCK_MONOTONIC);
    const double cpu0 = clock_secs(CLOCK_PROCESS_CPUTIME_ID);

    for (int t = 0; t < n_threads; ++t)
        must(pthread_create(&tids[t], NULL, worker, NULL), "pthread_create");
    for (int t = 0; t < n_threads; ++t)
        must(pthread_join(tids[t], NULL), "pthread_join");

    const double wall = clock_secs(CLOCK_MONOTONIC) - wall0;
    const double cpu = clock_secs(CLOCK_PROCESS_CPUTIME_ID) - cpu0;

    const long expected = (long)n_threads * per_thread;
    printf("Erwartet: %ld\n", expected);
    printf("Ergebnis: %ld\n", counter);

    if (counter == expected)
        puts("Ergebnis korrekt");
    else
        printf("FEHLER: %ld Erhoehungen verloren\n", expected - counter);

    printf("Laufzeit: %.6f Sekunden\n", wall);
    printf("CPU-Zeit: %.6f Sekunden\n", cpu);

    must(pthread_mutex_destroy(&mtx), "pthread_mutex_destroy");
    return EXIT_SUCCESS;
}
