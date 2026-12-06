#!/usr/bin/env bash
# Modus 1: Invarianten pruefen, Modus 2: Deadlock nachweisen, danach TSan
set -uo pipefail

readonly TRANSFERS=100000
readonly RUNS=10
readonly DEADLOCK_RUNS=5
readonly HANG_LIMIT=5           # Sekunden; laeuft es laenger, gilt es als Deadlock

# Threads Konten
readonly SETUPS=(
    "2 2"
    "4 2"
    "4 4"
    "8 16"
    "16 100"
)

gcc -O0 -pthread aufgabe3.c -o aufgabe3 || exit 1

echo "Threads | Konten | Invarianten erfuellt | erfolgreiche Ueberweisungen (Min - Max)"

for setup in "${SETUPS[@]}"; do
    read -r threads accounts <<< "$setup"
    passed=0
    successes=()

    for _ in $(seq "$RUNS"); do
        out=$(./aufgabe3 1 "$threads" "$accounts" "$TRANSFERS") || exit 1
        grep -q "Invarianten erfuellt" <<< "$out" && (( ++passed ))
        successes+=("$(awk '/^Erfolgreiche/ { print $3 }' <<< "$out")")
    done

    mapfile -t sorted < <(printf '%s\n' "${successes[@]}" | sort -n)
    echo "$threads | $accounts | $passed/$RUNS | ${sorted[0]} - ${sorted[-1]}"
done

echo
echo "Modus 2 (4 Threads, 2 Konten):"

hung=0
for _ in $(seq "$DEADLOCK_RUNS"); do
    timeout "$HANG_LIMIT" ./aufgabe3 2 4 2 "$TRANSFERS" > /dev/null
    (( $? == 124 )) && (( ++hung ))
done
echo "Deadlocks: $hung von $DEADLOCK_RUNS Laeufen"

# Eigener TSan-Build: Data Races und Sperrreihenfolge
gcc -O1 -g -fsanitize=thread -pthread aufgabe3.c -o aufgabe3_tsan || exit 1

echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for setup in "${SETUPS[@]}"; do
    tsan_log=$(./aufgabe3_tsan 1 $setup 10000 2>&1)
    status=$?
    races=$(grep -c "WARNING: ThreadSanitizer" <<< "$tsan_log")
    echo "./aufgabe3_tsan 1 $setup 10000 | $races | $status"
done

# Modus 2: TSan soll die ungeeignete Sperrreihenfolge melden
finding=$(timeout 30 ./aufgabe3_tsan 2 2 2 100 2>&1 | grep -m1 -o "lock-order-inversion")
echo "./aufgabe3_tsan 2 2 2 100 | ${finding:-keine Meldung}"
