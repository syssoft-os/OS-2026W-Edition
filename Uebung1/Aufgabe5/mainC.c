#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include "../common/check.h"
#include <stdatomic.h>
#include <time.h>
#include <unistd.h>

#define MAX_THREADS 256

/* ---------- Spinlock ---------- */

typedef struct {
    atomic_flag lock;
} Spinlock;

void spinlock_init(Spinlock *lock) {
    atomic_flag_clear(&lock->lock);
}

void spinlock_lock(Spinlock *lock) {
    while (atomic_flag_test_and_set(&lock->lock)) {
        // Aktives Warten
    }
}

void spinlock_unlock(Spinlock *lock) {
    atomic_flag_clear(&lock->lock);
}

/* ---------- Spin Barrier ---------- */

typedef struct {
    atomic_int count;
    atomic_int generation;
    int participants;
} SpinBarrier;

void spin_barrier_init(SpinBarrier *b, int participants) {
    atomic_init(&b->count, 0);
    atomic_init(&b->generation, 0);
    b->participants = participants;
}

void spin_barrier_wait(SpinBarrier *b) {
    int my_generation = atomic_load(&b->generation);
    int count = atomic_fetch_add(&b->count, 1) + 1;

    if (count == b->participants) {
        atomic_store(&b->count, 0);
        atomic_fetch_add(&b->generation, 1);
    } else {
        while (atomic_load(&b->generation) == my_generation) {
            // Aktives Warten
        }
    }
}

/* ---------- Blockierende Barrier ---------- */

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int count;
    int generation;
    int participants;
} BlockingBarrier;

void blocking_barrier_init(BlockingBarrier *b, int participants) {
    check(pthread_mutex_init(&b->mutex, NULL), "pthread_mutex_init");
    check(pthread_cond_init(&b->cond, NULL), "pthread_cond_init");

    b->count = 0;
    b->generation = 0;
    b->participants = participants;
}

void blocking_barrier_wait(BlockingBarrier *b) {
    check(pthread_mutex_lock(&b->mutex), "pthread_mutex_lock");

    int my_generation = b->generation;
    b->count++;

    if (b->count == b->participants) {
        b->count = 0;
        b->generation++;
        check(pthread_cond_broadcast(&b->cond), "pthread_cond_broadcast");
    } else {
        while (my_generation == b->generation) {
            check(pthread_cond_wait(&b->cond, &b->mutex), "pthread_cond_wait");
        }
    }

    check(pthread_mutex_unlock(&b->mutex), "pthread_mutex_unlock");
}

/* ---------- Gemeinsame Einstellungen ---------- */

typedef struct {
    int id;
    long iterations;
    long work;
    int uneven;
    int use_spin;
    int is_barrier_test;
} ThreadArgs;

int counter = 0;
pthread_mutex_t counter_mutex = PTHREAD_MUTEX_INITIALIZER;
Spinlock counter_spinlock;

SpinBarrier spin_barrier;
BlockingBarrier blocking_barrier;

/* Verhindert, dass die Berechnung vollständig wegoptimiert wird. */
volatile uint64_t results[MAX_THREADS];

/* Simuliert eine Berechnungsphase. */
void do_work(int id, long amount) {
    uint64_t x = (uint64_t)id + 1;

    for (long i = 0; i < amount; i++) {
        x = x * 1664525 + (uint64_t)i + 1013904223;
    }

    results[id] = x;
}

/* ---------- Thread-Funktion ---------- */

void *worker(void *arg) {
    ThreadArgs *a = (ThreadArgs *)arg;

    if (!a->is_barrier_test) {
        /* Zähler-Test */
        long iterations = a->iterations;

        if (a->uneven) {
            iterations *= (a->id + 1);
        }

        for (long i = 0; i < iterations; i++) {
            if (a->use_spin) {
                spinlock_lock(&counter_spinlock);
                counter++;
                spinlock_unlock(&counter_spinlock);
            } else {
                check(pthread_mutex_lock(&counter_mutex), "pthread_mutex_lock");
                counter++;
                check(pthread_mutex_unlock(&counter_mutex), "pthread_mutex_unlock");
            }
        }
    } else {
        /* Barrieren-Test */
        for (long i = 0; i < a->iterations; i++) {
            long work = a->work;

            if (a->uneven) {
                work *= (a->id + 1);
            }

            do_work(a->id, work);

            if (a->use_spin) {
                spin_barrier_wait(&spin_barrier);
            } else {
                blocking_barrier_wait(&blocking_barrier);
            }
        }
    }

    return NULL;
}

/* ---------- Zeitmessung ---------- */

double get_time(clockid_t clock_id) {
    struct timespec ts;
    clock_gettime(clock_id, &ts);

    return ts.tv_sec + ts.tv_nsec / 1000000000.0;
}

/* ---------- Main ---------- */

int main(int argc, char *argv[]) {

    if (argc < 5) {
        printf("Verwendung:\n");
        printf("./mainC counter spin|mutex THREADS ITERATIONS equal|uneven\n");
        printf("./mainC barrier spin|block THREADS ROUNDS WORK equal|uneven\n");
        return 1;
    }

    int is_barrier_test = strcmp(argv[1], "barrier") == 0;
    int is_counter_test = strcmp(argv[1], "counter") == 0;

    if (!is_barrier_test && !is_counter_test) {
        printf("Test muss counter oder barrier sein.\n");
        return 1;
    }

    int use_spin;

    if (strcmp(argv[2], "spin") == 0) {
        use_spin = 1;
    } else if (strcmp(argv[2], "mutex") == 0 ||
               strcmp(argv[2], "block") == 0) {
        use_spin = 0;
    } else {
        printf("Unbekannte Synchronisation.\n");
        return 1;
    }

    int num_threads = atoi(argv[3]);
    long iterations = atol(argv[4]);
    long work = 1000;

    if (is_barrier_test) {
        if (argc < 6) {
            printf("WORK fehlt.\n");
            return 1;
        }
        work = atol(argv[5]);
    }

    const char *distribution = argv[is_barrier_test ? 6 : 5];

    if (argc <= (is_barrier_test ? 6 : 5)) {
        printf("Verteilung equal oder uneven fehlt.\n");
        return 1;
    }

    int uneven = strcmp(distribution, "uneven") == 0;

    if (num_threads < 1 || num_threads > MAX_THREADS ||
        iterations < 1 || work < 1) {
        printf("Ungueltige Parameter.\n");
        return 1;
    }

    pthread_t threads[MAX_THREADS];
    ThreadArgs args[MAX_THREADS];

    counter = 0;

    if (is_barrier_test) {
        if (use_spin) {
            spin_barrier_init(&spin_barrier, num_threads);
        } else {
            blocking_barrier_init(&blocking_barrier, num_threads);
        }
    } else if (use_spin) {
        spinlock_init(&counter_spinlock);
    }

    double wall_start = get_time(CLOCK_MONOTONIC);
    double cpu_start = get_time(CLOCK_PROCESS_CPUTIME_ID);

    for (int i = 0; i < num_threads; i++) {
        args[i].id = i;
        args[i].iterations = iterations;
        args[i].work = work;
        args[i].uneven = uneven;
        args[i].use_spin = use_spin;
        args[i].is_barrier_test = is_barrier_test;

        check(pthread_create(&threads[i], NULL, worker, &args[i]), "pthread_create");
    }

    for (int i = 0; i < num_threads; i++) {
        check(pthread_join(threads[i], NULL), "pthread_join");
    }

    double cpu_end = get_time(CLOCK_PROCESS_CPUTIME_ID);
    double wall_end = get_time(CLOCK_MONOTONIC);

    printf("\n--- Ergebnis ---\n");
    printf("Test:             %s\n", is_barrier_test ? "Barrier" : "Zaehler");
    printf("Synchronisation:  %s\n",
           use_spin ? (is_barrier_test ? "Spin Barrier" : "Spinlock")
                    : (is_barrier_test ? "Blockierende Barrier" : "Mutex"));
    printf("Threads:          %d\n", num_threads);
    printf("Arbeitsverteilung: %s\n", uneven ? "ungleichmaessig" : "gleichmaessig");
    printf("Wall-Clock-Time:  %.6f Sekunden\n", wall_end - wall_start);
    printf("CPU-Zeit:         %.6f Sekunden\n", cpu_end - cpu_start);

    int correct = 1;

    if (is_counter_test) {
        long expected = 0;

        for (int i = 0; i < num_threads; i++) {
            expected += iterations * (uneven ? (i + 1) : 1);
        }

        printf("Zaehler:          %d\n", counter);
        printf("Erwartet:         %ld\n", expected);
        printf("Korrekt:          %s\n",
               counter == expected ? "JA" : "NEIN");
        correct = counter == expected;
    }

    if (is_barrier_test && !use_spin) {
        check(pthread_mutex_destroy(&blocking_barrier.mutex), "pthread_mutex_destroy");
        check(pthread_cond_destroy(&blocking_barrier.cond), "pthread_cond_destroy");
    }

    check(pthread_mutex_destroy(&counter_mutex), "pthread_mutex_destroy");

    // Exit-Code 1, wenn der Zähler falsch ist (wird von test.sh ausgewertet)
    return correct ? 0 : 1;
}


// --- Experiment 1 ---- 
/*
Gleiche Verteilung:

./mainC counter spin 4 1000000 equal
./mainC counter mutex 4 1000000 equal

Test:             Zaehler
Synchronisation:  Spinlock
Threads:          4
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.335949 Sekunden
CPU-Zeit:         1.240205 Sekunden
Zaehler:          4000000
Erwartet:         4000000
Korrekt:          JA

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Mutex
Threads:          4
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.075432 Sekunden
CPU-Zeit:         0.216051 Sekunden
Zaehler:          4000000
Erwartet:         4000000
Korrekt:          JA

Fazit Gleichmäßige Verteilung:
- Alle Threads führen gleich viele Operationen aus.
- Der Mutex ist mit 0,075 Sekunden deutlich schneller als der Spinlock mit 0,336 Sekunden.
- Der Spinlock benötigt deutlich mehr CPU-Zeit, da wartende Threads aktiv auf die Freigabe warten.
- Beide Varianten liefern das korrekte Ergebnis von 4.000.000.
*/

/*
Ungleichmäßige Verteilung:
./mainC counter spin 4 1000000 uneven
./mainC counter mutex 4 1000000 uneven

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Spinlock
Threads:          4
Arbeitsverteilung: ungleichmaessig
Wall-Clock-Time:  0.841262 Sekunden
CPU-Zeit:         2.990644 Sekunden
Zaehler:          10000000
Erwartet:         10000000
Korrekt:          JA

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Mutex
Threads:          4
Arbeitsverteilung: ungleichmaessig
Wall-Clock-Time:  0.190070 Sekunden
CPU-Zeit:         0.444243 Sekunden
Zaehler:          10000000
Erwartet:         10000000
Korrekt:          JA

Fazit Ungleichmäßige Verteilung:
- Die Laufzeit steigt bei beiden Varianten durch die höhere Gesamtzahl an Operationen.
- Der Mutex bleibt mit 0,190 Sekunden deutlich schneller als der Spinlock mit 0,841 Sekunden.
- Der Spinlock verbraucht mit 2,991 Sekunden erheblich mehr CPU-Zeit als der Mutex mit 0,444 Sekunden.
- Aktives Warten ist bei hoher Konkurrenz um einen kritischen Abschnitt ineffizient.
- Beide Varianten liefern das korrekte Ergebnis von 10.000.000.
*/

// --- Experiment 2 ---- Kurze vs Lange  Berechnungsphasen

/*
Kurze Berechnungsphasen:

./mainC barrier spin 4 100 1000 equal
./mainC barrier block 4 100 1000 equal

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Spin Barrier
Threads:          4
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.000360 Sekunden
CPU-Zeit:         0.001251 Sekunden

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Blockierende Barrier
Threads:          4
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.001207 Sekunden
CPU-Zeit:         0.002326 Sekunden

Kurze Berechnungsphasen:
- Die Spin Barrier ist mit 0,000360 Sekunden schneller als die blockierende Barrier mit 0,001207 Sekunden.
- Bei kurzen Wartezeiten lohnt sich das Blockieren und erneute Aufwecken von Threads möglicherweise nicht.
- Die Spin Barrier benötigt allerdings ebenfalls aktive CPU-Zeit.
*/

/*
Lange Berechnungsphasen
./mainC barrier spin 4 100 100000 equal
./mainC barrier block 4 100 100000 equal

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Spin Barrier
Threads:          4
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.018564 Sekunden
CPU-Zeit:         0.073347 Sekunden

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Blockierende Barrier
Threads:          4
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.019282 Sekunden
CPU-Zeit:         0.071601 Sekunden

Lange Berechnungsphasen:
- Beide Varianten erreichen eine ähnliche Laufzeit.
- Die Spin Barrier benötigt etwas mehr CPU-Zeit als die blockierende Barrier.
- Bei längeren Berechnungsphasen müssen Threads länger auf andere Teilnehmer warten.
- Die blockierende Barrier kann CPU-Ressourcen während des Wartens einsparen.
*/

/*Ungleichmäßige Arbeit

./mainC barrier spin 4 100 10000 uneven
./mainC barrier block 4 100 10000 uneven

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Spin Barrier
Threads:          4
Arbeitsverteilung: ungleichmaessig
Wall-Clock-Time:  0.007479 Sekunden
CPU-Zeit:         0.029400 Sekunden

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Blockierende Barrier
Threads:          4
Arbeitsverteilung: ungleichmaessig
Wall-Clock-Time:  0.008049 Sekunden
CPU-Zeit:         0.017489 Sekunden

Ungleichmäßige Arbeit:
- Die Spin Barrier ist bei der Laufzeit geringfügig schneller.
- Die CPU-Zeit der Spin Barrier ist mit 0,0294 Sekunden deutlich höher als die der blockierenden Barrier mit 0,0175 Sekunden.
- Bei ungleichmäßiger Arbeit müssen schnellere Threads auf langsamere Threads warten.
- Aktives Warten verursacht dabei zusätzlichen CPU-Verbrauch.

*/

/*
for T in 5 10 20
do
    echo ""
    echo "========== $T THREADS =========="

    echo "--- Spinlock ---"
    ./mainC counter spin $T 100000 equal

    echo "--- Mutex ---"
    ./mainC counter mutex $T 100000 equal

    echo "--- Spin Barrier ---"
    ./mainC barrier spin $T 100 10000 equal

    echo "--- Blockierende Barrier ---"
    ./mainC barrier block $T 100 10000 equal
done

*/

/*
========== 5 THREADS ==========
--- Spinlock ---

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Spinlock
Threads:          5
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.017345 Sekunden
CPU-Zeit:         0.048649 Sekunden
Zaehler:          500000
Erwartet:         500000
Korrekt:          JA
--- Mutex ---

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Mutex
Threads:          5
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.008029 Sekunden
CPU-Zeit:         0.014626 Sekunden
Zaehler:          500000
Erwartet:         500000
Korrekt:          JA
--- Spin Barrier ---

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Spin Barrier
Threads:          5
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.006806 Sekunden
CPU-Zeit:         0.023491 Sekunden
--- Blockierende Barrier ---

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Blockierende Barrier
Threads:          5
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.003697 Sekunden
CPU-Zeit:         0.011130 Sekunden

========== 10 THREADS ==========
--- Spinlock ---

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Spinlock
Threads:          10
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.277611 Sekunden
CPU-Zeit:         2.665696 Sekunden
Zaehler:          1000000
Erwartet:         1000000
Korrekt:          JA
--- Mutex ---

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Mutex
Threads:          10
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.015179 Sekunden
CPU-Zeit:         0.120520 Sekunden
Zaehler:          1000000
Erwartet:         1000000
Korrekt:          JA
--- Spin Barrier ---

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Spin Barrier
Threads:          10
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.004370 Sekunden
CPU-Zeit:         0.038665 Sekunden
--- Blockierende Barrier ---

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Blockierende Barrier
Threads:          10
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.005348 Sekunden
CPU-Zeit:         0.029965 Sekunden

========== 20 THREADS ==========
--- Spinlock ---

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Spinlock
Threads:          20
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  1.072721 Sekunden
CPU-Zeit:         10.077820 Sekunden
Zaehler:          2000000
Erwartet:         2000000
Korrekt:          JA
--- Mutex ---

--- Ergebnis ---
Test:             Zaehler
Synchronisation:  Mutex
Threads:          20
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.030569 Sekunden
CPU-Zeit:         0.252403 Sekunden
Zaehler:          2000000
Erwartet:         2000000
Korrekt:          JA
--- Spin Barrier ---

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Spin Barrier
Threads:          20
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  1.122236 Sekunden
CPU-Zeit:         10.803351 Sekunden
--- Blockierende Barrier ---

--- Ergebnis ---
Test:             Barrier
Synchronisation:  Blockierende Barrier
Threads:          20
Arbeitsverteilung: gleichmaessig
Wall-Clock-Time:  0.012571 Sekunden
CPU-Zeit:         0.078659 Sekunden


Experiment 3: Unterschiedliche Threadzahlen
5 Threads (unterhalb):
- Mutex und blockierende Barrier sind schneller.
- Aktives Warten verbraucht mehr CPU-Zeit.
10 Threads (auf Höhe):
- Mutex ist deutlich schneller als Spinlock.
- Spin Barrier ist etwas schneller, benötigt aber mehr CPU-Zeit.
20 Threads (oberhalb):
- Spinlock und Spin Barrier sind deutlich langsamer.
- Der CPU-Verbrauch steigt stark an.
- Blockierende Synchronisation ist deutlich effizienter, da wartende Threads keine CPU-Zeit durch aktives Warten verbrauchen.
*/