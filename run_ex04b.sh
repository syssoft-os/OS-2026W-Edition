#!/usr/bin/env bash
# Aufgabe 4B & 5b: Parallele Gitterberechnung
# Kann einzeln oder über run.sh ausgeführt werden. REPS=<n> überschreibt die Wiederholungen.

set -u
cd "$(dirname "$0")" || exit 1

REPS=${REPS:-10} # Wiederholungen pro Messung

section() { printf '\n=========== %s ===========\n' "$1"; }

make -s ex04b || exit 1

# Args: Variante Zeilen Spalten Iterationen Threads
section "4B: Parallele Gitterberechnung"
for size in 130 514 1026; do
    for threads in 1 2 4 8 16; do
        for variant in --block --spin; do
            ./ex04b "$variant" "$size" "$size" 200 "$threads" -r "$REPS"
        done
    done
done
