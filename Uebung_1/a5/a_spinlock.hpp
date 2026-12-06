// Aufgabe 5, Teil A: Spinlock with atomic operations.
#pragma once

#include <atomic>

class Spinlock {
    std::atomic<bool> locked;   // true = some thread holds the lock

public:
    Spinlock() {
        locked.store(false);
    }

    // Busy-wait until the lock is free, then take it.
    void lock() {
        while (locked.exchange(true)) {
            // lock was taken by another thread -> try again
        }
    }

    // Return the lock.
    void unlock() {
        locked.store(false);
    }
};
