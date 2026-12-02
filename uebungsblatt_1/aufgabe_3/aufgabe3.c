
#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

int anzahl_ueberweisungen; // Überweisungsvorschläge pro Thread 
int variante;  // 1 = sichere Sperrreihenfolge, 2 = Deadlock möglich
int anzahl_konten = 10;
int startguthaben = 1000;
int guthaben[10];
pthread_mutex_t konto_mutex[10];


void check(int ergebnis) {
    if (ergebnis != 0) {
        printf("Fehler: %s\n", strerror(ergebnis));
        exit(1);
    }
}

void ueberweisen(int von, int nach, int betrag) {
    if (variante == 1) {
        // Variante 1 sicher, Konto mit kleineren Nr zuerst sperren
        // so benutzen alle Threads gleiche Reihenfolge 
        if (von < nach) {
            check(pthread_mutex_lock(&konto_mutex[von]));
            check(pthread_mutex_lock(&konto_mutex[nach]));
        }
        else{
            check(pthread_mutex_lock(&konto_mutex[nach]));
            check(pthread_mutex_lock(&konto_mutex[von]));
        } 
    } else {
        // unsichere Reihenfolge, Deadlock möglich 
        check(pthread_mutex_lock(&konto_mutex[von]));
        check(pthread_mutex_lock(&konto_mutex[nach]));
    }

    if (guthaben[von] >= betrag) {// nur wenn gedeckt 
        guthaben[von] -= betrag;
        guthaben[nach] += betrag;
    }
    check(pthread_mutex_unlock(&konto_mutex[von]));
    check(pthread_mutex_unlock(&konto_mutex[nach]));
}

void* ueberweisungs_thread(void* arg) {
    unsigned int seed = *(int*)arg; // Nummer holen 
    for (int i = 0; i < anzahl_ueberweisungen; i++) {
        int von = rand_r(&seed) % anzahl_konten; // zufälliges Konto 
        int nach;
        do {                                    
            nach = rand_r(&seed) % anzahl_konten;
        } while (nach == von); // anderes Konto als von wählen
        int betrag = rand_r(&seed) % 500 + 1; // Betrag zwischen 1 bis 500
        ueberweisen(von, nach, betrag);
    }
    return NULL;
}

int main(int argc, char* argv[]) {
    if (argc != 4){
        printf("falsche Anzahl an command line Argumenten!");
        return 1;
    }

    variante = atoi(argv[1]);
    int anzahl_threads = atoi(argv[2]);
    anzahl_ueberweisungen = atoi(argv[3]);

    // Fehler abfangen 
    if (variante < 1 || variante > 2 || anzahl_threads <= 0 || anzahl_ueberweisungen <= 0) {
        printf("Variante muss 1 oder 2 sein, Threads und Überweisungen größer als 0\n");
        return 1;
    }

    for (int k = 0; k < anzahl_konten; k++) {
        guthaben[k] = startguthaben;
        check(pthread_mutex_init(&konto_mutex[k], NULL));
    }

    pthread_t threads[anzahl_threads];
    int nummern[anzahl_threads];
    for (int i = 0; i < anzahl_threads; i++) {
        nummern[i] = i;
        check(pthread_create(&threads[i], NULL, ueberweisungs_thread, &nummern[i]));
    }

    for (int i = 0; i < anzahl_threads; i++) {
        check(pthread_join(threads[i], NULL));
    }

    // Invarianten prüfen
    int summe = 0;
    int negativ = 0;
    for (int k = 0; k < anzahl_konten; k++) {
        summe += guthaben[k];
        if (guthaben[k] < 0) negativ++;
        check(pthread_mutex_destroy(&konto_mutex[k]));
    }
    printf("Summe vorher = %d, Summe nachher = %d, negative Konten = %d\n",
           anzahl_konten * startguthaben, summe, negativ);


    // Programm starten/ neu kompilieren: 
        // clang -Wall -O0 aufgabe3.c -o aufgabe3
    
    // Code ausführen: 
        // ./aufgabe3 variante threads ueberweisungen_pro_thread 

}