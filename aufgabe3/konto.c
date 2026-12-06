// Aufgabe 3: Kontoueberweisungen mit einem Mutex pro Konto
// Strategie gegen Deadlocks: Konten immer in aufsteigender Kontonummer sperren.
#include <pthread.h>
#include <string.h>
#include "../common.h"

#define STARTGUTHABEN 1000

int A;                       // Anzahl Konten
int T;                       // Anzahl Threads
int M;                       // Ueberweisungsvorschlaege pro Thread
int naiv;                    // 1 = falsche Sperrreihenfolge (Deadlock-Demo)
long *guthaben;              // ganzzahlige Guthaben
pthread_mutex_t *konto_m;    // ein eigener Mutex pro Konto
long *erfolgreich;           // erfolgreiche Ueberweisungen pro Thread

void ueberweisen(int von, int nach, long betrag, int thread) {
    int erstes, zweites;
    if (naiv) {                              // falsch: Reihenfolge haengt von der Richtung ab
        erstes = von;  zweites = nach;
    } else {                                 // richtig: immer kleinere Nummer zuerst
        erstes  = von < nach ? von : nach;
        zweites = von < nach ? nach : von;
    }
    check(pthread_mutex_lock(&konto_m[erstes]), "lock");
    check(pthread_mutex_lock(&konto_m[zweites]), "lock");

    // Pruefung + beide Kontobewegungen = eine geschuetzte Operation
    if (guthaben[von] >= betrag) {           // nur bei ausreichender Deckung
        guthaben[von]  -= betrag;
        guthaben[nach] += betrag;
        erfolgreich[thread]++;
    }

    check(pthread_mutex_unlock(&konto_m[zweites]), "unlock");
    check(pthread_mutex_unlock(&konto_m[erstes]), "unlock");
}

void *arbeiter(void *arg) {
    int nr = *(int *)arg;
    unsigned int seed = 1000 + nr;           // fester Seed, aus der Threadnummer abgeleitet
    for (int i = 0; i < M; i++) {
        // Zufallsentscheidungen haengen nicht vom Erfolg ab (reproduzierbar)
        int von    = rand_r(&seed) % A;
        int nach   = (von + 1 + rand_r(&seed) % (A - 1)) % A;   // garantiert != von
        long betrag = 1 + rand_r(&seed) % 300;
        ueberweisen(von, nach, betrag, nr);
    }
    return NULL;
}

// Konsistente Gesamtuebersicht waehrend laufender Transfers:
// alle Konten in aufsteigender Reihenfolge sperren (gleiche Regel, also kein Deadlock),
// summieren, wieder freigeben.
long summe_konsistent(void) {
    for (int k = 0; k < A; k++) check(pthread_mutex_lock(&konto_m[k]), "lock");
    long s = 0;
    for (int k = 0; k < A; k++) s += guthaben[k];
    for (int k = A - 1; k >= 0; k--) check(pthread_mutex_unlock(&konto_m[k]), "unlock");
    return s;
}

int pruefer_fehler = 0, pruefer_anzahl = 0;
void *pruefer(void *arg) {
    (void)arg;
    for (int i = 0; i < 200; i++) {
        if (summe_konsistent() != (long)A * STARTGUTHABEN) pruefer_fehler++;
        pruefer_anzahl++;
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc < 4 || argc > 5) {
        printf("Aufruf: %s <Konten> <Threads> <Vorschlaege pro Thread> [naiv]\n", argv[0]);
        return 1;
    }
    A = atoi(argv[1]);  T = atoi(argv[2]);  M = atoi(argv[3]);
    naiv = (argc == 5 && strcmp(argv[4], "naiv") == 0);
    if (A < 2 || T <= 0 || M <= 0) { printf("Konten >= 2, Threads und Vorschlaege > 0\n"); return 1; }

    guthaben = malloc(A * sizeof(long));
    konto_m = malloc(A * sizeof(pthread_mutex_t));
    erfolgreich = calloc(T, sizeof(long));
    if (!guthaben || !konto_m || !erfolgreich) { printf("malloc-Fehler\n"); return 1; }
    for (int k = 0; k < A; k++) {
        guthaben[k] = STARTGUTHABEN;
        check(pthread_mutex_init(&konto_m[k], NULL), "mutex_init");
    }

    if (naiv) { printf("NAIVE Sperrreihenfolge: kann haengen bleiben (Deadlock)!\n"); fflush(stdout); }

    pthread_t th[T], p;
    int nummer[T];
    for (int i = 0; i < T; i++) {
        nummer[i] = i;
        check(pthread_create(&th[i], NULL, arbeiter, &nummer[i]), "pthread_create");
    }
    if (!naiv) check(pthread_create(&p, NULL, pruefer, NULL), "pthread_create");

    for (int i = 0; i < T; i++) check(pthread_join(th[i], NULL), "pthread_join");
    if (!naiv) check(pthread_join(p, NULL), "pthread_join");

    // Invarianten nach dem Ende aller Threads pruefen
    long summe = 0, ok = 0;
    int negativ = 0;
    for (int k = 0; k < A; k++) {
        summe += guthaben[k];
        if (guthaben[k] < 0) negativ++;
    }
    for (int i = 0; i < T; i++) ok += erfolgreich[i];

    printf("Konten=%d Threads=%d Vorschlaege=%ld erfolgreich=%ld\n", A, T, (long)T * M, ok);
    printf("Summe: %ld (erwartet %ld) %s | negative Konten: %d %s\n",
           summe, (long)A * STARTGUTHABEN, summe == (long)A * STARTGUTHABEN ? "OK" : "FEHLER",
           negativ, negativ == 0 ? "OK" : "FEHLER");
    if (!naiv)
        printf("Gesamtuebersicht waehrend der Transfers: %d Messungen, %s\n",
               pruefer_anzahl, pruefer_fehler == 0 ? "Summe immer korrekt OK" : "FEHLER");

    for (int k = 0; k < A; k++) check(pthread_mutex_destroy(&konto_m[k]), "mutex_destroy");
    free(guthaben); free(konto_m); free(erfolgreich);
    return 0;
}
