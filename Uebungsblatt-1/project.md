# Betriebssysteme · Übungsblatt 1

Die Programme verwenden C11 und POSIX-Threads. Der aktuelle Bericht
dokumentiert die Messungen auf macOS mit Apple Clang. Die Build-Befehle
laufen im Wurzelverzeichnis des Repositories.

## Bauen

```sh
mkdir -p build
cc -std=c11 -O0 -Wall -Wextra -Wpedantic -pthread aufgabe1/counter.c -o build/counter-demo
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread aufgabe1/counter.c -o build/counter
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread aufgabe2/buffer.c -o build/buffer
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread aufgabe3/transfers.c -o build/transfers
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread aufgabe4/grid.c -o build/grid
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread aufgabe5/sync.c -o build/sync
```

## Ausführen

```sh
./build/counter-demo unsafe
./build/counter mutex
./build/counter local
./build/counter bench
./build/buffer
./build/transfers
./build/grid 40
./build/sync 10
```

- **Aufgabe 1.** Mit `./build/counter mutex 3 50000` werden drei Threads
  mit jeweils 50.000 Inkrementen gestartet. Ohne Zahlen laufen 1, 2, 4
  und 8 Threads mit je 100.000 Inkrementen. `bench` misst nur die
  beiden korrekten Varianten und prüft jeden Endwert.
- **Aufgabe 2.** Ohne Argumente laufen die sechs Producer-Consumer-Fälle
  und der separate FIFO-Test. `./build/buffer 2 3 2` verwendet Kapazität
  zwei, drei Produzenten und zwei Konsumenten.
- **Aufgabe 3.** Die festen Testfälle prüfen Deckung, Erhaltung der
  Gesamtsumme, nichtnegative Salden und die Reproduzierbarkeit der
  Vorschläge. Die Zahl der erfolgreichen Transfers kann dabei variieren.
- **Aufgabe 4.** Das optionale Argument gibt die Iterationszahl an
  (1 bis 10.000, Standardwert 40).
- **Aufgabe 5.** Das Argument gibt die Zahl der logischen Prozessoren an.
  Bei 10 werden 5, 10 und 15 Threads verglichen. Die Messwerte verwenden
  verstrichene Zeit und gesamte Prozess-CPU-Zeit.

## ThreadSanitizer

Unter einem unterstützten Clang lassen sich Programme separat mit
`-O1 -g -fsanitize=thread` bauen. Beispiel für Aufgabe 1:

```sh
clang -std=c11 -O1 -g -fsanitize=thread -pthread aufgabe1/counter.c -o build/counter-tsan
./build/counter-tsan mutex
./build/counter-tsan local
./build/counter-tsan unsafe
```

Für `unsafe` ist ein Data-Race-Bericht zu erwarten. Die Zeitwerte
instrumentierter Ausführungen gehen nicht in die Messreihen ein.
