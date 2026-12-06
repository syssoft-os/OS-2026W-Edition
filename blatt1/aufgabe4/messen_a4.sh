#!/bin/bash

# Einstellungen
ITERATIONEN=500
WIEDERHOLUNGEN=5
GROESSEN=(64 256 1024)
THREADZAHLEN=(1 2 4 8 16 32)

# Programm kompilieren
gcc -O2 -pthread aufgabe4.c -o aufgabe4 || exit 1

echo "n | Threads | Sequentiell Median | Parallel Median | Speedup Median | Speedup Min | Speedup Max"

for n in "${GROESSEN[@]}"; do
    for threads in "${THREADZAHLEN[@]}"; do

        seq=()
        par=()
        speedup=()

        for ((i=1; i<=WIEDERHOLUNGEN; i++)); do
            ausgabe=$(./aufgabe4 gitter "$threads" "$n" "$ITERATIONEN") || exit 1
            seq+=($(echo "$ausgabe" | awk '/^Sequentiell:/ {print $2}'))
            par+=($(echo "$ausgabe" | awk '/^Parallel:/ {print $2}'))
            speedup+=($(echo "$ausgabe" | awk '/^Speedup:/ {print $2}'))
        done

        # Sortieren, Median = mittlerer Wert
        seq=($(printf '%s\n' "${seq[@]}" | sort -g))
        par=($(printf '%s\n' "${par[@]}" | sort -g))
        speedup=($(printf '%s\n' "${speedup[@]}" | sort -g))
        mitte=$((WIEDERHOLUNGEN / 2))

        echo "$n | $threads | ${seq[$mitte]} | ${par[$mitte]} | ${speedup[$mitte]} | ${speedup[0]} | ${speedup[-1]}"
    done
done
