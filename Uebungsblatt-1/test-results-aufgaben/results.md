# Testergebnisse · Aufgaben 1–5

## Testgerät und Laufzeitumgebung

| Merkmal | Wert |
| --- | --- |
| Modellkennung | `Mac17,3` |
| Modellnummer | `MDH74D/A` |
| Chip | Apple M5 |
| CPU-Kerne | 10 |
| Logische Prozessoren | 10 online |
| Grafik | Integrierte Apple-M5-GPU mit 8 Kernen und Metal-Unterstützung |
| Arbeitsspeicher | 16 GB |
| Betriebssystem | macOS 27.2.1 (Build `26B131`) |
| Kernel und Architektur | Darwin 27.2.0, `arm64` |
| Systemfirmware und OS-Loader | `20457.41.3` |
| Compiler | Apple Clang 21.0.0 (`clang-2100.4.1.1`) |
| Compilerziel | `arm64-apple-darwin27.2.0` |
| macOS SDK | 27.2 |
| Sprache und Thread-API | C11 und POSIX-Threads |

## Übersicht

| Aufgabe | Standardlauf | ThreadSanitizer |
| --- | --- | --- |
| 1 | Mutex, lokale Zähler und 8 Benchmarkfälle bestanden. Ungeschützter Zähler mit 2, 4 und 8 Threads zu niedrig. | Erwartetes Datenrennen in `unsafe`. Mutex und lokale Zähler ohne Race-Meldung. |
| 2 | 6 Producer-Consumer-Fälle, FIFO-Test und Zusatzlauf bestanden. | 7 Standardtests ohne Race-Meldung. |
| 3 | 3 Transferfälle bestanden. Gesamtsummen erhalten, Salden nichtnegativ, Vorschläge reproduzierbar. | 3 Fälle ohne Race-Meldung. |
| 4 | 3 Barrieretests, kleiner Gittertest und 12 Gittervergleiche bestanden. | 16 Prüfungen ohne Race-Meldung. |
| 5 | Vorabtests und 18 Vergleiche mit 5, 10 und 15 Threads bestanden. | Vorabtests und 12 Vergleiche im verkürzten Lauf mit 1 und 2 Threads ohne Race-Meldung. |

## Aufgabe 1

### Ungeschützter Zähler

| Threads | Soll | Ist | Ergebnis |
| --- | --- | --- | --- |
| 1 | 100000 | 100000 | Stimmt überein |
| 2 | 200000 | 119670 | Abweichung |
| 4 | 400000 | 125208 | Abweichung |
| 8 | 800000 | 136365 | Abweichung |

Der Demonstrationslauf meldet auch bei Abweichungen Exitcode 0. Im instrumentierten Lauf erkannte ThreadSanitizer das Datenrennen. Der Symbolizer konnte keine Quellzeilen auflösen.

### Zählerbenchmark

Je Thread wurden 100.000 Inkremente ausgeführt. Die Zeiten sind Median [Minimum, Maximum] in ms.

| Threads | Mutex (ms) | Lokal (ms) |
| --- | --- | --- |
| 1 | 0.766 [0.702, 0.838] | 0.021 [0.018, 0.036] |
| 2 | 2.835 [2.638, 2.884] | 0.050 [0.035, 0.073] |
| 4 | 9.474 [8.993, 10.100] | 0.061 [0.059, 0.066] |
| 8 | 14.797 [14.538, 15.410] | 0.089 [0.084, 0.093] |

Der zusätzliche Mutex-Lauf mit 3 Threads und je 50.000 Inkrementen erreichte den Sollwert von 150.000.

<details>
<summary>Build-Befehle, vollständige Ausgabe und Exitcodes</summary>

```text
$ cc -std=c11 -O0 -Wall -Wextra -Wpedantic -pthread counter.c -o counter-demo
Exitcode: 0
```

```text
$ cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread counter.c -o counter
Exitcode: 0
```

```text
$ ./counter-demo unsafe
unsafe      threads=1 N=100000 expected=100000 actual=100000 match
unsafe      threads=2 N=100000 expected=200000 actual=119670 mismatch
unsafe      threads=4 N=100000 expected=400000 actual=125208 mismatch
unsafe      threads=8 N=100000 expected=800000 actual=136365 mismatch
Exitcode: 0
```

```text
$ ./counter mutex
mutex       threads=1 N=100000 expected=100000 actual=100000 match
mutex       threads=2 N=100000 expected=200000 actual=200000 match
mutex       threads=4 N=100000 expected=400000 actual=400000 match
mutex       threads=8 N=100000 expected=800000 actual=800000 match
Exitcode: 0
```

```text
$ ./counter local
local       threads=1 N=100000 expected=100000 actual=100000 match
local       threads=2 N=100000 expected=200000 actual=200000 match
local       threads=4 N=100000 expected=400000 actual=400000 match
local       threads=8 N=100000 expected=800000 actual=800000 match
Exitcode: 0
```

```text
$ ./counter bench
mutex threads=1 N=100000 0.766 [0.702, 0.838] ms PASS
local threads=1 N=100000 0.021 [0.018, 0.036] ms PASS
mutex threads=2 N=100000 2.835 [2.638, 2.884] ms PASS
local threads=2 N=100000 0.050 [0.035, 0.073] ms PASS
mutex threads=4 N=100000 9.474 [8.993, 10.100] ms PASS
local threads=4 N=100000 0.061 [0.059, 0.066] ms PASS
mutex threads=8 N=100000 14.797 [14.538, 15.410] ms PASS
local threads=8 N=100000 0.089 [0.084, 0.093] ms PASS
Exitcode: 0
```

```text
$ ./counter mutex 3 50000
mutex       threads=3 N=50000 expected=150000 actual=150000 match
Exitcode: 0
```

```text
$ clang -std=c11 -O1 -g -fsanitize=thread -pthread counter.c -o counter-tsan
Exitcode: 0
```

```text
$ ./counter-tsan mutex
mutex       threads=1 N=100000 expected=100000 actual=100000 match
mutex       threads=2 N=100000 expected=200000 actual=200000 match
mutex       threads=4 N=100000 expected=400000 actual=400000 match
mutex       threads=8 N=100000 expected=800000 actual=800000 match
Exitcode: 0
```

```text
$ ./counter-tsan local
local       threads=1 N=100000 expected=100000 actual=100000 match
local       threads=2 N=100000 expected=200000 actual=200000 match
local       threads=4 N=100000 expected=400000 actual=400000 match
local       threads=8 N=100000 expected=800000 actual=800000 match
Exitcode: 0
```

```text
$ ./counter-tsan unsafe
unsafe      threads=1 N=100000 expected=100000 actual=100000 match
unsafe      threads=2 N=100000 expected=200000 actual=200000 match
unsafe      threads=4 N=100000 expected=400000 actual=400000 match
unsafe      threads=8 N=100000 expected=800000 actual=800000 match
==14633==WARNING: external symbolizer didn't start up correctly!
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102a6fb18"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x1025590a0"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102a6fb18"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x1025590a0"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x189320d78"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102558be8"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102558d08"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102a6fbac"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x189320d78"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102558be8"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102558d08"
==14633==WARNING: Can't read from symbolizer at fd 3
==14633==WARNING: atos failed to symbolize address "0x102a6fbac"
==================
WARNING: ThreadSanitizer: data race (pid=14633)
  Write of size 8 at 0x00016d8a67d8 by thread T3:
    #0 count <null> (counter-tsan:arm64+0x1000010a0)

  Previous write of size 8 at 0x00016d8a67d8 by thread T2:
    #0 count <null> (counter-tsan:arm64+0x1000010a0)

  Location is stack of main thread.

  Thread T3 (tid=321598, running) created by main thread at:
    #0 pthread_create <null> (libclang_rt.tsan_osx_dynamic.dylib:arm64e+0x33bac)
    #1 run <null> (counter-tsan:arm64+0x100000d08)
    #2 run <null> (counter-tsan:arm64+0x100000be8)
    #3 start <null> (dyld:arm64e+0x31d78)

  Thread T2 (tid=321597, finished) created by main thread at:
    #0 pthread_create <null> (libclang_rt.tsan_osx_dynamic.dylib:arm64e+0x33bac)
    #1 run <null> (counter-tsan:arm64+0x100000d08)
    #2 run <null> (counter-tsan:arm64+0x100000be8)
    #3 start <null> (dyld:arm64e+0x31d78)

SUMMARY: ThreadSanitizer: data race (/private/var/folders/c7/sy59b1nd77s7h0yr314y1kgh0000gn/T/aufgabe1-skz8hfff/counter-tsan:arm64+0x1000010a0) in count+0xe0
==================
ThreadSanitizer: reported 1 warnings
Exitcode: -6
```

</details>

## Aufgabe 2

| Kapazität | Produzenten | Konsumenten | Erwartete Elemente | Ergebnis |
| --- | --- | --- | --- | --- |
| 1 | 1 | 1 | 1000 | Bestanden |
| 1 | 4 | 2 | 4000 | Bestanden |
| 1 | 2 | 4 | 2000 | Bestanden |
| 8 | 1 | 4 | 1000 | Bestanden |
| 8 | 4 | 1 | 4000 | Bestanden |
| 32 | 4 | 4 | 4000 | Bestanden |
| 2 | 3 | 2 | 3000 | Bestanden |

Der FIFO-Test prüfte den Ringpuffer-Umlauf und das Leeren nach dem Schließen.

<details>
<summary>Build-Befehle, vollständige Ausgabe und Exitcodes</summary>

```text
$ cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread buffer.c -o buffer
Exitcode: 0
```

```text
$ ./buffer
FIFO wraparound and drain after close: PASS
capacity=1 producers=1 consumers=1 expected=1000 PASS
capacity=1 producers=4 consumers=2 expected=4000 PASS
capacity=1 producers=2 consumers=4 expected=2000 PASS
capacity=8 producers=1 consumers=4 expected=1000 PASS
capacity=8 producers=4 consumers=1 expected=4000 PASS
capacity=32 producers=4 consumers=4 expected=4000 PASS
Exitcode: 0
```

```text
$ ./buffer 2 3 2
capacity=2 producers=3 consumers=2 expected=3000 PASS
Exitcode: 0
```

```text
$ clang -std=c11 -O1 -g -fsanitize=thread -pthread buffer.c -o buffer-tsan
Exitcode: 0
```

```text
$ ./buffer-tsan
FIFO wraparound and drain after close: PASS
capacity=1 producers=1 consumers=1 expected=1000 PASS
capacity=1 producers=4 consumers=2 expected=4000 PASS
capacity=1 producers=2 consumers=4 expected=2000 PASS
capacity=8 producers=1 consumers=4 expected=1000 PASS
capacity=8 producers=4 consumers=1 expected=4000 PASS
capacity=32 producers=4 consumers=4 expected=4000 PASS
Exitcode: 0
```

</details>

## Aufgabe 3

| Konten | Threads | Vorschläge | Angenommen | Abgelehnt | Summe (Ist/Soll) |
| --- | --- | --- | --- | --- | --- |
| 2 | 1 | 4000 | 2490 | 1510 | 200/200 |
| 2 | 8 | 32000 | 19940 | 12060 | 200/200 |
| 8 | 8 | 32000 | 17122 | 14878 | 800/800 |

<details>
<summary>Build-Befehle, vollständige Ausgabe und Exitcodes</summary>

```text
$ cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread transfers.c -o transfers
Exitcode: 0
```

```text
$ ./transfers
accounts=2 threads=1 proposals=4000 accepted=2490 rejected=1510 total=200/200 nonnegative=yes replay=yes transfer_rules=yes PASS
accounts=2 threads=8 proposals=32000 accepted=19940 rejected=12060 total=200/200 nonnegative=yes replay=yes transfer_rules=yes PASS
accounts=8 threads=8 proposals=32000 accepted=17122 rejected=14878 total=800/800 nonnegative=yes replay=yes transfer_rules=yes PASS
Exitcode: 0
```

```text
$ clang -std=c11 -O1 -g -fsanitize=thread -pthread transfers.c -o transfers-tsan
Exitcode: 0
```

```text
$ ./transfers-tsan
accounts=2 threads=1 proposals=4000 accepted=2490 rejected=1510 total=200/200 nonnegative=yes replay=yes transfer_rules=yes PASS
accounts=2 threads=8 proposals=32000 accepted=19920 rejected=12080 total=200/200 nonnegative=yes replay=yes transfer_rules=yes PASS
accounts=8 threads=8 proposals=32000 accepted=17353 rejected=14647 total=800/800 nonnegative=yes replay=yes transfer_rules=yes PASS
Exitcode: 0
```

</details>

## Aufgabe 4

Die Tabelle zeigt die Medianwerte für 40 Iterationen.

| Gitter | Threads | Sequenziell (ms) | Parallel (ms) | Speedup |
| --- | --- | --- | --- | --- |
| 96x96 | 1 | 0.143 | 0.208 | 0.69× |
| 96x96 | 2 | 0.143 | 0.450 | 0.32× |
| 96x96 | 4 | 0.143 | 1.340 | 0.11× |
| 96x96 | 8 | 0.143 | 2.664 | 0.05× |
| 384x384 | 1 | 2.876 | 2.245 | 1.28× |
| 384x384 | 2 | 2.876 | 1.807 | 1.59× |
| 384x384 | 4 | 2.876 | 2.197 | 1.31× |
| 384x384 | 8 | 2.876 | 3.092 | 0.93× |
| 768x768 | 1 | 7.575 | 7.635 | 0.99× |
| 768x768 | 2 | 7.575 | 4.445 | 1.70× |
| 768x768 | 4 | 7.575 | 4.633 | 1.64× |
| 768x768 | 8 | 7.575 | 4.919 | 1.54× |

<details>
<summary>Build-Befehle, vollständige Ausgabe und Exitcodes</summary>

```text
$ cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread aufgabe4/grid.c -o grid
Exitcode: 0
```

```text
$ ./grid 40
Barrier: threads=1 rounds=4000 uneven=no PASS
Barrier: threads=8 rounds=4000 uneven=no PASS
Barrier: threads=8 rounds=4000 uneven=yes PASS
Small grid: side=3 threads=8 iterations=3 PASS

96x96, iterations=40, sequential 0.143 ms [0.136, 0.146]
  threads=1 0.208 ms [0.184, 0.260] speedup=0.69x PASS
  threads=2 0.450 ms [0.437, 0.475] speedup=0.32x PASS
  threads=4 1.340 ms [1.175, 1.379] speedup=0.11x PASS
  threads=8 2.664 ms [2.373, 2.885] speedup=0.05x PASS

384x384, iterations=40, sequential 2.876 ms [2.081, 3.058]
  threads=1 2.245 ms [1.921, 3.352] speedup=1.28x PASS
  threads=2 1.807 ms [1.428, 2.012] speedup=1.59x PASS
  threads=4 2.197 ms [1.809, 2.531] speedup=1.31x PASS
  threads=8 3.092 ms [2.871, 3.155] speedup=0.93x PASS

768x768, iterations=40, sequential 7.575 ms [7.469, 8.104]
  threads=1 7.635 ms [7.572, 7.832] speedup=0.99x PASS
  threads=2 4.445 ms [4.229, 4.883] speedup=1.70x PASS
  threads=4 4.633 ms [4.213, 4.905] speedup=1.64x PASS
  threads=8 4.919 ms [4.637, 11.268] speedup=1.54x PASS
Exitcode: 0
```

```text
$ clang -std=c11 -O1 -g -fsanitize=thread -pthread aufgabe4/grid.c -o grid-tsan
Exitcode: 0
```

```text
$ ./grid-tsan 40
Barrier: threads=1 rounds=4000 uneven=no PASS
Barrier: threads=8 rounds=4000 uneven=no PASS
Barrier: threads=8 rounds=4000 uneven=yes PASS
Small grid: side=3 threads=8 iterations=3 PASS

96x96, iterations=40, sequential 11.139 ms [10.995, 11.255]
  threads=1 29.063 ms [28.273, 29.205] speedup=0.38x PASS
  threads=2 15.976 ms [15.814, 21.775] speedup=0.70x PASS
  threads=4 10.932 ms [10.874, 14.512] speedup=1.02x PASS
  threads=8 9.208 ms [8.511, 9.614] speedup=1.21x PASS

384x384, iterations=40, sequential 182.347 ms [181.635, 187.834]
  threads=1 470.431 ms [453.136, 471.995] speedup=0.39x PASS
  threads=2 237.548 ms [227.550, 255.798] speedup=0.77x PASS
  threads=4 153.558 ms [148.628, 164.298] speedup=1.19x PASS
  threads=8 92.663 ms [90.243, 96.254] speedup=1.97x PASS

768x768, iterations=40, sequential 741.380 ms [739.470, 754.916]
  threads=1 1859.266 ms [1803.052, 1940.554] speedup=0.40x PASS
  threads=2 935.512 ms [925.306, 949.422] speedup=0.79x PASS
  threads=4 620.321 ms [554.187, 640.142] speedup=1.20x PASS
  threads=8 399.334 ms [366.335, 430.247] speedup=1.86x PASS
Exitcode: 0
```

</details>

## Aufgabe 5

Die Tabelle zeigt die Medianwerte aus fünf Läufen je Variante. Jede Zelle enthält Laufzeit / Prozess-CPU-Zeit in ms.

| Test | Threads | Lastverteilung | Mutex / blockierende Barriere | Spinlock / Spin-Barriere |
| --- | --- | --- | --- | --- |
| Zähler | 5 | Gleichmäßig | 12.497 / 42.556 | 65.974 / 325.664 |
| 64x64 | 5 | Gleichmäßig | 0.868 / 1.457 | 0.133 / 0.396 |
| 512x512 | 5 | Gleichmäßig | 1.459 / 3.529 | 0.682 / 3.130 |
| Zähler | 5 | Ungleichmäßig | 9.411 / 27.093 | 39.811 / 190.982 |
| 64x64 | 5 | Ungleichmäßig | 0.914 / 1.426 | 0.128 / 0.391 |
| 512x512 | 5 | Ungleichmäßig | 1.676 / 3.492 | 0.997 / 4.681 |
| Zähler | 10 | Gleichmäßig | 15.460 / 117.728 | 359.362 / 2932.576 |
| 64x64 | 10 | Gleichmäßig | 2.232 / 10.440 | 63.016 / 548.152 |
| 512x512 | 10 | Gleichmäßig | 3.578 / 15.582 | 64.110 / 559.004 |
| Zähler | 10 | Ungleichmäßig | 12.757 / 72.174 | 206.082 / 1779.841 |
| 64x64 | 10 | Ungleichmäßig | 2.229 / 10.376 | 62.534 / 542.198 |
| 512x512 | 10 | Ungleichmäßig | 3.625 / 15.184 | 63.294 / 548.801 |
| Zähler | 15 | Gleichmäßig | 22.965 / 190.300 | 525.833 / 4378.513 |
| 64x64 | 15 | Gleichmäßig | 3.505 / 17.505 | 309.750 / 2598.095 |
| 512x512 | 15 | Gleichmäßig | 4.439 / 26.226 | 297.179 / 2516.284 |
| Zähler | 15 | Ungleichmäßig | 18.023 / 106.028 | 365.801 / 3026.661 |
| 64x64 | 15 | Ungleichmäßig | 3.473 / 19.440 | 277.800 / 2373.694 |
| 512x512 | 15 | Ungleichmäßig | 4.883 / 23.250 | 305.485 / 2526.369 |

<details>
<summary>Build-Befehle, vollständige Ausgabe und Exitcodes</summary>

```text
$ cc -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread aufgabe5/sync.c -o sync
Exitcode: 0
```

```text
$ ./sync 10
Counter and reusable barriers with 1 or 8 grid workers: PASS
Logical processors: 10. Times are medians [min, max] over 5 trials.

Counter: threads=5 work=even increments=500000 PASS
  mutex    elapsed   12.497 [  11.723,   12.773]  CPU   42.556 [  41.267,   45.030] ms
  spinlock elapsed   65.974 [  47.011,   70.004]  CPU  325.664 [ 221.828,  343.432] ms

Grid: 64x64 threads=5 work=even iterations=20 PASS
  blocking elapsed    0.868 [   0.405,    1.037]  CPU    1.457 [   0.385,    1.572] ms
  spin     elapsed    0.133 [   0.121,   16.054]  CPU    0.396 [   0.361,   22.996] ms

Grid: 512x512 threads=5 work=even iterations=20 PASS
  blocking elapsed    1.459 [   1.436,    1.557]  CPU    3.529 [   3.356,    3.648] ms
  spin     elapsed    0.682 [   0.635,    1.358]  CPU    3.130 [   2.875,    5.770] ms

Counter: threads=5 work=uneven increments=500000 PASS
  mutex    elapsed    9.411 [   9.133,   10.304]  CPU   27.093 [  16.034,   29.112] ms
  spinlock elapsed   39.811 [   8.520,   45.725]  CPU  190.982 [  20.271,  221.350] ms

Grid: 64x64 threads=5 work=uneven iterations=20 PASS
  blocking elapsed    0.914 [   0.879,    0.966]  CPU    1.426 [   1.396,    1.452] ms
  spin     elapsed    0.128 [   0.120,    0.132]  CPU    0.391 [   0.373,    0.396] ms

Grid: 512x512 threads=5 work=uneven iterations=20 PASS
  blocking elapsed    1.676 [   1.593,    1.864]  CPU    3.492 [   3.223,    3.729] ms
  spin     elapsed    0.997 [   0.941,    1.409]  CPU    4.681 [   4.454,    6.612] ms

Counter: threads=10 work=even increments=1000000 PASS
  mutex    elapsed   15.460 [  12.699,   17.291]  CPU  117.728 [   9.545,  123.180] ms
  spinlock elapsed  359.362 [  11.108,  381.656]  CPU 2932.576 [   7.577, 3165.527] ms

Grid: 64x64 threads=10 work=even iterations=20 PASS
  blocking elapsed    2.232 [   0.795,    2.480]  CPU   10.440 [   0.777,   11.886] ms
  spin     elapsed   63.016 [  53.978,   82.781]  CPU  548.152 [ 409.702,  678.749] ms

Grid: 512x512 threads=10 work=even iterations=20 PASS
  blocking elapsed    3.578 [   2.742,    3.856]  CPU   15.582 [   4.905,   19.258] ms
  spin     elapsed   64.110 [  62.204,  141.495]  CPU  559.004 [ 534.581,  894.440] ms

Counter: threads=10 work=uneven increments=1000000 PASS
  mutex    elapsed   12.757 [   9.307,   20.279]  CPU   72.174 [  12.297,   87.081] ms
  spinlock elapsed  206.082 [  58.840,  221.328]  CPU 1779.841 [ 318.736, 1911.078] ms

Grid: 64x64 threads=10 work=uneven iterations=20 PASS
  blocking elapsed    2.229 [   1.810,    2.612]  CPU   10.376 [   8.463,   11.893] ms
  spin     elapsed   62.534 [  13.845,  109.493]  CPU  542.198 [ 113.869,  843.373] ms

Grid: 512x512 threads=10 work=uneven iterations=20 PASS
  blocking elapsed    3.625 [   3.455,    3.896]  CPU   15.184 [  12.488,   15.373] ms
  spin     elapsed   63.294 [  61.902,   74.615]  CPU  548.801 [ 541.539,  643.032] ms

Counter: threads=15 work=even increments=1500000 PASS
  mutex    elapsed   22.965 [  22.478,   62.129]  CPU  190.300 [  45.670,  199.151] ms
  spinlock elapsed  525.833 [ 183.619,  811.536]  CPU 4378.513 [1401.394, 6903.951] ms

Grid: 64x64 threads=15 work=even iterations=20 PASS
  blocking elapsed    3.505 [   2.518,    3.708]  CPU   17.505 [  14.806,   22.172] ms
  spin     elapsed  309.750 [ 284.976,  363.073]  CPU 2598.095 [2330.259, 2803.890] ms

Grid: 512x512 threads=15 work=even iterations=20 PASS
  blocking elapsed    4.439 [   4.030,    4.643]  CPU   26.226 [  22.488,   26.815] ms
  spin     elapsed  297.179 [ 267.182,  343.183]  CPU 2516.284 [2242.786, 2701.346] ms

Counter: threads=15 work=uneven increments=1500000 PASS
  mutex    elapsed   18.023 [  17.725,   23.013]  CPU  106.028 [  99.324,  121.998] ms
  spinlock elapsed  365.801 [ 162.700,  403.431]  CPU 3026.661 [1220.789, 3430.159] ms

Grid: 64x64 threads=15 work=uneven iterations=20 PASS
  blocking elapsed    3.473 [   2.220,    3.845]  CPU   19.440 [   9.112,   22.528] ms
  spin     elapsed  277.800 [ 269.018,  289.445]  CPU 2373.694 [2060.962, 2466.625] ms

Grid: 512x512 threads=15 work=uneven iterations=20 PASS
  blocking elapsed    4.883 [   4.131,    4.950]  CPU   23.250 [  20.140,   24.234] ms
  spin     elapsed  305.485 [ 276.252,  339.639]  CPU 2526.369 [2310.033, 2696.090] ms
Exitcode: 0
```

```text
$ clang -std=c11 -O1 -g -fsanitize=thread -pthread aufgabe5/sync.c -o sync-tsan
Exitcode: 0
```

```text
$ ./sync-tsan 1
Counter and reusable barriers with 1 or 8 grid workers: PASS
Logical processors: 1. Times are medians [min, max] over 5 trials.

Counter: threads=1 work=even increments=100000 PASS
  mutex    elapsed   13.242 [  12.711,   16.406]  CPU   13.058 [  12.710,   15.284] ms
  spinlock elapsed   10.695 [   9.388,   11.982]  CPU   10.708 [   9.397,   12.005] ms

Grid: 64x64 threads=1 work=even iterations=20 PASS
  blocking elapsed    6.309 [   5.845,    6.534]  CPU    6.309 [   5.863,    6.401] ms
  spin     elapsed    6.246 [   6.230,    6.846]  CPU    6.257 [   6.241,    6.616] ms

Grid: 512x512 threads=1 work=even iterations=20 PASS
  blocking elapsed  413.851 [ 392.666,  418.936]  CPU  409.147 [ 386.589,  410.083] ms
  spin     elapsed  415.389 [ 411.516,  437.456]  CPU  408.944 [ 408.669,  412.761] ms

Counter: threads=1 work=uneven increments=100000 PASS
  mutex    elapsed   12.966 [  12.536,   13.110]  CPU   12.824 [  12.552,   12.989] ms
  spinlock elapsed    9.341 [   9.179,    9.706]  CPU    9.287 [   9.199,    9.499] ms

Grid: 64x64 threads=1 work=uneven iterations=20 PASS
  blocking elapsed    6.403 [   5.910,    6.564]  CPU    6.361 [   5.901,    6.449] ms
  spin     elapsed    6.312 [   6.250,    6.587]  CPU    6.303 [   6.265,    6.462] ms

Grid: 512x512 threads=1 work=uneven iterations=20 PASS
  blocking elapsed  414.891 [ 397.996,  417.111]  CPU  408.481 [ 387.722,  410.493] ms
  spin     elapsed  416.167 [ 410.231,  420.299]  CPU  408.710 [ 407.238,  410.897] ms

Counter: threads=2 work=even increments=200000 PASS
  mutex    elapsed   59.828 [  52.363,   60.781]  CPU   97.012 [  74.335,   99.110] ms
  spinlock elapsed   59.381 [  57.919,   74.014]  CPU  101.555 [  98.421,  120.107] ms

Grid: 64x64 threads=2 work=even iterations=20 PASS
  blocking elapsed    3.641 [   3.268,    3.913]  CPU    6.950 [   6.248,    7.086] ms
  spin     elapsed    3.536 [   3.527,    3.903]  CPU    7.001 [   6.979,    7.690] ms

Grid: 512x512 threads=2 work=even iterations=20 PASS
  blocking elapsed  213.360 [ 195.663,  235.654]  CPU  410.043 [ 385.888,  465.750] ms
  spin     elapsed  209.883 [ 206.617,  254.103]  CPU  410.562 [ 409.196,  478.137] ms

Counter: threads=2 work=uneven increments=200000 PASS
  mutex    elapsed   52.177 [  51.438,   56.649]  CPU   80.954 [  77.644,   90.860] ms
  spinlock elapsed   67.156 [  58.235,   80.588]  CPU  113.029 [  98.496,  136.984] ms

Grid: 64x64 threads=2 work=uneven iterations=20 PASS
  blocking elapsed    3.737 [   3.487,    3.899]  CPU    7.081 [   6.474,    7.225] ms
  spin     elapsed    3.565 [   3.554,    3.796]  CPU    7.047 [   7.035,    7.393] ms

Grid: 512x512 threads=2 work=uneven iterations=20 PASS
  blocking elapsed  216.010 [ 196.632,  256.953]  CPU  413.858 [ 387.042,  490.855] ms
  spin     elapsed  215.999 [ 213.532,  234.600]  CPU  417.434 [ 412.012,  466.060] ms
Exitcode: 0
```

</details>
