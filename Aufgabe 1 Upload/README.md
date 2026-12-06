# Betriebssysteme - Übungsblatt 1: Nebenläufigkeit mit POSIX Threads

Der Bericht mit Begründungen und Messergebnissen ist `bericht.pdf`. Jede Aufgabe hat einen eigenen Ordner. Die README darin erklärt, wie man das Programm baut, startet, testet und misst.

| Aufgabe | Ordner | Inhalt |
|---|---|---|
| 1 | `Aufgabe1_Gemeinsamer_Zaehler/` | Gemeinsamer Zähler: ungeschützt, Mutex je Erhöhung, lokal zählen |
| 2 | `Aufgabe2_Beschraenkter_Puffer/` | Beschränkter FIFO-Puffer mit Mutex und Bedingungsvariablen |
| 3 | `Aufgabe3_Kontotransfers/` | Kontotransfers mit Mutex je Konto, deadlockfreie Sperrreihenfolge |
| 4 | `Aufgabe4_Wiederverwendbare_Barriere/` | Wiederverwendbare Barriere und parallele Gitterberechnung |
| 5 | `Aufgabe5_Busy_Waiting/` | Spinlock und Spin Barrier mit C11-Atomics, Vergleich mit blockierendem Warten |

In jedem Ordner gilt:

- `aufgabeN*.c`: Quellcode
- `test_aN.sh` erzeugt `test_aN.txt`: Korrektheitstests und ThreadSanitizer
- `messen_aN.sh` erzeugt `messung_aN.txt`: Laufzeitmessung (nur Aufgabe 1, 4 und 5)

Voraussetzung: Linux (oder WSL) mit gcc und pthreads.
