#!/usr/bin/env bash
# Laufzeitvergleich der korrekten Varianten 2 (Mutex je Erhoehung) und 3 (lokal zaehlen)
set -euo pipefail

readonly INCREMENTS=1000000
readonly RUNS=11
readonly THREAD_COUNTS=(1 2 4 8 16 32)

gcc -O0 -pthread aufgabe1.c -o aufgabe1

# Gibt die Laufzeit eines einzelnen Aufrufs aus
runtime_of() {
    ./aufgabe1 "$@" | awk '/^Laufzeit:/ { print $2 }'
}

echo "Variante | Threads | Median | Min | Max"

for mode in 2 3; do
    for threads in "${THREAD_COUNTS[@]}"; do
        samples=()
        for _ in $(seq "$RUNS"); do
            t=$(runtime_of "$mode" "$threads" "$INCREMENTS")
            [[ -n $t ]] || { echo "Fehler: Keine Laufzeit gefunden." >&2; exit 1; }
            samples+=("$t")
        done

        mapfile -t sorted < <(printf '%s\n' "${samples[@]}" | sort -g)
        printf '%s | %s | %s | %s | %s\n' \
            "$mode" "$threads" "${sorted[RUNS / 2]}" "${sorted[0]}" "${sorted[-1]}"
    done
done
