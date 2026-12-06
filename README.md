# Abgabe Übungsblatt 1 – Sarah Hehn

Lösungen zu den Aufgaben 1–5 in C mit POSIX Threads. Der Bericht liegt als `os_portfolio1_bericht.pdf` bei.

## Voraussetzungen

- C-Compiler (`gcc` oder `clang`), getestet unter macOS
- POSIX Threads (unter macOS und Linux vorhanden)

## Ordnerstruktur

| Ordner     | Datei                  | Inhalt                                   |
|------------|------------------------|------------------------------------------|
| `aufgabe1` | `aufgabe_1.c`          | Gemeinsamer Zähler (3 Varianten)         |
| `aufgabe2` | `aufgabe_2.c`          | Beschränkter FIFO-Puffer                 |
| `aufgabe3` | `aufgabe_3.c`          | Kontotransfers                           |
| `aufgabe4` | `aufgabe_4_TeilA.c`    | Wiederverwendbare Barriere               |
| `aufgabe4` | `aufgabe_4TeilB.c`     | Parallele Gitterberechnung               |
| `aufgabe5` | `aufgabe_5A.c`         | Spinlock (nur Teil A)                    |

## Bauen und Ausführen

Jedes Programm wird in seinem eigenen Ordner gebaut und gestartet. Alle Testfälle laufen beim Start automatisch durch. Die Ergebnisse erscheinen auf der Konsole und werden zusätzlich in eine Textdatei im selben Ordner geschrieben.

```sh
# Aufgabe 1
cd aufgabe1
gcc aufgabe_1.c -o aufgabe_1 && ./aufgabe_1          # -> ergebnisse_aufgabe_1.txt
cd ..

# Aufgabe 2
cd aufgabe2
gcc aufgabe_2.c -o aufgabe_2 && ./aufgabe_2          # -> ergebnisse.txt
cd ..

# Aufgabe 3
cd aufgabe3
gcc aufgabe_3.c -o aufgabe_3 && ./aufgabe_3          # -> ergebnisse.txt
cd ..

# Aufgabe 4 Teil A
cd aufgabe4
gcc aufgabe_4_TeilA.c -o aufgabe_4_TeilA && ./aufgabe_4_TeilA   # -> TestA.txt

# Aufgabe 4 Teil B
gcc aufgabe_4TeilB.c -o aufgabe_4TeilB && ./aufgabe_4TeilB      # -> TestB.txt
cd ..

# Aufgabe 5 Teil A
cd aufgabe5
gcc aufgabe_5A.c -o aufgabe_5A && ./aufgabe_5A       # -> ergebnisse.txt
cd ..
```

Unter Linux muss gegebenenfalls `-pthread` ergänzt werden, bei Aufgabe 4 Teil B zusätzlich `-lm`:

```sh
gcc aufgabe_4TeilB.c -o aufgabe_4TeilB -pthread -lm
```

## Optional: Prüfung mit ThreadSanitizer

```sh
gcc -fsanitize=thread -g aufgabe_2.c -o aufgabe_2 && ./aufgabe_2
```

Ohne Data Race erscheint keine zusätzliche Ausgabe.

## Hinweise

- **Aufgabe 3:** Die Funktion `deadlockTransfer()` demonstriert einen Deadlock bei ungeeigneter Sperrreihenfolge. Wird sie im `worker` statt `transfer()` aufgerufen, bleibt das Programm hängen (Abbruch mit Strg+C).
- **Aufgabe 5:** Nur Teil A (Spinlock) wurde umgesetzt, Teil B und C nicht.
