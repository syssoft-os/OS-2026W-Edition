/*
 * grid.h - Gitterberechnung (Aufgabe 4 Teil B, wiederverwendet in Aufgabe 5 Teil B)
 *
 * Die Barriere wird über eine kleine Schnittstelle übergeben, damit derselbe
 * Code mit der blockierenden Barriere (A4) und der Spin Barrier (A5) läuft.
 * So bleiben Arbeitsaufteilung und Synchronisationspunkte identisch.
 */
#ifndef GRID_H
#define GRID_H

typedef struct {
    void *impl;                 /* barrier_t* oder spin_barrier_t* */
    void (*wait)(void *impl);
} barrier_ops;

typedef struct {
    long rows, cols;            /* inkl. Rand */
    double *buf[2];             /* zwei Puffer, row-major */
} grid_t;

#define GRID_AT(g, k, r, c) ((g)->buf[(k)][(r) * (g)->cols + (c)])

/* Legt beide Puffer an und setzt identische Randwerte. */
void grid_init(grid_t *g, long rows, long cols);
void grid_free(grid_t *g);

/* Sequenzielle Referenz. Liefert den Index des Puffers mit dem Endergebnis. */
int grid_run_sequential(grid_t *g, long iterations);

typedef struct {
    long threads;
    long iterations;
    long extra_work;            /* zusätzliche simulierte Arbeit pro Zelle (lange Phasen) */
    double imbalance;           /* 0 = gleichmäßig; >0 = Thread 0 bekommt mehr Arbeit (A5 Teil C) */
} grid_params;

/* Parallele Version. Liefert den Index des Puffers mit dem Endergebnis. */
int grid_run_parallel(grid_t *g, const grid_params *p, const barrier_ops *bar);

/* Maximale absolute Abweichung zwischen zwei Gittern (gleiche Größe). */
double grid_max_diff(const grid_t *a, int ka, const grid_t *b, int kb);

#endif
