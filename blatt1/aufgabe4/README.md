# Aufgabe 4: Wiederverwendbare Barriere

**Teil A:** Eine selbst gebaute Barriere aus Mutex und Bedingungsvariable (kein `pthread_barrier_t`).
Ein Rundenzähler trennt aufeinanderfolgende Runden: Wartende Threads schlafen, bis sich die Runde ändert.

**Teil B:** Parallele Gitterberechnung (Mittelwert der vier Nachbarn) auf zwei Puffern.
Pro Iteration: eigenen Zeilenbereich berechnen → Barriere → Thread 0 tauscht die Puffer → Barriere.
Das Ergebnis wird mit einer sequentiellen Referenz verglichen (Toleranz 1e-9).

Alle Befehle werden im Ordner `aufgabe4/` ausgeführt.

## Kompilieren

```bash
gcc -O2 -pthread aufgabe4.c -o aufgabe4
```

## Programm starten

```bash
./aufgabe4 test <threads> <runden> <verzoegerung_us>
./aufgabe4 gitter <threads> <n> <iterationen>
```

Beispiele:

```bash
./aufgabe4 test 8 1000 20       # Thread i wartet vor jeder Runde i*20 us
./aufgabe4 gitter 8 1024 500
```

## Testen und Messen

```bash
bash test_a4.sh     # Barrierentests und Gitter gegen Referenz -> test_a4.txt
bash messen_a4.sh   # Speedup fuer n = 64, 256, 1024 und 1-32 Threads -> messung_a4.txt
```

## Data Races untersuchen

```bash
gcc -O1 -g -fsanitize=thread -pthread aufgabe4.c -o aufgabe4_tsan
./aufgabe4_tsan test 4 1000 0
./aufgabe4_tsan gitter 8 6 100
```

ThreadSanitizer meldet keine Data Races.

## Testumgebung

Getestet unter Ubuntu 26.04 in WSL2 mit GCC 15.2.0.
