#include <stdio.h>
#include <pthread.h>
#include "../common/check.h"
#include <stdatomic.h>

#include <stdatomic.h>
#define NUM_THREADS 4
#define ITERATIONS 100000

// Lock feature mit option frei und geblockt 
typedef struct {
    atomic_flag lock;
} Spinlock;

// setzt lock auf frei
void spinlock_init(Spinlock* spinlock) {
    atomic_flag_clear(&spinlock->lock);
}

// Spinlock sperren
void spinlock_lock(Spinlock* spinlock) {
    // atomic_flag_test_and_set frag zustand ab und setzt auf lock
    // War das lock frei -> flase war lock gesperrt -> true 
    while (atomic_flag_test_and_set(&spinlock->lock)) {
        // Aktives Warten
    }
}

// Spinlock entsperren
void spinlock_unlock(Spinlock* spinlock) {
    atomic_flag_clear(&spinlock->lock);
}

//Counter den die Threads erhöhen sollen
int counter = 0;
Spinlock counter_lock;

void* thread_function(void* arg) {
    (void)arg;

    for (int i = 0; i < ITERATIONS; i++) {

        spinlock_lock(&counter_lock);

        counter++;

        spinlock_unlock(&counter_lock);
    }

    return NULL;
}

int main(void) {

    pthread_t threads[NUM_THREADS];

    spinlock_init(&counter_lock);

    // Threads starten
    for (int i = 0; i < NUM_THREADS; i++) {
        check(pthread_create(
            &threads[i],
            NULL,
            thread_function,
            NULL
        ), "pthread_create");
    }

    // Auf alle Threads warten
    for (int i = 0; i < NUM_THREADS; i++) {
        check(pthread_join(threads[i], NULL), "pthread_join");
    }

    printf("Endstand: %d\n", counter);

    // Ergebnis gegen Threadzahl × Iterationen prüfen
    int expected = NUM_THREADS * ITERATIONS;
    printf("Erwartet: %d -> %s\n", expected, counter == expected ? "korrekt" : "FEHLER");

    return counter == expected ? 0 : 1;
}