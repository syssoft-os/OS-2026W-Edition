#!/bin/bash
# Messung Aufgabe 4b: 3 Gittergrößen, 3 Threadzahlen, je 3 Läufe
clang -Wall -O0 aufgabe4b.c -o aufgabe4b

for n in 50 200 800; do
  for t in 2 4 8; do
    for r in 1 2 3; do
      echo -n "Gitter $n, $t Threads: "
      ./aufgabe4b $t $n 500 | grep sequenziell
    done
  done
done