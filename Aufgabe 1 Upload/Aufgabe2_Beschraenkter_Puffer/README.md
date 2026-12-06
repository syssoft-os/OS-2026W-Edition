# Beschränkter Puffer (Aufgabe 2)

Ein Ringpuffer fester Kapazität verbindet beliebig viele Produzenten mit beliebig vielen Konsumenten. Geschützt wird er durch einen Mutex und die zwei Bedingungsvariablen `has_space` und `has_items`.

Ablauf:

1. Produzenten legen fortlaufend nummerierte Elemente ab und warten, solange der Puffer voll ist.
2. Konsumenten entnehmen das älteste Element und warten, solange er leer ist.
3. Sobald alle Produzenten beendet sind, schließt `main` den Puffer und weckt alle Wartenden per Broadcast.
4. Konsumenten leeren den Rest und beenden sich, sobald der Puffer leer **und** geschlossen ist.
5. Ein Einfügen nach dem Schließen (`ring_put`) liefert `false` und wird abgelehnt.

Zum Schluss wird geprüft, ob jede ID genau einmal und in FIFO-Reihenfolge entnommen wurde.

## Dateien

- `aufgabe2.c`: Programm
- `test_a2.sh` → `test_a2.txt`: sieben Konfigurationen je 20-mal, danach ThreadSanitizer

## Bauen und starten

Alle Befehle laufen in diesem Ordner (`Aufgabe2_Beschraenkter_Puffer/`).

```bash
gcc -O0 -pthread aufgabe2.c -o aufgabe2
./aufgabe2 <produzenten> <konsumenten> <kapazitaet> <elemente_pro_produzent>
```

Ein harter Fall ist `./aufgabe2 4 4 1 1000`: Bei Kapazität 1 wechseln Produzenten und Konsumenten nach jedem einzelnen Element.

## Prüfen

```bash
bash test_a2.sh
```

Ein Lauf zählt als korrekt, wenn er „genau einmal“ meldet **und** das späte Einfügen abgelehnt wurde. Der TSan-Build (`-O1 -g -fsanitize=thread`) wird vom Skript selbst gebaut und darf keine Warnung ausgeben.

## Umgebung

WSL2 mit Ubuntu 26.04, GCC 15.2.0
