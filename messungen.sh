#!/bin/bash
# Laufzeitmessungen (ohne Race-Detector!). Aufruf: ./messungen.sh > messungen_ergebnis.txt
L=$(nproc)
echo "Logische Prozessoren: $L"
echo; echo "=== Aufgabe 1: Mutex vs. lokale Zaehler (N = 10.000.000, je 5 Laeufe) ==="
for T in 1 2 4 8; do
  for V in mutex local; do
    for i in 1 2 3 4 5; do ./aufgabe1/counter_$V $T 10000000; done | awk '{print $(NF-1)}' | sort -n | \
      awk -v T=$T -v V=$V '{a[n++]=$1} END {printf "%-6s %d Threads: Median %.4f s (min %.4f, max %.4f)\n", V, T, a[int(n/2)], a[0], a[n-1]}'
  done
done
echo; echo "=== Aufgabe 4B: Speedup (Gittergroessen x Threads) ==="
for S in 256 1024; do for T in 1 2 4 $L; do ./aufgabe4/gitter $S 200 $T; done; done
echo; echo "=== Aufgabe 5C-1: Spinlock vs. Mutex (Zaehler) ==="
for T in 1 2 $L $((2*L)); do ./aufgabe5/spin_zaehler mutex $T 2000000; ./aufgabe5/spin_zaehler spin $T 2000000; done
echo; echo "=== Aufgabe 5C-2: blockierende vs. Spin-Barriere ==="
for V in gleich ungleich; do
  for S in 64 1024; do
    for T in 2 $L $((L+2)); do
      ./aufgabe4/gitter $S 200 $T $V
      timeout 120 ./aufgabe5/gitter_spin $S 200 $T $V || echo "  (Spin-Variante nach 120 s abgebrochen)"
    done
  done
done
