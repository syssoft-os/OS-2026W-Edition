
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "../common/check.h"
#include <time.h>
#include <math.h>

// Einstellungen (Standardwerte, per Kommandozeile überschreibbar):
//   ./mainB ROWS COLS THREADS ITERATIONS
#define ROWS 100
#define COLS 100
#define NUM_THREADS 4
// Das Gitter wird 500 mal neuberechnet
#define NUM_ITERATIONS 500
// Maximale erlaubte Abweichung beim Ergebnisvergleich
#define TOLERANCE 1e-9

int rows = ROWS;
int cols = COLS;
int num_threads = NUM_THREADS;
int num_iterations = NUM_ITERATIONS;

// Zugriff auf Zelle (r, c) eines Gitters
#define AT(grid, r, c) ((grid)[(size_t)(r) * cols + (c)])


// TEIL A: ----

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;

    int count;
    int generation;
    int participants;
} Barrier;

// Barriere initialisieren
void barrier_init(Barrier* barrier, int participants) {

    check(pthread_mutex_init(&barrier->mutex, NULL), "pthread_mutex_init");
    check(pthread_cond_init(&barrier->cond, NULL), "pthread_cond_init");

    barrier->count = 0;
    barrier->generation = 0;
    barrier->participants = participants;
}

// Auf die anderen Threads warten
void barrier_wait(Barrier* barrier) {

    check(pthread_mutex_lock(&barrier->mutex), "pthread_mutex_lock");

    int my_generation = barrier->generation;

    barrier->count++;

    // Alle Threads sind angekommen
    if (barrier->count == barrier->participants) {

        barrier->count = 0;
        barrier->generation++;

        // Alle wartenden Threads aufwecken
        check(pthread_cond_broadcast(&barrier->cond), "pthread_cond_broadcast");

    } else {

        // Warten, bis eine neue Runde beginnt
        while (my_generation == barrier->generation) {
            check(pthread_cond_wait(&barrier->cond, &barrier->mutex), "pthread_cond_wait");
        }
    }

    check(pthread_mutex_unlock(&barrier->mutex), "pthread_mutex_unlock");
}


// TEIL B: Parallele Gitterberechnung


// Zwei Gitter für die parallele Berechnung
double *grid_a;
double *grid_b;

// Zeiger auf die beiden Puffer
// Von current wird gelesen
// In next wird geschrieben
double *current;
double *next;

// Referenzgitter für die sequenzielle Berechnung
double *ref_a;
double *ref_b;

// Argumente für die Threads
typedef struct {
    int thread_id;
    Barrier* barrier;
} ThreadArgs;


// Alle äußeren Zellen bekommen 100
// Alle anderen 0
void initialize_grid(double *grid) {

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {

            // Randwerte bleiben konstant
            if (r == 0 || r == rows - 1 ||
                c == 0 || c == cols - 1) {

                AT(grid, r, c) = 100.0;

            } else {

                AT(grid, r, c) = 0.0;
            }
        }
    }
}


// Thread-Funktion

void* thread_function(void* arg) {

    //Unsere Struktur verwenden
    ThreadArgs* args = (ThreadArgs*) arg;

    // Thread Variablen lokal speichern
    int thread_id = args->thread_id;
    Barrier* barrier = args->barrier;


    int inner_rows = rows - 2;

    int start_row = 1 + inner_rows * thread_id / num_threads;
    int end_row = 1 + inner_rows * (thread_id + 1) / num_threads;
    // Alle Iterationen durchführen
    for (int k = 0; k < num_iterations; k++) {

        for (int r = start_row; r < end_row; r++) {
            for (int c = 1; c < cols - 1; c++) {

                AT(next, r, c) = (
                    AT(current, r - 1, c) +
                    AT(current, r + 1, c) +
                    AT(current, r, c - 1) +
                    AT(current, r, c + 1)
                ) / 4.0;

            }
}

        // Thread ist fertig und wartet auf die anderen
        barrier_wait(barrier);

        // Nur Thread 0 tauscht die Puffer einmal
        if (thread_id == 0) {

            double *temp = current;
            current = next;
            next = temp;
        }

        // Zweite Barriere:
        // Alle Threads warten auf den Puffertausch
        barrier_wait(barrier);
    }

    return NULL;
}


// Sequenzielle Referenzberechnung

double *sequential_calculation(void) {

    double *ref_current = ref_a;
    double *ref_next = ref_b;

    for (int k = 0; k < num_iterations; k++) {

        // Alle inneren Zellen berechnen
        for (int r = 1; r < rows - 1; r++) {
            for (int c = 1; c < cols - 1; c++) {

                AT(ref_next, r, c) = (
                    AT(ref_current, r - 1, c) +
                    AT(ref_current, r + 1, c) +
                    AT(ref_current, r, c - 1) +
                    AT(ref_current, r, c + 1)
                ) / 4.0;
            }
        }

        // Puffer tauschen
        double *temp = ref_current;
        ref_current = ref_next;
        ref_next = temp;
    }

    // Zeiger auf das finale Referenzgitter zurückgeben
    return ref_current;
}


// Laufzeitmessung


double get_time(clockid_t clock_id) {

    struct timespec ts;
    clock_gettime(clock_id, &ts);

    // tv_sec -> sekunde
    // tv_nsec -> nanosekunde
    return ts.tv_sec + ts.tv_nsec / 1000000000.0;
}


// Ergebnisse vergleichen

// Sucht die größte Abweichung zwischen beiden Ansätzten
double compare_results(const double *reference) {

    double max_difference = 0.0;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {

            double difference = fabs(AT(current, r, c) - AT(reference, r, c));

            if (difference > max_difference) {
                max_difference = difference;
            }
        }
    }

    return max_difference;
}


// MAIN


int main(int argc, char *argv[]) {

    if (argc > 1) rows = atoi(argv[1]);
    if (argc > 2) cols = atoi(argv[2]);
    if (argc > 3) num_threads = atoi(argv[3]);
    if (argc > 4) num_iterations = atoi(argv[4]);

    if (rows < 3 || cols < 3 || num_threads < 1 || num_iterations < 1) {
        fprintf(stderr, "Verwendung: %s ROWS COLS THREADS ITERATIONS\n", argv[0]);
        return 1;
    }

    size_t cells = (size_t)rows * cols;
    grid_a = malloc(cells * sizeof(double));
    grid_b = malloc(cells * sizeof(double));
    ref_a = malloc(cells * sizeof(double));
    ref_b = malloc(cells * sizeof(double));

    pthread_t *threads = malloc(sizeof(pthread_t) * num_threads);
    ThreadArgs *args = malloc(sizeof(ThreadArgs) * num_threads);

    if (!grid_a || !grid_b || !ref_a || !ref_b || !threads || !args) {
        perror("malloc");
        return 1;
    }

    current = grid_a;
    next = grid_b;

    Barrier barrier;

    // Puffer für Thread Ansatz
    initialize_grid(grid_a);
    initialize_grid(grid_b);

    // Puffer für Sequenzieller
    initialize_grid(ref_a);
    initialize_grid(ref_b);

    // Sequenzielle Berechnung

    double start = get_time(CLOCK_MONOTONIC);

    double *reference = sequential_calculation();

    double end = get_time(CLOCK_MONOTONIC);

    double sequential_time = end - start;


    // Parallele Berechnung


    barrier_init(&barrier, num_threads);

    start = get_time(CLOCK_MONOTONIC);
    double cpu_start = get_time(CLOCK_PROCESS_CPUTIME_ID);

    // Threads erstellen
    for (int i = 0; i < num_threads; i++) {

        args[i].thread_id = i;
        args[i].barrier = &barrier;

        int result = pthread_create(
            &threads[i],
            NULL,
            thread_function,
            &args[i]
        );

        if (result != 0) {
            printf("Fehler beim Erstellen eines Threads\n");
            exit(EXIT_FAILURE);
        }
    }

    // Auf alle Threads warten
    for (int i = 0; i < num_threads; i++) {

        int result = pthread_join(threads[i], NULL);

        if (result != 0) {
            printf("Fehler beim Warten auf einen Thread\n");
            exit(EXIT_FAILURE);
        }
    }

    double cpu_end = get_time(CLOCK_PROCESS_CPUTIME_ID);
    end = get_time(CLOCK_MONOTONIC);

    double parallel_time = end - start;

    // Ergebnisse überprüfen


    double max_difference = compare_results(reference);

    // Ausgabe als eine CSV-Zeile (erst nach der Messung):
    // rows,cols,threads,iterationen,seq_s,par_s,par_cpu_s,speedup,max_abweichung,korrekt
    printf("%d,%d,%d,%d,%.6f,%.6f,%.6f,%.3f,%.3e,%s\n",
           rows, cols, num_threads, num_iterations,
           sequential_time, parallel_time, cpu_end - cpu_start,
           // Speedup berechnen
           parallel_time > 0.0 ? sequential_time / parallel_time : 0.0,
           max_difference,
           max_difference <= TOLERANCE ? "ja" : "nein");


    check(pthread_mutex_destroy(&barrier.mutex), "pthread_mutex_destroy");
    check(pthread_cond_destroy(&barrier.cond), "pthread_cond_destroy");

    free(grid_a);
    free(grid_b);
    free(ref_a);
    free(ref_b);
    free(threads);
    free(args);

    return max_difference <= TOLERANCE ? 0 : 1;
}
