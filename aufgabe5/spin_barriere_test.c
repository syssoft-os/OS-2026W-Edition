// Aufgabe 5B: Test der Spin-Barriere (gleiche Tests wie Aufgabe 4A)
// Viele kurze Runden, ungleich schnelle Teilnehmer, auch 1 Teilnehmer.
#include <pthread.h>
#include "../common.h"
#include "spin_barriere.h"

int T, R;                     // Teilnehmer, Runden
spin_barriere_t bar;
int *angekommen_in;           // angekommen_in[r] = wie viele haben Runde r erreicht
pthread_mutex_t stat_m = PTHREAD_MUTEX_INITIALIZER;
int fehler = 0;

void *teilnehmer(void *arg) {
    int nr = *(int *)arg;
    for (int r = 0; r < R; r++) {
        // Ungleich schnelle Teilnehmer simulieren: Thread nr arbeitet nr*200 Schritte
        volatile long arbeit = 0;
        for (int k = 0; k < nr * 200; k++) arbeit++;

        check(pthread_mutex_lock(&stat_m), "lock");
        angekommen_in[r]++;
        check(pthread_mutex_unlock(&stat_m), "unlock");

        spin_barriere_warten(&bar);

        // Nach der Barriere muessen alle T Teilnehmer Runde r erreicht haben
        check(pthread_mutex_lock(&stat_m), "lock");
        if (angekommen_in[r] != T) fehler++;
        check(pthread_mutex_unlock(&stat_m), "unlock");
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 3) { printf("Aufruf: %s <Teilnehmer> <Runden>\n", argv[0]); return 1; }
    T = atoi(argv[1]);  R = atoi(argv[2]);
    if (T <= 0 || R <= 0) { printf("Werte muessen > 0 sein\n"); return 1; }

    angekommen_in = calloc(R, sizeof(int));
    if (!angekommen_in) { printf("calloc-Fehler\n"); return 1; }
    spin_barriere_init(&bar, T);

    pthread_t th[T];
    int nummer[T];
    for (int i = 0; i < T; i++) {
        nummer[i] = i;
        check(pthread_create(&th[i], NULL, teilnehmer, &nummer[i]), "pthread_create");
    }
    for (int i = 0; i < T; i++) check(pthread_join(th[i], NULL), "pthread_join");

    printf("Teilnehmer=%d Runden=%d: %s\n", T, R,
           fehler == 0 ? "kein Thread hat eine Runde zu frueh verlassen OK" : "FEHLER");
    free(angekommen_in);
    return fehler == 0 ? 0 : 1;
}
