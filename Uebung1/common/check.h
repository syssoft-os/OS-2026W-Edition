#ifndef CHECK_H
#define CHECK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Prüft den Rückgabewert einer pthread-Funktion.
// pthread-Funktionen liefern 0 bei Erfolg, sonst einen Fehlercode (kein errno).
// Bei einem Fehler wird das Programm mit Meldung beendet.
static inline void check(int rc, const char *what) {
    if (rc != 0) {
        fprintf(stderr, "Fehler bei %s: %s\n", what, strerror(rc));
        exit(EXIT_FAILURE);
    }
}

#endif
