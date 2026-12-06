#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>


long zaehler = 0;
long n;
int variante;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;


// Prüft den Rückgabewert einer pthread-Funktion (0 = alles gut)
void pruefe(int fehler, char *was)
{
    if (fehler != 0) {
        printf("Fehler bei %s: %d\n", was, fehler);
        exit(EXIT_FAILURE);
    }
}


void *zaehlen(void *argument)
{
    (void)argument;     // nicht benutzt
    // Variante 1: Ohne Mutex
    if (variante == 1) {
        for (long i = 0; i < n; i++) {
            zaehler++;
        }
    }

    // Variante 2: Jede Erhöhung mit Mutex
    else if (variante == 2) {
        for (long i = 0; i < n; i++) {
            pruefe(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
            zaehler++;
            pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
        }
    }

    // Variante 3: Lokal zählen und einmal addieren
    else if (variante == 3) {
        long lokaler_zaehler = 0;

        for (long i = 0; i < n; i++) {
            lokaler_zaehler++;
        }

        pruefe(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        zaehler += lokaler_zaehler;
        pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
    }

    return NULL;
}


int main(int argc, char *argv[])
{
    if (argc != 4) {
        printf("Aufruf: %s variante threads n\n", argv[0]);
        return EXIT_FAILURE;
    }

    variante = atoi(argv[1]);
    int anzahl_threads = atoi(argv[2]);
    n = atol(argv[3]);

    if (variante < 1 || variante > 3) {
        printf("Die Variante muss 1, 2 oder 3 sein\n");
        return EXIT_FAILURE;
    }

    if (anzahl_threads < 1) {
        printf("Es muss mindestens 1 Thread sein\n");
        return EXIT_FAILURE;
    }

    if (n < 1) {
        printf("n muss mindestens 1 sein\n");
        return EXIT_FAILURE;
    }

    pthread_t threads[anzahl_threads];

    struct timespec start, ende;
    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        printf("Fehler bei clock_gettime\n");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < anzahl_threads; i++) {
        pruefe(pthread_create(&threads[i], NULL, zaehlen, NULL), "pthread_create");
    }

    for (int i = 0; i < anzahl_threads; i++) {
        pruefe(pthread_join(threads[i], NULL), "pthread_join");
    }

    if (clock_gettime(CLOCK_MONOTONIC, &ende) != 0) {
        printf("Fehler bei clock_gettime\n");
        return EXIT_FAILURE;
    }

    double sekunden =
        (ende.tv_sec - start.tv_sec) +
        (ende.tv_nsec - start.tv_nsec) / 1000000000.0;

    long erwartet = anzahl_threads * n;

    printf("Erwartet: %ld\n", erwartet);
    printf("Ergebnis: %ld\n", zaehler);

    // Variante 1 bleibt fehlerhaft, auch wenn das Ergebnis zufällig stimmt
    if (variante == 1) {
        printf("Variante 1 ungeschuetzt (Data Race): %ld Erhoehungen verloren\n", erwartet - zaehler);
    }
    else if (zaehler == erwartet) {
        printf("Ergebnis korrekt, keine Erhoehung verloren\n");
    }
    else {
        printf("FEHLER: %ld Erhoehungen verloren\n", erwartet - zaehler);
    }

    printf("Laufzeit: %.6f Sekunden\n", sekunden);

    pruefe(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");

    return EXIT_SUCCESS;
}
