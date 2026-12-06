#!/bin/bash

# Einstellungen
UEBERWEISUNGEN=100000
WIEDERHOLUNGEN=10

# Kombinationen: Threads Konten
KOMBINATIONEN=(
    "2 2"
    "4 2"
    "4 4"
    "8 16"
    "16 100"
)

# Programm kompilieren
gcc -O0 -pthread aufgabe3.c -o aufgabe3 || exit 1

# Modus 1: feste Sperrreihenfolge
echo "Threads | Konten | Invarianten erfuellt | erfolgreiche Ueberweisungen (Min - Max)"

for kombi in "${KOMBINATIONEN[@]}"; do

    korrekt=0
    erfolge=()

    for ((i=1; i<=WIEDERHOLUNGEN; i++)); do

        ausgabe=$(./aufgabe3 1 $kombi $UEBERWEISUNGEN) || exit 1

        if echo "$ausgabe" | grep -q "Invarianten erfuellt"; then
            korrekt=$((korrekt + 1))
        fi

        erfolge+=($(echo "$ausgabe" | awk '/^Erfolgreiche/ {print $3}'))

    done

    sortiert=($(printf '%s\n' "${erfolge[@]}" | sort -n))

    set -- $kombi
    echo "$1 | $2 | $korrekt/$WIEDERHOLUNGEN | ${sortiert[0]} - ${sortiert[-1]}"

done

# Modus 2: ungeeignete Sperrreihenfolge, haengt das Programm nach 5 Sekunden noch, ist es ein Deadlock
echo
echo "Modus 2 (4 Threads, 2 Konten):"

deadlocks=0
for ((i=1; i<=5; i++)); do
    timeout 5 ./aufgabe3 2 4 2 $UEBERWEISUNGEN > /dev/null
    if [[ $? -eq 124 ]]; then
        deadlocks=$((deadlocks + 1))
    fi
done

echo "Deadlocks: $deadlocks von 5 Laeufen"

# Data Races und Sperrreihenfolge mit ThreadSanitizer pruefen (eigener Build)
gcc -O1 -g -fsanitize=thread -pthread aufgabe3.c -o aufgabe3_tsan || exit 1
echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for kombi in "${KOMBINATIONEN[@]}"; do
    ausgabe=$(./aufgabe3_tsan 1 $kombi 10000 2>&1); code=$?
    warnungen=$(echo "$ausgabe" | grep -c "WARNING: ThreadSanitizer")
    echo "./aufgabe3_tsan 1 $kombi 10000 | $warnungen | $code"
done
# Modus 2: TSan soll die ungeeignete Sperrreihenfolge erkennen
meldung=$(timeout 30 ./aufgabe3_tsan 2 2 2 100 2>&1 | grep -m1 -o "lock-order-inversion")
echo "./aufgabe3_tsan 2 2 2 100 | ${meldung:-keine Meldung}"
