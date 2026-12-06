// Aufgabe 5, Teil B: reusable barrier with busy waiting.
#pragma once

#include <atomic>

class SpinBarrier {
    int participants;
    std::atomic<int> arrived;    // how many threads have arrived in this round
    std::atomic<long> round;     // number of the current round

public:
    SpinBarrier(int num_participants) {
        participants = num_participants;
        arrived.store(0);
        round.store(0);
    }

    void wait() {
        long current_round = round.load();

        if (arrived.fetch_add(1) == participants - 1) {
            arrived.store(0);
            round.fetch_add(1);
        } else {
            while (round.load() == current_round) {
                // spin until the last thread starts the next round
            }
        }
    }
};
