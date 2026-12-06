#!/bin/bash

# Einstellungen
N=1000000
WIEDERHOLUNGEN=11
THREADZAHLEN=(1 2 4 8 16 32)

# Programm kompilieren
gcc -O0 -pthread aufgabe1.c -o aufgabe1 || exit 1

echo "Variante | Threads | Median | Min | Max"

# Varianten 2 und 3 messen
for variante in 2 3; do

    for threads in "${THREADZAHLEN[@]}"; do

        zeiten=()

        # Mehrere Messungen durchführen
        for ((i=1; i<=WIEDERHOLUNGEN; i++)); do

            ausgabe=$(./aufgabe1 "$variante" "$threads" "$N") || exit 1

            zeit=$(echo "$ausgabe" | awk '/^Laufzeit:/ {print $2}')

            if [[ -z "$zeit" ]]; then
                echo "Fehler: Keine Laufzeit gefunden."
                exit 1
            fi

            zeiten+=("$zeit")

        done

        # Messwerte sortieren
        mapfile -t sortierte_zeiten < <(
            printf '%s\n' "${zeiten[@]}" | sort -g
        )

        # Median, Minimum und Maximum bestimmen
        median=${sortierte_zeiten[5]}
        minimum=${sortierte_zeiten[0]}
        maximum=${sortierte_zeiten[10]}

        echo "$variante | $threads | $median | $minimum | $maximum"

    done

done
