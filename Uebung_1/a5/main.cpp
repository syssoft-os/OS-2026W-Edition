// Aufgabe 5: Busy Waiting – Spinlock und Spin Barrier
//
// Build:  g++ -std=c++20 -O2 -Wall -Wextra -pthread main.cpp a_counter.cpp b_grid.cpp -o spin
// Run:    ./spin counter <spin|mutex> <threads> <n>                             (Teil A + C)
//         ./spin grid <spin|block> <threads> <size> <iterations> <even|uneven>  (Teil B + C)
//
// Files:
//   main.cpp            reads arguments, starts the counter or the grid
//   a_spinlock.hpp      Teil A: spinlock class
//   a_counter.cpp       Teil A: shared counter, protected by spinlock or mutex
//   b_spin_barrier.hpp  Teil B: the SpinBarrier class
//   b_grid.cpp          Teil B: grid computation with spin or blocking barrier
//
// Teil C (comparison) uses both programs.
// Wall-clock time (CLOCK_MONOTONIC) and CPU time of the whole process (CLOCK_PROCESS_CPUTIME_ID).


#include "../common/helpers.hpp"

// Defined in a_counter.cpp, b_grid.cpp.
void run_counter(const char* variant, int num_threads, long n);
void run_grid(const char* variant, int num_threads, int size, long iterations, bool uneven);

int main(int argc, char** argv) {
    const char* mode = parse_choice(argc > 1 ? argv[1] : "", "mode", "counter|grid");

    if (std::strcmp(mode, "counter") == 0) {
        check_argc(argc, argv, 5, "counter <spin|mutex> <threads> <n>");
        const char* variant   = parse_choice(argv[2], "variant", "spin|mutex");
        const int num_threads = parse_long(argv[3], "threads", 1);
        const long n          = parse_long(argv[4], "n", 0);
        run_counter(variant, num_threads, n);
    } else {
        check_argc(argc, argv, 7, "grid <spin|block> <threads> <size> <iterations> <even|uneven>");
        const char* variant   = parse_choice(argv[2], "variant", "spin|block");
        const int num_threads = parse_long(argv[3], "threads", 1);
        const int size        = parse_long(argv[4], "size", 3);
        const long iterations = parse_long(argv[5], "iterations", 0);
        const char* work      = parse_choice(argv[6], "work", "even|uneven");
        run_grid(variant, num_threads, size, iterations, std::strcmp(work, "uneven") == 0);
    }
    return 0;
}
