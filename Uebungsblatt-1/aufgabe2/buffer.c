#include <errno.h>
#include <stdint.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_WORKERS = 4, ITEMS_PER_PRODUCER = 1000 };

struct buffer {
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
    int *items;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t count;
    bool closed;
};

struct producer {
    struct buffer *buffer;
    int index;
};

struct consumer {
    struct buffer *buffer;
    int items[MAX_WORKERS * ITEMS_PER_PRODUCER];
    size_t count;
};

static void check_pthread(int error, const char *operation)
{
    if (error != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        exit(EXIT_FAILURE);
    }
}

static bool push(struct buffer *buffer, int item)
{
    check_pthread(pthread_mutex_lock(&buffer->mutex), "pthread_mutex_lock");
    while (buffer->count == buffer->capacity && !buffer->closed) {
        check_pthread(pthread_cond_wait(&buffer->not_full, &buffer->mutex),
                      "pthread_cond_wait");
    }
    if (buffer->closed) {
        check_pthread(pthread_mutex_unlock(&buffer->mutex), "pthread_mutex_unlock");
        return false;
    }

    buffer->items[buffer->tail] = item;
    buffer->tail = (buffer->tail + 1) % buffer->capacity;
    ++buffer->count;
    check_pthread(pthread_cond_signal(&buffer->not_empty), "pthread_cond_signal");
    check_pthread(pthread_mutex_unlock(&buffer->mutex), "pthread_mutex_unlock");
    return true;
}

static bool pop(struct buffer *buffer, int *item)
{
    check_pthread(pthread_mutex_lock(&buffer->mutex), "pthread_mutex_lock");
    while (buffer->count == 0 && !buffer->closed) {
        check_pthread(pthread_cond_wait(&buffer->not_empty, &buffer->mutex),
                      "pthread_cond_wait");
    }
    if (buffer->count == 0) {
        check_pthread(pthread_mutex_unlock(&buffer->mutex), "pthread_mutex_unlock");
        return false;
    }

    *item = buffer->items[buffer->head];
    buffer->head = (buffer->head + 1) % buffer->capacity;
    --buffer->count;
    check_pthread(pthread_cond_signal(&buffer->not_full), "pthread_cond_signal");
    check_pthread(pthread_mutex_unlock(&buffer->mutex), "pthread_mutex_unlock");
    return true;
}

static void close_buffer(struct buffer *buffer)
{
    check_pthread(pthread_mutex_lock(&buffer->mutex), "pthread_mutex_lock");
    buffer->closed = true;
    check_pthread(pthread_cond_broadcast(&buffer->not_empty), "pthread_cond_broadcast");
    check_pthread(pthread_cond_broadcast(&buffer->not_full), "pthread_cond_broadcast");
    check_pthread(pthread_mutex_unlock(&buffer->mutex), "pthread_mutex_unlock");
}

static void *produce(void *argument)
{
    struct producer *producer = argument;
    int first = producer->index * ITEMS_PER_PRODUCER;

    for (int i = 0; i < ITEMS_PER_PRODUCER; ++i) {
        if (!push(producer->buffer, first + i)) {
            break;
        }
    }
    return NULL;
}

static void *consume(void *argument)
{
    struct consumer *consumer = argument;
    int item;

    while (pop(consumer->buffer, &item)) {
        if (consumer->count == MAX_WORKERS * ITEMS_PER_PRODUCER) {
            fputs("Consumer received more items than the test can produce\n", stderr);
            exit(EXIT_FAILURE);
        }
        consumer->items[consumer->count++] = item;
    }
    return NULL;
}

static bool verify(const struct consumer consumers[], int consumer_count, int expected)
{
    bool seen[MAX_WORKERS * ITEMS_PER_PRODUCER] = { false };
    int received = 0;

    for (int i = 0; i < consumer_count; ++i) {
        for (size_t j = 0; j < consumers[i].count; ++j) {
            int id = consumers[i].items[j];
            if (id < 0 || id >= expected || seen[id]) {
                fprintf(stderr, "Invalid or duplicate item ID: %d\n", id);
                return false;
            }
            seen[id] = true;
            ++received;
        }
    }
    if (received != expected) {
        fprintf(stderr, "Expected %d items, received %d\n", expected, received);
        return false;
    }
    return true;
}

static bool run(size_t capacity, int producer_count, int consumer_count)
{
    struct buffer buffer = { .capacity = capacity };
    buffer.items = calloc(capacity, sizeof *buffer.items);
    if (buffer.items == NULL) {
        perror("calloc");
        return false;
    }
    check_pthread(pthread_mutex_init(&buffer.mutex, NULL), "pthread_mutex_init");
    check_pthread(pthread_cond_init(&buffer.not_empty, NULL), "pthread_cond_init");
    check_pthread(pthread_cond_init(&buffer.not_full, NULL), "pthread_cond_init");

    struct producer producers[MAX_WORKERS];
    struct consumer consumers[MAX_WORKERS] = { 0 };
    pthread_t producer_threads[MAX_WORKERS];
    pthread_t consumer_threads[MAX_WORKERS];
    int started_consumers = 0;
    int started_producers = 0;
    int error = 0;

    for (; started_consumers < consumer_count; ++started_consumers) {
        consumers[started_consumers].buffer = &buffer;
        error = pthread_create(&consumer_threads[started_consumers], NULL,
                               consume, &consumers[started_consumers]);
        if (error != 0) {
            break;
        }
    }
    for (; error == 0 && started_producers < producer_count; ++started_producers) {
        producers[started_producers] = (struct producer){ &buffer, started_producers };
        error = pthread_create(&producer_threads[started_producers], NULL,
                               produce, &producers[started_producers]);
        if (error != 0) {
            break;
        }
    }

    for (int i = 0; i < started_producers; ++i) {
        check_pthread(pthread_join(producer_threads[i], NULL), "pthread_join");
    }
    close_buffer(&buffer);
    for (int i = 0; i < started_consumers; ++i) {
        check_pthread(pthread_join(consumer_threads[i], NULL), "pthread_join");
    }

    int expected = producer_count * ITEMS_PER_PRODUCER;
    bool rejects_push = !push(&buffer, expected);
    bool passed = error == 0 && rejects_push && verify(consumers, consumer_count, expected);

    check_pthread(pthread_cond_destroy(&buffer.not_empty), "pthread_cond_destroy");
    check_pthread(pthread_cond_destroy(&buffer.not_full), "pthread_cond_destroy");
    check_pthread(pthread_mutex_destroy(&buffer.mutex), "pthread_mutex_destroy");
    free(buffer.items);
    check_pthread(error, "pthread_create");

    printf("capacity=%zu producers=%d consumers=%d expected=%d %s\n",
           capacity, producer_count, consumer_count, expected, passed ? "PASS" : "FAIL");
    return passed;
}

static bool verify_fifo_after_close(void)
{
    int slots[2];
    struct buffer buffer = {
        .mutex = PTHREAD_MUTEX_INITIALIZER,
        .not_empty = PTHREAD_COND_INITIALIZER,
        .not_full = PTHREAD_COND_INITIALIZER,
        .items = slots,
        .capacity = 2,
    };
    int item;
    bool passed = push(&buffer, 10) && push(&buffer, 20)
                  && pop(&buffer, &item) && item == 10
                  && push(&buffer, 30);

    close_buffer(&buffer);
    passed = passed && !push(&buffer, 40)
             && pop(&buffer, &item) && item == 20
             && pop(&buffer, &item) && item == 30
             && !pop(&buffer, &item);

    check_pthread(pthread_cond_destroy(&buffer.not_empty), "pthread_cond_destroy");
    check_pthread(pthread_cond_destroy(&buffer.not_full), "pthread_cond_destroy");
    check_pthread(pthread_mutex_destroy(&buffer.mutex), "pthread_mutex_destroy");
    printf("FIFO wraparound and drain after close: %s\n", passed ? "PASS" : "FAIL");
    return passed;
}

static bool parse_positive(const char *text, size_t *value)
{
    char *end;
    errno = 0;
    unsigned long long parsed = strtoull(text, &end, 10);
    if (text[0] < '0' || text[0] > '9' || *end != '\0' || errno != 0
        || parsed == 0 || parsed > SIZE_MAX) {
        return false;
    }
    *value = (size_t)parsed;
    return true;
}

int main(int argc, char **argv)
{
    if (argc == 4) {
        size_t capacity, producers, consumers;
        if (!parse_positive(argv[1], &capacity) || capacity > SIZE_MAX / sizeof(int)
            || !parse_positive(argv[2], &producers) || producers > MAX_WORKERS
            || !parse_positive(argv[3], &consumers) || consumers > MAX_WORKERS) {
            fprintf(stderr, "Expected a positive capacity and 1–%d producers and consumers.\n",
                    MAX_WORKERS);
            return EXIT_FAILURE;
        }
        return run(capacity, (int)producers, (int)consumers) ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (argc != 1) {
        fprintf(stderr, "Usage: %s [capacity producers consumers]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const struct {
        size_t capacity;
        int producers;
        int consumers;
    } cases[] = {
        { 1, 1, 1 },
        { 1, 4, 2 },
        { 1, 2, 4 },
        { 8, 1, 4 },
        { 8, 4, 1 },
        { 32, 4, 4 },
    };

    bool passed = verify_fifo_after_close();
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        if (!run(cases[i].capacity, cases[i].producers, cases[i].consumers)) {
            passed = false;
        }
    }
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
