// Aufgabe 4, Teil A: reusable barrier (mutex + condition variable).

#pragma once

#include <pthread.h>
#include "../common/helpers.hpp"

class Barrier {

    pthread_mutex_t mtx;
    pthread_cond_t cv;
    int participants;
    int arrived;
    long round;


public:

    Barrier(int num_participants) {
        check(pthread_mutex_init(&mtx, nullptr), "mutex_init");
        check(pthread_cond_init(&cv, nullptr), "cond_init");
        participants = num_participants;
        arrived = 0;
        round = 0;
    }

    ~Barrier() {
        check(pthread_mutex_destroy(&mtx), "mutex_destroy");
        check(pthread_cond_destroy(&cv), "cond_destroy");
    }

    void wait() {
        check(pthread_mutex_lock(&mtx), "mutex_lock");

        long current_round = round;     // round of the thread
        arrived++;                      // count thread as arrived

        if (arrived == participants) {  // last one closes the barrier
            arrived = 0;
            round++;
            check(pthread_cond_broadcast(&cv), "cond_broadcast");
        } else {
            // sleep until the round number changes
            while (round == current_round) {
                check(pthread_cond_wait(&cv, &mtx), "cond_wait");
            }
        }

        check(pthread_mutex_unlock(&mtx), "mutex_unlock");
    }
};
