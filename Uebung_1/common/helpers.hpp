// Helper functions shared by all tasks.
#pragma once  

#include <errno.h>
#include <time.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

// ---------------------------------------------------------------------------
// Error checking

// Stop the program with an error message if a pthread call failed.
static inline void check(int return_code, const char* fn_name) {
    if (return_code != 0) {
        std::fprintf(stderr, "%s failed: %s\n", fn_name, std::strerror(return_code));
        std::exit(1);
    }
}

// ---------------------------------------------------------------------------
// Time measurement

// Wall-clock time in seconds (CLOCK_MONOTONIC)
static inline double now_seconds() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// CPU time of the whole process in seconds, all threads added up (CLOCK_PROCESS_CPUTIME_ID)
static inline double cpu_seconds() {
    timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// ---------------------------------------------------------------------------
// Command-line arguments (all exit with code 2 and a message on bad input)

// Exit unless the program got exactly expected arguments (argv[0] included).
static inline void check_argc(int argc, char** argv, int expected, const char* usage) {
    if (argc != expected) {
        std::fprintf(stderr, "usage: %s %s\n", argv[0], usage);
        std::exit(2);
    }
}

// Parse a whole number >= min.
static inline long parse_long(const char* text, const char* name, long min) {
    char* end = nullptr;
    errno = 0;
    long value = std::strtol(text, &end, 10);   // end: first character not read

    if (end == text || *end != '\0' || errno == ERANGE || value < min) {
        std::fprintf(stderr, "invalid %s '%s': must be a whole number >= %ld\n", name, text, min);
        std::exit(2);
    }
    return value;
}

// Return "text" if it is one of the options in "options" ("a|b|c").
static inline const char* parse_choice(const char* text, const char* name, const char* options) {
    const size_t len = std::strlen(text);
    const char* option = options;

    while (true) {
        const char* bar = std::strchr(option, '|');   // end of the current option
        const size_t option_len = bar ? (size_t)(bar - option) : std::strlen(option);

        if (len == option_len && std::strncmp(text, option, len) == 0) {
            return text;
        }
        if (!bar) {
            break;
        }
        option = bar + 1;
    }

    std::fprintf(stderr, "invalid %s '%s': must be one of %s\n", name, text, options);
    std::exit(2);
}

// ---------------------------------------------------------------------------
// Result output
//
// Every program prints its result as key=value lines between
//   BEGIN RESULT
//   ...
//   END RESULT
// (read by eval.py)

static inline void result_begin() { std::printf("BEGIN RESULT\n"); }
static inline void result_end()   { std::printf("END RESULT\n"); }
