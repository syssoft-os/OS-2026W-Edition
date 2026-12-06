# Busy Waiting: Spinlock und Spin Barrier (Aufgabe 5)

Beide Mechanismen bestehen nur aus C11-Atomics in der Standardordnung `seq_cst`, ohne Mutex und ohne Bedingungsvariable. Zum Vergleich steht jeweils die blockierende Variante im selben Programm.

| Programm | Mechanismus | Umsetzung |
|---|---|---|
| `aufgabe5_zaehler.c` | Spinlock | `atomic_flag`: `atomic_flag_test_and_set` in einer Schleife, `atomic_flag_clear` zum Freigeben |
| `aufgabe5_gitter.c` | Spin Barrier | `atomic_fetch_add` auf den Ankunftszähler; die Wartenden lesen `spin_gen`, bis die Generation wechselt |

Der Zähler ist der aus Aufgabe 1, das Gitter samt Aufteilung und zwei Barrieren pro Iteration das aus Aufgabe 4. Mit `ungleich = 1` bekommt Thread 0 die Hälfte der Zeilen, die übrigen Threads warten dann an jeder Barriere auf ihn.

Gemessen werden die Wandzeit (`CLOCK_MONOTONIC`) und die CPU-Zeit aller Threads (`CLOCK_PROCESS_CPUTIME_ID`). An der CPU-Zeit sieht man, wie viel Rechenzeit das aktive Warten verbraucht.

## Dateien

- `aufgabe5_zaehler.c`, `aufgabe5_gitter.c`: Programme
- `test_a5.sh` → `test_a5.txt`: Korrektheit von Spinlock, Spin Barrier und Gitter, ThreadSanitizer
- `messen_a5.sh` → `messung_a5.txt`: Spin gegen blockierend bei 4, 16 und 32 Threads, kurze und lange Phasen, gleiche und ungleiche Last

## Bauen und starten

Alle Befehle laufen in diesem Ordner (`Aufgabe5_Busy_Waiting/`).

```bash
gcc -O2 -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler
gcc -O2 -pthread aufgabe5_gitter.c -o aufgabe5_gitter

./aufgabe5_zaehler <mutex|spin> <threads> <n>
./aufgabe5_gitter test   <blockierend|spin> <threads> <runden> <verzoegerung_us>
./aufgabe5_gitter gitter <blockierend|spin> <threads> <n> <iterationen> <ungleich 0|1>
```

```bash
./aufgabe5_zaehler spin 4 1000000
./aufgabe5_gitter gitter spin 16 1024 200 1
```

## Prüfen und messen

```bash
bash test_a5.sh
bash messen_a5.sh   # dauert einige Minuten, Spin mit 32 Threads ist sehr langsam
```

ThreadSanitizer bleibt bei allen Aufrufen aus `test_a5.sh` ohne Warnung.

## Umgebung

WSL2 mit Ubuntu 26.04, GCC 15.2.0, AMD Ryzen 7 5800X (8 Kerne, 16 logische Prozessoren)
