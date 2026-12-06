#!/usr/bin/env bash
# Führt alle run_ex*.sh-Skripte aus und speichert die Ausgaben in results/<ex>.txt.
# REPS=<n> ./run.sh überschreibt die Wiederholungen pro Messung (Standard 10).

set -u
cd "$(dirname "$0")" || exit 1

# Von make erzeugte Binaries nach Ende (auch bei Abbruch/Fehler) entfernen
trap 'make -s clean' EXIT

make -s all || exit 1
mkdir -p results

status=0
for script in run_ex*.sh; do
    name=${script#run_}
    name=${name%.sh}
    out="results/$name.txt"
    printf '%-14s -> %s ... ' "$script" "$out"
    if bash "$script" > "$out" 2>&1; then
        echo "ok"
    else
        echo "FEHLER (Exit $?)"
        status=1
    fi
done

exit "$status"
