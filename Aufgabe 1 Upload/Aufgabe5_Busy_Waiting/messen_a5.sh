#!/usr/bin/env bash
# C1: Spinlock vs. Mutex, C2: Spin Barrier vs. blockierende Barriere
# Gemessen werden Wandzeit (Median, Min, Max) und CPU-Zeit (Median).
set -euo pipefail

readonly RUNS=5
readonly MID=$(( RUNS / 2 ))
readonly THREAD_COUNTS=(4 16 32)    # unter, gleich und ueber 16 logischen Prozessoren
readonly INCREMENTS=1000000         # pro Thread, wie Aufgabe 1

gcc -O2 -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler
gcc -O2 -pthread aufgabe5_gitter.c -o aufgabe5_gitter

field() { awk -v k="$1:" '$1 == k { print $2 }' <<< "$2"; }

# Fuehrt den Aufruf RUNS-mal aus, bricht bei falschem Ergebnis ab, gibt die Statistik aus
measure() {
    local wall=() cpu=() out
    for _ in $(seq "$RUNS"); do
        out=$("$@")
        grep -q "korrekt" <<< "$out" || { echo "FEHLER bei: $*"; exit 1; }
        wall+=("$(field Laufzeit "$out")")
        cpu+=("$(field CPU-Zeit "$out")")
    done
    mapfile -t wall < <(printf '%s\n' "${wall[@]}" | sort -g)
    mapfile -t cpu < <(printf '%s\n' "${cpu[@]}" | sort -g)
    echo "${wall[MID]} | ${wall[0]} | ${wall[-1]} | ${cpu[MID]}"
}

echo "Zaehler: Sperre | Threads | Laufzeit Median | Min | Max | CPU-Zeit Median"
for lock in mutex spin; do
    for threads in "${THREAD_COUNTS[@]}"; do
        printf '%s | %s | ' "$lock" "$threads"
        measure ./aufgabe5_zaehler "$lock" "$threads" "$INCREMENTS"
    done
done

# Arbeitslast: Name n Iterationen ungleich
#   kurz = kleines Gitter, lang = grosses Gitter, ungleich = Thread 0 bekommt die Haelfte der Zeilen
readonly WORKLOADS=(
    "kurz-gleich 64 1000 0"
    "kurz-ungleich 64 1000 1"
    "lang-gleich 1024 200 0"
    "lang-ungleich 1024 200 1"
)

echo
echo "Gitter: Last | Barriere | Threads | Laufzeit Median | Min | Max | CPU-Zeit Median"
for load in "${WORKLOADS[@]}"; do
    read -r label size steps skew <<< "$load"
    for barrier in blockierend spin; do
        for threads in "${THREAD_COUNTS[@]}"; do
            printf '%s | %s | %s | ' "$label" "$barrier" "$threads"
            measure ./aufgabe5_gitter gitter "$barrier" "$threads" "$size" "$steps" "$skew"
        done
    done
done
