# Betriebssysteme WS 2026/27, Übungsblatt 1

Nebenläufigkeit mit POSIX Threads. C11, ausschließlich pthreads (Aufgabe 5 zusätzlich `<stdatomic.h>`).

## Voraussetzungen

- Linux (getestet unter Ubuntu 24.04.5 LTS in WSL2, GCC 13.3.0)
- `gcc` oder `clang`, `make`, `python3`
- optional: `valgrind` (Helgrind/DRD)
- für den Bericht: TeX Live mit `latexmk`, `pgfplots`, `siunitx`, deutschem `babel`

```bash
sudo apt install build-essential valgrind python3 latexmk \
     texlive-latex-extra texlive-science texlive-lang-german texlive-pictures
```

## Bauen

```bash
make            # Release (-O2) nach build/release/, für Messungen
make tsan       # ThreadSanitizer nach build/tsan/
make debug      # -O0 -g nach build/debug/, für gdb und Valgrind
```

## Korrektheit prüfen

```bash
make check      # kurze Läufe aller Programme mit TSan
make helgrind   # kurze Läufe unter Valgrind Helgrind
```

`a1_counter -v unsafe` ist absichtlich fehlerhaft und deshalb nicht in `make check` enthalten.
TSan meldet dort erwartungsgemäß einen Data Race:

```bash
setarch $(uname -m) -R ./build/tsan/a1_counter -t 4 -n 10000 -v unsafe

`setarch -R` schaltet die Adressraum-Randomisierung (ASLR) für den Lauf ab. Neuere Kernel
platzieren Programme sonst gelegentlich in Bereichen, die ThreadSanitizer für sich reserviert,
was zum Abbruch mit „unexpected memory mapping“ führt. `make check` verwendet das automatisch.
```

## Programme

| Programm | Aufgabe | Beispiel |
|---|---|---|
| `a1_counter` | 1 | `a1_counter -t 4 -n 1000000 -v unsafe\|mutex\|local` |
| `a2_buffer` | 2 | `a2_buffer -c 1 -p 3 -k 2 -n 10000` |
| `a3_transfers` | 3 | `a3_transfers -a 10 -t 4 -n 100000` (Deadlock-Demo: `-d`) |
| `a4_barrier` | 4 | `a4_barrier -m barrier -t 4 -r 100000 -u` / `a4_barrier -m grid -t 4 -R 512 -C 512 -i 200` |
| `a5_spin` | 5 | `a5_spin -m counter -s spin\|mutex -t 4 -n 1000000` / `a5_spin -m grid -s spin\|block -t 4 -x 200 -w 1` |

Jedes Programm prüft sein Ergebnis selbst, gibt am Ende eine Zeile `RESULT key=value ...` aus
und endet mit Code 2, wenn die Prüfung fehlschlägt.

## Messungen

```bash
make sysinfo                       # Hardware, OS, Compiler -> results/sysinfo.txt
scripts/experiments.sh all         # alle Messreihen -> results/*.csv
REPS=21 scripts/experiments.sh a5  # einzelne Aufgabe, mehr Wiederholungen
```

`scripts/bench.py` führt einen Befehl mehrfach aus und schreibt Median, Quartile, Minimum und
Maximum von Wall-Clock- und CPU-Zeit in eine CSV. Messungen nur mit dem Release-Build,
nie mit TSan oder Valgrind.

## Bericht

Der Bericht liegt als `Bericht.pdf` im Hauptordner.