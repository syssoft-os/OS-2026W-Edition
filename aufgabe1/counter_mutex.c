// Aufgabe 1, Variante 2: Zaehler mit Mutex bei jedem Zugriff (korrekt)
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

long counter = 0;
long N;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    for (long i = 0; i < N; i++) {
        if (pthread_mutex_lock(&lock) != 0) { printf("lock-Fehler\n"); exit(1); }
        counter++;                                   // nur ein Thread gleichzeitig hier
        if (pthread_mutex_unlock(&lock) != 0) { printf("unlock-Fehler\n"); exit(1); }
    }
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
    clock_gettime(CLOCK_MONOTONIC, &start);          // Zeitmessung Start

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

    clock_gettime(CLOCK_MONOTONIC, &end);            // Zeitmessung Ende
    double seconds = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;

    long expected = (long)T * N;
    printf("Erwartet: %ld  Ergebnis: %ld  %s  Zeit: %.4f s\n",
           expected, counter, counter == expected ? "OK" : "FEHLER", seconds);
    pthread_mutex_destroy(&lock);                    // Ressource freigeben
    return 0;
}
