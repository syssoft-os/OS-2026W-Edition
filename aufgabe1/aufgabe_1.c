// Gemeinsamer ZÄhler

/*
mehrere Zhreads erhöhen einen Zähler jeweils N-Mal


1. Einen absichtlich ungeschützten Zugriff als Fehlerdemonstration.
2. Eine Mutex geschützte Erhöhung bei jedem Zugriff.
3. Lokale Zähler pro Thread mit anschließender sicherer Zusammenführung

*/


#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <pthread.h>
#include <time.h>
#include <stdatomic.h>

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


// variante 1: absichtlich ungeschützter Zugriff
void* workerUngeschützterZugriff(void* arg){
    for (long i = 0; i<n; i++){
        zähler++;
    }
    return NULL;
}

// variante 2: Mutex
void* workerMutexGeschützt(void* arg){
    for (long i = 0; i<n; i++){
        pthread_mutex_lock(&lock);
        zähler++;
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

// variante 3: lokaler Zähler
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




// erzeugt die Threads mit dem Worker der gewählten Variante
void threadsTesten(int variante, int anzahlThreads, long anzahlN){
    zähler = 0;
    n = anzahlN;

    struct timespec start, ende;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_t threads[anzahlThreads];
    for (int i = 0; i<anzahlThreads; i++){
        if (variante == 1){
            pthread_create(&threads[i], NULL, workerUngeschützterZugriff, NULL);
        } else if (variante == 2){
            pthread_create(&threads[i], NULL, workerMutexGeschützt, NULL);
        } else if (variante == 3){
            pthread_create(&threads[i], NULL, workerLokalerZähler, NULL);
        }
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
    ausgabe = fopen("ergebnisse_aufgabe_1.txt", "w");
    if (ausgabe == NULL){
        perror("Ergebnisdatei konnte nicht geöffnet werden");
        return 1;
    }

    int threadWerte[] = {1, 2, 4, 8};
    long nWerte[] = {1000, 10000, 100000};

    ausgeben("Variante 1: ungeschützt\n");
    for (int t = 0; t<4; t++){
        for (int k = 0; k<3; k++){
            threadsTesten(1, threadWerte[t], nWerte[k]);
        }
    }

    ausgeben("\nVariante 2: Mutex\n");
    for (int t = 0; t<4; t++){
        for (int k = 0; k<3; k++){
            threadsTesten(2, threadWerte[t], nWerte[k]);
        }
    }

    ausgeben("\nVariante 3: lokaler Zähler\n");
    for (int t = 0; t<4; t++){
        for (int k = 0; k<3; k++){
            threadsTesten(3, threadWerte[t], nWerte[k]);
        }
    }

    fclose(ausgabe);
    return 0;
}