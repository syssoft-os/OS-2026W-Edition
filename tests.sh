#!/bin/bash
# Korrektheitstests aller Aufgaben. Aufruf: ./tests.sh
echo "=== Aufgabe 1: gemeinsamer Zaehler (N = 1.000.000) ==="
for T in 1 2 4 8; do
  ./aufgabe1/counter_unsafe $T 1000000
  ./aufgabe1/counter_mutex  $T 1000000
  ./aufgabe1/counter_local  $T 1000000
done
echo; echo "=== Aufgabe 2: Puffer (Kapazitaet, Produzenten, Konsumenten, Elemente) ==="
for a in "1 1 1 10000" "1 4 1 10000" "1 1 4 10000" "1 4 4 10000" "4 3 5 20000" "16 8 2 20000"; do
  ./aufgabe2/puffer $a
done
echo; echo "=== Aufgabe 3: Kontotransfers ==="
./aufgabe3/konto 10 4 100000
./aufgabe3/konto 3 8 50000
echo "--- Deadlock-Demo mit naiver Sperrreihenfolge (Abbruch nach 5 s):"
timeout 5 ./aufgabe3/konto 2 4 100000 naiv
[ $? -eq 124 ] && echo "Programm haengt -> nach 5 s abgebrochen = Deadlock"
echo; echo "=== Aufgabe 4A: Barriere (Teilnehmer, Runden) ==="
./aufgabe4/barriere_test 4 20000
./aufgabe4/barriere_test 8 5000
./aufgabe4/barriere_test 1 20000
echo; echo "=== Aufgabe 4B: Gitter (kurz) ==="
./aufgabe4/gitter 64 100 4
./aufgabe4/gitter 10 50 12
echo; echo "=== Aufgabe 5: Spinlock und Spin-Barriere ==="
./aufgabe5/spin_zaehler spin 4 1000000
./aufgabe5/spin_barriere_test 4 20000
./aufgabe5/spin_barriere_test 1 20000
./aufgabe5/gitter_spin 64 100 4
