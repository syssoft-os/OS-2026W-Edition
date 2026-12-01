#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include "../common/check.h"

// Aufruf:
//   ./main [THREADS] [RUNDEN] [VERZOEGERUNG_US] [-q]
//   VERZOEGERUNG_US: Thread i wartet (i+1) * VERZOEGERUNG_US pro Runde
//                    -> ungleich schnelle Teilnehmer; 0 = viele kurze Runden
//   -q: keine Ausgabe pro Runde
#define NUM_THREADS 1
#define NUM_ROUNDS 10
#define DELAY_US 200000

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;

    int count;
    int generation;
    int participants;
} Barrier;

typedef struct {
    Barrier* barrier;
    int thread_id;
    int rounds;
} ThreadArgs;

int delay_us = DELAY_US;
int quiet = 0;

// Prüfung: arrived[r] zählt, wie viele Threads Runde r erreicht haben.
// Nach der Barriere muss arrived[r] == Teilnehmerzahl gelten,
// sonst hätte ein Thread die Runde zu früh verlassen.
int *arrived;
int errors = 0;
pthread_mutex_t check_mutex = PTHREAD_MUTEX_INITIALIZER;

// Barriere initialisieren
void barrier_init(Barrier* barrier, int participants)
{
    // Mutex initialisieren
    check(pthread_mutex_init(&barrier->mutex, NULL), "pthread_mutex_init");
    // Bedingungsvaribale > um schlafende Threads zu wecken
    check(pthread_cond_init(&barrier->cond, NULL), "pthread_cond_init");

    // wie viele Threads an der Barriere angekommen sind
    barrier->count = 0;
    // runde
    barrier->generation = 0;
    // Teilnehmeranzahl
    barrier->participants = participants;
}


void barrier_wait(Barrier* barrier){

    check(pthread_mutex_lock(&barrier->mutex), "pthread_mutex_lock");


    int my_generation = barrier->generation;

    barrier->count++;

    // alle angekommen
    if (barrier->count == barrier->participants){
        // neue Barriere
        barrier->count = 0;
        barrier->generation++;
        // Threads aufwecken
        check(pthread_cond_broadcast(&barrier->cond), "pthread_cond_broadcast");
    }
    // nicht alle angekommen
    else {
        // den Thread einschalfen
        while (my_generation == barrier->generation) {
            check(pthread_cond_wait(&barrier->cond, &barrier->mutex), "pthread_cond_wait");
        }
    }

    check(pthread_mutex_unlock(&barrier->mutex), "pthread_mutex_unlock");

}
void* thread_function(void* arg) {
    ThreadArgs* args = (ThreadArgs*) arg;

    for (int i = 0; i < args->rounds; i++) {

        if (!quiet)
        printf("Thread %d: Runde %d erreicht\n",
               args->thread_id, i);

        // Unterschiedlich lange Wartezeiten simulieren
        if (delay_us > 0)
        usleep((args->thread_id + 1) * delay_us);

        // Ankunft in Runde i vermerken
        check(pthread_mutex_lock(&check_mutex), "pthread_mutex_lock");
        arrived[i]++;
        check(pthread_mutex_unlock(&check_mutex), "pthread_mutex_unlock");

        barrier_wait(args->barrier);

        // Nach der Barriere müssen alle Teilnehmer Runde i erreicht haben
        check(pthread_mutex_lock(&check_mutex), "pthread_mutex_lock");
        if (arrived[i] != args->barrier->participants) {
            errors++;
        }
        check(pthread_mutex_unlock(&check_mutex), "pthread_mutex_unlock");

        if (!quiet)
        printf("Thread %d: Runde %d verlassen\n",
               args->thread_id, i);
    }
    return NULL;
}


int main(int argc, char *argv[]) {

    int num_threads = NUM_THREADS;
    int num_rounds = NUM_ROUNDS;

    int pos = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-q") == 0) { quiet = 1; continue; }
        if (pos == 0) num_threads = atoi(argv[i]);
        else if (pos == 1) num_rounds = atoi(argv[i]);
        else if (pos == 2) delay_us = atoi(argv[i]);
        pos++;
    }

    if (num_threads < 1 || num_rounds < 1 || delay_us < 0) {
        fprintf(stderr, "Verwendung: %s [THREADS] [RUNDEN] [VERZOEGERUNG_US] [-q]\n", argv[0]);
        return 1;
    }

    pthread_t *threads = malloc(sizeof(pthread_t) * num_threads);
    ThreadArgs *args = malloc(sizeof(ThreadArgs) * num_threads);
    arrived = calloc(num_rounds, sizeof(int));
    if (!threads || !args || !arrived) {
        perror("malloc");
        return 1;
    }

    Barrier barrier;

    // Barriere initialisieren
    barrier_init(&barrier, num_threads);

    // Threads erstellen
    for (int i = 0; i < num_threads; i++) {

        args[i].barrier = &barrier;
        args[i].thread_id = i;
        args[i].rounds = num_rounds;

        check(pthread_create(
            &threads[i],
            NULL,
            thread_function,
            &args[i]
        ), "pthread_create");
    }

    // Auf alle Threads warten
    for (int i = 0; i < num_threads; i++) {
        check(pthread_join(threads[i], NULL), "pthread_join");
    }

    // Jede Runde muss genau von allen Teilnehmern erreicht worden sein
    for (int r = 0; r < num_rounds; r++) {
        if (arrived[r] != num_threads) {
            errors++;
        }
    }

    // threads,runden,verzoegerung_us,fehler,korrekt
    printf("%d,%d,%d,%d,%s\n", num_threads, num_rounds, delay_us, errors,
           errors == 0 ? "ja" : "nein");

    // Synchronisationsmittel aufräumen
    check(pthread_mutex_destroy(&barrier.mutex), "pthread_mutex_destroy");
    check(pthread_cond_destroy(&barrier.cond), "pthread_cond_destroy");
    check(pthread_mutex_destroy(&check_mutex), "pthread_mutex_destroy");

    free(threads);
    free(args);
    free(arrived);

    return errors == 0 ? 0 : 1;
}
