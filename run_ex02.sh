#!/usr/bin/env bash
# Aufgabe 2: Beschränkter Puffer
# Kann einzeln oder über run.sh ausgeführt werden. REPS=<n> überschreibt die Wiederholungen.

set -u
cd "$(dirname "$0")" || exit 1

REPS=${REPS:-10} # Wiederholungen pro Messung

section() { printf '\n=========== %s ===========\n' "$1"; }

make -s ex02 || exit 1

# Args: Produzenten Konsumenten Kapazität #Elemente [Delay P µs, Delay K µs]
section "2: Beschränkter Puffer"
./ex02 1 1 1   2000          -r "$REPS" # Kapazität 1: 1 Prod/Kon
./ex02 4 1 1   2000          -r "$REPS" # Kapazität 1: Prod > Kons
./ex02 1 4 1   2000          -r "$REPS" # Kapazität 1: Kons > Prod
./ex02 10 10 4   2000        -r "$REPS" # Wenig Kapazität, viele Threads
./ex02 10 10 8   2000        -r "$REPS" # Viel Kapazität, viele Threads
./ex02 10 10 100 2000        -r "$REPS" # Mehr Kapazität als Threads
./ex02 3 3 2   2000  50 0    -r "$REPS" # Langsame Produzenten
./ex02 3 3 2   2000  0 50    -r "$REPS" # Langsame Konsumenten
