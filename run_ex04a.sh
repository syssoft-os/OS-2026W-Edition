#!/usr/bin/env bash
# Aufgabe 4A & 5b: Wiederverwendbare Barriere
# Kann einzeln oder über run.sh ausgeführt werden. REPS=<n> überschreibt die Wiederholungen.

set -u
cd "$(dirname "$0")" || exit 1

REPS=${REPS:-10} # Wiederholungen pro Messung

section() { printf '\n=========== %s ===========\n' "$1"; }

make -s ex04a || exit 1

# Args: Variante Threads Runden [--uneven]
section "4A: Synchronisationsmechanismus (wiederverwendbare Barriere)"
for variant in --block --spin; do
    ./ex04a "$variant" 1 1000          -r "$REPS"  # Einzelner Teilnehmer
    ./ex04a "$variant" 4 10000         -r "$REPS"  # Viele kurze Runden
    ./ex04a "$variant" 8 1000 --uneven -r "$REPS"  # Ungleich schnelle Teilnehmer
done
