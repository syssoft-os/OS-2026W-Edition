# Übungsblatt 1 – Nebenläufigkeit mit POSIX Threads

Der Bericht liegt in **`Ausarbeitung/main.pdf`**.

## Struktur

| Datei | Programm | Inhalt |
|---|---|---|
| `Aufgabe1/main.c` | `a1` | Gemeinsamer Zähler: 1 = ungeschützt, 2 = Mutex, 3 = lokale Zähler |
| `Aufgabe2/main.c` | `a2` | Beschränkter FIFO-Puffer, mehrere Produzenten/Konsumenten |
| `Aufgabe3/main.c` | `a3` | Kontotransfers mit Mutex pro Konto, feste Sperrreihenfolge |
| `Aufgabe4/mainA.c` | `a4a` | Teil A: wiederverwendbare Barriere (Mutex + Bedingungsvariable) |
| `Aufgabe4/mainB.c` | `a4b` | Teil B: parallele Gitterberechnung mit Speedup-Messung |
| `Aufgabe5/mainA.c` | `a5a` | Teil A: Spinlock mit `atomic_flag` |
| `Aufgabe5/mainB.c` | `a5b` | Teil B: Spin Barrier in der Gitterberechnung (`spin`), Vergleich mit `block` |
| `Aufgabe5/mainC.c` | `a5c` | Teil C: Experimente Spinlock/Mutex und Spin/blockierende Barriere |
| `common/check.h` | – | Prüfung der Rückgabewerte aller pthread-Aufrufe |
| `test.sh` | – | Funktionstests aller Aufgaben |
| `tsan.sh` | – | alle Programme unter ThreadSanitizer |
| `results/` | – | Ergebnisse von Tests, TSan und Laufzeitmessungen |
| `Ausarbeitung/main.pdf` | – | Bericht |

## Bauen

Voraussetzung: C11-Compiler mit pthreads (getestet mit Apple clang 21) und `make`.

```sh
make          # optimierter Build (-O2) für Laufzeitmessungen  -> build/opt/
make tsan     # Build mit ThreadSanitizer (-O1 -g)              -> build/tsan/
make clean
```

## Ausführen

```sh
build/opt/a1  VARIANTE THREADS N                # z. B. build/opt/a1 2 8 1000000
build/opt/a2  KAPAZITAET PRODUCER CONSUMER ELEMENTE [-v]
build/opt/a3  [sicher|deadlock] [TRANSFERS_PRO_THREAD] [-q]   # deadlock: Exit 2 = Deadlock erkannt
build/opt/a4a [THREADS] [RUNDEN] [VERZOEGERUNG_US] [-q]
build/opt/a4b ROWS COLS THREADS ITERATIONEN
build/opt/a5a
build/opt/a5b ROWS COLS THREADS ITERATIONEN spin|block
build/opt/a5c counter spin|mutex THREADS ITERATIONEN equal|uneven
build/opt/a5c barrier spin|block THREADS RUNDEN ARBEIT equal|uneven
```

`a1`, `a2`, `a4a`, `a4b` und `a5b` geben eine CSV-Zeile aus; der Ergebnistest steht in der Spalte `korrekt`.

## Prüfung und Messung

```sh
./test.sh     # Funktionstests aller Aufgaben         -> results/tests.txt
./tsan.sh     # alle Programme unter ThreadSanitizer -> results/tsan/*.txt
```

Erwartetes Ergebnis: `test.sh` meldet „Alle Tests bestanden“. Der Test `a3 deadlock` endet
dabei absichtlich mit Exit-Code 2 (Deadlock erkannt). `tsan.sh` meldet nur bei
`a1_v1_ungeschuetzt` ein Data Race, da Variante 1 von Aufgabe 1 absichtlich ungeschützt ist.

Die Messergebnisse (Median, Interquartilsabstand und Min/Max aus je 10 Läufen) stehen in
`results/summary.md`, die Messumgebung in `results/umgebung.txt`. Gemessen wurde nur der
optimierte Build; ThreadSanitizer lief getrennt davon. Innerhalb der Messbereiche gibt es
keine Konsolenausgaben.

Valgrind (Helgrind/DRD) ist auf macOS/Apple Silicon nicht verfügbar; deshalb wird ThreadSanitizer verwendet.
