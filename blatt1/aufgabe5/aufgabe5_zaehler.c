#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


long zaehler = 0;
long n;
int mit_spinlock;                       // 1 = Spinlock, 0 = Mutex

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
atomic_flag spinlock = ATOMIC_FLAG_INIT;    // frei = nicht gesetzt


// Prüft den Rückgabewert einer pthread-Funktion (0 = alles gut)
void pruefe(int fehler, char *was)
{
    if (fehler != 0) {
        printf("Fehler bei %s: %d\n", was, fehler);
        exit(EXIT_FAILURE);
    }
}


// Zeit in Sekunden: CLOCK_MONOTONIC = verstrichene Zeit, CLOCK_PROCESS_CPUTIME_ID = CPU-Zeit
double zeit(clockid_t uhr)
{
    struct timespec t;
    if (clock_gettime(uhr, &t) != 0) {
        printf("Fehler bei clock_gettime\n");
        exit(EXIT_FAILURE);
    }
    return t.tv_sec + t.tv_nsec / 1e9;
}


// Spinlock: test_and_set setzt das Flag und liefert den alten Wert.
// War es schon gesetzt, hält ein anderer Thread den Lock -> aktiv weiter versuchen.
void spin_sperren(void)
{
    while (atomic_flag_test_and_set(&spinlock)) {
    }
}

void spin_entsperren(void)
{
    atomic_flag_clear(&spinlock);
}


void *zaehlen(void *argument)
{
    (void)argument;     // nicht benutzt
    for (long i = 0; i < n; i++) {
        if (mit_spinlock) {
            spin_sperren();
            zaehler++;
            spin_entsperren();
        }
        else {
            pruefe(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
            zaehler++;
            pruefe(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
        }
    }
    return NULL;
}


int main(int argc, char *argv[])
{
    if (argc != 4 || (strcmp(argv[1], "mutex") != 0 && strcmp(argv[1], "spin") != 0)) {
        printf("Aufruf: %s <mutex|spin> <threads> <n>\n", argv[0]);
        return EXIT_FAILURE;
    }

    mit_spinlock = (strcmp(argv[1], "spin") == 0);
    int anzahl_threads = atoi(argv[2]);
    n = atol(argv[3]);

    if (anzahl_threads < 1 || n < 1) {
        printf("Mindestens 1 Thread und n mindestens 1\n");
        return EXIT_FAILURE;
    }

    pthread_t threads[anzahl_threads];

    double start = zeit(CLOCK_MONOTONIC);
    double cpu_start = zeit(CLOCK_PROCESS_CPUTIME_ID);

    for (int i = 0; i < anzahl_threads; i++) {
        pruefe(pthread_create(&threads[i], NULL, zaehlen, NULL), "pthread_create");
    }
    for (int i = 0; i < anzahl_threads; i++) {
        pruefe(pthread_join(threads[i], NULL), "pthread_join");
    }

    double laufzeit = zeit(CLOCK_MONOTONIC) - start;
    double cpu_zeit = zeit(CLOCK_PROCESS_CPUTIME_ID) - cpu_start;

    long erwartet = anzahl_threads * n;
    printf("Erwartet: %ld\n", erwartet);
    printf("Ergebnis: %ld\n", zaehler);

    if (zaehler == erwartet) {
        printf("Ergebnis korrekt\n");
    }
    else {
        printf("FEHLER: %ld Erhoehungen verloren\n", erwartet - zaehler);
    }

    printf("Laufzeit: %.6f Sekunden\n", laufzeit);
    printf("CPU-Zeit: %.6f Sekunden\n", cpu_zeit);

    pruefe(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");
    return EXIT_SUCCESS;
}
