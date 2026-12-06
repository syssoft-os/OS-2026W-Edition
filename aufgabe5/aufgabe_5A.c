// Spinlock

/*
spinlock mit atomaren itrationen implementieren

testen mit gemeinsamen zähler aus aufgabe 1

*/


#include <stdio.h>
#include <pthread.h>
#include <time.h>
#include <stdatomic.h>
#include <stdarg.h>

atomic_flag spin = ATOMIC_FLAG_INIT;
int zähler = 0;
long n;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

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


// Hilfsfunktion: Zeit zwischen start und ende in Sekunden
double zeitDifferenz(struct timespec start, struct timespec ende){
    return (ende.tv_sec - start.tv_sec) + (ende.tv_nsec - start.tv_nsec) / 1e9;
}

// variante 4: spinlock
void spin_lock(atomic_flag *lock) {
    while (atomic_flag_test_and_set_explicit(lock, memory_order_acquire)) {
        // Lock ist belegt: weiter versuchen (aktives Warten)
    }
}

void spin_unlock(atomic_flag *lock) {
    atomic_flag_clear_explicit(lock, memory_order_release);
}

void* workerSpinlockGeschützt(void* arg){
    for (long i = 0; i<n; i++){
        spin_lock(&spin);
        zähler++;
        spin_unlock(&spin);
    }
    return NULL;
}

void spinlockGeschützt(int anzahlThreads, long anzahlN){
    zähler = 0;
    n = anzahlN;

    struct timespec start, ende;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_t threads[anzahlThreads];
    for (int i = 0; i<anzahlThreads; i++){
        pthread_create(&threads[i], NULL, workerSpinlockGeschützt, NULL);
    }
    for (int i = 0; i<anzahlThreads; i++){
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &ende);

    ausgeben("Threads: %d, N: %ld -> Ergebnis: %d, erwartet: %ld, Zeit: %f s, %s\n",
           anzahlThreads, anzahlN, zähler, anzahlThreads * anzahlN,
           zeitDifferenz(start, ende),
           zähler == anzahlThreads * anzahlN ? "OK" : "FEHLER");
}


// variante 1
void* workerUngeschützterZugriff(void* arg){
    for (long i = 0; i<n; i++){
        zähler++;
    }
    return NULL;
}

// absichtlich ungeschützter Zugriff
void ungeschützterZugriff(int anzahlThreads, long anzahlN){
    zähler = 0;
    n = anzahlN;

    struct timespec start, ende;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_t threads[anzahlThreads];
    for (int i = 0; i<anzahlThreads; i++){
        pthread_create(&threads[i], NULL, workerUngeschützterZugriff, NULL);
    }
    for (int i = 0; i<anzahlThreads; i++){
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &ende);

    ausgeben("Threads: %d, N: %ld -> Ergebnis: %d, erwartet: %ld, Zeit: %f s\n",
           anzahlThreads, anzahlN, zähler, anzahlThreads * anzahlN,
           zeitDifferenz(start, ende));
}


// variante 2
void* workerMutexGeschützt(void* arg){
    for (long i = 0; i<n; i++){
        pthread_mutex_lock(&lock);
        zähler++;
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

void mutexGeschützt(int anzahlThreads, long anzahlN){
    zähler = 0;
    n = anzahlN;

    struct timespec start, ende;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_t threads[anzahlThreads];
    for (int i = 0; i<anzahlThreads; i++){
        pthread_create(&threads[i], NULL, workerMutexGeschützt, NULL);
    }
    for (int i = 0; i<anzahlThreads; i++){
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &ende);

    ausgeben("Threads: %d, N: %ld -> Ergebnis: %d, erwartet: %ld, Zeit: %f s\n",
           anzahlThreads, anzahlN, zähler, anzahlThreads * anzahlN,
           zeitDifferenz(start, ende));
}


// variante 3
void* workerLokalerZähler(void* arg){
    int lokaler_zähler = 0;
    for (long i = 0; i<n; i++){
        lokaler_zähler++;
    }

    pthread_mutex_lock(&lock);
    zähler += lokaler_zähler;   // sichere Zusammenführung
    pthread_mutex_unlock(&lock);

    return NULL;
}

void lokalerZähler(int anzahlThreads, long anzahlN){
    zähler = 0;
    n = anzahlN;

    struct timespec start, ende;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_t threads[anzahlThreads];
    for (int i = 0; i<anzahlThreads; i++){
        pthread_create(&threads[i], NULL, workerLokalerZähler, NULL);
    }
    for (int i = 0; i<anzahlThreads; i++){
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &ende);

    ausgeben("Threads: %d, N: %ld -> Ergebnis: %d, erwartet: %ld, Zeit: %f s\n",
           anzahlThreads, anzahlN, zähler, anzahlThreads * anzahlN,
           zeitDifferenz(start, ende));
}


int main(){
    ausgabe = fopen("ergebnisse.txt", "w");
    if (ausgabe == NULL){
        perror("Ergebnisdatei konnte nicht geöffnet werden");
        return 1;
    }

    int threadWerte[] = {1, 2, 4, 8};
    long nWerte[] = {1000, 10000, 100000};

    ausgeben("Variante 1: ungeschützt\n");
    for (int t = 0; t<4; t++){
        for (int k = 0; k<3; k++){
            ungeschützterZugriff(threadWerte[t], nWerte[k]);
        }
    }

    ausgeben("\nVariante 2: Mutex\n");
    for (int t = 0; t<4; t++){
        for (int k = 0; k<3; k++){
            mutexGeschützt(threadWerte[t], nWerte[k]);
        }
    }

    ausgeben("\nVariante 3: lokaler Zähler\n");
    for (int t = 0; t<4; t++){
        for (int k = 0; k<3; k++){
            lokalerZähler(threadWerte[t], nWerte[k]);
        }
    }

    ausgeben("\nVariante 4: Spinlock\n");
    for (int t = 0; t<4; t++){
        for (int k = 0; k<3; k++){
            spinlockGeschützt(threadWerte[t], nWerte[k]);
        }
    }

    fclose(ausgabe);
    return 0;
}