# Gemeinsamer Zähler (Aufgabe 1)

Mehrere Threads erhöhen einen globalen Zähler jeweils `n`-mal. Danach vergleicht `main` den Endstand mit `threads × n`.

| Variante | Schutz | Erwartung |
|---|---|---|
| 1 | keiner | Data Race, Erhöhungen gehen verloren (wird immer als fehlerhaft gemeldet) |
| 2 | Mutex um jedes `++` | korrekt, aber viel Sperrverkehr |
| 3 | lokal zählen, einmal unter Mutex addieren | korrekt, kaum Synchronisation |

## Dateien

- `aufgabe1.c`: Programm
- `test_a1.sh` → `test_a1.txt`: Korrektheit aller Varianten und ThreadSanitizer
- `messen_a1.sh` → `messung_a1.txt`: Laufzeit von Variante 2 und 3

## Bauen und starten

Alle Befehle laufen in diesem Ordner (`Aufgabe1_Gemeinsamer_Zaehler/`).

```bash
gcc -O0 -pthread aufgabe1.c -o aufgabe1
./aufgabe1 <variante 1|2|3> <threads> <n>
```

`./aufgabe1 3 8 1000000` startet zum Beispiel 8 Threads mit lokalen Zählern und je einer Million Erhöhungen. Ausgegeben werden erwarteter Wert, Ergebnis, Bewertung und Laufzeit.

Bewusst `-O0`: Mit `-O2` fasst der Compiler die Zählschleife zu einer Addition zusammen, dann gibt es nichts Sinnvolles mehr zu messen.

## Prüfen und messen

```bash
bash test_a1.sh     # 4 Threads, alle drei Varianten, plus TSan-Build
bash messen_a1.sh   # Varianten 2 und 3, 1 bis 32 Threads, je 11 Läufe (Median, Min, Max)
```

Variante 1 von Hand mit ThreadSanitizer:

```bash
gcc -O1 -g -fsanitize=thread -pthread aufgabe1.c -o aufgabe1_tsan
./aufgabe1_tsan 1 4 10000000
```

TSan meldet den unsynchronisierten Zugriff auf `shared_count`. Variante 2 und 3 bleiben ohne Meldung.

## Umgebung

WSL2 mit Ubuntu 26.04, GCC 15.2.0
