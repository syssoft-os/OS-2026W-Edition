#!/usr/bin/env bash
# Ringpuffer mit verschiedenen Produzenten/Konsumenten/Kapazitaeten pruefen, danach TSan
set -uo pipefail

readonly ITEMS=1000
readonly RUNS=20

# Produzenten Konsumenten Kapazitaet
readonly SETUPS=(
    "1 1 1"
    "4 1 1"
    "1 4 1"
    "4 4 1"
    "8 3 2"
    "3 8 16"
    "16 16 4"
)

gcc -O0 -pthread aufgabe2.c -o aufgabe2 || exit 1

# Ein Lauf ist korrekt, wenn alles genau einmal entnommen und das spaete Einfuegen abgelehnt wurde
run_ok() {
    local out
    out=$(./aufgabe2 "$@") || exit 1
    grep -q "genau einmal" <<< "$out" && grep -q "abgelehnt" <<< "$out"
}

echo "Produzenten | Konsumenten | Kapazitaet | korrekte Laeufe"

for setup in "${SETUPS[@]}"; do
    read -r prod cons cap <<< "$setup"
    passed=0
    for _ in $(seq "$RUNS"); do
        run_ok "$prod" "$cons" "$cap" "$ITEMS" && (( ++passed ))
    done
    echo "$prod | $cons | $cap | $passed/$RUNS"
done

# Eigener TSan-Build, nicht fuer Zeitmessungen
gcc -O1 -g -fsanitize=thread -pthread aufgabe2.c -o aufgabe2_tsan || exit 1

echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for setup in "${SETUPS[@]}"; do
    tsan_log=$(./aufgabe2_tsan $setup "$ITEMS" 2>&1)
    status=$?
    races=$(grep -c "WARNING: ThreadSanitizer" <<< "$tsan_log")
    echo "./aufgabe2_tsan $setup $ITEMS | $races | $status"
done
