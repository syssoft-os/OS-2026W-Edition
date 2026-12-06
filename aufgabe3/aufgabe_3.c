// Kontotransfers
/*
Mehrere Thredss führen Überweisungen zwischen zufällig gewählten, verschiedenen Konten aus.
Verwenden Sie ganzzahlige Guthaben und einen eigenen Mutex pro Konto.

Überweisung nur bei ausreichender Deckung
Prüfen+Kontobewegung -> geschützte Operation
Summe aller Guthaben bleibt erhalten, keins darf negativ sein
*/
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdarg.h>


#define MAX_ACCOUNTS 100
#define MAX_THREADS  100

// werden pro Testlauf gesetzt
int NUM_ACCOUNTS;
int NUM_TRANSFERS;
int MAX_AMOUNT;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    long balance;
    pthread_mutex_t lock;
} Account;

Account accounts[MAX_ACCOUNTS];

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

void transfer(int from, int to, long amount) {
    
    // auswählen, welches konto immer als erstes gesperrt wird
    // dadurch wird deadlock da es eine feste reihenfolge zum sperren/entsperren gibt 
    int first  = (from < to) ? from : to;
    int second = (from < to) ? to   : from;
    pthread_mutex_lock(&accounts[first].lock);
    pthread_mutex_lock(&accounts[second].lock);

    if (accounts[from].balance >= amount){
        accounts[from].balance -= amount;
        accounts[to].balance += amount;
    } else {
        ausgeben("Guthaben nicht ausreichend\n");
    }
    pthread_mutex_unlock(&accounts[first].lock);   
    pthread_mutex_unlock(&accounts[second].lock);
}

// transfer mit deadlock: sperrt from und hält es, während es auf to wartet
void deadlockTransfer(int from, int to, long amount) {
    pthread_mutex_lock(&accounts[from].lock);
    pthread_mutex_lock(&accounts[to].lock);
    if (accounts[from].balance >= amount){
        accounts[from].balance -= amount;
        accounts[to].balance += amount;
    }
    pthread_mutex_unlock(&accounts[to].lock);
    pthread_mutex_unlock(&accounts[from].lock);
}

void *worker(void *arg){
    int id = *(int *)arg;
    unsigned int seed = 1000 + id;

    for (int t = 0; t < NUM_TRANSFERS; t++) {
        int from = rand_r(&seed) % NUM_ACCOUNTS;
        int to   = (from + 1 + rand_r(&seed) % (NUM_ACCOUNTS - 1)) % NUM_ACCOUNTS;
        long amount = 1 + rand_r(&seed) % MAX_AMOUNT;

        transfer(from, to, amount);
        
    }
    return NULL;
}


int testlauf(int num_accounts, int num_threads, int num_transfers,
             int max_amount, long startguthaben) {
    ausgeben("\n===== Testlauf: %d Konten, %d Threads, %d Transfers/Thread, "
           "Betrag 1..%d, Startguthaben %ld =====\n",
           num_accounts, num_threads, num_transfers, max_amount, startguthaben);

    NUM_ACCOUNTS  = num_accounts;
    NUM_TRANSFERS = num_transfers;
    MAX_AMOUNT    = max_amount;

    pthread_t threads[num_threads];
    int ids[num_threads];

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        accounts[i].balance = startguthaben;
        pthread_mutex_init(&accounts[i].lock, NULL);
    }

    for (int i = 0; i < num_threads; i++) {
        ids[i] = i;
        pthread_create(&threads[i], NULL, worker, &ids[i]);
    }

    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    long sum = 0;
    int ok = 1;

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        ausgeben("Konto %d: %ld\n", i, accounts[i].balance);
        sum += accounts[i].balance;

        if (accounts[i].balance < 0) {
            ausgeben("FEHLER: Konto %d ist negativ!\n", i);
            ok = 0;
        }
    }

    long expected = (long)NUM_ACCOUNTS * startguthaben;
    ausgeben("Summe: %ld (erwartet %ld)\n", sum, expected);

    if (sum != expected) {
        ausgeben("FEHLER: Summe stimmt nicht!\n");
        ok = 0;
    }

    ausgeben("Invarianten: %s\n", ok ? "OK" : "VERLETZT");

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        pthread_mutex_destroy(&accounts[i].lock);
    }

    return ok;
}


int main(void) {
    ausgabe = fopen("ergebnisse.txt", "w");
    if (ausgabe == NULL){
        perror("Ergebnisdatei konnte nicht geöffnet werden");
        return 1;
    }

    // {Konten, Threads, Transfers pro Thread, max. Betrag, Startguthaben}
    int tests[][5] = {
        {10, 10, 50,  500, 1000},   // Ausgangskonfiguration
        { 2,  8, 50,  100, 1000},   // nur 2 Konten -> maximale Konkurrenz
        { 3,  4, 50, 2000, 1000},   // Beträge oft größer als Guthaben
        {50, 16, 50,  300,  500},   // viele Konten, viele Threads
        {10,  1, 50,  500, 1000},   // ein Thread -> keine Konkurrenz
    };
    int anzahl_tests = sizeof(tests) / sizeof(tests[0]);

    int bestanden = 0;
    for (int i = 0; i < anzahl_tests; i++) {
        bestanden += testlauf(tests[i][0], tests[i][1], tests[i][2],
                              tests[i][3], tests[i][4]);
    }
    ausgeben("\n===== %d von %d Testläufen bestanden =====\n", bestanden, anzahl_tests);

    fclose(ausgabe);
    return bestanden == anzahl_tests ? 0 : 1;
}