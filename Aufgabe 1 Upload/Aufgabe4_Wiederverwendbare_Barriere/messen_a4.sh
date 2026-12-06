#!/usr/bin/env bash
# Speedup der parallelen Gitterberechnung gegenueber der sequentiellen Referenz
set -euo pipefail

readonly STEPS=500
readonly RUNS=5
readonly SIZES=(64 256 1024)
readonly THREAD_COUNTS=(1 2 4 8 16 32)
readonly MID=$(( RUNS / 2 ))

gcc -O2 -pthread aufgabe4.c -o aufgabe4

# Liest die Zeilen "<Schluessel>: <Wert>" aus einer Programmausgabe
field() { awk -v k="$1:" '$1 == k { print $2 }' <<< "$2"; }

# Sortiert die Argumente numerisch, eine Zeile pro Wert
sorted() { printf '%s\n' "$@" | sort -g; }

echo "n | Threads | Sequentiell Median | Parallel Median | Speedup Median | Speedup Min | Speedup Max"

for size in "${SIZES[@]}"; do
    for threads in "${THREAD_COUNTS[@]}"; do
        seq_t=() par_t=() gain=()

        for _ in $(seq "$RUNS"); do
            out=$(./aufgabe4 gitter "$threads" "$size" "$STEPS")
            seq_t+=("$(field Sequentiell "$out")")
            par_t+=("$(field Parallel "$out")")
            gain+=("$(field Speedup "$out")")
        done

        mapfile -t seq_t < <(sorted "${seq_t[@]}")
        mapfile -t par_t < <(sorted "${par_t[@]}")
        mapfile -t gain < <(sorted "${gain[@]}")

        echo "$size | $threads | ${seq_t[MID]} | ${par_t[MID]} | ${gain[MID]} | ${gain[0]} | ${gain[-1]}"
    done
done
