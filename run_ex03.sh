#!/usr/bin/env bash
# Aufgabe 3: Kontotransfers
# Kann einzeln oder über run.sh ausgeführt werden. REPS=<n> überschreibt die Wiederholungen.

set -u
cd "$(dirname "$0")" || exit 1

REPS=${REPS:-10} # Wiederholungen pro Messung

section() { printf '\n=========== %s ===========\n' "$1"; }

make -s ex03 || exit 1

# Args: Threads Konten Überweisungen/Thread
section "3: Kontotransfers"
./ex03 1  10  100000 -r "$REPS"  # Ein Thread, viele Konten
./ex03 3  10  100000 -r "$REPS"  # Wenige Threads, viele Konten
./ex03 10  3  100000 -r "$REPS"  # Viele Threads, wenige Konten
./ex03 10  10 100000 -r "$REPS"  # Viele Threads, viele Konten

section "3: Deadlock-Demo"
./ex03 --deadlock -r "$REPS"
