# Betriebssysteme WS 2026/27 · Übungsblatt 1

Lösungen zum Übungsblatt 1, *Nebenläufigkeit mit POSIX Threads*
(Aufgabenstellung: [OS-2026W-Uebungsblatt-1.pdf](../OS-2026W-Uebungsblatt-1.pdf)).

Alle Programme sind in C++20 geschrieben und verwenden zur Nebenläufigkeit ausschließlich POSIX Threads.
(`pthread_create`, `pthread_join`, `pthread_mutex_*`, `pthread_cond_*`)

## Projektstruktur

| Verzeichnis | Aufgabe                                      | Programm    |
|-------------|----------------------------------------------|-------------|
| `a1/`       | Aufgabe 1 · Gemeinsamer Zähler               | `counter`   |
| `a2/`       | Aufgabe 2 · Beschränkter Puffer              | `buffer`    |
| `a3/`       | Aufgabe 3 · Kontotransfers                   | `transfers` |
| `a4/`       | Aufgabe 4 · Wiederverwendbare Barriere       | `barrier`   |
| `a5/`       | Aufgabe 5 · Spinlock und Spin Barrier        | `spin`      |
| `common/`   | Geteilte Hilfsfunktionen (`helpers.hpp`)     | –           |
| `data/`     | Messergebnisse (CSV)                         | –           |
| `eval.py`   | Evaluationsskript                            | –           |
| `out/`      | Kompilierte Programme                        | –           |

## Voraussetzungen

- Linux (oder ein anderes POSIX-System)
- `g++` mit C++20-Unterstützung

## Build-Anweisungen

Die Befehle im Hauptverzeichnis des Projekts ausführen. Programme werden in `out/` gespeichert.

```bash
mkdir -p out
g++ -std=c++20 -O0 -Wall -Wextra -pthread a1/counter.cpp   -o out/counter
g++ -std=c++20 -O2 -Wall -Wextra -pthread a2/buffer.cpp    -o out/buffer
g++ -std=c++20 -O2 -Wall -Wextra -pthread a3/transfers.cpp -o out/transfers
g++ -std=c++20 -O2 -Wall -Wextra -pthread a4/main.cpp a4/a_barrier_test.cpp a4/b_grid.cpp -o out/barrier
g++ -std=c++20 -O2 -Wall -Wextra -pthread a5/main.cpp a5/a_counter.cpp a5/b_grid.cpp -o out/spin
```
Aufgabe 1 wird mit `-O0` gebaut (auch im Messskript `eval.py`). Grund dafür ist eine Compileroptimierung mit `-O2`, welche in der Aufgabe die ungeschützte Schleife zusammenfasst, sodass
der Data Race in der Variante `race` nicht mehr sichtbar ist.

## Ausführen

| Programm     | Verwendung                                                         | Beispiel                         |
|-------------|---------------------------------------------------------------|---------------------------------|
| `counter`   | `./out/counter <race\|mutex\|local> <threads> <n>`            | `./out/counter mutex 4 1000000` |
| `buffer`    | `./out/buffer <capacity> <producers> <consumers> <items_per_producer>` | `./out/buffer 1 4 2 10000` |
| `transfers` | `./out/transfers <accounts> <threads> <transfers_per_thread>` | `./out/transfers 10 4 1000000`  |
| `barrier`   | `./out/barrier test <threads> <rounds>`                       | `./out/barrier test 4 100000`   |
|             | `./out/barrier grid <threads> <size> <iterations>`            | `./out/barrier grid 4 1000 500` |
| `spin`      | `./out/spin counter <spin\|mutex> <threads> <n>`              | `./out/spin counter spin 4 1000000` |
|             | `./out/spin grid <spin\|block> <threads> <size> <iterations> <even\|uneven>` | `./out/spin grid spin 4 200 2000 even` |

Jedes Programm gibt sein Ergebnis als `key=value`-Zeilen zwischen `BEGIN RESULT` und `END RESULT` aus.
Beispiel: 

```
BEGIN RESULT
variant=mutex
threads=4
n=1000000
counter=4000000
expected=4000000
ok=1
time=0.312
cpu_time=1.124
END RESULT
```

Unzulässige Argumente werden mit einer Meldung und Exit-Code 2 verworfen.

## Messungen
Die Messungen werden mit einem separaten Python-Skript durchgeführt und ausgewertet

```bash
python3 eval.py                        # alle Experimente, jeweils 5 Durchläufe
python3 eval.py --runs 10 --only a1_counter,a5_grid
```

Das Skript baut alle Programme nach `out/`, führt jede Parameterkombination
mehrfach aus und schreibt Ergebnisse nach `data/`:

| Datei                   | Inhalt                                                |
|-------------------------|-------------------------------------------------------|
| `<group>_raw.csv`       | eine Zeile pro Durchlauf                              |
| `<group>_summary.csv`   | pro Parameterkombination: Durchläufe korrekt?, Fehlschläge, Zeit (median, min, max). Aufgabenabhängig: CPU-Zeit (median), Speedup, Zählerstand |
| `environment.txt`       | CPU, OS, Compiler, Flags, Anzahl Durchläufe           |

Gruppen: `a1_counter`, `a2_buffer`, `a3_transfers`, `a4_barrier_test`, `a4_grid`, `a5_counter`, `a5_grid`.

## Data Race Prüfung

```bash
python3 eval.py --tsan
```
Baut alle Programme mit ThreadSanitizer (`-fsanitize=thread -g`) nach `out/tsan/`, führt jede Variante einmal mit kleinen Parametern aus und schreibt nach `data/tsan.csv`.
Nur die `race` Variante aus Aufgabe 1 enthält erwartungsgemäß ein Data Race.