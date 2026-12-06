/*
 * Aufgabe 1: Mehrere Threads erhöhen einen gemeinsamen Zähler.
 *   Variante 1: ungeschützt (Data Race)
 *   Variante 2: jede Erhöhung unter Mutex
 *   Variante 3: lokal zählen, am Ende einmal unter Mutex addieren
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum mode { MODE_UNSAFE = 1, MODE_LOCKED = 2, MODE_LOCAL = 3 };

static long shared_count = 0;
static long increments_per_thread;
static enum mode mode;
static pthread_mutex_t count_lock = PTHREAD_MUTEX_INITIALIZER;

/* Beendet das Programm, wenn eine pthread-Funktion einen Fehlercode liefert. */
static void must(int rc, const char *call) {
    if (rc == 0)
        return;
    fprintf(stderr, "Fehler bei %s: %d\n", call, rc);
    exit(EXIT_FAILURE);
}

static double elapsed_seconds(const struct timespec *from, const struct timespec *to) {
    return (double)(to->tv_sec - from->tv_sec) + (to->tv_nsec - from->tv_nsec) / 1e9;
}

static void *worker(void *unused) {
    (void)unused;

    switch (mode) {
    case MODE_UNSAFE:
        for (long k = 0; k < increments_per_thread; ++k)
            ++shared_count;
        break;

    case MODE_LOCKED:
        for (long k = 0; k < increments_per_thread; ++k) {
            must(pthread_mutex_lock(&count_lock), "pthread_mutex_lock");
            ++shared_count;
            must(pthread_mutex_unlock(&count_lock), "pthread_mutex_unlock");
        }
        break;

    case MODE_LOCAL: {
        long mine = 0;
        for (long k = 0; k < increments_per_thread; ++k)
            ++mine;
        must(pthread_mutex_lock(&count_lock), "pthread_mutex_lock");
        shared_count += mine;
        must(pthread_mutex_unlock(&count_lock), "pthread_mutex_unlock");
        break;
    }
    }

    return NULL;
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "Aufruf: %s variante threads n\n", argv[0]);
        return EXIT_FAILURE;
    }

    int chosen = atoi(argv[1]);
    int thread_count = atoi(argv[2]);
    increments_per_thread = atol(argv[3]);

    if (chosen < MODE_UNSAFE || chosen > MODE_LOCAL) {
        fprintf(stderr, "Die Variante muss 1, 2 oder 3 sein\n");
        return EXIT_FAILURE;
    }
    if (thread_count < 1) {
        fprintf(stderr, "Es muss mindestens 1 Thread sein\n");
        return EXIT_FAILURE;
    }
    if (increments_per_thread < 1) {
        fprintf(stderr, "n muss mindestens 1 sein\n");
        return EXIT_FAILURE;
    }
    mode = (enum mode)chosen;

    pthread_t tids[thread_count];
    struct timespec t0, t1;

    if (clock_gettime(CLOCK_MONOTONIC, &t0) != 0) {
        perror("clock_gettime");
        return EXIT_FAILURE;
    }

    for (int t = 0; t < thread_count; ++t)
        must(pthread_create(&tids[t], NULL, worker, NULL), "pthread_create");
    for (int t = 0; t < thread_count; ++t)
        must(pthread_join(tids[t], NULL), "pthread_join");

    if (clock_gettime(CLOCK_MONOTONIC, &t1) != 0) {
        perror("clock_gettime");
        return EXIT_FAILURE;
    }

    const long expected = (long)thread_count * increments_per_thread;
    const long lost = expected - shared_count;

    printf("Erwartet: %ld\n", expected);
    printf("Ergebnis: %ld\n", shared_count);

    /* Variante 1 bleibt fehlerhaft, auch wenn das Ergebnis zufällig stimmt. */
    if (mode == MODE_UNSAFE)
        printf("Variante 1 ungeschuetzt (Data Race): %ld Erhoehungen verloren\n", lost);
    else if (lost == 0)
        printf("Ergebnis korrekt, keine Erhoehung verloren\n");
    else
        printf("FEHLER: %ld Erhoehungen verloren\n", lost);

    printf("Laufzeit: %.6f Sekunden\n", elapsed_seconds(&t0, &t1));

    must(pthread_mutex_destroy(&count_lock), "pthread_mutex_destroy");
    return EXIT_SUCCESS;
}
