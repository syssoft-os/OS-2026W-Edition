/*
 * Aufgabe 3 - Kontotransfers
 *
 * Aufruf: a3_transfers -a <Konten> -t <Threads> -n <Vorschläge pro Thread> [-b <Startguthaben>] [-d]
 *   -d  Deadlock-Demonstration mit ungeeigneter Sperrreihenfolge (Programm hängt absichtlich)
 *
 * Zufallszahlen: pro Thread ein eigener Generator mit festem Seed aus der Threadnummer.
 * rand_r() ist POSIX und threadsicher, alternativ ein eigener xorshift/LCG.
 */
#define _POSIX_C_SOURCE 200809L
#include "common/common.h"

#include <pthread.h>
#include <stdbool.h>
#include <unistd.h>

typedef struct {
    long balance;
    pthread_mutex_t lock;
} account;

typedef struct {
    long id;
    long n;
    bool deadlock_demo;
    long succeeded;   /* nur vom eigenen Thread geschrieben */
    long rejected;
} worker_arg;

/* ---- Gemeinsame Daten ------------------------------------------------- */
static account *accounts;
static long num_accounts;

/* Ein einfacher, reproduzierbarer Generator pro Thread (xorshift64). */
static unsigned long rng_next(unsigned long *state)
{
    unsigned long x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return *state = x;
}

/* Überweisung mit deadlockfreier Sperrung: Beide Konten werden immer in
 * aufsteigender Kontonummer gesperrt. Liefert true, wenn gebucht wurde,
 * false bei unzureichender Deckung. */
static bool transfer(long from, long to, long amount)
{
   long first = (from < to) ? from : to;
   long second = (from < to) ? to: from;

   PT_CHECK(pthread_mutex_lock(&accounts[first].lock));
   PT_CHECK(pthread_mutex_lock(&accounts[second].lock));

   bool transferred = false;

   if(accounts[from].balance >= amount){
        accounts[from].balance -= amount;
        accounts[to].balance += amount;
        transferred = true;
   }

   PT_CHECK(pthread_mutex_unlock(&accounts[second].lock));
   PT_CHECK(pthread_mutex_unlock(&accounts[first].lock));

   return transferred;

}


static bool transfer_naive(long from, long to, long amount)
{
    
    PT_CHECK(pthread_mutex_lock(&accounts[from].lock));
    busy_work(100000);
    PT_CHECK(pthread_mutex_lock(&accounts[to].lock));

    bool transferred = false;

    if(accounts[from].balance >= amount){
        accounts[from].balance -= amount;
        accounts[to].balance += amount;
        transferred = true;
    }

    PT_CHECK(pthread_mutex_unlock(&accounts[to].lock));
    PT_CHECK(pthread_mutex_unlock(&accounts[from].lock));

    return transferred;
}

static void *worker(void *p)
{
    worker_arg *a = p;
    unsigned long rng = 0x9E3779B97F4A7C15UL ^ (unsigned long)(a->id + 1); /* fester Seed */
    for(long i = 0; i<a->n;i++){
        long from = rng_next(&rng) % num_accounts;
        long offset = 1 + rng_next(&rng) % (num_accounts - 1);
        long to = (from + offset) % num_accounts;
        long amount = 1 + rng_next(&rng) % 100;
        bool transferred = a->deadlock_demo ? transfer_naive(from, to, amount)
                                            : transfer(from, to, amount);
        if(transferred)
            a->succeeded +=1;
        else
            a->rejected +=1;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    long threads = 4, n = 100000, start_balance = 1000;
    bool deadlock = false;
    num_accounts = 10;

    int opt;
    while ((opt = getopt(argc, argv, "a:t:n:b:d")) != -1) {
        switch (opt) {
        case 'a': num_accounts = parse_long(optarg, 2, "Konten"); break;
        case 't': threads = parse_long(optarg, 1, "Threads"); break;
        case 'n': n = parse_long(optarg, 0, "n"); break;
        case 'b': start_balance = parse_long(optarg, 0, "Startguthaben"); break;
        case 'd': deadlock = true; break;
        default:
            fprintf(stderr, "Aufruf: %s -a konten -t threads -n vorschläge [-b guthaben] [-d]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }
    

    accounts = xcalloc((size_t)num_accounts, sizeof *accounts);
    for (long i = 0; i < num_accounts; i++) {
        accounts[i].balance = start_balance;
        PT_CHECK(pthread_mutex_init(&accounts[i].lock, NULL));
    }
    long expected_sum = num_accounts * start_balance;

    pthread_t *tid = xmalloc((size_t)threads * sizeof *tid);
    worker_arg *args = xcalloc((size_t)threads, sizeof *args);

    timer_snapshot t0 = timer_now();
    for (long i = 0; i < threads; i++) {
        args[i] = (worker_arg){ .id = i, .n = n, .deadlock_demo = deadlock };
        PT_CHECK(pthread_create(&tid[i], NULL, worker, &args[i]));
    }
    long succeeded = 0, rejected = 0;
    for (long i = 0; i < threads; i++) {
        PT_CHECK(pthread_join(tid[i], NULL));
        succeeded += args[i].succeeded;
        rejected += args[i].rejected;
    }
    timer_snapshot t1 = timer_now();

    /* Invarianten nach dem Ende aller Threads */
    long sum = 0, negative = 0;
    for (long i = 0; i < num_accounts; i++) {
        sum += accounts[i].balance;
        if (accounts[i].balance < 0) negative++;
        PT_CHECK(pthread_mutex_destroy(&accounts[i].lock));
    }
    free(accounts); free(tid); free(args);

    int ok = sum == expected_sum && negative == 0;
    result_begin();
    result_kv_str("task", "a3");
    result_kv_long("accounts", num_accounts);
    result_kv_long("threads", threads);
    result_kv_long("proposals", threads * n);
    result_kv_long("succeeded", succeeded);
    result_kv_long("rejected", rejected);
    result_kv_long("sum", sum);
    result_kv_long("expected_sum", expected_sum);
    result_kv_long("negative", negative);
    result_kv_long("ok", ok);
    result_kv_double("wall_s", timer_wall_s(t0, t1));
    result_kv_double("cpu_s", timer_cpu_s(t0, t1));
    result_end();
    return ok ? EXIT_SUCCESS : 2;
}
