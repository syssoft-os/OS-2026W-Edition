#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

long counter = 0; 
long N = 1000; 

// Rückgabewerte prüfen 
void check(int ergebnis){
    if(ergebnis !=0){ // bei erfolg gibt pthread_create 0 zurück 
        printf("Fehler %s\n", strerror(ergebnis));
        exit(1);
    }
}

// variante 1: ungeschützter Zugriff
void* variante1(void* arg){
    for (long i = 0; i < N; i++){
        counter++;
    }
    return NULL;
}

// variante 2: Mutex geschützte Erhöhung bei Zugriff
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER; 
void* variante2(void* arg){
    for (long i = 0; i < N; i++){
        check(pthread_mutex_lock(&mutex));
        counter++;
        check(pthread_mutex_unlock(&mutex));
    }
    return NULL;
}

// variante 3: Lokaler Zähler pro Thread; sichere zusammenführung 
void* variante3(void* arg){
    long local_count = 0;
    for (long i = 0; i < N; i++){
        local_count++; 
    }
    check(pthread_mutex_lock(&mutex));
    counter += local_count; // alle threads zusammenzählen 
    check(pthread_mutex_unlock(&mutex));
    return NULL; 
}

int main(int argc, char *argv[]){ 
    // command line arguments argc: anzahl argumente, argv: liste von argumenten 

    if (argc != 4){
        printf("falsche Anzahl an command line Argumenten!");
        return 1;
    }

    int variante = atoi(argv[1]);   
    int anzahl_threads = atoi(argv[2]); // übergebene nr in int umwandeln 
    N = atol(argv[3]); 

    // Fehler abfangen
    if (variante < 1 || variante > 3 || anzahl_threads <= 0 || N <= 0) {
    printf("Variante muss 1, 2 oder 3 sein, Threads und N muss größer als 0 sein\n");
    return 1;
    }

    struct timespec start, ende;
    clock_gettime(CLOCK_MONOTONIC, &start); // Startzeit merken


    pthread_t threads[anzahl_threads];

    for (int i = 0; i < anzahl_threads; i++){
        if (variante == 1) check(pthread_create(&threads[i], NULL, variante1, NULL)); // threads führen mit standard einstellung fkt variante1 aus
        if (variante == 2) check(pthread_create(&threads[i], NULL, variante2, NULL));
        if (variante == 3) check(pthread_create(&threads[i], NULL, variante3, NULL));  
    }

    for (int i = 0; i < anzahl_threads; i++) {
        // für rückgabewert warten, bis Thread i fertig ist
        check(pthread_join(threads[i], NULL));
    }
    clock_gettime(CLOCK_MONOTONIC, &ende); // Endzeit merken
    double zeit = (ende.tv_sec - start.tv_sec) + (ende.tv_nsec - start.tv_nsec) / 1e9;
    check(pthread_mutex_destroy(&mutex)); 


    printf("counter = %ld, erwartet = %ld, zeit = %.4f s\n", counter, anzahl_threads * N, zeit);

    // Programm starten/ neu kompilieren: 
        // clang -Wall -O0 aufgabe1.c -o aufgabe1
    
    // Code ausführen: 
        // ./aufgabe1 variante anzahl_threads N 

}