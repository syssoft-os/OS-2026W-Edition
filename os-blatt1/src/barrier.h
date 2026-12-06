/*
 * barrier.h - Wiederverwendbare blockierende Barriere (Aufgabe 4, Teil A)
 * Nur pthread_mutex_* und pthread_cond_*, kein pthread_barrier_t.
 */
#ifndef BARRIER_H
#define BARRIER_H

#include <pthread.h>

typedef struct {
    long participants;
    long arrived;
    unsigned long generation; 
    pthread_mutex_t lock;
    pthread_cond_t cond;
} barrier_t;

void barrier_init(barrier_t *b, long participants);
void barrier_wait(barrier_t *b);
void barrier_destroy(barrier_t *b);

#endif
