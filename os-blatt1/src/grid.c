#define _POSIX_C_SOURCE 200809L
#include "grid.h"
#include "common/common.h"

#include <math.h>
#include <pthread.h>

void grid_init(grid_t *g, long rows, long cols)
{
    if (rows < 3 || cols < 3)
        die("Gitter muss mindestens 3x3 sein");
    g->rows = rows;
    g->cols = cols;
    for (int k = 0; k < 2; k++)
        g->buf[k] = xcalloc((size_t)(rows * cols), sizeof(double));

    /* Beispiel-Randwerte (frei wählbar, aber in beiden Puffern identisch):
     * oberer Rand 100, übrige Ränder 0. */
    for (int k = 0; k < 2; k++)
        for (long c = 0; c < cols; c++)
            GRID_AT(g, k, 0, c) = 100.0;
}

void grid_free(grid_t *g)
{
    free(g->buf[0]);
    free(g->buf[1]);
}

int grid_run_sequential(grid_t *g, long iterations)
{
    int src = 0;
    for(long it = 0; it < iterations; it++){
        int dst = 1 - src;
        for(long r = 1; r<g->rows - 1 ;r++){
            for(long c = 1; c < g->cols - 1; c++){
                GRID_AT(g, dst, r, c) = (GRID_AT(g, src, r-1, c)
                                        +GRID_AT(g, src, r+1, c)
                                        +GRID_AT(g, src, r, c-1)
                                        +GRID_AT(g, src, r, c+1)) / 4.0;
            }

        }
        src = dst;
    }
    return src;
}

/* ---- Parallel --------------------------------------------------------- */

typedef struct {
    long id;
    grid_t *g;
    const grid_params *p;
    const barrier_ops *bar;
    long row_begin;
    long row_end;
    int *cur;
} grid_worker_arg;

static void *grid_worker(void *arg)
{
    grid_worker_arg *a = arg;
    grid_t *g = a->g;
    for (long it = 0; it < a->p->iterations; it++) {
        int src = *a->cur;               
        int dst = 1 - src;

        
        for (long r = a->row_begin; r < a->row_end; r++) {
            for (long c = 1; c < g->cols - 1; c++) {
                GRID_AT(g, dst, r, c) = (GRID_AT(g, src, r-1, c)
                                        +GRID_AT(g, src, r+1, c)
                                        +GRID_AT(g, src, r, c-1)
                                        +GRID_AT(g, src, r, c+1)) / 4.0;
                if (a->p->extra_work > 0)
                    busy_work((unsigned long)a->p->extra_work);
            }
        }

        a->bar->wait(a->bar->impl);      /* (2) erste Barriere */

        if(a->id == 0)
            *a->cur = dst;

        a->bar->wait(a->bar->impl);      /* (4) zweite Barriere */
    }
    return NULL;
}

int grid_run_parallel(grid_t *g, const grid_params *p, const barrier_ops *bar)
{
    pthread_t *tid = xmalloc((size_t)p->threads * sizeof *tid);
    grid_worker_arg *args = xcalloc((size_t)p->threads, sizeof *args);

    int cur = 0;
    long inner = g->rows-2;
        
    long others = p->threads - 1;
    long first = (long)((double)inner * (1.0 + p->imbalance)
                        / ((double)p->threads + p->imbalance));
    if (others == 0 || first > inner)
        first = inner;
    long rest  = inner - first;
    long base  = others > 0 ? rest / others : 0;
    long extra = others > 0 ? rest % others : 0;
    long start = 1;   
    for (long i = 0; i < p->threads; i++) {
        long count = (i == 0) ? first
                              : base + ((i - 1) < extra ? 1 : 0);
        args[i] = (grid_worker_arg){ .id = i, .g = g, .p = p, .bar = bar, .row_begin = start, .row_end = start + count, .cur = &cur };
        start += count;
        PT_CHECK(pthread_create(&tid[i], NULL, grid_worker, &args[i]));
    }
    for (long i = 0; i < p->threads; i++)
        PT_CHECK(pthread_join(tid[i], NULL));

    free(tid);
    free(args);
    return cur;
}

double grid_max_diff(const grid_t *a, int ka, const grid_t *b, int kb)
{
    double m = 0.0;
    for (long i = 0; i < a->rows * a->cols; i++) {
        double d = fabs(a->buf[ka][i] - b->buf[kb][i]);
        if (d > m) m = d;
    }
    return m;
}
