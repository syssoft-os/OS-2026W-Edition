# Aufgabe 1: Gemeinsamer Zähler

Das Programm untersucht, wie mehrere Threads gleichzeitig einen gemeinsamen Zähler verändern.

Dafür gibt es drei Varianten:

1. **Ohne Schutz:** Alle Threads erhöhen den gemeinsamen Zähler direkt.
2. **Mit Mutex:** Jede Erhöhung wird durch einen Mutex geschützt.
3. **Lokale Zähler:** Jeder Thread zählt zunächst selbst. Anschließend werden die Ergebnisse zusammengeführt.

Am Ende wird das Ergebnis mit der erwarteten Anzahl verglichen:

`Anzahl Threads × N`

Alle Befehle werden im Ordner `aufgabe1/` ausgeführt.

## Kompilieren

```bash
gcc -O0 -pthread aufgabe1.c -o aufgabe1
```

## Programm starten

```bash
./aufgabe1 <variante> <threads> <n>
```

Beispiel:

```bash
./aufgabe1 2 4 1000000
```

Das startet Variante 2 mit vier Threads. Jeder Thread erhöht den Zähler eine Million Mal.

## Laufzeitvergleich

Das Skript `messen_a1.sh` vergleicht die beiden korrekten Varianten 2 und 3.

```bash
bash messen_a1.sh
```

Jede Kombination aus Variante und Threadzahl wird elfmal ausgeführt. Anschließend werden Median, schnellster und langsamster Lauf ausgegeben.

## Testen

```bash
bash test_a1.sh
```

Prüft alle drei Varianten und zählt die ThreadSanitizer-Warnungen. Das Protokoll steht in `test_a1.txt`. Variante 1 wird immer als Data Race gemeldet, auch wenn das Ergebnis zufällig stimmt (z. B. mit `-O2`).

## Data Races untersuchen

Mit ThreadSanitizer lässt sich die ungeschützte Variante auf Data Races untersuchen.

Kompilieren:

```bash
gcc -O1 -g -fsanitize=thread -pthread aufgabe1.c -o aufgabe1_tsan
```

Ausführen:

```bash
./aufgabe1_tsan 1 4 10000000
```

ThreadSanitizer sollte dabei den ungeschützten Zugriff auf den gemeinsamen Zähler melden.

## Testumgebung

Getestet unter Ubuntu 26.04 in WSL2 mit GCC.
