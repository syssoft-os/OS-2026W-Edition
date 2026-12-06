# Übungsblatt 1 - Nebenläufigkeit mit POSIX Threads

## Setup
Benötigt Linux (getestet mit Ubuntu in WSL 2), `gcc` und `make`.

```
sudo apt install build-essential
```

## Bauen
Im Projektordner:

```
make
```

Mit ThreadSanitizer bauen: `make tsan`. Gebaute Programme löschen: `make clean`.

## Tests ausführen

```
./tests.sh
```

## Messungen ausführen

```
./messungen.sh
```

## Programme einzeln starten

```
./aufgabe1/counter_unsafe <Threads> <N>
./aufgabe1/counter_mutex  <Threads> <N>
./aufgabe1/counter_local  <Threads> <N>
./aufgabe2/puffer <Kapazität> <Produzenten> <Konsumenten> <Elemente pro Produzent>
./aufgabe3/konto <Konten> <Threads> <Vorschläge pro Thread> [naiv]
./aufgabe4/barriere_test <Teilnehmer> <Runden>
./aufgabe4/gitter <Größe> <Iterationen> <Threads> [ungleich]
./aufgabe5/spin_zaehler spin|mutex <Threads> <N>
./aufgabe5/spin_barriere_test <Teilnehmer> <Runden>
./aufgabe5/gitter_spin <Größe> <Iterationen> <Threads> [ungleich]
```

Beispiel: `./aufgabe2/puffer 1 4 4 10000`

Die Deadlock-Demo (`naiv`) bleibt absichtlich hängen, daher mit Zeitlimit starten:
`timeout 5 ./aufgabe3/konto 2 4 100000 naiv`

## Projektstruktur

```
aufgabe1/ ... aufgabe5/   Code der fünf Aufgaben
common.h                  Hilfsfunktionen (Fehlerprüfung, Zeitmessung, Median)
tests.sh                  Korrektheitstests
messungen.sh              Laufzeitmessungen
info.sh                   Hardware- und Systeminfos
Makefile                  Bauen mit make
Bericht_Uebungsblatt1_Sarra.pdf   Bericht
```
