#!/bin/bash
# Messung Aufgabe 5C je 3 Läufe
clang -Wall -O0 aufgabe5a.c -o aufgabe5a
clang -Wall -O0 aufgabe5b.c -o aufgabe5b

echo "Messung 1: Mutex (1) gegen Spinlock (2), N = 1000000"
for t in 4 8 16; do
  for v in 1 2; do
    for r in 1 2 3; do
      echo -n "Variante $v, $t Threads: "
      ./aufgabe5a $v $t 1000000
    done
  done
done

echo "Messung 2: blockierende Barriere (1) gegen Spin Barrier (2)"
for u in 0 1; do
  for g in "100 500" "800 100"; do
    for t in 4 8 16; do
      for v in 1 2; do
        for r in 1 2 3; do
          echo -n "ungleich $u, Gitter+Iterationen $g, $t Threads, Variante $v: "
          ./aufgabe5b $v $t $g $u | grep -E "sequenziell|Toleranz" | tr '\n' ' '
          echo
        done
      done
    done
  done
done