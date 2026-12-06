#!/bin/bash

# Einstellungen
WIEDERHOLUNGEN=5
THREADZAHLEN=(4 16 32)      # unter, auf Hoehe und ueber den 16 logischen Prozessoren
N=1000000                   # Erhoehungen pro Thread, wie in Aufgabe 1
mitte=$((WIEDERHOLUNGEN / 2))

# Programme kompilieren
gcc -O2 -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler || exit 1
gcc -O2 -pthread aufgabe5_gitter.c -o aufgabe5_gitter || exit 1

# Fuehrt den uebergebenen Aufruf mehrmals aus, prueft das Ergebnis und gibt
# Laufzeit (Median, Min, Max) und CPU-Zeit (Median) aus
messen() {
    laufzeiten=()
    cpuzeiten=()
    for ((i=1; i<=WIEDERHOLUNGEN; i++)); do
        ausgabe=$("$@") || exit 1
        if ! echo "$ausgabe" | grep -q "korrekt"; then
            echo "FEHLER bei: $*"
            exit 1
        fi
        laufzeiten+=($(echo "$ausgabe" | awk '/^Laufzeit:/ {print $2}'))
        cpuzeiten+=($(echo "$ausgabe" | awk '/^CPU-Zeit:/ {print $2}'))
    done
    laufzeiten=($(printf '%s\n' "${laufzeiten[@]}" | sort -g))
    cpuzeiten=($(printf '%s\n' "${cpuzeiten[@]}" | sort -g))
    echo "${laufzeiten[$mitte]} | ${laufzeiten[0]} | ${laufzeiten[-1]} | ${cpuzeiten[$mitte]}"
}

# Teil C1: Spinlock gegen Mutex
echo "Zaehler: Sperre | Threads | Laufzeit Median | Min | Max | CPU-Zeit Median"
for sperre in mutex spin; do
    for threads in "${THREADZAHLEN[@]}"; do
        echo -n "$sperre | $threads | "
        messen ./aufgabe5_zaehler $sperre $threads $N
    done
done

# Teil C2: Spin Barrier gegen blockierende Barriere
# Arbeitslast: "n Iterationen ungleich"
#   kurz = kleines Gitter (kurze Rechenphase), lang = grosses Gitter
#   ungleich = Thread 0 bekommt die Haelfte aller Zeilen
echo
echo "Gitter: Last | Barriere | Threads | Laufzeit Median | Min | Max | CPU-Zeit Median"
for last in "kurz-gleich 64 1000 0" "kurz-ungleich 64 1000 1" "lang-gleich 1024 200 0" "lang-ungleich 1024 200 1"; do
    set -- $last
    name=$1; n=$2; iterationen=$3; ungleich=$4
    for barriere in blockierend spin; do
        for threads in "${THREADZAHLEN[@]}"; do
            echo -n "$name | $barriere | $threads | "
            messen ./aufgabe5_gitter gitter $barriere $threads $n $iterationen $ungleich
        done
    done
done
