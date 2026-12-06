#!/usr/bin/env bash
# Aufgabe 1 & 5a: Gemeinsamer Zähler
# Kann einzeln oder über run.sh ausgeführt werden. REPS=<n> überschreibt die Wiederholungen.

set -u
cd "$(dirname "$0")" || exit 1

REPS=${REPS:-10} # Wiederholungen pro Messung

section() { printf '\n=========== %s ===========\n' "$1"; }

make -s ex01 || exit 1

# Args: Variante Threads #Increments
section "1: Gemeinsamer Zähler"
for threads in 5 25 50; do
    for n in 100 10000 1000000; do
        for variant in --unprotected --mutex --spinlock --local; do
            ./ex01 "$variant" "$threads" "$n" -r "$REPS"
        done
    done
done
