// Aufgabe 4, Teil B: Parallele Gitterberechnung

#include <pthread.h>

#include <cstdio>
#include <vector>
#include <cmath>

#include "a_barrier.hpp"
#include "../common/helpers.hpp"

// Grid = a 2D grid of doubles
using Grid = std::vector<std::vector<double>>;

// ---------------------------------------------------------------------------
// Global Variables

Barrier* grid_barrier = nullptr;
int grid_size = 0;
long grid_iterations = 0;
Grid* current_buf = nullptr;     // read from this grid
Grid* next_buf = nullptr;        // write into this grid

// ---------------------------------------------------------------------------
// Helpers

// Initialize grid at given size. Borders 1, other cells 0
void init_buffer(Grid& grid, int size) {
    // initialize borders
    grid.resize(size);
    for (int r = 0; r < size; r++) {
        grid[r].resize(size);
        for (int c = 0; c < size; c++) {
            if (r == 0 || c == 0 || r == size - 1 || c == size - 1) {
                grid[r][c] = 1;
            } else {
                grid[r][c] = 0;
            }
        }
    }
}

// Compute values from read only grid and write to write grid
void compute_rows(const Grid& from, Grid& to, int size, int first_row, int last_row) {
    for (int r = first_row; r < last_row; r++) {
        for (int c = 1; c < size - 1; c++) {
            to[r][c] = (from[r-1][c] + from[r+1][c] + from[r][c-1] + from[r][c+1]) / 4;
        }
    }
}

// Largest absolute difference between two grids
double max_difference(const Grid& a, const Grid& b, int size) {
    double max = 0;
    for (int r = 0; r < size; r++) {
        for (int c = 0; c < size; c++) {
            double diff = std::fabs(a[r][c] - b[r][c]);
            if (max < diff) {
              max = diff;
            }
        }
    }
    return max;
}

// ---------------------------------------------------------------------------
// Threads

struct GridArgs {
    int id;          // thread number
    int first_row;   // first row this thread computes
    int last_row;    // one past the last row (first_row == last_row: no rows)
};

void* grid_worker(void* arg) {
    GridArgs* args = static_cast<GridArgs*>(arg);
    for (long it = 0; it < grid_iterations; it++) {
        compute_rows(*current_buf, *next_buf, grid_size, args->first_row, args->last_row);
        grid_barrier->wait();       // wait until all threads have finished their task

        if (args->id == 0) {        // thread 0 is tasked to swap the buffers for the next iteration
            Grid* tmp = current_buf;
            current_buf = next_buf;
            next_buf = tmp;
        }

        grid_barrier->wait();       // wait until swap is done before proceeding
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Experiment

void run_grid(int num_threads, int size, long iterations) {
    grid_size = size;
    grid_iterations = iterations;

    // --- Sequential reference ---
    Grid seq_a;
    Grid seq_b;
    init_buffer(seq_a, size);
    init_buffer(seq_b, size);
    Grid* seq_current = &seq_a;
    Grid* seq_next = &seq_b;

    double start = now_seconds();
    for (long it = 0; it < iterations; it++) {
        compute_rows(*seq_current, *seq_next, size, 1, size - 1);  // all inner rows
        Grid* tmp = seq_current;                                   // swap roles
        seq_current = seq_next;
        seq_next = tmp;
    }
    double seq_time = now_seconds() - start;

    // --- Parallel ---
    Grid buf_a;
    Grid buf_b;
    init_buffer(buf_a, size);
    init_buffer(buf_b, size);
    current_buf = &buf_a;
    next_buf = &buf_b;

    grid_barrier = new Barrier(num_threads);

    std::vector<pthread_t> threads(num_threads);
    std::vector<GridArgs> args(num_threads);
    const int inner_rows = size - 2;   // rows 1,...,size-2

    start = now_seconds();
    double cpu_start = cpu_seconds();
    for (int i = 0; i < num_threads; i++) {
        // split inner rows into num_threads (nearly) equal blocks
        args[i].id = i;
        args[i].first_row = 1 + i * inner_rows / num_threads;
        args[i].last_row  = 1 + (i + 1) * inner_rows / num_threads;
        check(pthread_create(&threads[i], nullptr, grid_worker, &args[i]), "pthread_create");
    }
    for (int i = 0; i < num_threads; i++) {
        check(pthread_join(threads[i], nullptr), "pthread_join");
    }
    double par_time = now_seconds() - start;
    double cpu_time = cpu_seconds() - cpu_start;

    // --- Compare and print ---
    const double tolerance = 1e-9;
    double diff = max_difference(*seq_current, *current_buf, size);

    delete grid_barrier;

    result_begin();
    std::printf("threads=%d\nsize=%d\niterations=%ld\n", num_threads, size, iterations);
    std::printf("max_difference=%g\nok=%d\n", diff, diff <= tolerance);
    std::printf("seq_time=%f\ntime=%f\ncpu_time=%f\nspeedup=%f\n", seq_time, par_time, cpu_time, seq_time / par_time);
    result_end();
}
