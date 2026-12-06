/*
 * common.h - Hilfsfunktionen für alle Aufgaben
 *
 * - Fehlerprüfung für pthread-Aufrufe (die Fehler als Rückgabewert liefern, nicht über errno)
 * - Zeitmessung: Wall-Clock (CLOCK_MONOTONIC) und Prozess-CPU-Zeit (CLOCK_PROCESS_CPUTIME_ID)
 * - Einheitliche Ergebniszeile, die scripts/bench.py auswertet
 */
#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---- Fehlerbehandlung ------------------------------------------------- */

/* pthread_* liefern 0 bei Erfolg, sonst einen Fehlercode. */
#define PT_CHECK(call)                                                        \
    do {                                                                      \
        int pt_rc_ = (call);                                                  \
        if (pt_rc_ != 0) {                                                    \
            fprintf(stderr, "%s:%d: %s fehlgeschlagen: %s\n", __FILE__,       \
                    __LINE__, #call, strerror(pt_rc_));                       \
            exit(EXIT_FAILURE);                                               \
        }                                                                     \
    } while (0)

/* Für Funktionen, die -1 liefern und errno setzen (z. B. clock_gettime). */
#define SYS_CHECK(call)                                                       \
    do {                                                                      \
        if ((call) == -1) {                                                   \
            perror(#call);                                                    \
            exit(EXIT_FAILURE);                                               \
        }                                                                     \
    } while (0)

void die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
void *xmalloc(size_t n);
void *xcalloc(size_t count, size_t size);

/* ---- Argumente -------------------------------------------------------- */

/* Parst eine Ganzzahl >= min, bricht sonst mit Fehlermeldung ab. */
long parse_long(const char *s, long min, const char *name);
double parse_double(const char *s, const char *name);

/* ---- Zeitmessung ------------------------------------------------------ */

typedef struct {
    struct timespec wall;
    struct timespec cpu;
} timer_snapshot;

timer_snapshot timer_now(void);
/* Differenzen in Sekunden */
double timer_wall_s(timer_snapshot start, timer_snapshot end);
double timer_cpu_s(timer_snapshot start, timer_snapshot end);

/* Simulierte Arbeit ohne Systemaufruf (für ungleich verteilte Last etc.).
 * Gibt einen Wert zurück, damit der Compiler die Schleife nicht entfernt. */
unsigned long busy_work(unsigned long iterations);

/* ---- Ausgabe ---------------------------------------------------------- */

/*
 * Ergebniszeile für scripts/bench.py, z. B.
 *   RESULT task=a1 variant=mutex threads=4 n=1000000 ok=1 wall_s=0.012 cpu_s=0.045
 * Nur nach dem Ende der Messung ausgeben, nie innerhalb des gemessenen Abschnitts.
 * Aufruf: result_begin(); result_kv_*(...); result_end();
 */
void result_begin(void);
void result_kv_str(const char *key, const char *value);
void result_kv_long(const char *key, long value);
void result_kv_double(const char *key, double value);
void result_end(void);

/* Anzahl logischer Prozessoren (sysconf) */
long logical_cpus(void);

#endif /* COMMON_H */
