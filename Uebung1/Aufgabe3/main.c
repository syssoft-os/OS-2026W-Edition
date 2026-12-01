


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include "../common/check.h"

// Aufruf:
//   ./main [sicher|deadlock] [TRANSFERS_PER_THREAD] [-q]
//   sicher   : feste Sperrreihenfolge (kleinere Konto-ID zuerst)  -> Standard
//   deadlock : Sperrreihenfolge "von" vor "nach" -> Deadlock möglich (Demonstration)
//              Standard hier 1000 Überweisungen pro Thread, da der Deadlock
//              meist erst nach einigen hundert Überweisungen auftritt
//   -q       : keine Ausgabe pro Überweisung
#define TRANSFERS_PER_THREAD 10
#define DEADLOCK_TRANSFERS_PER_THREAD 1000
#define NUM_THREADS 4
#define NUM_ACCOUNTS 4

int transfers_per_thread = TRANSFERS_PER_THREAD;
int deadlock_mode = 0;
int quiet = 0;

// Struct für die accounts
typedef struct {
    int balance;
    pthread_mutex_t mutex;
} Account;

typedef struct {
    int thread_id;
    // Anzahl erfolgreicher / abgelehnter Überweisungen dieses Threads
    int succeeded;
    int rejected;
} ThreadArgs;

// Thread Referenzen
pthread_t threads[NUM_THREADS];
// Speichert Thread-Handels und Argumente > hier die id
ThreadArgs args[NUM_THREADS];

// Fortschritt für die Deadlock-Erkennung (nur im Modus "deadlock" relevant)
pthread_mutex_t progress_mutex = PTHREAD_MUTEX_INITIALIZER;
long progress = 0;
int finished_threads = 0;

// Vier Account anlegen
Account accounts[NUM_ACCOUNTS] = {
    {1000, PTHREAD_MUTEX_INITIALIZER},
    {1000, PTHREAD_MUTEX_INITIALIZER},
    {1000, PTHREAD_MUTEX_INITIALIZER},
    {1000, PTHREAD_MUTEX_INITIALIZER}
};

void* thread_function(void* arg) {
    ThreadArgs* args = (ThreadArgs*) arg;

    unsigned int seed = 1234 + args->thread_id;

    for (int i = 0; i < transfers_per_thread; i++) {

        // random zwei Accounts aussuchen
        int from = rand_r(&seed) % NUM_ACCOUNTS;
        int to = rand_r(&seed) % NUM_ACCOUNTS;

        // Durfen nicht die selben sein
        while (to == from) {
            to = rand_r(&seed) % NUM_ACCOUNTS;
        }

        // betrag festlegen
        int amount = rand_r(&seed) % 100 + 1;

        // Block-Reihenfolge festlegen > wegen Deadlock
        int first = (from < to) ? from : to;
        int second = (from < to) ? to : from;

        // Demonstration: ungeeignete Sperrreihenfolge (erst "from", dann "to")
        if (deadlock_mode) {
            first = from;
            second = to;
        }

        check(pthread_mutex_lock(&accounts[first].mutex), "pthread_mutex_lock");
        check(pthread_mutex_lock(&accounts[second].mutex), "pthread_mutex_lock");

        if (accounts[from].balance >= amount) {
            // Betrag verschieben
            accounts[from].balance -= amount;
            accounts[to].balance += amount;
            args->succeeded++;

            if (!quiet)
            printf("Überweisung erfolgreich: %d von Konto %d auf Konto %d\n",
                   amount, from, to);
        } else {
            args->rejected++;
            if (!quiet)
            printf("Überweisung fehlgeschlagen: Konto %d hat zu wenig Guthaben\n",
                   from);
        }

        check(pthread_mutex_unlock(&accounts[second].mutex), "pthread_mutex_unlock");
        check(pthread_mutex_unlock(&accounts[first].mutex), "pthread_mutex_unlock");

        check(pthread_mutex_lock(&progress_mutex), "pthread_mutex_lock");
        progress++;
        check(pthread_mutex_unlock(&progress_mutex), "pthread_mutex_unlock");
    }

    check(pthread_mutex_lock(&progress_mutex), "pthread_mutex_lock");
    finished_threads++;
    check(pthread_mutex_unlock(&progress_mutex), "pthread_mutex_unlock");

    return NULL;
}

// Wächter für die Deadlock-Demonstration:
// Gibt es eine Sekunde lang keinen Fortschritt, obwohl noch Threads laufen,
// hängen die Threads in einem Deadlock. Das Programm meldet das und beendet sich.
// (Der Wächter dient nur der Erkennung, nicht der Synchronisation der Transfers.)
void* watchdog_function(void* arg) {
    (void)arg;
    long last = -1;

    for (;;) {
        sleep(1);

        check(pthread_mutex_lock(&progress_mutex), "pthread_mutex_lock");
        long now = progress;
        int done = finished_threads == NUM_THREADS;
        check(pthread_mutex_unlock(&progress_mutex), "pthread_mutex_unlock");

        if (done) {
            return NULL;
        }
        if (now == last) {
            printf("DEADLOCK: seit 1 s kein Fortschritt nach %ld Überweisungen "
                   "(Sperrreihenfolge von -> nach)\n", now);
            fflush(stdout);
            _exit(2);
        }
        last = now;
    }
}

void print_overview(void) {

    // Alle Accounts sperren
    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        check(pthread_mutex_lock(&accounts[i].mutex), "pthread_mutex_lock");
    }

    printf("\n--- Aktuelle Gesamtübersicht ---\n");

    int total_balance = 0;

    // Alle Kontostände auslesen
    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        printf("Konto %d: %d\n", i, accounts[i].balance);
        total_balance += accounts[i].balance;
    }

    printf("Gesamtguthaben: %d\n\n", total_balance);

    // Alle Accounts wieder freigeben
    for (int i = NUM_ACCOUNTS - 1; i >= 0; i--) {
        check(pthread_mutex_unlock(&accounts[i].mutex), "pthread_mutex_unlock");
    }
}

int main(int argc, char *argv[]) {

    int transfers_given = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "deadlock") == 0) deadlock_mode = 1;
        else if (strcmp(argv[i], "sicher") == 0) deadlock_mode = 0;
        else if (strcmp(argv[i], "-q") == 0) quiet = 1;
        else { transfers_per_thread = atoi(argv[i]); transfers_given = 1; }
    }

    if (deadlock_mode && !transfers_given) {
        transfers_per_thread = DEADLOCK_TRANSFERS_PER_THREAD;
    }

    if (transfers_per_thread < 1) {
        fprintf(stderr, "Verwendung: %s [sicher|deadlock] [TRANSFERS_PER_THREAD] [-q]\n", argv[0]);
        return 1;
    }

    pthread_t watchdog;
    if (deadlock_mode) {
        check(pthread_create(&watchdog, NULL, watchdog_function, NULL), "pthread_create");
    }

    // erstellt vier Threads
    for (int i = 0; i < NUM_THREADS; i++) {
        args[i].thread_id = i;
        args[i].succeeded = 0;
        args[i].rejected = 0;

        // &threads[i] : hier wird der thread geichert
        // NULL : keine speziellen Thread-Attribute
        // thread_function : die funktion die der thread ausführt
        // &args[i]: thread id
        int result = pthread_create(
            &threads[i], NULL, thread_function, &args[i]
        );

        if (result != 0) {
            printf("Fehler beim Erstellen eines Threads\n");
            return 1;
        }
    }

    // Gesamtübersicht während die Threads laufen
    if (!deadlock_mode) {
        print_overview();
    }

    // warten bis alle Threads durch sind
    for (int i = 0; i < NUM_THREADS; i++) {
        int result = pthread_join(threads[i], NULL);

        if (result != 0) {
            printf("Fehler beim Warten auf einen Thread\n");
            return 1;
        }
    }

    if (deadlock_mode) {
        check(pthread_join(watchdog, NULL), "pthread_join");
    }

    // Gesamtguthaben und Kontostände überprüfen
    int total_balance = 0;
    int valid = 1;

    printf("\n--- Endgültige Kontostände ---\n");

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        printf("Konto %d: %d\n", i, accounts[i].balance);

        total_balance += accounts[i].balance;

        if (accounts[i].balance < 0) {
            valid = 0;
        }
    }

    printf("\nGesamtguthaben: %d\n", total_balance);

    int succeeded = 0, rejected = 0;
    for (int i = 0; i < NUM_THREADS; i++) {
        succeeded += args[i].succeeded;
        rejected += args[i].rejected;
    }
    printf("Überweisungen: %d erfolgreich, %d abgelehnt, %d vorgeschlagen\n",
           succeeded, rejected, NUM_THREADS * transfers_per_thread);

    if (total_balance != NUM_ACCOUNTS * 1000 ||
        succeeded + rejected != NUM_THREADS * transfers_per_thread) {
        valid = 0;
    }

    if (valid) {
        printf("Alle Invarianten erfüllt!\n");
    } else {
        printf("Fehler: Eine Invariante wurde verletzt!\n");
    }

    // Mutexes zerstören
    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        check(pthread_mutex_destroy(&accounts[i].mutex), "pthread_mutex_destroy");
    }
    check(pthread_mutex_destroy(&progress_mutex), "pthread_mutex_destroy");

    return valid ? 0 : 1;
}


// Wenn man es zwei parallele Thread A und B gibt
// Thread A möchte von K1 nach K3 100 überweisen
// Thread B möchte von K3 nach K1 50 überweisen

// Ohne feste Sperrreihenfolge:
// Thread A sperrt zuerst K1
// Thread B sperrt zuerst K3
// Thread A wartet auf K3
// Thread B wartet auf K1
// Beide Threads warten aufeinander. Es entsteht ein Deadlock.

// Jetzt wird immer das Konto mit der niedrigsten ID als erstes gesperrt
// Also Thread A sperrt K1 als erstes
// Und Thread B würde auch K1 sperren
// aber muss dann warten bis die Transaktion von Thread A fertig ist und die Sperre für K1 raus ist
