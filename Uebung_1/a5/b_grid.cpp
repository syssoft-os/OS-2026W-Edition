// Aufgabe 5, Teil B: grid computation with the spin barrier
// (Teil C: compared with the blocking barrier from Aufgabe 4)

#include <pthread.h>

#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>

#include "b_spin_barrier.hpp"
#include "../a4/a_barrier.hpp"     // blocking barrier for the comparison
#include "../common/helpers.hpp"

using Grid = std::vector<std::vector<double>>;

// ---------------------------------------------------------------------------
// Global Variables

bool use_spin = true;                   // which barrier the threads use
SpinBarrier* spin_barrier = nullptr;    // Spin barrier from this task
Barrier* block_barrier = nullptr;       // Blocking barrier from task 4

int grid_size = 0;
long grid_iterations = 0;
Grid* current_buf = nullptr;
Grid* next_buf = nullptr;

// ---------------------------------------------------------------------------
// Helpers

// Wait at whichever barrier was selected (spin | block).
void barrier_wait() {
    if (use_spin) {
        spin_barrier->wait();
    } else {
        block_barrier->wait();
    }
}

// Same as in a4/b_grid.cpp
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

// Same loop as in a4/b_grid.cpp, but with barrier_wait()
void* grid_worker(void* arg) {
    GridArgs* args = static_cast<GridArgs*>(arg);
    for (long it = 0; it < grid_iterations; it++) {
        compute_rows(*current_buf, *next_buf, grid_size, args->first_row, args->last_row);
        barrier_wait();         // wait until all threads have finished their rows

        if (args->id == 0) {    // thread 0 swaps the buffers for the next iteration
            Grid* tmp = current_buf;
            current_buf = next_buf;
            next_buf = tmp;
        }

        barrier_wait();         // wait until the swap is done before proceeding
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Experiment

void run_grid(const char* variant, int num_threads, int size, long iterations, bool uneven) {
    grid_size = size;
    grid_iterations = iterations;

    // --- Pick the barrier ---
    use_spin = (std::strcmp(variant, "spin") == 0);
    if (use_spin) {
        spin_barrier = new SpinBarrier(num_threads);
    } else {
        block_barrier = new Barrier(num_threads);
    }

    // --- Sequential reference (as in a4) ---
    Grid seq_a;
    Grid seq_b;
    init_buffer(seq_a, size);
    init_buffer(seq_b, size);
    Grid* seq_current = &seq_a;
    Grid* seq_next = &seq_b;

    double start = now_seconds();
    for (long it = 0; it < iterations; it++) {
        compute_rows(*seq_current, *seq_next, size, 1, size - 1);
        Grid* tmp = seq_current;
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

    std::vector<pthread_t> threads(num_threads);
    std::vector<GridArgs> args(num_threads);
    const int inner_rows = size - 2;   // rows 1,...,size-2

    // Split the rows.
    // even:   num_threads (nearly) equal blocks (as in a4)
    // uneven: thread 0 gets half of all rows, the others share the other half
    for (int i = 0; i < num_threads; i++) {
        args[i].id = i;
        if (!uneven || num_threads == 1) {
            args[i].first_row = 1 + i * inner_rows / num_threads;
            args[i].last_row  = 1 + (i + 1) * inner_rows / num_threads;
        } else {
            const int big = inner_rows / 2;          // rows of thread 0
            const int rest = inner_rows - big;       // rows for all other threads
            const int others = num_threads - 1;
            if (i == 0) {
                args[i].first_row = 1;
                args[i].last_row  = 1 + big;
            } else {
                args[i].first_row = 1 + big + (i - 1) * rest / others;
                args[i].last_row  = 1 + big + i * rest / others;
            }
        }
    }

    start = now_seconds();
    double cpu_start = cpu_seconds();

    for (int i = 0; i < num_threads; i++) {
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

    delete spin_barrier;
    delete block_barrier;

    result_begin();
    std::printf("variant=%s\nthreads=%d\nsize=%d\niterations=%ld\nwork=%s\n", variant, num_threads, size, iterations, uneven ? "uneven" : "even");
    std::printf("max_difference=%g\nok=%d\n", diff, diff <= tolerance);
    std::printf("seq_time=%f\ntime=%f\ncpu_time=%f\nspeedup=%f\n", seq_time, par_time, cpu_time, seq_time / par_time);
    result_end();
}
