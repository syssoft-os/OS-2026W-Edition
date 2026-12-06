// Aufgabe 3: Kontotransfers
//
// Build:  g++ -std=c++20 -O2 -Wall -Wextra -pthread transfers.cpp -o transfers
// Run:    ./transfers <accounts> <threads> <transfers_per_thread>

#include <pthread.h>

#include <cstdio>
#include <cstdlib>
#include <vector>
#include <random>
#include <algorithm>

#include "../common/helpers.hpp"

// ---------------------------------------------------------------------------
// Bank

class Bank {

    struct Account  {
        long balance;
        pthread_mutex_t mtx;

    };

private:
    std::vector<Account> accounts;

public:
    Bank(int num_accounts, long total_balance) {
        std::mt19937 rng(42);
        std::uniform_int_distribution<long> dist(0, total_balance);

        std::vector<long> cuts;
        for (int i = 0; i < num_accounts - 1; i++) {
            cuts.push_back(dist(rng));                      // cut total_balance at random points
        }
        cuts.push_back(0);
        cuts.push_back(total_balance);
        std::sort(cuts.begin(), cuts.end());

        accounts.resize(num_accounts);
        for (int i = 0; i < num_accounts; i++) {
            accounts[i].balance = cuts[i + 1] - cuts[i];    // gap between two cuts represents account's balance
            check(pthread_mutex_init(&accounts[i].mtx, nullptr), "mutex_init");
        }
    }

    ~Bank() {
        for (int i = 0; i < (int)accounts.size(); i++) {
            check(pthread_mutex_destroy(&accounts[i].mtx), "mutex_destroy");
        }
    }

    bool make_transaction(int source, int target, long amount) {
        // lock accounts
        int first_acc  = (source < target) ? source : target;
        int second_acc = (source < target) ? target : source;
        check(pthread_mutex_lock(&accounts[first_acc].mtx), "mutex_lock");
        check(pthread_mutex_lock(&accounts[second_acc].mtx), "mutex_lock");

        // check if source account's balance is sufficient
        if (accounts[source].balance < amount) {
            check(pthread_mutex_unlock(&accounts[first_acc].mtx), "mutex_unlock");
            check(pthread_mutex_unlock(&accounts[second_acc].mtx), "mutex_unlock");
            return false;
        }

        // perform transaction
        accounts[source].balance -= amount;
        accounts[target].balance += amount;
        
        check(pthread_mutex_unlock(&accounts[first_acc].mtx), "mutex_unlock");
        check(pthread_mutex_unlock(&accounts[second_acc].mtx), "mutex_unlock");
        return true;
    }

    // Check the invariants.
    bool check_invariants(long total_balance) {
        long sum = 0;
        bool ok = true;

        for (int i = 0; i < (int)accounts.size(); i++) {
            if (accounts[i].balance < 0) {
                std::fprintf(stderr, "account %d is negative: %ld\n", i, accounts[i].balance);
                ok = false;
            }
            sum += accounts[i].balance;
        }

        if (sum != total_balance) {
            std::fprintf(stderr, "sum is %ld, expected %ld\n", sum, total_balance);
            ok = false;
        }
        return ok;
    }
    
    int get_num_accounts() {
        return accounts.size();
    }
};

// ---------------------------------------------------------------------------
// Global Variables

Bank* bank = nullptr;


struct WorkerArgs {
    int thread_id;              // used as random seed
    long transfers_per_thread;  // how many transfers to perform
    long max_amount;            // for a single transfer
    long success;               // output: amount of successful transfers
};

// ---------------------------------------------------------------------------
// Threads


void* worker(void* arg) {
    WorkerArgs* args = static_cast<WorkerArgs*>(arg);

    std::mt19937 rng(args->thread_id);                                                 // own generator, seed = thread number
    std::uniform_int_distribution<int>  account_dist(0, bank->get_num_accounts() - 1); // which accounts to make transactions from
    std::uniform_int_distribution<long> amount_dist(1, args->max_amount);              // transaction size

    args->success = 0;
    for (long tx = 0; tx < args->transfers_per_thread; tx++) {
        int source = account_dist(rng);
        int target = account_dist(rng);
        while (target == source) {
            target = account_dist(rng);   // redraw until different
        }
        long amount = amount_dist(rng);

        if (bank->make_transaction(source, target, amount)) {
            args->success++;
        }
    }
    return nullptr;
}


// ---------------------------------------------------------------------------
// Experiment

int main(int argc, char** argv) {
    check_argc(argc, argv, 4, "<accounts> <threads> <transfers_per_thread>");
    const int num_accounts          = parse_long(argv[1], "accounts", 2);   // a transfer needs 2 accounts
    const int num_threads           = parse_long(argv[2], "threads", 1);
    const long transfers_per_thread = parse_long(argv[3], "transfers_per_thread", 0);

    const long total_balance = 1'000'000;
    bank = new Bank(num_accounts, total_balance);

    std::vector<pthread_t> threads(num_threads);
    std::vector<WorkerArgs> args(num_threads);

    double start = now_seconds();

    for (int i = 0; i < num_threads; i++) {
        args[i].thread_id = i;
        args[i].transfers_per_thread = transfers_per_thread;
        args[i].max_amount = total_balance / num_accounts;   // average balance -> some transfers fail
        check(pthread_create(&threads[i], nullptr, worker, &args[i]), "pthread_create");
    }
    for (int i = 0; i < num_threads; i++) {
        check(pthread_join(threads[i], nullptr), "pthread_join");
    }

    double time = now_seconds() - start;

    long successes = 0;
    for (int i = 0; i < num_threads; i++) {
        successes += args[i].success;
    }
    bool ok = bank->check_invariants(total_balance);

    delete bank;

    result_begin();
    std::printf("accounts=%d\nthreads=%d\ntransfers_per_thread=%ld\n", num_accounts, num_threads, transfers_per_thread);
    std::printf("successes=%ld\nok=%d\ntime=%f\n", successes, ok, time);
    result_end();

    return 0;
}
