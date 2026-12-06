// Aufgabe 5B: gleiche Gitterberechnung wie Aufgabe 4B, aber mit der Spin-Barriere
// Jede innere Zelle = Mittelwert der 4 Nachbarn. Zwei Puffer, Rollen werden getauscht.
#include <pthread.h>
#include <string.h>
#include <math.h>
#include "../common.h"
#include "spin_barriere.h"

#define WIEDERHOLUNGEN 5     // jede Messung 5x, dann Median und Streuung
#define TOLERANZ 1e-9

int S, I, T, ungleich;       // Gittergroesse SxS, Iterationen, Threads, Arbeitsverteilung
double *quelle, *ziel;       // aktuelle Rollen der beiden Puffer (gemeinsam!)
spin_barriere_t bar;

#define P(g, r, c) ((g)[(r) * S + (c)])

void initialisieren(double *g) {                 // Randwerte: oben 100, sonst 0
    memset(g, 0, sizeof(double) * S * S);
    for (int c = 0; c < S; c++) P(g, 0, c) = 100.0;
}

void zeilen_berechnen(double *q, double *z, int von, int bis) {   // Zeilen [von, bis)
    for (int r = von; r < bis; r++)
        for (int c = 1; c < S - 1; c++)
            P(z, r, c) = (P(q, r - 1, c) + P(q, r + 1, c) + P(q, r, c - 1) + P(q, r, c + 1)) / 4.0;
}

typedef struct { int nr, von, bis; } auftrag_t;

void *arbeiter(void *arg) {
    auftrag_t *a = arg;
    for (int it = 0; it < I; it++) {
        zeilen_berechnen(quelle, ziel, a->von, a->bis);   // 1. eigenen Bereich berechnen
        spin_barriere_warten(&bar);                            // 2. erste Barriere
        if (a->nr == 0) {                                 // 3. festgelegter Thread tauscht
            double *tmp = quelle; quelle = ziel; ziel = tmp;
        }
        spin_barriere_warten(&bar);                            // 4. zweite Barriere: naechste Iteration
    }
    return NULL;
}

// Innere Zeilen 1..S-2 auf T Threads verteilen. ungleich=1: Thread 0 bekommt die Haelfte.
void verteilen(auftrag_t *a) {
    int innen = S - 2, start = 1;
    for (int i = 0; i < T; i++) {
        int anzahl;
        if (ungleich && T > 1)
            anzahl = (i == 0) ? innen / 2 : (innen - innen / 2) / (T - 1) + (i - 1 < (innen - innen / 2) % (T - 1));
        else
            anzahl = innen / T + (i < innen % T);
        a[i].nr = i;  a[i].von = start;  a[i].bis = start + anzahl;   // anzahl kann 0 sein
        start += anzahl;
    }
}

double *parallel(double *A, double *B) {
    initialisieren(A);  initialisieren(B);
    quelle = A;  ziel = B;
    pthread_t th[T];
    auftrag_t auftrag[T];
    verteilen(auftrag);
    spin_barriere_init(&bar, T);
    for (int i = 0; i < T; i++)
        check(pthread_create(&th[i], NULL, arbeiter, &auftrag[i]), "pthread_create");
    for (int i = 0; i < T; i++) check(pthread_join(th[i], NULL), "pthread_join");
    return quelle;                     // nach dem letzten Tausch liegt das Ergebnis hier
}

double *sequenziell(double *A, double *B) {
    initialisieren(A);  initialisieren(B);
    double *q = A, *z = B;
    for (int it = 0; it < I; it++) {
        zeilen_berechnen(q, z, 1, S - 1);
        double *tmp = q; q = z; z = tmp;
    }
    return q;
}

int main(int argc, char *argv[]) {
    if (argc < 4 || argc > 5) {
        printf("Aufruf: %s <Gittergroesse> <Iterationen> <Threads> [ungleich]\n", argv[0]);
        return 1;
    }
    S = atoi(argv[1]);  I = atoi(argv[2]);  T = atoi(argv[3]);
    ungleich = (argc == 5 && strcmp(argv[4], "ungleich") == 0);
    if (S < 3 || I <= 0 || T <= 0) { printf("Gitter >= 3, Iterationen und Threads > 0\n"); return 1; }

    double *A = malloc(sizeof(double) * S * S), *B = malloc(sizeof(double) * S * S);
    double *A2 = malloc(sizeof(double) * S * S), *B2 = malloc(sizeof(double) * S * S);
    if (!A || !B || !A2 || !B2) { printf("malloc-Fehler\n"); return 1; }

    double seq_wand[WIEDERHOLUNGEN], par_wand[WIEDERHOLUNGEN], par_cpu[WIEDERHOLUNGEN];
    double *ref = NULL, *erg = NULL;
    for (int w = 0; w < WIEDERHOLUNGEN; w++) {
        double t0 = zeit(CLOCK_MONOTONIC);
        ref = sequenziell(A2, B2);
        seq_wand[w] = zeit(CLOCK_MONOTONIC) - t0;

        double w0 = zeit(CLOCK_MONOTONIC), c0 = zeit(CLOCK_PROCESS_CPUTIME_ID);
        erg = parallel(A, B);
        par_wand[w] = zeit(CLOCK_MONOTONIC) - w0;
        par_cpu[w] = zeit(CLOCK_PROCESS_CPUTIME_ID) - c0;
    }

    double max_abw = 0;
    for (int k = 0; k < S * S; k++) max_abw = fmax(max_abw, fabs(erg[k] - ref[k]));

    printf("Gitter %dx%d, %d Iterationen, %d Threads, Verteilung %s, Barriere: Spin (aktives Warten)\n",
           S, S, I, T, ungleich ? "ungleich" : "gleich");
    printf("  Vergleich mit Referenz: max. Abweichung %.2e  %s\n", max_abw, max_abw <= TOLERANZ ? "OK" : "FEHLER");
    double ms = median_ausgeben("sequenziell", seq_wand, WIEDERHOLUNGEN);
    double mp = median_ausgeben("parallel", par_wand, WIEDERHOLUNGEN);
    median_ausgeben("CPU-Zeit par.", par_cpu, WIEDERHOLUNGEN);
    printf("  Speedup (Median): %.2f\n", ms / mp);

    free(A); free(B); free(A2); free(B2);
    return max_abw <= TOLERANZ ? 0 : 1;
}
