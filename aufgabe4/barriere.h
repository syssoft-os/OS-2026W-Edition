// barriere.h: wiederverwendbare Barriere aus Mutex + Bedingungsvariable (Aufgabe 4A)
#ifndef BARRIERE_H
#define BARRIERE_H
#include <pthread.h>
#include "../common.h"

typedef struct {
    pthread_mutex_t m;
    pthread_cond_t alle_da;
    int teilnehmer;          // feste Teilnehmerzahl
    int angekommen;          // wie viele sind in der aktuellen Runde schon da
    unsigned long runde;     // Rundennummer ("Generation")
} barriere_t;

void barriere_init(barriere_t *b, int teilnehmer) {
    check(pthread_mutex_init(&b->m, NULL), "mutex_init");
    check(pthread_cond_init(&b->alle_da, NULL), "cond_init");
    b->teilnehmer = teilnehmer;
    b->angekommen = 0;
    b->runde = 0;
}

void barriere_warten(barriere_t *b) {
    check(pthread_mutex_lock(&b->m), "lock");
    unsigned long meine_runde = b->runde;    // in welcher Runde bin ich angekommen?
    b->angekommen++;
    if (b->angekommen == b->teilnehmer) {
        // Letzter Teilnehmer: Zaehler zuruecksetzen, Runde weiterschalten, alle wecken
        b->angekommen = 0;
        b->runde++;
        check(pthread_cond_broadcast(&b->alle_da), "broadcast");
    } else {
        // Warten, bis die Runde weitergeschaltet wurde. Wir pruefen die Rundennummer,
        // nicht den Zaehler: schnelle Threads der naechsten Runde erhoehen den Zaehler
        // schon wieder, aber die Rundennummer hat sich fuer uns bereits geaendert.
        while (b->runde == meine_runde)
            check(pthread_cond_wait(&b->alle_da, &b->m), "cond_wait");
    }
    check(pthread_mutex_unlock(&b->m), "unlock");
}

void barriere_zerstoeren(barriere_t *b) {
    check(pthread_mutex_destroy(&b->m), "mutex_destroy");
    check(pthread_cond_destroy(&b->alle_da), "cond_destroy");
}
#endif
