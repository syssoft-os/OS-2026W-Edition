// spinlock.h: Spinlock mit atomarem Test-and-Set (Aufgabe 5A)
#ifndef SPINLOCK_H
#define SPINLOCK_H
#include <stdatomic.h>

typedef struct { atomic_flag belegt; } spinlock_t_eigen;
#define SPINLOCK_INIT { ATOMIC_FLAG_INIT }

// Sperren: atomar "auf belegt setzen und alten Wert liefern" (Test-and-Set).
// Wenn schon belegt: immer wieder versuchen (aktives Warten / Busy Waiting).
static inline void spin_lock(spinlock_t_eigen *s) {
    while (atomic_flag_test_and_set(&s->belegt)) {
        /* aktiv warten */
    }
}

// Freigeben: Flag wieder loeschen. Standard-Speicherordnung = sequenziell konsistent,
// daher sind alle Schreibzugriffe im kritischen Abschnitt fuer den naechsten Halter sichtbar.
static inline void spin_unlock(spinlock_t_eigen *s) {
    atomic_flag_clear(&s->belegt);
}
#endif
