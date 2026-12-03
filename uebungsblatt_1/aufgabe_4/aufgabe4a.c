#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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

int anzahl_runden;
int unterschiedlich_schnell;    
long gesamt_angekommen = 0;
int fehler = 0; 
pthread_mutex_t teilnehmer_mutex = PTHREAD_MUTEX_INITIALIZER;


// Teilnehmer läuft Runde für Runde durch die Barriere und prüft danach,
// ob wirklich alle angekommen sind
void* teilnehmer_thread(void* arg) {
    int nr = *(int*)arg;
    for (int r = 0; r < anzahl_runden; r++) {
        if (unterschiedlich_schnell) usleep(nr * 50);  // unterschiedliclh schnelle Threads 
        check(pthread_mutex_lock(&teilnehmer_mutex));
        gesamt_angekommen++;
        check(pthread_mutex_unlock(&teilnehmer_mutex));
        barriere();

        // nach der Barriere nachzählen ob alle da sind 
        check(pthread_mutex_lock(&teilnehmer_mutex));
        if (gesamt_angekommen < (long)(r + 1) * teilnehmer) fehler++;
        check(pthread_mutex_unlock(&teilnehmer_mutex));
    }
    return NULL;
}

int main(int argc, char* argv[]) {
    if (argc != 4){
        printf("falsche Anzahl an command line Argumenten!");
        return 1;
    }

    teilnehmer = atoi(argv[1]);
    anzahl_runden = atoi(argv[2]);
    unterschiedlich_schnell = atoi(argv[3]);

    if (teilnehmer <= 0 || anzahl_runden <= 0) {
        printf("Threads und Runden müssen größer als 0 sein\n");
        return 1;
    }

    pthread_t threads[teilnehmer];
    int nummern[teilnehmer];
    for (int i = 0; i < teilnehmer; i++) {
        nummern[i] = i;
        check(pthread_create(&threads[i], NULL, teilnehmer_thread, &nummern[i]));
    }
    for (int i = 0; i < teilnehmer; i++) {
        check(pthread_join(threads[i], NULL));
    }

    printf("Runden = %d, Runde vorzeitig verlassen = %d\n", runde, fehler);

    check(pthread_mutex_destroy(&barriere_mutex));
    check(pthread_cond_destroy(&alle_da));
    check(pthread_mutex_destroy(&teilnehmer_mutex));

    // Programm starten/ neu kompilieren: 
        // clang -Wall -O0 aufgabe4a.c -o aufgabe4a
    
    // Code ausführen: 
        // ./aufgabe4a threads runden unterschiedlich_schnell
}