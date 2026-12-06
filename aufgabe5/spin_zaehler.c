// Aufgabe 5A + 5C: gemeinsamer Zaehler mit Spinlock oder Mutex (gleiche Arbeitslast)
#include <pthread.h>
#include <string.h>
#include "../common.h"
#include "spinlock.h"

#define WIEDERHOLUNGEN 5

long zaehler, N;
int spin;                                     // 1 = Spinlock, 0 = Mutex
spinlock_t_eigen sl = SPINLOCK_INIT;
pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;

void *arbeiter(void *arg) {
    (void)arg;
    for (long i = 0; i < N; i++) {
        if (spin) {
            spin_lock(&sl);
            zaehler++;
            spin_unlock(&sl);
        } else {
            check(pthread_mutex_lock(&mx), "lock");
            zaehler++;
            check(pthread_mutex_unlock(&mx), "unlock");
        }
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 4 || (strcmp(argv[1], "spin") && strcmp(argv[1], "mutex"))) {
        printf("Aufruf: %s spin|mutex <Threads> <N>\n", argv[0]);
        return 1;
    }
    spin = strcmp(argv[1], "spin") == 0;
    int T = atoi(argv[2]);  N = atol(argv[3]);
    if (T <= 0 || N <= 0) { printf("Werte muessen > 0 sein\n"); return 1; }

    double wand[WIEDERHOLUNGEN], cpu[WIEDERHOLUNGEN];
    int ok = 1;
    for (int w = 0; w < WIEDERHOLUNGEN; w++) {
        zaehler = 0;
        pthread_t th[T];
        double w0 = zeit(CLOCK_MONOTONIC), c0 = zeit(CLOCK_PROCESS_CPUTIME_ID);
        for (int i = 0; i < T; i++) check(pthread_create(&th[i], NULL, arbeiter, NULL), "pthread_create");
        for (int i = 0; i < T; i++) check(pthread_join(th[i], NULL), "pthread_join");
        wand[w] = zeit(CLOCK_MONOTONIC) - w0;
        cpu[w] = zeit(CLOCK_PROCESS_CPUTIME_ID) - c0;
        if (zaehler != (long)T * N) ok = 0;
    }
    printf("%s, %d Threads, N=%ld: Ergebnis %s\n", spin ? "Spinlock" : "Mutex", T, N,
           ok ? "immer korrekt OK" : "FEHLER");
    median_ausgeben("Wandzeit", wand, WIEDERHOLUNGEN);
    median_ausgeben("CPU-Zeit", cpu, WIEDERHOLUNGEN);
    return ok ? 0 : 1;
}
