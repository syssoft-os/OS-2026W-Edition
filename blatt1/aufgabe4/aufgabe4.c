#define _DEFAULT_SOURCE     // damit usleep auch mit -std=c11 deklariert ist
#include <pthread.h>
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


// Aktuelle Zeit in Sekunden
double jetzt(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        printf("Fehler bei clock_gettime\n");
        exit(EXIT_FAILURE);
    }
    return t.tv_sec + t.tv_nsec / 1e9;
}


// ---------- Teil A: Barriere ----------

int barriere_teilnehmer;
int barriere_angekommen = 0;    // wie viele sind in dieser Runde schon da?
int barriere_runde = 0;         // Nummer der aktuellen Runde
pthread_mutex_t barriere_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t barriere_cond = PTHREAD_COND_INITIALIZER;

// Wartet, bis alle Teilnehmer der aktuellen Runde angekommen sind
void barriere_warten(void)
{
    pruefe(pthread_mutex_lock(&barriere_mutex), "pthread_mutex_lock");

    int meine_runde = barriere_runde;
    barriere_angekommen++;

    if (barriere_angekommen == barriere_teilnehmer) {
        // Letzter Thread: Zähler für die nächste Runde zurücksetzen und alle wecken
        barriere_angekommen = 0;
        barriere_runde++;
        pruefe(pthread_cond_broadcast(&barriere_cond), "pthread_cond_broadcast");
    }
    else {
        // Warten, bis die Runde wechselt (while: nach dem Aufwachen neu prüfen)
        while (meine_runde == barriere_runde) {
            pruefe(pthread_cond_wait(&barriere_cond, &barriere_mutex), "pthread_cond_wait");
        }
    }

    pruefe(pthread_mutex_unlock(&barriere_mutex), "pthread_mutex_unlock");
}


// Test: jeder Thread zählt sich vor der Barriere in seiner Runde mit.
// Hinter der Barriere müssen in dieser Runde alle angekommen sein.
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


// ---------- Teil B: Gitter ----------

int n;                  // Gittergröße n x n
int iterationen;
int anzahl_threads;
double *quelle;         // Werte der aktuellen Iteration
double *ziel;           // hierhin werden die neuen Werte geschrieben

// Oberer Rand 100, alle anderen Zellen 0
void initialisiere(double *gitter)
{
    for (int i = 0; i < n * n; i++) {
        gitter[i] = 0.0;
    }
    for (int c = 0; c < n; c++) {
        gitter[c] = 100.0;
    }
}

// Berechnet die Zeilen von bis bis-1 neu: Mittelwert der vier Nachbarn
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

    // Innere Zeilen 1 bis n-2 gleichmäßig verteilen (manche Threads bekommen evtl. keine)
    int innere_zeilen = n - 2;
    int von = 1 + nummer * innere_zeilen / anzahl_threads;
    int bis = 1 + (nummer + 1) * innere_zeilen / anzahl_threads;

    for (int k = 0; k < iterationen; k++) {

        berechne_zeilen(quelle, ziel, von, bis);   // 1. eigenen Bereich berechnen
        barriere_warten();                          // 2. erste Barriere

        if (nummer == 0) {                          // 3. Thread 0 tauscht die Puffer
            double *tausch = quelle;
            quelle = ziel;
            ziel = tausch;
        }
        barriere_warten();                          // 4. zweite Barriere
    }
    return NULL;
}

// Sequentielle Referenz, gemessen wird nur die Rechenschleife
double zeit_sequentiell;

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

    double start = jetzt();
    for (int k = 0; k < iterationen; k++) {
        berechne_zeilen(alt, neu, 1, n - 1);
        double *tausch = alt;
        alt = neu;
        neu = tausch;
    }
    zeit_sequentiell = jetzt() - start;

    free(neu);
    return alt;
}


int main(int argc, char *argv[])
{
    if (argc != 5 || (strcmp(argv[1], "test") != 0 && strcmp(argv[1], "gitter") != 0)) {
        printf("Aufruf: %s test <threads> <runden> <verzoegerung_us>\n", argv[0]);
        printf("        %s gitter <threads> <n> <iterationen>\n", argv[0]);
        return EXIT_FAILURE;
    }

    anzahl_threads = atoi(argv[2]);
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

    // ---------- Teil A: Barriere testen ----------
    if (strcmp(argv[1], "test") == 0) {

        runden = atoi(argv[3]);
        verzoegerung = atoi(argv[4]);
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

    // ---------- Teil B: Gitterberechnung ----------
    else {
        n = atoi(argv[3]);
        iterationen = atoi(argv[4]);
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

        // enthält auch Erzeugen und Joinen der Threads
        double start = jetzt();
        for (int i = 0; i < anzahl_threads; i++) {
            pruefe(pthread_create(&threads[i], NULL, gitter_arbeiter, &nummern[i]), "pthread_create");
        }
        for (int i = 0; i < anzahl_threads; i++) {
            pruefe(pthread_join(threads[i], NULL), "pthread_join");
        }
        double zeit_parallel = jetzt() - start;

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

        printf("Sequentiell: %.6f Sekunden\n", zeit_sequentiell);
        printf("Parallel: %.6f Sekunden\n", zeit_parallel);
        printf("Speedup: %.3f\n", zeit_sequentiell / zeit_parallel);
        printf("Maximale Abweichung: %g\n", max_abweichung);

        if (max_abweichung <= 1e-9) {
            printf("Ergebnis: korrekt (Toleranz 1e-9)\n");
        }
        else {
            printf("Ergebnis: FEHLER, Abweichung zu gross\n");
        }

        free(referenz);
        free(quelle);
        free(ziel);
    }

    pruefe(pthread_mutex_destroy(&barriere_mutex), "pthread_mutex_destroy");
    pruefe(pthread_cond_destroy(&barriere_cond), "pthread_cond_destroy");
    pruefe(pthread_mutex_destroy(&test_mutex), "pthread_mutex_destroy");

    return EXIT_SUCCESS;
}
