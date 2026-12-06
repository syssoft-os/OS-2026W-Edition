// Aufgabe 4: Wiederverwendbare Barriere
//
// Build:  g++ -std=c++20 -O2 -Wall -Wextra -pthread main.cpp a_barrier_test.cpp b_grid.cpp -o barrier
// Run:    ./barrier test <threads> <rounds>                 (Teil A: barrier tests)
//         ./barrier grid <threads> <size> <iterations>      (Teil B: grid computation)
//
// Files:
//   main.cpp            reads arguments and starts Teil A/B
//   a_barrier.hpp       Teil A: the Barrier class (also used in Teil B)
//   a_barrier_test.cpp  Teil A: tests for the barrier
//   b_grid.cpp          Teil B: parallel grid computation

#include "../common/helpers.hpp"

// Defined in a_barrier_test.cpp, b_grid.cpp.
void run_barrier_test(int num_threads, long rounds);
void run_grid(int num_threads, int size, long iterations);

int main(int argc, char** argv) {
    const char* mode = parse_choice(argc > 1 ? argv[1] : "", "mode", "test|grid");

    if (std::strcmp(mode, "test") == 0) {
        check_argc(argc, argv, 4, "test <threads> <rounds>");
        const int num_threads = parse_long(argv[2], "threads", 1);
        const long rounds     = parse_long(argv[3], "rounds", 0);
        run_barrier_test(num_threads, rounds);
    } else {
        check_argc(argc, argv, 5, "grid <threads> <size> <iterations>");
        const int num_threads = parse_long(argv[2], "threads", 1);
        const int size        = parse_long(argv[3], "size", 3);
        const long iterations = parse_long(argv[4], "iterations", 0);
        run_grid(num_threads, size, iterations);
    }
    return 0;
}
