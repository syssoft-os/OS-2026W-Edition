#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_ACCOUNTS = 8,
    MAX_THREADS = 8,
    INITIAL_BALANCE = 100,
    PROPOSALS_PER_THREAD = 4000,
    MAX_AMOUNT = 150
};

struct account {
    int balance;
    pthread_mutex_t mutex;
};

struct proposal {
    int from;
    int to;
    int amount;
};

struct worker {
    struct account *accounts;
    int account_count;
    uint32_t seed;
    int succeeded;
    struct proposal proposals[PROPOSALS_PER_THREAD];
};

static void check_pthread(int error, const char *operation)
{
    if (error != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        exit(EXIT_FAILURE);
    }
}

static uint32_t next_random(uint32_t *state)
{
    /* xorshift32 uses a nonzero state owned by one worker. */
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static struct proposal next_proposal(uint32_t *state, int account_count)
{
    int from = (int)(next_random(state) % (uint32_t)account_count);
    int to = (int)(next_random(state) % (uint32_t)(account_count - 1));
    if (to >= from) {
        ++to;
    }
    int amount = 1 + (int)(next_random(state) % MAX_AMOUNT);
    return (struct proposal){ .from = from, .to = to, .amount = amount };
}

static bool transfer(struct account accounts[], struct proposal proposal)
{
    int first = proposal.from < proposal.to ? proposal.from : proposal.to;
    int second = proposal.from < proposal.to ? proposal.to : proposal.from;
    check_pthread(pthread_mutex_lock(&accounts[first].mutex), "pthread_mutex_lock");
    check_pthread(pthread_mutex_lock(&accounts[second].mutex), "pthread_mutex_lock");

    bool covered = accounts[proposal.from].balance >= proposal.amount;
    if (covered) {
        accounts[proposal.from].balance -= proposal.amount;
        accounts[proposal.to].balance += proposal.amount;
    }

    check_pthread(pthread_mutex_unlock(&accounts[second].mutex), "pthread_mutex_unlock");
    check_pthread(pthread_mutex_unlock(&accounts[first].mutex), "pthread_mutex_unlock");
    return covered;
}

static void *perform_transfers(void *argument)
{
    struct worker *worker = argument;
    uint32_t state = worker->seed;

    for (int i = 0; i < PROPOSALS_PER_THREAD; ++i) {
        struct proposal proposal = next_proposal(&state, worker->account_count);
        worker->proposals[i] = proposal;
        if (transfer(worker->accounts, proposal)) {
            ++worker->succeeded;
        }
    }
    return NULL;
}

static bool verify_proposals(const struct worker *worker)
{
    uint32_t state = worker->seed;
    for (int i = 0; i < PROPOSALS_PER_THREAD; ++i) {
        struct proposal expected = next_proposal(&state, worker->account_count);
        struct proposal actual = worker->proposals[i];
        if (actual.from != expected.from || actual.to != expected.to
            || actual.amount != expected.amount) {
            fprintf(stderr, "Proposal %d differs from replay for seed %lu\n",
                    i, (unsigned long)worker->seed);
            return false;
        }
    }
    return true;
}

static bool verify_transfer_rules(struct account accounts[])
{
    bool rejected = !transfer(accounts, (struct proposal){0, 1, INITIAL_BALANCE + 1})
                    && accounts[0].balance == INITIAL_BALANCE
                    && accounts[1].balance == INITIAL_BALANCE;
    bool exact = transfer(accounts, (struct proposal){0, 1, INITIAL_BALANCE})
                 && accounts[0].balance == 0
                 && accounts[1].balance == 2 * INITIAL_BALANCE;
    bool restored = transfer(accounts, (struct proposal){1, 0, INITIAL_BALANCE})
                     && accounts[0].balance == INITIAL_BALANCE
                     && accounts[1].balance == INITIAL_BALANCE;
    return rejected && exact && restored;
}

static bool run(int account_count, int thread_count)
{
    struct worker *workers = calloc((size_t)thread_count, sizeof *workers);
    if (workers == NULL) {
        perror("calloc");
        return false;
    }

    struct account accounts[MAX_ACCOUNTS];
    pthread_t threads[MAX_THREADS];
    for (int i = 0; i < account_count; ++i) {
        accounts[i].balance = INITIAL_BALANCE;
        check_pthread(pthread_mutex_init(&accounts[i].mutex, NULL), "pthread_mutex_init");
    }

    bool rules_ok = verify_transfer_rules(accounts);
    int started = 0;
    int create_error = 0;
    for (; started < thread_count; ++started) {
        workers[started].accounts = accounts;
        workers[started].account_count = account_count;
        workers[started].seed = (uint32_t)started + 1;
        create_error = pthread_create(&threads[started], NULL, perform_transfers,
                                      &workers[started]);
        if (create_error != 0) {
            break;
        }
    }
    for (int i = 0; i < started; ++i) {
        check_pthread(pthread_join(threads[i], NULL), "pthread_join");
    }

    bool replay_ok = true;
    int succeeded = 0;
    for (int i = 0; i < started; ++i) {
        if (!verify_proposals(&workers[i])) {
            replay_ok = false;
        }
        succeeded += workers[i].succeeded;
    }

    bool nonnegative = true;
    int total = 0;
    for (int i = 0; i < account_count; ++i) {
        if (accounts[i].balance < 0) {
            nonnegative = false;
        }
        total += accounts[i].balance;
        check_pthread(pthread_mutex_destroy(&accounts[i].mutex), "pthread_mutex_destroy");
    }
    free(workers);
    check_pthread(create_error, "pthread_create");

    int expected = account_count * INITIAL_BALANCE;
    int attempted = thread_count * PROPOSALS_PER_THREAD;
    bool passed = rules_ok && replay_ok && nonnegative && total == expected;
    printf("accounts=%d threads=%d proposals=%d accepted=%d rejected=%d total=%d/%d"
           " nonnegative=%s replay=%s transfer_rules=%s %s\n",
           account_count, thread_count, attempted, succeeded, attempted - succeeded,
           total, expected, nonnegative ? "yes" : "no", replay_ok ? "yes" : "no",
           rules_ok ? "yes" : "no", passed ? "PASS" : "FAIL");
    return passed;
}

int main(void)
{
    bool single = run(2, 1);
    bool contended = run(2, 8);
    bool multiple = run(8, 8);
    return single && contended && multiple ? EXIT_SUCCESS : EXIT_FAILURE;
}
