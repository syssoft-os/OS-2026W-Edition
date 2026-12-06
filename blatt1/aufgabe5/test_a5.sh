#!/bin/bash

# Programme kompilieren
gcc -O2 -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler || exit 1
gcc -O2 -pthread aufgabe5_gitter.c -o aufgabe5_gitter || exit 1

# Teil A: Spinlock mit dem gemeinsamen Zaehler (n = 100000 pro Thread)
echo "Zaehler: Sperre | Threads | Ergebnis"
for sperre in mutex spin; do
    for threads in 1 4 16 32; do
        ergebnis=$(./aufgabe5_zaehler $sperre $threads 100000 | grep "korrekt\|FEHLER") || exit 1
        echo "$sperre | $threads | $ergebnis"
    done
done

# Teil B: Spin Barrier testen (Threads Runden Verzoegerung_us)
echo
echo "Spin Barrier: Threads | Runden | Verzoegerung | Ergebnis"
for kombi in "8 20000 0" "8 1000 20" "1 100000 0" "32 500 0"; do
    ergebnis=$(./aufgabe5_gitter test spin $kombi | grep "^Ergebnis") || exit 1
    set -- $kombi
    echo "$1 | $2 | $3 us | $ergebnis"
done

# Gitter mit Spin Barrier gegen die sequentielle Referenz (Threads n Iterationen ungleich)
echo
echo "Gitter mit Spin Barrier: Threads | n | Iterationen | ungleich | Ergebnis"
for kombi in "4 64 100 0" "16 10 100 0" "7 100 333 1" "16 256 50 1"; do
    ergebnis=$(./aufgabe5_gitter gitter spin $kombi | grep "^Ergebnis") || exit 1
    set -- $kombi
    echo "$1 | $2 | $3 | $4 | $ergebnis"
done

# Data Races mit ThreadSanitizer suchen (eigene Builds, nicht fuer Zeitmessungen)
gcc -O1 -g -fsanitize=thread -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler_tsan || exit 1
gcc -O1 -g -fsanitize=thread -pthread aufgabe5_gitter.c -o aufgabe5_gitter_tsan || exit 1
echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for aufruf in "mutex 4 10000" "spin 4 10000"; do
    ausgabe=$(./aufgabe5_zaehler_tsan $aufruf 2>&1); code=$?
    warnungen=$(echo "$ausgabe" | grep -c "WARNING: ThreadSanitizer")
    echo "./aufgabe5_zaehler_tsan $aufruf | $warnungen | $code"
done
for aufruf in "test spin 4 1000 0" "test spin 4 200 20" "gitter spin 4 64 100 0" "gitter spin 4 64 100 1" "gitter spin 8 6 100 0"; do
    ausgabe=$(./aufgabe5_gitter_tsan $aufruf 2>&1); code=$?
    warnungen=$(echo "$ausgabe" | grep -c "WARNING: ThreadSanitizer")
    echo "./aufgabe5_gitter_tsan $aufruf | $warnungen | $code"
done
