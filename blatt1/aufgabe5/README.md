# Aufgabe 5: Spinlock und Spin Barrier

Beide Mechanismen sind nur mit C11-Atomics gebaut (keine Mutexe, keine Bedingungsvariablen).

**Teil A – `aufgabe5_zaehler.c`:** Gemeinsamer Zähler aus Aufgabe 1, wahlweise mit Mutex oder Spinlock
(`atomic_flag_test_and_set` / `atomic_flag_clear`).

**Teil B – `aufgabe5_gitter.c`:** Gitterberechnung aus Aufgabe 4, wahlweise mit der blockierenden
Barriere oder der Spin Barrier (`atomic_fetch_add` und aktives Warten auf den Rundenzähler).
Mit `ungleich = 1` bekommt Thread 0 die Hälfte aller Zeilen.

Beide Programme messen verstrichene Zeit (`CLOCK_MONOTONIC`) und CPU-Zeit (`CLOCK_PROCESS_CPUTIME_ID`).

Alle Befehle werden im Ordner `aufgabe5/` ausgeführt.

## Kompilieren

```bash
gcc -O2 -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler
gcc -O2 -pthread aufgabe5_gitter.c -o aufgabe5_gitter
```

## Programm starten

```bash
./aufgabe5_zaehler <mutex|spin> <threads> <n>
./aufgabe5_gitter test <blockierend|spin> <threads> <runden> <verzoegerung_us>
./aufgabe5_gitter gitter <blockierend|spin> <threads> <n> <iterationen> <ungleich 0|1>
```

Beispiele:

```bash
./aufgabe5_zaehler spin 4 1000000
./aufgabe5_gitter gitter spin 16 1024 200 1
```

## Testen und Messen

```bash
bash test_a5.sh     # Zaehler, Spin Barrier und Gitter pruefen -> test_a5.txt
bash messen_a5.sh   # Spin gegen blockierend, 4/16/32 Threads -> messung_a5.txt
```

## Data Races untersuchen

```bash
gcc -O1 -g -fsanitize=thread -pthread aufgabe5_zaehler.c -o zaehler_tsan
gcc -O1 -g -fsanitize=thread -pthread aufgabe5_gitter.c -o gitter_tsan
./zaehler_tsan spin 4 10000
./gitter_tsan test spin 4 1000 0
./gitter_tsan gitter spin 4 64 100 1
```

ThreadSanitizer meldet keine Data Races.

## Testumgebung

Getestet unter Ubuntu 26.04 in WSL2 mit GCC 15.2.0 auf einem AMD Ryzen 7 5800X
(8 physische Kerne, 16 logische Prozessoren).
