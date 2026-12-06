#!/bin/bash

# Normales Programm (wie bei der Messung) und eigener Build mit ThreadSanitizer
gcc -O0 -pthread aufgabe1.c -o aufgabe1 || exit 1
gcc -O1 -g -fsanitize=thread -pthread aufgabe1.c -o aufgabe1_tsan || exit 1

echo "Variante | Ergebnis (4 Threads, N = 1000000) | TSan-Warnungen (N = 100000) | Exit-Code"
for variante in 1 2 3; do
    ergebnis=$(./aufgabe1 $variante 4 1000000 | grep "verloren") || exit 1
    ausgabe=$(./aufgabe1_tsan $variante 4 100000 2>&1); code=$?
    warnungen=$(echo "$ausgabe" | grep -c "WARNING: ThreadSanitizer")
    echo "$variante | $ergebnis | $warnungen | $code"
done
