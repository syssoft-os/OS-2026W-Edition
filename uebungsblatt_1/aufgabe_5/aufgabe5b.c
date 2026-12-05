#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <stdatomic.h>

void check(int ergebnis) {
    if (ergebnis != 0) {
        printf("Fehler: %s\n", strerror(ergebnis));
        exit(1);
    }
}

pthread_mutex_t barriere_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t alle_da = PTHREAD_COND_INITIALIZER;

int teilnehmer;
int angekommen = 0; // wieviele in der aktuellen Runde angekommen sind 
int runde = 0;  // nummer der aktuellen Runde 

void barriere(void) {
    check(pthread_mutex_lock(&barriere_mutex));
    int meine_runde = runde;
    angekommen++; 
    if (angekommen == teilnehmer) { // letzter Teilnehmer
        angekommen = 0; 
        runde++; 
        check(pthread_cond_broadcast(&alle_da));  // alle wartenden wecken 
    }
    else{ // alle anderen Teilnehmer 
        while (runde == meine_runde) {
            check(pthread_cond_wait(&alle_da, &barriere_mutex));
        }
    }
    check(pthread_mutex_unlock(&barriere_mutex));
}


atomic_int spin_angekommen = 0; // wie viele in der aktuellen Runde schon da sind
atomic_int spin_runde = 0; // Nummer der aktuellen Runde

void spin_barriere(void) {
    int meine_runde = atomic_load(&spin_runde);
    if (atomic_fetch_add(&spin_angekommen, 1) == teilnehmer - 1) { // letzter Teilnehmer
        atomic_store(&spin_angekommen, 0);                          
        atomic_store(&spin_runde, meine_runde + 1); // Runde beenden
    } else {
        while (atomic_load(&spin_runde) == meine_runde) {
            // aktiv warten, bis meine Runde vorbei ist
        }
    }
}

int variante; // 1 = blockierende Barriere, 2 = Spin Barrier
int ungleich; // 1 = Thread 0 bekommt mehr Arbeit

void warten(void) {
    if (variante == 1) barriere();
    else spin_barriere();
}


int n; // n x n Gitter 
int iterationen;
double* alt;  // aus diesem Gitter lesen
double* neu;  // in diesem Gitter schreiben 

void initialisieren(double* g) {
    for (int k = 0; k < n * n; k++) {
        g[k] = 0.0; // alle Werte auf 0
    }
    for (int c = 0; c < n; c++) {
        g[c] = 42.0; // oberste Zeile 42
    }
}

// inneren Zeilen berechenen Mittelwerte aus Nachbarn 
void berechne_zeilen(double* von, double* nach, int start, int ende) {
    for (int r = start; r < ende; r++) {
        for (int c = 1; c < n - 1; c++) {
            nach[r * n + c] = (von[(r - 1) * n + c] + von[(r + 1) * n + c] + von[r * n + c - 1] + von[r * n + c + 1]) / 4.0;
        }
    }
}

void* gitter_thread(void* arg) {
    int nr = *(int*)arg;
    int innen = n - 2; // innere Zeilen ohne oberste udn unterste 
    // Zeilen auf threads aufteilen 
    int start = 1 + nr * innen / teilnehmer; 
    int ende = 1 + (nr + 1) * innen / teilnehmer;       

    for (int i = 0; i < iterationen; i++) {
        berechne_zeilen(alt, neu, start, ende);
        if (ungleich && nr == 0) { // Thread 0 rechnet seine Zeilen 3-mal extra
            for (int x = 0; x < 3; x++) berechne_zeilen(alt, neu, start, ende);
        }
        warten();
        if (nr == 0) { // Thread 0: Gitter tauschen
            double* tmp = alt;
            alt = neu;
            neu = tmp;
        }
        warten();
    }
    return NULL;
}

double zeit(clockid_t uhr) {
    struct timespec t;
    clock_gettime(uhr, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char* argv[]) {
    if (argc != 6){
        printf("falsche Anzahl an command line Argumenten!");
        return 1;
    }

    variante = atoi(argv[1]);
    teilnehmer = atoi(argv[2]);
    n = atoi(argv[3]);
    iterationen = atoi(argv[4]);
    ungleich = atoi(argv[5]);
    if (variante < 1 || variante > 2 || teilnehmer <= 0 || n < 3 || iterationen <= 0) {
        printf("Threads und Iterationen größer als 0, Größe mindestens 3\n");
        return 1;
    }

    // SPeicher für Gitter reservieren (einmal mit, einmal ohne Threads)
    // ohne Threads
    double* seq_alt = malloc(n * n * sizeof(double)); 
    double* seq_neu = malloc(n * n * sizeof(double)); 
    // mit Threads
    alt = malloc(n * n * sizeof(double)); 
    neu = malloc(n * n * sizeof(double)); 
    // Prüfen ob speicher reserviert 
    if (seq_alt == NULL || seq_neu == NULL || alt == NULL || neu == NULL) {
        printf("Fehler: kein Speicher\n");
        return 1;
    }

    // Alle gleich initialisieren 
    initialisieren(seq_alt); 
    initialisieren(seq_neu);
    initialisieren(alt);    
    initialisieren(neu);

    // RECHUNGN OHNE THREADS 
    double t0 = zeit(CLOCK_MONOTONIC);
    for (int i = 0; i < iterationen; i++) {
        berechne_zeilen(seq_alt, seq_neu, 1, n - 1);
        double* tmp = seq_alt;
        seq_alt = seq_neu;
        seq_neu = tmp;
    }
    double zeit_seq = zeit(CLOCK_MONOTONIC) - t0;

    // RECHUNGN MIT THREADS 
    pthread_t threads[teilnehmer];
    int nummern[teilnehmer];
    t0 = zeit(CLOCK_MONOTONIC);
    double cpu0 = zeit(CLOCK_PROCESS_CPUTIME_ID);
    for (int i = 0; i < teilnehmer; i++) {
        nummern[i] = i;
        check(pthread_create(&threads[i], NULL, gitter_thread, &nummern[i]));
    }
    for (int i = 0; i < teilnehmer; i++) {
        check(pthread_join(threads[i], NULL));
    }
    double zeit_par = zeit(CLOCK_MONOTONIC) - t0;
    double cpu_par = zeit(CLOCK_PROCESS_CPUTIME_ID) - cpu0;

    double toleranz = 1e-9;
    int fehler = 0;
    for (int k = 0; k < n * n; k++) {
        if (fabs(alt[k] - seq_alt[k]) > toleranz) fehler++;   // Zelle weicht zu stark ab
    }
    printf("Zellen ausserhalb der Toleranz = %d\n", fehler);
        printf("sequenziell = %.4f s, parallel = %.4f s, CPU-Zeit parallel = %.4f s\n", zeit_seq, zeit_par, cpu_par);


    free(seq_alt); free(seq_neu); free(alt); free(neu);
    check(pthread_mutex_destroy(&barriere_mutex));
    check(pthread_cond_destroy(&alle_da));

    // Programm starten/ neu kompilieren: 
        // clang -Wall -O0 aufgabe5b.c -o aufgabe5b
    
    // Code ausführen: 
        // ./aufgabe5b variante threads größe_n iterationen ungleich
}