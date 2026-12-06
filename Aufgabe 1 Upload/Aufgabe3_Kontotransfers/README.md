# Kontotransfers (Aufgabe 3)

Threads verschieben zufällige Beträge (1–200) zwischen zwei verschiedenen Konten. Jedes Konto (`struct account`) hat ein Guthaben, das mit 1000 startet, und einen eigenen Mutex. Ein Transfer sperrt beide Konten, prüft die Deckung und bucht nur dann. Prüfung und beide Buchungen bilden also einen geschützten Schritt.

**Invarianten:** Die Gesamtsumme bleibt gleich, und kein Konto wird negativ.

| Modus | Sperrreihenfolge | Folge |
|---|---|---|
| 1 | kleinere Kontonummer zuerst | deadlockfrei; `main` prüft zusätzlich 100-mal eine konsistente Gesamtsumme während der Laufzeit |
| 2 | erst Quelle, dann Ziel | gegenläufige Transfers können sich gegenseitig blockieren (Deadlock) |

Jeder Thread zieht seine Zufallszahlen mit `rand_r` und dem Seed `Threadindex + 1`. Die Folge der Transfervorschläge ist deshalb reproduzierbar, und nur die Erfolgsquote schwankt mit der Ausführungsreihenfolge.

## Dateien

- `aufgabe3.c`: Programm
- `test_a3.sh` → `test_a3.txt`: Modus 1 in fünf Konfigurationen je 10-mal, Deadlock-Nachweis für Modus 2, ThreadSanitizer

## Bauen und starten

Alle Befehle laufen in diesem Ordner (`Aufgabe3_Kontotransfers/`).

```bash
gcc -O0 -pthread aufgabe3.c -o aufgabe3
./aufgabe3 <modus 1|2> <threads> <konten> <transfers_pro_thread>
```

```bash
./aufgabe3 1 8 16 100000            # deadlockfrei
timeout 5 ./aufgabe3 2 4 2 100000   # hängt fest; timeout beendet nach 5 s mit Exit-Code 124
```

## Prüfen

```bash
bash test_a3.sh
```

Im TSan-Build bleibt Modus 1 ohne Warnung. Für Modus 2 meldet TSan eine `lock-order-inversion`.

## Umgebung

WSL2 mit Ubuntu 26.04, GCC 15.2.0
