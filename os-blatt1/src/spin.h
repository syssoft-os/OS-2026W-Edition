/*
 * spin.h - Spinlock und Spin Barrier mit C11-Atomics (Aufgabe 5)
 * Keine Mutexe, keine Bedingungsvariablen, keine blockierenden atomaren Warteoperationen.
 */
#ifndef SPIN_H
#define SPIN_H

#include <stdatomic.h>

typedef struct {
    atomic_int locked;   
} spin_lock_t;

void spinlock_init(spin_lock_t *l);
void spinlock_lock(spin_lock_t *l);
void spinlock_unlock(spin_lock_t *l);

typedef struct {
    long participants;
    atomic_long arrived;
    atomic_ulong generation;
} spin_barrier_t;

void spin_barrier_init(spin_barrier_t *b, long participants);
void spin_barrier_wait(spin_barrier_t *b);
void spin_barrier_destroy(spin_barrier_t *b);

#endif
