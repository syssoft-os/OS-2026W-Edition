/*
 * Aufgabe 2: Begrenzter Ringpuffer mit mehreren Produzenten und Konsumenten.
 * Nach dem Schließen nimmt der Puffer nichts mehr an; Konsumenten leeren ihn noch.
 */
#include <limits.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/* Alle Felder nur mit gehaltenem lock lesen oder schreiben. */
struct ring {
    int *slots;
    int capacity;
    int size;
    int head;           /* nächste Entnahme */
    int tail;           /* nächstes Einfügen */
    bool closed;

    pthread_mutex_t lock;
    pthread_cond_t has_space;
    pthread_cond_t has_items;
};

/* Prüfdaten, ebenfalls durch ring.lock geschützt. */
struct audit {
    int next_id;        /* ID des nächsten erzeugten Elements */
    int taken;          /* Anzahl Entnahmen = erwartete nächste ID (FIFO) */
    int *take_count;    /* take_count[id] = wie oft entnommen */
    bool fifo_ok;
};

static struct ring rb = {
    .lock = PTHREAD_MUTEX_INITIALIZER,
    .has_space = PTHREAD_COND_INITIALIZER,
    .has_items = PTHREAD_COND_INITIALIZER,
};
static struct audit stats = { .fifo_ok = true };
static int items_per_producer;

static void must(int rc, const char *call) {
    if (rc == 0)
        return;
    fprintf(stderr, "Fehler bei %s: %d\n", call, rc);
    exit(EXIT_FAILURE);
}

static void ring_lock(void)   { must(pthread_mutex_lock(&rb.lock), "pthread_mutex_lock"); }
static void ring_unlock(void) { must(pthread_mutex_unlock(&rb.lock), "pthread_mutex_unlock"); }

/* Legt ein neues Element ab. false, wenn der Puffer bereits geschlossen ist. */
static bool ring_put(void) {
    ring_lock();

    while (!rb.closed && rb.size == rb.capacity)
        must(pthread_cond_wait(&rb.has_space, &rb.lock), "pthread_cond_wait");

    if (rb.closed) {
        ring_unlock();
        return false;
    }

    rb.slots[rb.tail] = stats.next_id++;
    rb.tail = (rb.tail + 1) % rb.capacity;
    ++rb.size;

    must(pthread_cond_signal(&rb.has_items), "pthread_cond_signal");
    ring_unlock();
    return true;
}

/* Holt das älteste Element. false, wenn der Puffer leer und geschlossen ist. */
static bool ring_take(int *out) {
    ring_lock();

    while (!rb.closed && rb.size == 0)
        must(pthread_cond_wait(&rb.has_items, &rb.lock), "pthread_cond_wait");

    if (rb.size == 0) {
        ring_unlock();
        return false;
    }

    *out = rb.slots[rb.head];
    rb.head = (rb.head + 1) % rb.capacity;
    --rb.size;

    if (*out != stats.taken)
        stats.fifo_ok = false;
    ++stats.taken;
    ++stats.take_count[*out];

    must(pthread_cond_signal(&rb.has_space), "pthread_cond_signal");
    ring_unlock();
    return true;
}

static void ring_close(void) {
    ring_lock();
    rb.closed = true;
    must(pthread_cond_broadcast(&rb.has_items), "pthread_cond_broadcast");
    must(pthread_cond_broadcast(&rb.has_space), "pthread_cond_broadcast");
    ring_unlock();
}

static void *producer(void *unused) {
    (void)unused;
    for (int k = 0; k < items_per_producer && ring_put(); ++k)
        ;
    return NULL;
}

static void *consumer(void *unused) {
    (void)unused;
    int id;
    while (ring_take(&id))
        ;
    return NULL;
}

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "Aufruf: %s produzenten konsumenten kapazitaet elemente\n", argv[0]);
        return EXIT_FAILURE;
    }

    const int n_prod = atoi(argv[1]);
    const int n_cons = atoi(argv[2]);
    rb.capacity = atoi(argv[3]);
    items_per_producer = atoi(argv[4]);

    if (n_prod < 1 || n_cons < 1 || rb.capacity < 1 || items_per_producer < 1) {
        fprintf(stderr, "Alle Eingaben muessen mindestens 1 sein\n");
        return EXIT_FAILURE;
    }
    if ((long)n_prod * items_per_producer > INT_MAX) {
        fprintf(stderr, "Zu viele Elemente\n");
        return EXIT_FAILURE;
    }
    const int total = n_prod * items_per_producer;

    rb.slots = malloc(sizeof *rb.slots * (size_t)rb.capacity);
    stats.take_count = calloc((size_t)total, sizeof *stats.take_count);
    if (!rb.slots || !stats.take_count) {
        fprintf(stderr, "Speicher konnte nicht reserviert werden\n");
        return EXIT_FAILURE;
    }

    pthread_t prod[n_prod], cons[n_cons];

    for (int t = 0; t < n_cons; ++t)
        must(pthread_create(&cons[t], NULL, consumer, NULL), "pthread_create");
    for (int t = 0; t < n_prod; ++t)
        must(pthread_create(&prod[t], NULL, producer, NULL), "pthread_create");

    for (int t = 0; t < n_prod; ++t)
        must(pthread_join(prod[t], NULL), "pthread_join");

    ring_close();

    /* Nach dem Schließen muss ein weiteres Einfügen abgelehnt werden. */
    printf(ring_put() ? "Einfuegen nach dem Schliessen: FEHLER, wurde angenommen\n"
                      : "Einfuegen nach dem Schliessen: abgelehnt\n");

    for (int t = 0; t < n_cons; ++t)
        must(pthread_join(cons[t], NULL), "pthread_join");

    /* Jedes Element genau einmal entnommen? */
    bool each_once = (stats.next_id == total);
    for (int id = 0; id < total && each_once; ++id)
        each_once = (stats.take_count[id] == 1);

    printf("Erzeugte Elemente: %d\n", stats.next_id);
    printf("Entnommene Elemente: %d\n", stats.taken);
    printf("FIFO-Reihenfolge: %s\n", stats.fifo_ok ? "korrekt" : "FEHLER");
    printf("Ergebnis: %s\n", each_once && stats.fifo_ok
                                 ? "Alle Elemente genau einmal entnommen"
                                 : "FEHLER bei der Verarbeitung");

    must(pthread_mutex_destroy(&rb.lock), "pthread_mutex_destroy");
    must(pthread_cond_destroy(&rb.has_space), "pthread_cond_destroy");
    must(pthread_cond_destroy(&rb.has_items), "pthread_cond_destroy");
    free(rb.slots);
    free(stats.take_count);
    return EXIT_SUCCESS;
}
