# Aufgabe 3: Kontotransfers

Mehrere Threads führen Überweisungen zwischen zufällig gewählten, verschiedenen Konten aus. Jedes Konto hat ein ganzzahliges Guthaben und einen eigenen Mutex.

- Eine Überweisung wird nur bei ausreichender Deckung ausgeführt.
- Prüfung und beide Buchungen passieren, während beide Konten gesperrt sind.
- Jeder Thread hat einen eigenen Zufallsgenerator mit festem Seed (Threadnummer + 1).

Es gibt zwei Modi:

1. **Feste Sperrreihenfolge:** Es wird immer zuerst das Konto mit der kleineren Nummer gesperrt. Dadurch ist kein Deadlock möglich.
2. **Ungeeignete Sperrreihenfolge:** Es wird zuerst das Absenderkonto gesperrt. Dabei kann ein Deadlock entstehen und das Programm bleibt hängen.

Am Ende prüft das Programm, ob die Gesamtsumme erhalten ist und kein Guthaben negativ ist.

Alle Befehle werden im Ordner `aufgabe3/` ausgeführt.

## Kompilieren

```bash
gcc -O0 -pthread aufgabe3.c -o aufgabe3
```

## Programm starten

```bash
./aufgabe3 <modus> <threads> <konten> <ueberweisungen_pro_thread>
```

Beispiel:

```bash
./aufgabe3 1 4 4 100000
```

Deadlock zeigen (bricht nach 5 Sekunden ab):

```bash
timeout 5 ./aufgabe3 2 4 2 100000
```

## Testen

```bash
bash test_a3.sh
```

Das Skript führt Modus 1 für mehrere Kombinationen je 10-mal aus und zeigt Modus 2 mit Deadlock.

## Data Races und Deadlocks untersuchen

```bash
gcc -O1 -g -fsanitize=thread -pthread aufgabe3.c -o aufgabe3_tsan
./aufgabe3_tsan 1 4 4 10000
./aufgabe3_tsan 2 2 2 100
```

In Modus 1 meldet ThreadSanitizer nichts, in Modus 2 eine `lock-order-inversion (potential deadlock)`.

## Testumgebung

Getestet unter Ubuntu 26.04 in WSL2 mit GCC.
