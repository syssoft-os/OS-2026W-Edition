// Aufgabe 1: Gemeinsamer Zähler
//
// Build:  g++ -std=c++20 -O0 -Wall -Wextra -pthread counter.cpp -o counter
// Run:    ./counter <variant> <threads> <n>
//         variant: race | mutex | local

#include <pthread.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../common/helpers.hpp"

// ---------------------------------------------------------------------------
// Global Variables

long counter = 0;                                   // shared counter
pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;    // variant mutex
std::vector<long> local_counter;                    // variant local: one slot per thread

struct WorkerArgs {
    long n;   // increments per thread
    int i;    // thread index
};

// ---------------------------------------------------------------------------
// Helpers

// Create and join threads
static void create_threads(std::vector<pthread_t>& threads, void* (*worker)(void*), long n) {
    const int num_threads = threads.size();
    WorkerArgs* args = new WorkerArgs[num_threads];  // one struct per thread

    for (int i = 0; i < num_threads; ++i) {
        args[i].n = n;
        args[i].i = i;
        check(pthread_create(&threads[i], nullptr, worker, &args[i]), "create");
    }
    for (int i = 0; i < num_threads; ++i) {
        check(pthread_join(threads[i], nullptr), "join");
    }

    delete[] args;  // all threads are done, nobody uses the structs anymore
}

// ---------------------------------------------------------------------------
// Variants

void* worker_race(void* arg) {
    WorkerArgs* args = static_cast<WorkerArgs*>(arg);

    for (long i = 0; i < args->n; i++) {
        counter++;
    }
    return nullptr;
}

void* worker_mutex(void* arg) {
    WorkerArgs* args = static_cast<WorkerArgs*>(arg);
    
    for (long i = 0; i < args->n; i++) {
        check(pthread_mutex_lock(&mtx), "mutex_lock");
        counter++;
        check(pthread_mutex_unlock(&mtx), "mutex_unlock");
    }
    return nullptr;
}

void* worker_local(void* arg) {
    WorkerArgs* args = static_cast<WorkerArgs*>(arg);
    
    for (long i = 0; i < args->n; i++) {
        local_counter[args->i]++;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Experiment

int main(int argc, char** argv) {
    check_argc(argc, argv, 4, "<race|mutex|local> <threads> <n>");
    const char* variant   = parse_choice(argv[1], "variant", "race|mutex|local");
    const int num_threads = parse_long(argv[2], "threads", 1);
    const long n          = parse_long(argv[3], "n", 0);

    void* (*worker)(void*) = worker_race;
    if (std::strcmp(variant, "mutex") == 0) {
        worker = worker_mutex;
    } else if (std::strcmp(variant, "local") == 0) {
        worker = worker_local;
        local_counter.resize(num_threads);
    }

    std::vector<pthread_t> threads(num_threads);

    double start = now_seconds();
    double cpu_start = cpu_seconds();

    create_threads(threads, worker, n);

    // Variant local: merge the local counters
    if (std::strcmp(variant, "local") == 0) {
        for (long val : local_counter) {
            counter += val;
        }
    }

    double time = now_seconds() - start;
    double cpu_time = cpu_seconds() - cpu_start;

    check(pthread_mutex_destroy(&mtx), "mutex_destroy");

    const long expected = num_threads * n;
    
    // Log results
    result_begin();
    std::printf("variant=%s\nthreads=%d\nn=%ld\n", variant, num_threads, n);
    std::printf("counter=%ld\nexpected=%ld\nok=%d\n", counter, expected, counter == expected);
    std::printf("time=%f\ncpu_time=%f\n", time, cpu_time);
    result_end();

    return 0;
}
