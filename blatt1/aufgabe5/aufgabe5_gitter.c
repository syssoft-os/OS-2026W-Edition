#define _DEFAULT_SOURCE     // damit usleep auch mit -std=c11 deklariert ist
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>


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


// ---------- Barrieren ----------

int barriere_teilnehmer;
int mit_spin;                   // 1 = Spin Barrier, 0 = blockierende Barriere

// Blockierende Barriere aus Aufgabe 4 (Mutex + Bedingungsvariable)
int angekommen = 0;
int runde = 0;
pthread_mutex_t barriere_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t barriere_cond = PTHREAD_COND_INITIALIZER;

void barriere_blockierend(void)
{
    pruefe(pthread_mutex_lock(&barriere_mutex), "pthread_mutex_lock");

    int meine_runde = runde;
    angekommen++;

    if (angekommen == barriere_teilnehmer) {
        angekommen = 0;
        runde++;
        pruefe(pthread_cond_broadcast(&barriere_cond), "pthread_cond_broadcast");
    }
    else {
        while (meine_runde == runde) {
            pruefe(pthread_cond_wait(&barriere_cond, &barriere_mutex), "pthread_cond_wait");
        }
    }

    pruefe(pthread_mutex_unlock(&barriere_mutex), "pthread_mutex_unlock");
}

// Spin Barrier mit Atomics (sequenziell konsistent, Standard bei atomic_*)
atomic_int spin_angekommen = 0;
atomic_int spin_runde = 0;

void barriere_spin(void)
{
    // Runde merken, bevor man sich anmeldet
    int meine_runde = atomic_load(&spin_runde);

    // fetch_add liefert den alten Wert, + 1 = wievielter Teilnehmer ich bin
    if (atomic_fetch_add(&spin_angekommen, 1) + 1 == barriere_teilnehmer) {
        // Letzter Thread: Zähler zurücksetzen, dann die nächste Runde freigeben
        atomic_store(&spin_angekommen, 0);
        atomic_fetch_add(&spin_runde, 1);
    }
    else {
        // Aktiv warten, bis die Runde wechselt
        while (atomic_load(&spin_runde) == meine_runde) {
        }
    }
}

void barriere_warten(void)
{
    if (mit_spin) {
        barriere_spin();
    }
    else {
        barriere_blockierend();
    }
}


// ---------- Test der Barriere (wie in Aufgabe 4) ----------

int runden;
int verzoegerung;               // Thread i schläft i * verzoegerung µs
int *ankuenfte;                 // ankuenfte[r] = Threads, die Runde r erreicht haben
int zu_frueh = 0;
pthread_mutex_t test_mutex = PTHREAD_MUTEX_INITIALIZER;

void *test_arbeiter(void *argument)
{
    int nummer = *(int *)argument;

    for (int r = 0; r < runden; r++) {
        int pause = nummer * verzoegerung;
        if (pause > 0 && usleep(pause) != 0) {
            printf("Fehler bei usleep\n");
            exit(EXIT_FAILURE);
        }

        pruefe(pthread_mutex_lock(&test_mutex), "pthread_mutex_lock");
        ankuenfte[r]++;
        pruefe(pthread_mutex_unlock(&test_mutex), "pthread_mutex_unlock");

        barriere_warten();

        pruefe(pthread_mutex_lock(&test_mutex), "pthread_mutex_lock");
        if (ankuenfte[r] < barriere_teilnehmer) {
            zu_frueh++;
        }
        pruefe(pthread_mutex_unlock(&test_mutex), "pthread_mutex_unlock");
    }
    return NULL;
}


// ---------- Gitter (wie in Aufgabe 4) ----------

int n;
int iterationen;
int anzahl_threads;
int ungleich;                   // 1 = Thread 0 bekommt die Hälfte aller Zeilen
double *quelle;
double *ziel;

void initialisiere(double *gitter)
{
    for (int i = 0; i < n * n; i++) {
        gitter[i] = 0.0;
    }
    for (int c = 0; c < n; c++) {
        gitter[c] = 100.0;
    }
}

void berechne_zeilen(double *alt, double *neu, int von, int bis)
{
    for (int r = von; r < bis; r++) {
        for (int c = 1; c < n - 1; c++) {
            neu[r * n + c] = (alt[(r - 1) * n + c] + alt[(r + 1) * n + c] +
                              alt[r * n + c - 1] + alt[r * n + c + 1]) / 4.0;
        }
    }
}

void *gitter_arbeiter(void *argument)
{
    int nummer = *(int *)argument;
    int innere_zeilen = n - 2;
    int von, bis;

    if (ungleich && anzahl_threads > 1) {
        // Bewusst ungleich: Thread 0 bekommt die Hälfte, die anderen teilen sich den Rest
        int haelfte = innere_zeilen / 2;
        int rest = innere_zeilen - haelfte;
        if (nummer == 0) {
            von = 1;
            bis = 1 + haelfte;
        }
        else {
            von = 1 + haelfte + (nummer - 1) * rest / (anzahl_threads - 1);
            bis = 1 + haelfte + nummer * rest / (anzahl_threads - 1);
        }
    }
    else {
        von = 1 + nummer * innere_zeilen / anzahl_threads;
        bis = 1 + (nummer + 1) * innere_zeilen / anzahl_threads;
    }

    for (int k = 0; k < iterationen; k++) {
        berechne_zeilen(quelle, ziel, von, bis);
        barriere_warten();
        if (nummer == 0) {
            double *tausch = quelle;
            quelle = ziel;
            ziel = tausch;
        }
        barriere_warten();
    }
    return NULL;
}

double *sequentiell(void)
{
    double *alt = malloc(n * n * sizeof(double));
    double *neu = malloc(n * n * sizeof(double));
    if (alt == NULL || neu == NULL) {
        printf("Speicher konnte nicht reserviert werden\n");
        exit(EXIT_FAILURE);
    }
    initialisiere(alt);
    initialisiere(neu);

    for (int k = 0; k < iterationen; k++) {
        berechne_zeilen(alt, neu, 1, n - 1);
        double *tausch = alt;
        alt = neu;
        neu = tausch;
    }
    free(neu);
    return alt;
}


int main(int argc, char *argv[])
{
    int ist_test = (argc == 6 && strcmp(argv[1], "test") == 0);
    int ist_gitter = (argc == 7 && strcmp(argv[1], "gitter") == 0);

    if ((!ist_test && !ist_gitter) ||
        (strcmp(argv[2], "blockierend") != 0 && strcmp(argv[2], "spin") != 0)) {
        printf("Aufruf: %s test <blockierend|spin> <threads> <runden> <verzoegerung_us>\n", argv[0]);
        printf("        %s gitter <blockierend|spin> <threads> <n> <iterationen> <ungleich 0|1>\n", argv[0]);
        return EXIT_FAILURE;
    }

    mit_spin = (strcmp(argv[2], "spin") == 0);
    anzahl_threads = atoi(argv[3]);
    if (anzahl_threads < 1) {
        printf("Es muss mindestens 1 Thread sein\n");
        return EXIT_FAILURE;
    }
    barriere_teilnehmer = anzahl_threads;

    pthread_t threads[anzahl_threads];
    int nummern[anzahl_threads];
    for (int i = 0; i < anzahl_threads; i++) {
        nummern[i] = i;
    }

    if (ist_test) {
        runden = atoi(argv[4]);
        verzoegerung = atoi(argv[5]);
        if (runden < 1 || verzoegerung < 0) {
            printf("Mindestens 1 Runde, Verzoegerung nicht negativ\n");
            return EXIT_FAILURE;
        }
        ankuenfte = calloc(runden, sizeof(int));
        if (ankuenfte == NULL) {
            printf("Kein Speicher\n");
            return EXIT_FAILURE;
        }

        for (int i = 0; i < anzahl_threads; i++) {
            pruefe(pthread_create(&threads[i], NULL, test_arbeiter, &nummern[i]), "pthread_create");
        }
        for (int i = 0; i < anzahl_threads; i++) {
            pruefe(pthread_join(threads[i], NULL), "pthread_join");
        }

        free(ankuenfte);

        printf("Zu frueh verlassene Runden: %d\n", zu_frueh);
        if (zu_frueh == 0) {
            printf("Ergebnis: Barriere korrekt\n");
        }
        else {
            printf("Ergebnis: FEHLER in der Barriere\n");
        }
    }

    else {
        n = atoi(argv[4]);
        iterationen = atoi(argv[5]);
        ungleich = atoi(argv[6]);
        if (n < 3 || iterationen < 1) {
            printf("n muss mindestens 3 sein, mindestens 1 Iteration\n");
            return EXIT_FAILURE;
        }

        double *referenz = sequentiell();

        quelle = malloc(n * n * sizeof(double));
        ziel = malloc(n * n * sizeof(double));
        if (quelle == NULL || ziel == NULL) {
            printf("Speicher konnte nicht reserviert werden\n");
            return EXIT_FAILURE;
        }
        initialisiere(quelle);
        initialisiere(ziel);

        double start = zeit(CLOCK_MONOTONIC);
        double cpu_start = zeit(CLOCK_PROCESS_CPUTIME_ID);

        for (int i = 0; i < anzahl_threads; i++) {
            pruefe(pthread_create(&threads[i], NULL, gitter_arbeiter, &nummern[i]), "pthread_create");
        }
        for (int i = 0; i < anzahl_threads; i++) {
            pruefe(pthread_join(threads[i], NULL), "pthread_join");
        }

        double laufzeit = zeit(CLOCK_MONOTONIC) - start;
        double cpu_zeit = zeit(CLOCK_PROCESS_CPUTIME_ID) - cpu_start;

        double max_abweichung = 0.0;
        for (int i = 0; i < n * n; i++) {
            double abweichung = quelle[i] - referenz[i];
            if (abweichung < 0) {
                abweichung = -abweichung;
            }
            if (abweichung > max_abweichung) {
                max_abweichung = abweichung;
            }
        }

        if (max_abweichung <= 1e-9) {
            printf("Ergebnis: korrekt (Toleranz 1e-9)\n");
        }
        else {
            printf("Ergebnis: FEHLER, Abweichung zu gross\n");
        }
        printf("Laufzeit: %.6f Sekunden\n", laufzeit);
        printf("CPU-Zeit: %.6f Sekunden\n", cpu_zeit);

        free(referenz);
        free(quelle);
        free(ziel);
    }

    pruefe(pthread_mutex_destroy(&barriere_mutex), "pthread_mutex_destroy");
    pruefe(pthread_cond_destroy(&barriere_cond), "pthread_cond_destroy");
    pruefe(pthread_mutex_destroy(&test_mutex), "pthread_mutex_destroy");

    return EXIT_SUCCESS;
}
