/*
parallele gitterberchnung

berechne innere Zelle auf bases des mittelwerts ihrer direkten nachbarn
rand ist konstant, zwei uffer

innere zeilen auf threads aufteilen, feste konfigurierbare anzahl von iterationen

*/

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <math.h>
#include <time.h>
#include <string.h>
#include <stdarg.h>


// werden pro Testlauf gesetzt
int ROWS;
int COLS;
int ITERATIONEN;
int NUM_THREADS;
#define IDX(r, c) ((r) * COLS + (c))

#define TOLERANZ    1e-9

FILE *ausgabe;   // Datei, in die die Ergebnisse zusätzlich geschrieben werden

// schreibt gleichzeitig auf die Konsole und in die Ergebnisdatei
void ausgeben(const char *format, ...){
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);

    va_start(args, format);
    vfprintf(ausgabe, format, args);
    va_end(args);
}

double *src;   // wird gelesen
double *dst;   // wird beschrieben

// aktuelle zeit in sek
double jetzt(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t  cond;
    int count;
    int n;
    int runde;
} Barrier;

Barrier barrier;

void barrier_init(Barrier *b, int n) {
    pthread_mutex_init(&b->lock, NULL);
    pthread_cond_init(&b->cond, NULL);
    b->count = 0;
    b->n = n;
    b->runde = 0;
}

void barrier_destroy(Barrier *b) {
    pthread_cond_destroy(&b->cond);
    pthread_mutex_destroy(&b->lock);
}

void barrier_wait(Barrier *b) {
    pthread_mutex_lock(&b->lock);
    int meine_runde = b->runde;
    b->count++;
    if (b->count == b->n) {
        b->count = 0;
        b->runde++;
        pthread_cond_broadcast(&b->cond);
    } else {
        while (b->runde == meine_runde) {
            pthread_cond_wait(&b->cond, &b->lock);
        }
    }
    pthread_mutex_unlock(&b->lock);
}


void init_grid(double *g) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            g[IDX(r, c)] = (r == 0) ? 100.0 : 0.0;
        }
    }
}

void print_grid(double *g) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            ausgeben("%7.2f ", g[IDX(r, c)]);
        }
        ausgeben("\n");
    }
    ausgeben("\n");
}

// sequenzielle lösung
void seq_iteration(const double *src, double *dst) {
    for (int r = 1; r < ROWS - 1; r++) {
        for (int c = 1; c < COLS - 1; c++) {
            dst[IDX(r, c)] = (src[IDX(r - 1, c)] +
                              src[IDX(r + 1, c)] +
                              src[IDX(r, c - 1)] +
                              src[IDX(r, c + 1)]) / 4.0;
        }
    }

}

// lösung mit thread
// funktion erhält den Werte bereich
void iteration_nicht_sequentiell(const double *src, double *dst, int r_start, int r_end){
    for (int r=r_start; r<r_end; r++){
        for (int c = 1; c < COLS - 1; c++) {
            dst[IDX(r, c)] = (src[IDX(r - 1, c)] +
                              src[IDX(r + 1, c)] +
                              src[IDX(r, c - 1)] +
                              src[IDX(r, c + 1)]) / 4.0;
        }
    }
}

void *worker(void *arg) {
    int id = *(int *)arg;

    int innere = ROWS - 2;
    int basis  = innere / NUM_THREADS;
    int rest   = innere % NUM_THREADS;
    int r_start = 1 + id * basis + (id < rest ? id : rest);
    int r_end   = r_start + basis + (id < rest ? 1 : 0);

    for (int k = 0; k < ITERATIONEN; k++) {
        // 1. eigenen bereich berechnen (ggf. leer)
        iteration_nicht_sequentiell(src, dst, r_start, r_end);

        // 2. erste Barriere: alle sind mit Rechnen fertig
        barrier_wait(&barrier);

        // 3. ein festgelegter Thread tauscht die Puffer
        if (id == 0) {
            double *tmp = src;
            src = dst;
            dst = tmp;
        }

        // 4. zweite Barriere: Tausch ist erledigt, nächste Iteration darf starten
        barrier_wait(&barrier);
    }
    return NULL;
}

// initialisiere die beiden puffer
void init_program(void) {
    src = malloc(ROWS * COLS * sizeof(double));
    dst = malloc(ROWS * COLS * sizeof(double));
    if (src == NULL || dst == NULL) {
        fprintf(stderr, "Speicher konnte nicht reserviert werden\n");
        exit(1);
    }
    init_grid(src);
    init_grid(dst);   // beide Puffer mit identischen Randwerten
}

// sauber beenden so dass hinterher ein sauberer neustart starten kann
void cleanup_program(void) {
    free(src);
    free(dst);
    src = NULL;
    dst = NULL;
}

// gibt 1 zurück, wenn alle Zellen innerhalb der Toleranz übereinstimmen
int vergleiche(const double *a, const double *b) {
    double max_diff = 0.0;
    for (int i = 0; i < ROWS * COLS; i++) {
        double diff = fabs(a[i] - b[i]);
        if (diff > max_diff) max_diff = diff;
    }
    ausgeben("Maximale Abweichung: %g (Toleranz %g)\n", max_diff, TOLERANZ);
    return max_diff <= TOLERANZ;
}


// führt einen Testlauf mit den angegebenen Parametern durch
void testlauf(int rows, int cols, int iterationen, int num_threads) {
    ROWS = rows;
    COLS = cols;
    ITERATIONEN = iterationen;
    NUM_THREADS = num_threads;

    pthread_t threads[NUM_THREADS];
    int ids[NUM_THREADS];

    // parallele Lösung
    init_program();
    barrier_init(&barrier, NUM_THREADS);

    double t_start = jetzt();
    for (int i = 0; i < NUM_THREADS; i++) {
        ids[i] = i;
        int rc = pthread_create(&threads[i], NULL, worker, &ids[i]);
        if (rc != 0) {
            fprintf(stderr, "pthread_create fehlgeschlagen: %s\n", strerror(rc));
            exit(1);
        }
    }
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    double t_par = jetzt() - t_start;

    // Gitter nur bei kleinen Größen ausgeben
    if (ROWS <= 8) {
        ausgeben("parallele lösung:\n");
        print_grid(src);
    }
    double *par_ergebnis = malloc(ROWS * COLS * sizeof(double));
    if (par_ergebnis == NULL) {
        fprintf(stderr, "Speicher konnte nicht reserviert werden\n");
        exit(1);
    }
    for (int i = 0; i < ROWS * COLS; i++) {
        par_ergebnis[i] = src[i];
    }
    barrier_destroy(&barrier);
    cleanup_program();

    // sequentielle lösung
    init_program();

    t_start = jetzt();
    for (int k = 0; k < ITERATIONEN; k++) {
        seq_iteration(src, dst);   // alle inneren Zeilen
        double *tmp = src;                  // Puffer tauschen
        src = dst;
        dst = tmp;
    }
    double t_seq = jetzt() - t_start;

    if (ROWS <= 8) {
        ausgeben("sequentielle lösung:\n");
        print_grid(src);
    }

    ausgeben("Gitter %dx%d, %d Threads, %d Iterationen\n", ROWS, COLS, NUM_THREADS, ITERATIONEN);
    ausgeben("sequenziell: %.4f s\n", t_seq);
    ausgeben("parallel:    %.4f s\n", t_par);
    ausgeben("Speedup:     %.4g\n", t_seq / t_par);

    if (vergleiche(par_ergebnis, src)) {
        ausgeben("Vergleich OK\n\n");
    } else {
        ausgeben("Vergleich FEHLGESCHLAGEN\n\n");
    }
    free(par_ergebnis);
    cleanup_program();
}


int main(void) {
    ausgabe = fopen("TestB.txt", "w");
    if (ausgabe == NULL){
        perror("Ergebnisdatei konnte nicht geöffnet werden");
        return 1;
    }

    // {Zeilen, Spalten, Iterationen, Threads}
    int tests[][4] = {
        {   6,    6, 100000, 10},
        { 100,  100,  10000,  1},
        { 100,  100,  10000,  4},
        { 100,  100,  10000,  8},
        {1000, 1000,    200,  1},
        {1000, 1000,    200,  4},
        {1000, 1000,    200,  8},
    };
    int anzahl_tests = sizeof(tests) / sizeof(tests[0]);

    for (int i = 0; i < anzahl_tests; i++) {
        testlauf(tests[i][0], tests[i][1], tests[i][2], tests[i][3]);
    }

    fclose(ausgabe);
    return 0;
}