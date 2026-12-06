#!/usr/bin/env bash
# Messreihen für den Bericht. Vorher: make release && make sysinfo
#
#   scripts/experiments.sh a1     # nur Aufgabe 1
#   scripts/experiments.sh all
#
# Ergebnisse landen in results/*.csv (eine Datei pro Variante/Konfiguration) und werden im Bericht per pgfplots eingelesen.
# Parameter (Threadzahlen, Größen, Wiederholungen) an deine Maschine anpassen.
set -euo pipefail
cd "$(dirname "$0")/.."

BIN=build/release
REPS=${REPS:-11}
CPUS=$(nproc)
BENCH="python3 scripts/bench.py -r $REPS"

# Threadzahlen unterhalb, auf Höhe und oberhalb der logischen Prozessorzahl
THREADS="1 2 $((CPUS / 2)) $CPUS $((CPUS * 2))"
THREADS=$(echo $THREADS | tr ' ' '\n' | awk '$1>0' | sort -n | uniq | tr '\n' ' ')

a1() {
    for v in mutex local; do
        rm -f results/a1_$v.csv
        for t in $THREADS; do
            $BENCH -o results/a1_$v.csv -- $BIN/a1_counter -t "$t" -n 1000000 -v "$v"
        done
    done
}

a4() {
    for size in 128 512 2048; do
        rm -f results/a4_$size.csv
        for t in $THREADS; do
            $BENCH -o results/a4_$size.csv -- $BIN/a4_barrier -m grid -t "$t" -R "$size" -C "$size" -i 100
        done
    done
}

a5() {
    for s in spin mutex; do
        rm -f results/a5_counter_$s.csv
        for t in $THREADS; do
            $BENCH -o results/a5_counter_$s.csv -- $BIN/a5_spin -m counter -s "$s" -t "$t" -n 100000
        done
    done
    # kurze/lange Phasen (-x) und gleich/ungleich verteilte Arbeit (-w)
    for s in spin block; do
        for x in 0 200; do
            for w in 0 1; do
                out=results/a5_grid_${s}_x${x}_w${w}.csv
                rm -f "$out"
                for t in $THREADS; do
                    $BENCH -o "$out" -- \
                        $BIN/a5_spin -m grid -s "$s" -t "$t" -R 256 -C 256 -i 100 -x "$x" -w "$w"
                done
            done
        done
    done
}

case "${1:-all}" in
    a1) a1 ;; a4) a4 ;; a5) a5 ;;
    all) a1; a4; a5 ;;
    *) echo "Aufruf: $0 [a1|a4|a5|all]"; exit 1 ;;
esac
