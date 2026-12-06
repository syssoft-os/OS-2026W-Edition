// Aufgabe 4, Teil A: Barrieren Tests

#include <pthread.h>
#include <unistd.h>

#include <cstdio>
#include <vector>

#include "a_barrier.hpp"
#include "../common/helpers.hpp"

// ---------------------------------------------------------------------------
// Global Variables

Barrier* barrier = nullptr;
std::vector<long> progress;     
// sleep time in microseconds before each round
std::vector<int> speeds = {0, 5, 20, 50};

// ---------------------------------------------------------------------------
// Threads

struct TestArgs {
    int id;          // thread id
    long rounds;     // number of runs
    long errors;     // output: how often this thread encountered wrong progress values
};

void* test_worker(void* arg) {
    TestArgs* args = static_cast<TestArgs*>(arg);
    int my_speed = speeds[args->id % speeds.size()];
    args->errors = 0;

    for (long r = 1; r <= args->rounds; r++) {
        if (my_speed > 0) {
            usleep(my_speed);         // slower threads arrive later
        }

        progress[args->id] = r;       
        barrier->wait();              // wait until all threads reached round r

        // now every thread must be in round r
        for (int j = 0; j < (int)progress.size(); j++) {
            if (progress[j] != r) {
                args->errors++;
            }
        }

        // nobody starts round r+1 while others are still checking
        barrier->wait();              
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Experiment

void run_barrier_test(int num_threads, long rounds) {
    barrier = new Barrier(num_threads);
    progress.resize(num_threads);

    std::vector<pthread_t> threads(num_threads);
    std::vector<TestArgs> args(num_threads);

    double start = now_seconds();

    for (int i = 0; i < num_threads; i++) {
        args[i].id = i;
        args[i].rounds = rounds;
        check(pthread_create(&threads[i], nullptr, test_worker, &args[i]), "pthread_create");
    }
    for (int i = 0; i < num_threads; i++) {
        check(pthread_join(threads[i], nullptr), "pthread_join");
    }

    double time = now_seconds() - start;

    long errors = 0;
    for (int i = 0; i < num_threads; i++) {
        errors += args[i].errors;
    }

    delete barrier;

    result_begin();
    std::printf("threads=%d\nrounds=%ld\n", num_threads, rounds);
    std::printf("errors=%ld\nok=%d\ntime=%f\n", errors, errors == 0, time);
    result_end();
}
