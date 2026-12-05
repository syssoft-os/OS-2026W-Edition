 #include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdatomic.h>

long counter = 0;
long N;

void check(int ergebnis) {
    if (ergebnis != 0) {
        printf("Fehler: %s\n", strerror(ergebnis));
        exit(1);
    }
}

atomic_flag spinlock = ATOMIC_FLAG_INIT; // false = frei, true = belegt

void spin_lock(void) {
    while (atomic_flag_test_and_set(&spinlock)) {
        // aktiv warten bis Spinlock frei
    }
}

void spin_unlock(void) {
    atomic_flag_clear(&spinlock);
}

// variante 1: Mutex 
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
void* variante1(void* arg) {
    for (long i = 0; i < N; i++) {
        check(pthread_mutex_lock(&mutex));
        counter++;
        check(pthread_mutex_unlock(&mutex));
    }
    return NULL;
}

// variante 2: Spinlock
void* variante2(void* arg) {
    for (long i = 0; i < N; i++) {
        spin_lock();
        counter++;
        spin_unlock();
    }
    return NULL;
}

double zeit(clockid_t uhr) {
    struct timespec t;
    clock_gettime(uhr, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        printf("falsche Anzahl an command line Argumenten!");
        return 1;
    }
    int variante = atoi(argv[1]);
    int anzahl_threads = atoi(argv[2]);
    N = atol(argv[3]);
    if (variante < 1 || variante > 2 || anzahl_threads <= 0 || N <= 0) {
        printf("Variante 1 oder 2, Threads und N größer als 0\n");
        return 1;
    }

    pthread_t threads[anzahl_threads];
    double wand_start = zeit(CLOCK_MONOTONIC);
    double cpu_start = zeit(CLOCK_PROCESS_CPUTIME_ID);
    for (int i = 0; i < anzahl_threads; i++) {
        if (variante == 1) check(pthread_create(&threads[i], NULL, variante1, NULL));
        if (variante == 2) check(pthread_create(&threads[i], NULL, variante2, NULL));
    }
    for (int i = 0; i < anzahl_threads; i++) {
        check(pthread_join(threads[i], NULL));
    }
    double wandzeit = zeit(CLOCK_MONOTONIC) - wand_start;
    double cpuzeit = zeit(CLOCK_PROCESS_CPUTIME_ID) - cpu_start;

    printf("counter = %ld, erwartet = %ld, Zeit = %.4f s, CPU-Zeit = %.4f s\n",
           counter, anzahl_threads * N, wandzeit, cpuzeit);
    check(pthread_mutex_destroy(&mutex));

    // Programm starten/ neu kompilieren: 
        // clang -Wall -O0 aufgabe5a.c -o aufgabe5a
    
    // Code ausführen: 
        // ./aufgabe5a variante threads N
}