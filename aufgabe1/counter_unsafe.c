// Aufgabe 1, Variante 1: ungeschuetzter Zaehler (absichtlich fehlerhaft)
// Mehrere Threads erhoehen denselben Zaehler ohne Schutz (Data Race).
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

// Gemeinsamer Zaehler, den alle Threads benutzen.
// "volatile" sorgt nur dafuer, dass der Compiler jedes counter++ wirklich
// ausfuehrt (sonst versteckt er den Fehler). volatile schuetzt nichts!
volatile long counter = 0;
long N;   // wie oft jeder Thread erhoeht

void *worker(void *arg) {
    for (long i = 0; i < N; i++) {
        counter++;          // lesen, +1, schreiben (ungeschuetzt)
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

    // 1) Threads starten
    for (int t = 0; t < T; t++) {
        if (pthread_create(&threads[t], NULL, worker, NULL) != 0) {
            printf("Fehler bei pthread_create\n");
            return 1;
        }
    }
    // 2) Auf alle Threads warten
    for (int t = 0; t < T; t++) {
        if (pthread_join(threads[t], NULL) != 0) {
            printf("Fehler bei pthread_join\n");
            return 1;
        }
    }

    long expected = (long)T * N;
    printf("Erwartet: %ld  Ergebnis: %ld  Verloren: %ld\n",
           expected, counter, expected - counter);
    return 0;
}
