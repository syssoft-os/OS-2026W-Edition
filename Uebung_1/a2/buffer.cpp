// Aufgabe 2: Beschränkter Puffer
//
// Build:  g++ -std=c++20 -O2 -Wall -Wextra -pthread buffer.cpp -o buffer
// Run:    ./buffer <capacity> <producers> <consumers> <items_per_producer>

#include <pthread.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../common/helpers.hpp"

// ---------------------------------------------------------------------------
// Bounded buffer (ring buffer)

template<typename T>
class Buffer {
private:
    std::vector<T> buffer;
    int head = 0;
    int tail = 0;
    int count = 0;
    bool closed = false;      // set when all producers are done
    pthread_mutex_t mtx;      // protects fields above
    pthread_cond_t not_full;  // producers wait while count == capacity
    pthread_cond_t not_empty; // consumers wait while count == 0 and not closed

public:
    Buffer(int capacity) {
        buffer.resize(capacity);
        check(pthread_mutex_init(&mtx, nullptr), "mutex_init");
        check(pthread_cond_init(&not_full, nullptr), "cond_init");
        check(pthread_cond_init(&not_empty, nullptr), "cond_init");
    }

    ~Buffer() {
        check(pthread_mutex_destroy(&mtx), "mutex_destroy");
        check(pthread_cond_destroy(&not_full), "cond_destroy");
        check(pthread_cond_destroy(&not_empty), "cond_destroy");
    }

    // Insert one element. Waits while the buffer is full.
    // Returns false if the buffer is closed.
    bool put(T item) {
        check(pthread_mutex_lock(&mtx), "mutex_lock");
        while ( count == (int) buffer.size() && !closed ) {
            check(pthread_cond_wait(&not_full, &mtx), "cond_wait");
        }

        if (closed) {
            check(pthread_mutex_unlock(&mtx), "mutex_unlock");
            return false;
        }

        buffer[tail] = item;
        tail = (tail + 1) % buffer.size();
        count++;

        check(pthread_cond_signal(&not_empty), "cond_signal");
        check(pthread_mutex_unlock(&mtx), "mutex_unlock");
        return true;
    }

    // Take out one element into "item". Waits while the buffer is empty.
    // Returns false if the buffer is closed AND empty.
    bool get(T &item) {
        check(pthread_mutex_lock(&mtx), "mutex_lock");

        while  (count == 0 && !closed) {
            check(pthread_cond_wait(&not_empty, &mtx), "cond_wait");
        }

        if (count == 0) {
            check(pthread_mutex_unlock(&mtx), "mutex_unlock");
            return false;
        }

        item = buffer[head];
        head = (head + 1 ) % buffer.size();
        count--;

        check(pthread_cond_signal(&not_full), "cond_signal");
        check(pthread_mutex_unlock(&mtx), "mutex_unlock");

        return true;
    }

    // Mark the buffer as closed and wake up ALL waiting threads,
    void close() {
        check(pthread_mutex_lock(&mtx), "mutex_lock");
        closed = true;
        check(pthread_cond_broadcast(&not_empty), "cond_broadcast");  // wake all consumers
        check(pthread_cond_broadcast(&not_full), "cond_broadcast");   // wake all producers
        check(pthread_mutex_unlock(&mtx), "mutex_unlock");
    }
};

// ---------------------------------------------------------------------------
// Global Variables

Buffer<long>* buffer = nullptr;
std::vector<int> seen;  // seen[id] = how often item id was consumed. expected to be "1" for each id

struct ProducerArgs {
    long start_id;      // first id producer produces
    long num_ids;       // amount of ids
};

// ---------------------------------------------------------------------------
// Threads



// Write its items (ids) into buffer as long as it is open
void* producer(void* arg) {
    ProducerArgs* args = static_cast<ProducerArgs*>(arg);

    for (long id = args->start_id; id < args->start_id + args->num_ids; id++) {
        if (!buffer->put(id)) {
            std::fprintf(stderr, "put after close\n");
            break;
        }
    }

    return nullptr;
}

// Read items and update seen based on the ids
void* consumer(void*) {
    long id;
    while (buffer->get(id)) {
        seen[id]++;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Experiment

int main(int argc, char** argv) {
    check_argc(argc, argv, 5, "<capacity> <producers> <consumers> <items_per_producer>");
    const int capacity            = parse_long(argv[1], "capacity", 1);
    const int num_producers       = parse_long(argv[2], "producers", 1);
    const int num_consumers       = parse_long(argv[3], "consumers", 1);
    const long items_per_producer = parse_long(argv[4], "items_per_producer", 0);

    buffer = new Buffer<long>(capacity);
    seen.resize(num_producers * items_per_producer);

    std::vector<ProducerArgs> pargs(num_producers);
    std::vector<pthread_t> producers(num_producers);
    std::vector<pthread_t> consumers(num_consumers);

    double start = now_seconds();

    for (int p = 0; p < num_producers; p++) {
        pargs[p].start_id = p * items_per_producer;
        pargs[p].num_ids = items_per_producer;
        check(pthread_create(&producers[p], nullptr, producer, &pargs[p]), "pthread_create");
    }
    for (int c = 0; c < num_consumers; c++) {
        check(pthread_create(&consumers[c], nullptr, consumer, nullptr), "pthread_create");
    }

    for (int p = 0; p < num_producers; p++) {
        check(pthread_join(producers[p], nullptr), "pthread_join");
    }
    buffer->close();
    for (int c = 0; c < num_consumers; c++) {
        check(pthread_join(consumers[c], nullptr), "pthread_join");
    }

    double time = now_seconds() - start;

    // every id must have been taken out exactly once
    long wrong = 0;
    for (int s : seen) {
        if (s != 1) {
            wrong++;
        }
    }

    delete buffer;

    result_begin();
    std::printf("capacity=%d\nproducers=%d\nconsumers=%d\nitems_per_producer=%ld\n", capacity, num_producers, num_consumers, items_per_producer);
    std::printf("wrong_ids=%ld\nok=%d\ntime=%f\n", wrong, wrong == 0, time);
    result_end();

    return 0;
}
