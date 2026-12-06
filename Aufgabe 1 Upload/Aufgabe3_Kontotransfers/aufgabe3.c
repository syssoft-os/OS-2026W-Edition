/*
 * Aufgabe 3: Nebenläufige Überweisungen zwischen Konten, ein Mutex pro Konto.
 *   Modus 1: Sperren in fester Reihenfolge (kleinere Kontonummer zuerst) -> kein Deadlock
 *   Modus 2: Sperren in Reihenfolge Quelle, Ziel -> Deadlock möglich
 */
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define INITIAL_BALANCE 1000L
#define MAX_AMOUNT      200
#define SNAPSHOTS       100

enum lock_order { ORDERED = 1, NAIVE = 2 };

struct account {
    long balance;
    pthread_mutex_t mtx;
};

struct worker_arg {
    int index;
    long succeeded;     /* vom Thread geschrieben, nach join gelesen */
};

static enum lock_order order;
static int n_accounts;
static int transfers_per_thread;
static struct account *bank;

static void must(int rc, const char *call) {
    if (rc == 0)
        return;
    fprintf(stderr, "Fehler bei %s: %d\n", call, rc);
    exit(EXIT_FAILURE);
}

static void acquire(int acc) { must(pthread_mutex_lock(&bank[acc].mtx), "pthread_mutex_lock"); }
static void release(int acc) { must(pthread_mutex_unlock(&bank[acc].mtx), "pthread_mutex_unlock"); }

static void acquire_pair(int src, int dst) {
    if (order == ORDERED && dst < src) {
        acquire(dst);
        acquire(src);
    } else {
        acquire(src);
        acquire(dst);
    }
}

/*
 * Bucht amount von src nach dst, falls src gedeckt ist.
 * Deckungsprüfung und beide Buchungen laufen unter beiden Sperren.
 */
static bool transfer(int src, int dst, long amount) {
    acquire_pair(src, dst);

    const bool covered = bank[src].balance >= amount;
    if (covered) {
        bank[src].balance -= amount;
        bank[dst].balance += amount;
    }

    release(src);
    release(dst);
    return covered;
}

/* Konsistente Momentaufnahme: alle Konten aufsteigend sperren, summieren, freigeben. */
static long snapshot_total(void) {
    long total = 0;
    for (int a = 0; a < n_accounts; ++a)
        acquire(a);
    for (int a = 0; a < n_accounts; ++a)
        total += bank[a].balance;
    for (int a = 0; a < n_accounts; ++a)
        release(a);
    return total;
}

static void *teller(void *p) {
    struct worker_arg *me = p;
    unsigned int seed = (unsigned int)me->index + 1;   /* eigener Zufallsstrom pro Thread */

    for (int k = 0; k < transfers_per_thread; ++k) {
        /* Zufallswerte unabhängig vom Erfolg früherer Überweisungen */
        int src = rand_r(&seed) % n_accounts;
        int dst = rand_r(&seed) % (n_accounts - 1);
        dst += (dst >= src);                            /* nie dasselbe Konto */
        long amount = 1 + rand_r(&seed) % MAX_AMOUNT;

        me->succeeded += transfer(src, dst, amount);
    }
    return NULL;
}

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "Aufruf: %s modus threads konten ueberweisungen\n", argv[0]);
        return EXIT_FAILURE;
    }

    const int mode_arg = atoi(argv[1]);
    const int n_threads = atoi(argv[2]);
    n_accounts = atoi(argv[3]);
    transfers_per_thread = atoi(argv[4]);

    if (mode_arg != ORDERED && mode_arg != NAIVE) {
        fprintf(stderr, "Der Modus muss 1 oder 2 sein\n");
        return EXIT_FAILURE;
    }
    if (n_threads < 1 || n_accounts < 2 || transfers_per_thread < 1) {
        fprintf(stderr, "Mindestens 1 Thread, 2 Konten und 1 Ueberweisung\n");
        return EXIT_FAILURE;
    }
    order = (enum lock_order)mode_arg;

    bank = malloc(sizeof *bank * (size_t)n_accounts);
    struct worker_arg *args = calloc((size_t)n_threads, sizeof *args);
    if (!bank || !args) {
        fprintf(stderr, "Speicher konnte nicht reserviert werden\n");
        return EXIT_FAILURE;
    }

    for (int a = 0; a < n_accounts; ++a) {
        bank[a].balance = INITIAL_BALANCE;
        must(pthread_mutex_init(&bank[a].mtx, NULL), "pthread_mutex_init");
    }
    const long expected_total = n_accounts * INITIAL_BALANCE;

    pthread_t tids[n_threads];
    for (int t = 0; t < n_threads; ++t) {
        args[t].index = t;
        must(pthread_create(&tids[t], NULL, teller, &args[t]), "pthread_create");
    }

    /* Nur bei fester Reihenfolge: Gesamtsumme mehrfach während des Betriebs prüfen. */
    int mismatches = 0;
    if (order == ORDERED)
        for (int s = 0; s < SNAPSHOTS; ++s)
            mismatches += (snapshot_total() != expected_total);

    for (int t = 0; t < n_threads; ++t)
        must(pthread_join(tids[t], NULL), "pthread_join");

    long final_total = 0;
    int overdrawn = 0;
    for (int a = 0; a < n_accounts; ++a) {
        final_total += bank[a].balance;
        overdrawn += (bank[a].balance < 0);
    }

    long ok_transfers = 0;
    for (int t = 0; t < n_threads; ++t)
        ok_transfers += args[t].succeeded;

    printf("Gesamtsumme erwartet: %ld\n", expected_total);
    printf("Gesamtsumme am Ende: %ld\n", final_total);
    printf("Negative Konten: %d\n", overdrawn);
    printf("Abweichende Zwischensummen: %d\n", mismatches);
    printf("Erfolgreiche Ueberweisungen: %ld von %ld\n",
           ok_transfers, (long)n_threads * transfers_per_thread);

    const bool invariants_hold =
        final_total == expected_total && overdrawn == 0 && mismatches == 0;
    puts(invariants_hold ? "Ergebnis: Invarianten erfuellt"
                         : "Ergebnis: FEHLER, Invariante verletzt");

    for (int a = 0; a < n_accounts; ++a)
        must(pthread_mutex_destroy(&bank[a].mtx), "pthread_mutex_destroy");
    free(bank);
    free(args);
    return EXIT_SUCCESS;
}
