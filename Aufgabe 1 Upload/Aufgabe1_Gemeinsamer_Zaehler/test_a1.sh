#!/usr/bin/env bash
# Prueft alle drei Varianten: Ergebnis im normalen Build, Data Races im TSan-Build
set -uo pipefail

gcc -O0 -pthread aufgabe1.c -o aufgabe1 || exit 1
gcc -O1 -g -fsanitize=thread -pthread aufgabe1.c -o aufgabe1_tsan || exit 1

echo "Variante | Ergebnis (4 Threads, N = 1000000) | TSan-Warnungen (N = 100000) | Exit-Code"

for mode in 1 2 3; do
    verdict=$(./aufgabe1 "$mode" 4 1000000 | grep "verloren") || exit 1

    tsan_log=$(./aufgabe1_tsan "$mode" 4 100000 2>&1)
    status=$?
    races=$(grep -c "WARNING: ThreadSanitizer" <<< "$tsan_log")

    echo "$mode | $verdict | $races | $status"
done
