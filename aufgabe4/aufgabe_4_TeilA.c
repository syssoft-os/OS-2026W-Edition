// barriere für feste teilnehmerzahl

/*
mutex und bedingungsvariable für eine feste positive teilnehmerzahl
kein thread darf runde verlassen bevor alle teilnehmer angenommen sind

wiederverwendbarkeit derselben barriere über viele runden

teste:
- viele kurze Runden
- ungleich schnelle Teilnehmer
- ein einzelner Teilnehmer

*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <stdatomic.h>
#include <stdarg.h>

// werden pro Testlauf gesetzt
int NUM_THREADS;
int ANZAHL_RUNDEN;
int MAX_PAUSE;     // maximale zufällige Pause vor der Barriere in Mikrosekunden
int LANGSAM;       // 1: Thread 0 ist in jeder Runde absichtlich langsam

atomic_int *angekommen;   // angekommen[t] = Anzahl Threads, die Runde t erreicht haben
atomic_int fehler = 0;

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t  cond;
    int count;
    int n;
} Barrier;

Barrier barrier;

int runde = 0;

FILE *ausgabe;   // Datei, in die die Ergebnisse zusätzlich geschrieben werden

// schreibt gleichzeitig auf die Konsole und in die Ergebnisdatei
void ausgeben(const char *format, ...){
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);

    va_start(args, format);
    vfprintf(ausgabe, format, args);
    va_end(args);
}

/*
Jeder Thread merkt sich beim Ankommen die Rundennummer, nur der letzte erhöht sie.
While Schleife fängt spurios wakeups ab. 
*/
void barrier_wait(int id){
    pthread_mutex_lock(&barrier.lock);

    int meine_runde = runde; // merken, in welcher Runde ich angekommen bin

    barrier.count++;

    // überprüfung ob schon alle threads da sind
    // wenn ja informaier alle anderen
    if (barrier.count == barrier.n) {
        pthread_cond_broadcast(&barrier.cond);
        barrier.count = 0;
        runde += 1; // runde vorbei
    } else {
        while (runde == meine_runde){
            // warten bis zum geweckt werden
            pthread_cond_wait(&barrier.cond, &barrier.lock);
        }
    }
    pthread_mutex_unlock(&barrier.lock);
}

void *worker(void *arg){
    int id = *(int *)arg;
    unsigned int seed = 1000 + id;

    for (int t=0; t<ANZAHL_RUNDEN; t++){
        // pause der teilnehmer (simuliert unterschiedlich lange Arbeit)
        if (LANGSAM && id == 0) {
            usleep(MAX_PAUSE);                      // Thread 0 immer langsam
        } else if (MAX_PAUSE > 0) {
            usleep(rand_r(&seed) % MAX_PAUSE);      // zufällige Pause
        }

        atomic_fetch_add(&angekommen[t], 1);   // vor der Barriere eintragen
        barrier_wait(id);

        // nach der Barriere: müssen alle da gewesen sein
        if (atomic_load(&angekommen[t]) != NUM_THREADS) {
            ausgeben("FEHLER: Thread %d hat Runde %d zu früh verlassen (%d/%d)\n",
                   id, t, atomic_load(&angekommen[t]), NUM_THREADS);
            atomic_fetch_add(&fehler, 1);
        }
    }
    return NULL;
}

int testlauf(const char *name, int num_threads, int anzahl_runden, int max_pause, int langsam){
    ausgeben("\n===== Test: %s (%d Threads, %d Runden, Pause bis %d us%s) =====\n",
             name, num_threads, anzahl_runden, max_pause,
             langsam ? ", Thread 0 langsam" : "");

    NUM_THREADS   = num_threads;
    ANZAHL_RUNDEN = anzahl_runden;
    MAX_PAUSE     = max_pause;
    LANGSAM       = langsam;

    angekommen = calloc(ANZAHL_RUNDEN, sizeof(atomic_int));
    if (angekommen == NULL){
        ausgeben("Speicher konnte nicht reserviert werden\n");
        exit(1);
    }
    atomic_store(&fehler, 0);
    runde = 0;

    pthread_mutex_init(&barrier.lock, NULL);
    pthread_cond_init(&barrier.cond, NULL);
    barrier.count = 0;
    barrier.n = NUM_THREADS;

    pthread_t threads[NUM_THREADS];
    int ids[NUM_THREADS];

    for (int i = 0; i < NUM_THREADS; i++){
        ids[i] = i;
        int rc = pthread_create(&threads[i], NULL, worker, &ids[i]);
        if (rc != 0){
            ausgeben("pthread_create fehlgeschlagen: %s\n", strerror(rc));
            exit(1);
        }
    }

    for (int i = 0; i < NUM_THREADS; i++){
        pthread_join(threads[i], NULL);
    }

    int ok = (atomic_load(&fehler) == 0 && runde == ANZAHL_RUNDEN);
    if (ok) {
        ausgeben("Prüfung OK: %d Runden abgeschlossen, kein Thread zu früh\n", runde);
    } else {
        ausgeben("Prüfung FEHLGESCHLAGEN: %d Fehler, %d von %d Runden\n",
                 atomic_load(&fehler), runde, ANZAHL_RUNDEN);
    }

    pthread_cond_destroy(&barrier.cond);
    pthread_mutex_destroy(&barrier.lock);
    free(angekommen);

    return ok;
}

int main(void){
    ausgabe = fopen("ergebnisse_TeilA.txt", "w");
    if (ausgabe == NULL){
        perror("Ergebnisdatei konnte nicht geöffnet werden");
        return 1;
    }

    int bestanden = 0;
    int anzahl = 0;

    // {Name, Threads, Runden, max. Pause in us, Thread 0 langsam}
    anzahl++; bestanden += testlauf("Ausgangskonfiguration",       10,   100, 5000, 0);
    anzahl++; bestanden += testlauf("viele kurze Runden",          10, 10000,    0, 0);
    anzahl++; bestanden += testlauf("viele kurze Runden, viele Threads", 100, 1000, 0, 0);
    anzahl++; bestanden += testlauf("ungleich schnelle Teilnehmer", 10,   100, 5000, 1);
    anzahl++; bestanden += testlauf("ein einzelner Teilnehmer",      1,  1000,    0, 0);

    ausgeben("\n===== %d von %d Tests bestanden =====\n", bestanden, anzahl);

    fclose(ausgabe);
    return bestanden == anzahl ? 0 : 1;
}