// spin_barriere.h: wiederverwendbare Barriere mit aktivem Warten (Aufgabe 5B)
// Nur Atomics, kein Mutex, keine Bedingungsvariable.
#ifndef SPIN_BARRIERE_H
#define SPIN_BARRIERE_H
#include <stdatomic.h>

typedef struct {
    atomic_int angekommen;   // Teilnehmer in der aktuellen Runde
    atomic_int runde;        // Rundennummer
    int teilnehmer;
} spin_barriere_t;

static inline void spin_barriere_init(spin_barriere_t *b, int teilnehmer) {
    atomic_init(&b->angekommen, 0);
    atomic_init(&b->runde, 0);
    b->teilnehmer = teilnehmer;
}

static inline void spin_barriere_warten(spin_barriere_t *b) {
    int meine_runde = atomic_load(&b->runde);           // vor dem Ankommen lesen
    if (atomic_fetch_add(&b->angekommen, 1) == b->teilnehmer - 1) {
        // Letzter: erst Zaehler zuruecksetzen, dann Runde weiterschalten
        atomic_store(&b->angekommen, 0);
        atomic_fetch_add(&b->runde, 1);
    } else {
        while (atomic_load(&b->runde) == meine_runde) {
            /* aktiv warten, bis die Runde weitergeschaltet wurde */
        }
    }
}
#endif
