
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "../common/check.h"

// Standardwerte, können per Kommandozeile überschrieben werden:
//   ./main KAPAZITAET PRODUCER CONSUMER ELEMENTE_PRO_PRODUCER [-v]
#define BUFFER_SIZE 1
#define PRODUCER_COUNT 2
#define CONSUMER_COUNT 2
#define ITEMS_PER_PRODUCER 5

int buffer_size = BUFFER_SIZE;
int producer_count = PRODUCER_COUNT;
int consumer_count = CONSUMER_COUNT;
int items_per_producer = ITEMS_PER_PRODUCER;
int verbose = 0;

int *buffer;

// Wo das nächste Element eingefügt werden kann
int in = 0;
// Welches Element als nächstes entnommen werden kann
int out = 0;
// Wie viele Elemente im Buffer sind
int count = 0;
// Ob noch Elemente in den Buffer kommen
int closed = 0;

// Überprüfung der entnommenen Elemente
// consumed[id] zählt, wie oft das Element mit der Kennung id entnommen wurde
int *consumed;
pthread_mutex_t consumed_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;
pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;


int put(int value) {
    check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");

    // wenn buffer offen aber voll dann warten
    while (count == buffer_size && !closed) {
        check(pthread_cond_wait(&not_full, &mutex), "pthread_cond_wait");
    }

    // wenn buffer geschlossen dann abbrechen
    if (closed) {
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
        return 0;
    }

    // in buffer schreiben
    buffer[in] = value;
    // nächste insert stelle updaten
    in = (in + 1) % buffer_size;
    count++;

    // Consumer sagen dass es was zu holen gibt
    check(pthread_cond_signal(&not_empty), "pthread_cond_signal");

    check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

    return 1;
}

int get(int *value) {
    check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");

    // Wenn buffer leer ist aber offen warten
    while (count == 0 && !closed) {
        check(pthread_cond_wait(&not_empty, &mutex), "pthread_cond_wait");
    }

    // Wenn buffer geschlossen wird abbrechen
    if (count == 0 && closed) {
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
        return 0;
    }

    // In übergebenen Speicheradresse schreiben
    *value = buffer[out];
    out = (out + 1) % buffer_size;
    count--;

    // Producer updaten dass buffer nicht mehr voll ist
    check(pthread_cond_signal(&not_full), "pthread_cond_signal");

    check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

    return 1;
}

void *producer(void *arg) {
    int producer_id = *(int *)arg;

    // Erzeuge 5 Elemente pro Producer
    // (Anzahl jetzt per Kommandozeile einstellbar, Standard 5)
    for (int i = 1; i <= items_per_producer; i++) {
        // eindeutige Kennung: 0 .. producer_count * items_per_producer - 1
        int value = producer_id * items_per_producer + (i - 1);

        // erfolgreich hinzugefügt
        if (put(value)) {
            if (verbose) printf("Producer %d: %d eingefügt\n", producer_id, value);
        }
        else {
            // nicht hinzugefügt
            if (verbose) printf("Producer %d: Buffer geschlossen\n", producer_id);
            break;
        }
    }

    return NULL;
}

void *consumer(void *arg) {
    int received;
    (void)arg;

    while (get(&received)) {

    // Producer-ID und Elementnummer bestimmen
    int producer_id = received / items_per_producer;
    int element_id = received % items_per_producer + 1;

    // Prüfen, ob die ID gültig ist
    if (received < 0 || producer_id >= producer_count ||
        element_id < 1 || element_id > items_per_producer) {

        printf("FEHLER: Ungültige Element-ID %d\n", received);
        continue;
    }

    // Zugriff auf consumed absichern
    check(pthread_mutex_lock(&consumed_mutex), "pthread_mutex_lock");

    consumed[producer_id * items_per_producer + (element_id - 1)]++;

    check(pthread_mutex_unlock(&consumed_mutex), "pthread_mutex_unlock");

    if (verbose) printf("Consumer: %d entnommen\n", received);
}

    return NULL;
}

int main(int argc, char *argv[]) {
    int argi = 1;
    if (argc > argi && strcmp(argv[argc - 1], "-v") == 0) {
        verbose = 1;
        argc--;
    }
    if (argc > argi) buffer_size = atoi(argv[argi++]);
    if (argc > argi) producer_count = atoi(argv[argi++]);
    if (argc > argi) consumer_count = atoi(argv[argi++]);
    if (argc > argi) items_per_producer = atoi(argv[argi++]);

    if (buffer_size < 1 || producer_count < 1 || consumer_count < 1 || items_per_producer < 1) {
        fprintf(stderr, "Verwendung: %s KAPAZITAET PRODUCER CONSUMER ELEMENTE [-v]\n", argv[0]);
        return 1;
    }

    buffer = malloc(sizeof(int) * buffer_size);
    consumed = calloc((size_t)producer_count * items_per_producer, sizeof(int));

    // thread objekte
    pthread_t *producers = malloc(sizeof(pthread_t) * producer_count);
    pthread_t *consumers = malloc(sizeof(pthread_t) * consumer_count);

    // ids der threat objekte
    int *producer_ids = malloc(sizeof(int) * producer_count);

    if (!buffer || !consumed || !producers || !consumers || !producer_ids) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < producer_count; i++) {
        producer_ids[i] = i;
        int result = pthread_create(
            &producers[i],
            NULL,
            producer,
            &producer_ids[i]
        );

        if (result != 0) {
            printf("Fehler beim Erstellen des Producers: %d\n", result);
            exit(EXIT_FAILURE);
        }
    }

    for (int i = 0; i < consumer_count; i++) {
        int result = pthread_create(
            &consumers[i],
            NULL,
            consumer,
            NULL
        );

        if (result != 0) {
            printf("Fehler beim Erstellen des Consumers: %d\n", result);
            exit(EXIT_FAILURE);
        }
    }

    // Warten bis alle Producer fertig sind
    for (int i = 0; i < producer_count; i++) {
        int result = pthread_join(producers[i], NULL);

        if (result != 0) {
            printf("Fehler beim Warten auf Producer %d: %d\n", i, result);
            exit(EXIT_FAILURE);
        }
    }

    // Buffer schließen
    check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
    closed = 1;
    check(pthread_cond_broadcast(&not_full), "pthread_cond_broadcast");
    check(pthread_cond_broadcast(&not_empty), "pthread_cond_broadcast");
    check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

    // Warten bis alle Consumer die restlichen Elemente entnommen haben und terminieren
    for (int i = 0; i < consumer_count; i++) {
        int result = pthread_join(consumers[i], NULL);

        if (result != 0) {
            printf("Fehler beim Warten auf Consumer %d: %d\n", i, result);
            exit(EXIT_FAILURE);
        }
    }

    int all_correct = 1;

    // Festgelegtes Verhalten: Einfügen nach dem Schließen schlägt fehl (Rückgabe 0)
    if (put(-1) != 0) {
        printf("FEHLER: Einfügen nach dem Schließen war erfolgreich\n");
        all_correct = 0;
    }

    // Überprüfen, ob jedes Element genau einmal entnommen wurde
for (int i = 0; i < producer_count; i++) {
    for (int j = 0; j < items_per_producer; j++) {
        int id = i * items_per_producer + j;

        if (consumed[id] != 1) {
            printf(
                "FEHLER: Producer %d, Element %d wurde %d-mal entnommen\n",
                i, j + 1, consumed[id]
            );

            all_correct = 0;
        }
    }
}

    // kapazitaet,producer,consumer,elemente_pro_producer,korrekt
    printf("%d,%d,%d,%d,%s\n", buffer_size, producer_count, consumer_count,
           items_per_producer, all_correct ? "ja" : "nein");

if (all_correct) {
    if (verbose) printf("\nErfolgreich: Jedes Element wurde genau einmal entnommen!\n");
}
else {
    printf("\nFEHLER: Die Überprüfung ist fehlgeschlagen!\n");
}

    check(pthread_cond_destroy(&not_full), "pthread_cond_destroy");
    check(pthread_cond_destroy(&not_empty), "pthread_cond_destroy");
    check(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");
    check(pthread_mutex_destroy(&consumed_mutex), "pthread_mutex_destroy");

    free(buffer);
    free(consumed);
    free(producers);
    free(consumers);
    free(producer_ids);

    return all_correct ? 0 : 1;
}
