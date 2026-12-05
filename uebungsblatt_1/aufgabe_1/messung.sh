#!/bin/bash
# Messung Aufgabe 1: je 3 Läufe pro Einstellung, Median sowie Min und Max der Zeit
N=1000000
clang -Wall -O0 aufgabe1.c -o aufgabe1 || exit 1

echo "Variante | Threads | Ergebnis | Erwartet | Median (s) | Min (s) | Max (s)"
for v in 1 2 3; do
  for t in 2 4 8; do
    for r in 1 2 3; do
      ./aufgabe1 $v $t $N | awk -F'[=, ]+' '{print $6, $2, $4}'   # zeit ergebnis erwartet
    done | sort -n | awk -v v=$v -v t=$t '
      { zeit[NR] = $1; erg[NR] = $2; erw = $3 }
      END { printf "%s | %s | %s | %s | %s | %s | %s\n", v, t, erg[2], erw, zeit[2], zeit[1], zeit[3] }'
  done
done