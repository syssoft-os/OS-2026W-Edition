// Aufgabe 1, Variante 3: lokaler Zaehler pro Thread + sichere Zusammenfuehrung
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

long counter = 0;
long N;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    // gehoert nur diesem Thread. volatile nur, damit der Compiler die Schleife nicht
    // wegoptimiert (fairer Zeitvergleich); local ist privat, also kein Data Race.
    volatile long local = 0;
    for (long i = 0; i < N; i++) {
        local++;                        // kein Schutz noetig: niemand sonst sieht "local"
    }
    // Einmal am Ende: geschuetzt zum gemeinsamen Zaehler addieren
    if (pthread_mutex_lock(&lock) != 0) { printf("lock-Fehler\n"); exit(1); }
    counter += local;
    if (pthread_mutex_unlock(&lock) != 0) { printf("unlock-Fehler\n"); exit(1); }
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Aufruf: %s <Threads> <N>\n", argv[0]);
        return 1;
    }
    int T = atoi(argv[1]);
    N = atol(argv[2]);
    if (T <= 0 || N <= 0) {
        printf("Threads und N muessen > 0 sein\n");
        return 1;
    }

    pthread_t threads[T];
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int t = 0; t < T; t++) {
        if (pthread_create(&threads[t], NULL, worker, NULL) != 0) {
            printf("Fehler bei pthread_create\n");
            return 1;
        }
    }
    for (int t = 0; t < T; t++) {
        if (pthread_join(threads[t], NULL) != 0) {
            printf("Fehler bei pthread_join\n");
            return 1;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double seconds = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    long expected = (long)T * N;
    printf("Erwartet: %ld  Ergebnis: %ld  %s  Zeit: %.4f s\n",
           expected, counter, counter == expected ? "OK" : "FEHLER", seconds);
    pthread_mutex_destroy(&lock);
    return 0;
}
