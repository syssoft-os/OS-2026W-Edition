# Aufgabe 2: Beschränkter Puffer

Mehrere Produzenten legen Elemente mit eindeutiger ID in einen FIFO-Puffer, mehrere Konsumenten nehmen sie wieder heraus.

- Puffer voll: Produzenten warten
- Puffer leer: Konsumenten warten
- Sind alle Produzenten fertig, wird der Puffer geschlossen. Die Konsumenten leeren den Rest und beenden sich.
- Ein Einfügeversuch nach dem Schließen wird abgelehnt.

Am Ende prüft das Programm, dass jedes Element genau einmal entnommen wurde.

Alle Befehle werden im Ordner `aufgabe2/` ausgeführt.

## Kompilieren

```bash
gcc -O0 -pthread aufgabe2.c -o aufgabe2
```

## Programm starten

```bash
./aufgabe2 <produzenten> <konsumenten> <kapazitaet> <elemente_pro_produzent>
```

Beispiel:

```bash
./aufgabe2 4 4 1 1000
```

Das startet 4 Produzenten und 4 Konsumenten mit einem Puffer der Kapazität 1. Jeder Produzent erzeugt 1000 Elemente.

## Testen

Das Skript `test_a2.sh` führt mehrere Kombinationen (darunter Kapazität 1) je 20-mal aus und zählt die korrekten Läufe.

```bash
bash test_a2.sh
```

## Data Races untersuchen

```bash
gcc -O1 -g -fsanitize=thread -pthread aufgabe2.c -o aufgabe2_tsan
./aufgabe2_tsan 4 4 1 1000
```

ThreadSanitizer sollte keine Warnung ausgeben.

## Testumgebung

Getestet unter Ubuntu 26.04 in WSL2 mit GCC.
