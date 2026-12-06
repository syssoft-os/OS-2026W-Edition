#!/bin/bash

# Programm kompilieren
gcc -O2 -pthread aufgabe4.c -o aufgabe4 || exit 1

# Teil A: Barriere testen (Threads Runden Verzoegerung_us)
echo "Barrierentests: Threads | Runden | Verzoegerung | Ergebnis"
for kombi in "8 20000 0" "8 1000 20" "1 100000 0" "32 5000 0"; do
    ergebnis=$(./aufgabe4 test $kombi | grep "^Ergebnis") || exit 1
    set -- $kombi
    echo "$1 | $2 | $3 us | $ergebnis"
done

# Teil B: Gitter gegen sequentielle Referenz pruefen (Threads n Iterationen)
# "16 10 100": nur 8 innere Zeilen, also haben 8 Threads keine Zeilen
echo
echo "Gittertests: Threads | n | Iterationen | Ergebnis"
for kombi in "1 64 100" "4 64 100" "16 10 100" "7 100 333" "32 256 50"; do
    ergebnis=$(./aufgabe4 gitter $kombi | grep "^Ergebnis") || exit 1
    set -- $kombi
    echo "$1 | $2 | $3 | $ergebnis"
done

# Data Races mit ThreadSanitizer suchen (eigener Build, nicht fuer Zeitmessungen)
gcc -O1 -g -fsanitize=thread -pthread aufgabe4.c -o aufgabe4_tsan || exit 1
echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for aufruf in "test 4 1000 0" "test 4 200 20" "test 1 1000 0" "gitter 4 64 100" "gitter 8 6 100"; do
    ausgabe=$(./aufgabe4_tsan $aufruf 2>&1); code=$?
    warnungen=$(echo "$ausgabe" | grep -c "WARNING: ThreadSanitizer")
    echo "./aufgabe4_tsan $aufruf | $warnungen | $code"
done
