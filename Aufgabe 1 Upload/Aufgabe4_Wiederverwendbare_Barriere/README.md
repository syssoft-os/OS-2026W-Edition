# Wiederverwendbare Barriere (Aufgabe 4)

## Teil A: Barriere

Eigene Barriere aus einem Mutex und einer Bedingungsvariable, ohne `pthread_barrier_t`. Sie zählt die Ankünfte und führt einen Generationszähler `gen`. Der letzte Thread setzt den Ankunftszähler zurück, erhöht `gen` und weckt alle. Die übrigen warten, bis sich `gen` gegenüber ihrem Eintrittswert geändert hat. Dadurch bleiben aufeinanderfolgende Runden getrennt, auch wenn schnelle Threads schon wieder ankommen.

Der Test (`test`) lässt Thread *i* vor jeder Runde *i × Verzögerung* µs schlafen und zählt, wie oft ein Thread die Barriere verlassen hat, bevor alle angekommen waren. Erwartet wird 0.

## Teil B: Gitter

Jacobi-Iteration auf einem `n × n`-Gitter: Jede innere Zelle bekommt den Mittelwert ihrer vier Nachbarn, der obere Rand bleibt fest auf 100. Die inneren Zeilen werden blockweise verteilt. Pro Iteration läuft das so ab:

```
eigene Zeilen rechnen → Barriere → Thread 0 tauscht cur/next → Barriere
```

Threads ohne eigene Zeilen nehmen trotzdem an beiden Barrieren teil. Verglichen wird mit einer sequentiellen Referenz (Toleranz 1e-9), und der Speedup wird ausgegeben.

## Dateien

- `aufgabe4.c`: Programm, beide Teile
- `test_a4.sh` → `test_a4.txt`: Barrierentests, Gittertests, ThreadSanitizer
- `messen_a4.sh` → `messung_a4.txt`: Speedup für `n` = 64, 256, 1024 bei 1–32 Threads, je 5 Läufe

## Bauen und starten

Alle Befehle laufen in diesem Ordner (`Aufgabe4_Wiederverwendbare_Barriere/`).

```bash
gcc -O2 -pthread aufgabe4.c -o aufgabe4
./aufgabe4 test   <threads> <runden> <verzoegerung_us>
./aufgabe4 gitter <threads> <n> <iterationen>
```

```bash
./aufgabe4 test 8 1000 20
./aufgabe4 gitter 4 1024 500
```

## Prüfen und messen

```bash
bash test_a4.sh
bash messen_a4.sh
```

## Umgebung

WSL2 mit Ubuntu 26.04, GCC 15.2.0
