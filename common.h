// common.h: kleine Hilfsfunktionen fuer alle Aufgaben
#ifndef COMMON_H
#define COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// Prueft den Rueckgabewert einer pthread-Funktion: bei Fehler wird das Programm beendet.
static inline void check(int rc, const char *was) {
    if (rc != 0) {
        fprintf(stderr, "Fehler bei %s (Code %d)\n", was, rc);
        exit(1);
    }
}

// Liefert die Zeit der angegebenen Uhr in Sekunden.
// CLOCK_MONOTONIC = verstrichene Zeit (Stoppuhr)
// CLOCK_PROCESS_CPUTIME_ID = CPU-Zeit aller Threads des Prozesses zusammen
static inline double zeit(clockid_t uhr) {
    struct timespec ts;
    clock_gettime(uhr, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static int vergleiche(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

// Sortiert die Messwerte und gibt Median, Minimum und Maximum aus.
static inline double median_ausgeben(const char *name, double *werte, int n) {
    qsort(werte, n, sizeof(double), vergleiche);
    double median = (n % 2) ? werte[n / 2] : (werte[n / 2 - 1] + werte[n / 2]) / 2;
    printf("  %-14s Median %.4f s   (min %.4f, max %.4f, %d Laeufe)\n",
           name, median, werte[0], werte[n - 1], n);
    return median;
}
#endif
