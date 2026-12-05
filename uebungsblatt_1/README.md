# Anleitung 

## Bauen

Im Ordner der jeweiligen Aufgabe (unter Linux zusätzlich `-pthread`):

```bash
clang -Wall -O0 aufgabe1.c -o aufgabe1
```

Mit ThreadSanitizer:

```bash
clang -Wall -O1 -g -fsanitize=thread aufgabe1.c -o aufgabe1_tsan
```

Für die anderen Aufgaben entsprechend mit `aufgabe2.c`, `aufgabe3.c`, `aufgabe4a.c`, `aufgabe4b.c`, `aufgabe5a.c`, `aufgabe5b.c`.

## Ausführen
im unteren Teil jeder Main auch nochmal hinterlegt 

```bash
./aufgabe1  <variante> <threads> <N>
./aufgabe2  <kapazität> <produzenten> <konsumenten> <elemente_pro_produzent>
./aufgabe3  <variante> <threads> <überweisungen_pro_thread>
./aufgabe4a <threads> <runden> <unterschiedlich_schnell 0/1>
./aufgabe4b <threads> <n> <iterationen>
./aufgabe5a <variante 1=Mutex, 2=Spinlock> <threads> <N>
./aufgabe5b <variante 1=blockierend, 2=Spin> <threads> <n> <iterationen> <ungleich 0/1>
```

Die Messungen werden mit `bash messung.sh` im Ordner der Aufgabe 1, 4 und 5 ausgeführt.