// Aufgabe 5, Teil A: shared counter protected by the spinlock
// (Teil C: compared with the mutex counter from Aufgabe 1)

#include <pthread.h>

#include <cstdio>
#include <cstring>
#include <vector>

#include "a_spinlock.hpp"
#include "../common/helpers.hpp"

// ---------------------------------------------------------------------------
// Global Variables

long counter = 0;
Spinlock spin;
pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;

struct CounterArgs {
    long n;   // how often this thread increments the counter
};

// ---------------------------------------------------------------------------
// Threads

void* worker_spin(void* arg) {
    CounterArgs* args = static_cast<CounterArgs*>(arg);
    
    for (long i = 0; i < args->n; i++) {
        spin.lock();        // busy-waits until the lock is free
        counter++;
        spin.unlock();
    }    

    return nullptr;
}

// Same as worker_mutex in Aufgabe 1
void* worker_mutex(void* arg) {
    CounterArgs* args = static_cast<CounterArgs*>(arg);
    
    for (long i = 0; i < args->n; i++) {
        check(pthread_mutex_lock(&mtx), "mutex_lock");
        counter++;
        check(pthread_mutex_unlock(&mtx), "mutex_unlock");
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Experiment

void run_counter(const char* variant, int num_threads, long n) {
    // pick the worker
    void* (*worker)(void*) = worker_mutex;
    if (std::strcmp(variant, "spin") == 0) {
        worker = worker_spin;
    }

    std::vector<pthread_t> threads(num_threads);
    std::vector<CounterArgs> args(num_threads);

    double start = now_seconds();
    double cpu_start = cpu_seconds();

    for (int i = 0; i < num_threads; i++) {
        args[i].n = n;
        check(pthread_create(&threads[i], nullptr, worker, &args[i]), "pthread_create");
    }
    for (int i = 0; i < num_threads; i++) {
        check(pthread_join(threads[i], nullptr), "pthread_join");
    }

    double time = now_seconds() - start;
    double cpu_time = cpu_seconds() - cpu_start;

    const long expected = num_threads * n;
    check(pthread_mutex_destroy(&mtx), "mutex_destroy");

    result_begin();
    std::printf("variant=%s\nthreads=%d\nn=%ld\n", variant, num_threads, n);
    std::printf("counter=%ld\nexpected=%ld\nok=%d\n", counter, expected, counter == expected);
    std::printf("time=%f\ncpu_time=%f\n", time, cpu_time);
    result_end();
}
