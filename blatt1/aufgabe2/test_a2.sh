#!/bin/bash

# Einstellungen
ELEMENTE=1000
WIEDERHOLUNGEN=20

# Kombinationen: Produzenten Konsumenten Kapazitaet
KOMBINATIONEN=(
    "1 1 1"
    "4 1 1"
    "1 4 1"
    "4 4 1"
    "8 3 2"
    "3 8 16"
    "16 16 4"
)

# Programm kompilieren
gcc -O0 -pthread aufgabe2.c -o aufgabe2 || exit 1

echo "Produzenten | Konsumenten | Kapazitaet | korrekte Laeufe"

for kombi in "${KOMBINATIONEN[@]}"; do

    korrekt=0

    for ((i=1; i<=WIEDERHOLUNGEN; i++)); do

        ausgabe=$(./aufgabe2 $kombi $ELEMENTE) || exit 1

        # Korrekt: alles genau einmal entnommen und Einfuegen nach dem Schliessen abgelehnt
        if echo "$ausgabe" | grep -q "genau einmal" && echo "$ausgabe" | grep -q "abgelehnt"; then
            korrekt=$((korrekt + 1))
        fi

    done

    set -- $kombi
    echo "$1 | $2 | $3 | $korrekt/$WIEDERHOLUNGEN"

done

# Data Races mit ThreadSanitizer suchen (eigener Build, nicht fuer Zeitmessungen)
gcc -O1 -g -fsanitize=thread -pthread aufgabe2.c -o aufgabe2_tsan || exit 1
echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for kombi in "${KOMBINATIONEN[@]}"; do
    ausgabe=$(./aufgabe2_tsan $kombi $ELEMENTE 2>&1); code=$?
    warnungen=$(echo "$ausgabe" | grep -c "WARNING: ThreadSanitizer")
    echo "./aufgabe2_tsan $kombi $ELEMENTE | $warnungen | $code"
done
