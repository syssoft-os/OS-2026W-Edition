# Betriebssysteme – Übungsblatt 1

## Voraussetzungen

- `g++` mit C++17-Unterstützung
- `make`, `bash` (Linux)

## Bauen

```bash
make          # Baut alle Aufgabenteile
make tsan     # Baut ThreadSanitizer-Varianten für Korrektheitsprüfung
make clean    # Entfernt alle Binaries
```

## Ausführen

Alle Testreihen (baut automatisch, räumt danach auf):

```bash
./run.sh              # Führt alle run_ex*.sh aus, Ausgaben in results/<ex>.txt
REPS=3 ./run.sh       # Andere Anzahl Wiederholungen pro Messung (Standard 10)
./run_ex02.sh         # Einzelne Aufgabe, Ausgabe auf stdout
./runTSan.sh          # Race-Prüfung mit ThreadSanitizer
```

Pro Aufgabe gibt es ein Skript (`run_ex01.sh`, `run_ex02.sh`, `run_ex03.sh`, `run_ex04a.sh`, `run_ex04b.sh`), dessen Ausgabe `run.sh` nach `results/ex01.txt`, `results/ex02.txt`, … schreibt.

Einzelne Programme (`-r <n>` = Anzahl Wiederholungen, Standard 1):

| Programm | Aufruf | Beispiel |
|---|---|---|
| `ex01` Zähler | `--unprotected\|--mutex\|--spinlock\|--local <Threads> <N>` | `./ex01 --mutex 4 100000 -r 5` |
| `ex02` Bounded Buffer | `<Prod> <Kons> <Kapazität> <Elemente/Prod> [<Delay P µs> <Delay K µs>]` | `./ex02 3 3 2 2000 50 0` |
| `ex03` Kontotransfers | `<Threads> <Konten> <Überweisungen/Thread>` oder `--deadlock` | `./ex03 10 10 100000` |
| `ex04a` Barriere | `--block\|--spin <Teilnehmer> <Runden> [--uneven]` | `./ex04a --spin 8 1000 --uneven` |
| `ex04b` Gitter | `--block\|--spin <Zeilen> <Spalten> <Iterationen> <Threads>` | `./ex04b --block 514 514 200 8` |

Zeitmessungen nur mit dem normalen Build (`-O2`) durchführen, nicht mit den `-tsan`-Binaries.
