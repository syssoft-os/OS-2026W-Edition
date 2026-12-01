# Messergebnisse

Alle Zeiten in ms. Median über die Wiederholungen; IQR = Interquartilsabstand (Q3 − Q1).

## Aufgabe 1 – Mutex-Zähler vs. lokale Zähler (N = 10^6 pro Thread)

| Konfiguration | n | Wall Median | Wall IQR | Wall Min–Max | CPU Median | CPU IQR | korrekt |
|---|---|---|---|---|---|---|---|
| mutex, threads=1 | 10 | 6.80 | 0.02 | 6.79–7.32 | 6.80 | 0.02 | ja |
| lokal, threads=1 | 10 | 0.48 | 0.01 | 0.48–0.51 | 0.48 | 0.01 | ja |
| mutex, threads=2 | 10 | 24.65 | 1.55 | 23.90–30.72 | 38.21 | 2.33 | ja |
| lokal, threads=2 | 10 | 1.23 | 0.31 | 0.89–1.58 | 2.44 | 0.61 | ja |
| mutex, threads=4 | 10 | 93.86 | 35.21 | 75.86–127.38 | 219.21 | 81.63 | ja |
| lokal, threads=4 | 10 | 1.00 | 0.04 | 0.95–1.02 | 3.71 | 0.06 | ja |
| mutex, threads=8 | 10 | 149.69 | 12.27 | 127.10–160.51 | 930.15 | 102.11 | ja |
| lokal, threads=8 | 10 | 1.23 | 0.01 | 1.12–1.50 | 7.64 | 0.25 | ja |
| mutex, threads=10 | 10 | 167.60 | 38.53 | 132.89–223.44 | 1210.60 | 179.19 | ja |
| lokal, threads=10 | 10 | 1.60 | 0.16 | 1.50–1.88 | 9.74 | 0.72 | ja |
| mutex, threads=16 | 10 | 249.61 | 15.02 | 236.51–269.47 | 2096.13 | 76.07 | ja |
| lokal, threads=16 | 10 | 2.21 | 0.17 | 2.06–2.40 | 16.32 | 0.93 | ja |
| mutex, threads=20 | 10 | 336.71 | 25.21 | 311.60–362.27 | 2653.87 | 64.77 | ja |
| lokal, threads=20 | 10 | 2.83 | 0.04 | 2.73–2.89 | 20.59 | 1.01 | ja |

## Aufgabe 4B – Gitter, blockierende Barriere (200 Iterationen)

| Konfiguration | n | Wall Median | Wall IQR | Wall Min–Max | CPU Median | CPU IQR | korrekt | Seq Median | Speedup |
|---|---|---|---|---|---|---|---|---|---|
| grid=128x128, threads=1 | 10 | 1.09 | 0.01 | 1.08–1.13 | 1.08 | 0.01 | ja | 1.04 | 0.96 |
| grid=128x128, threads=2 | 10 | 2.65 | 0.06 | 2.56–2.69 | 3.28 | 0.06 | ja | 1.05 | 0.39 |
| grid=128x128, threads=4 | 10 | 6.04 | 0.88 | 5.82–7.33 | 9.02 | 0.80 | ja | 1.05 | 0.17 |
| grid=128x128, threads=8 | 10 | 11.94 | 1.18 | 10.21–12.54 | 36.03 | 9.78 | ja | 1.06 | 0.09 |
| grid=128x128, threads=10 | 10 | 14.77 | 2.02 | 13.62–16.91 | 46.54 | 3.83 | ja | 1.05 | 0.07 |
| grid=128x128, threads=16 | 10 | 24.01 | 0.37 | 23.52–24.33 | 93.46 | 1.19 | ja | 1.05 | 0.04 |
| grid=512x512, threads=1 | 10 | 17.27 | 0.45 | 17.18–35.98 | 17.27 | 0.44 | ja | 17.23 | 1.00 |
| grid=512x512, threads=2 | 10 | 11.12 | 0.09 | 10.99–11.32 | 20.06 | 0.17 | ja | 17.19 | 1.55 |
| grid=512x512, threads=4 | 10 | 13.24 | 0.29 | 12.98–16.81 | 28.05 | 0.60 | ja | 17.23 | 1.30 |
| grid=512x512, threads=8 | 10 | 16.78 | 1.58 | 15.50–21.05 | 64.07 | 9.21 | ja | 17.21 | 1.03 |
| grid=512x512, threads=10 | 10 | 20.89 | 2.50 | 17.33–32.12 | 107.57 | 16.47 | ja | 18.86 | 0.90 |
| grid=512x512, threads=16 | 10 | 25.68 | 3.32 | 23.93–29.88 | 139.89 | 48.60 | ja | 18.68 | 0.73 |
| grid=1024x1024, threads=1 | 10 | 74.47 | 0.40 | 74.20–94.47 | 74.44 | 0.38 | ja | 74.91 | 1.01 |
| grid=1024x1024, threads=2 | 10 | 42.93 | 8.51 | 39.98–147.27 | 83.24 | 15.18 | ja | 84.04 | 1.96 |
| grid=1024x1024, threads=4 | 10 | 35.19 | 0.68 | 33.32–39.30 | 100.03 | 2.40 | ja | 88.58 | 2.52 |
| grid=1024x1024, threads=8 | 10 | 32.11 | 0.78 | 31.44–60.54 | 155.06 | 4.15 | ja | 89.38 | 2.78 |
| grid=1024x1024, threads=10 | 10 | 35.68 | 2.01 | 33.84–110.39 | 198.33 | 10.20 | ja | 89.03 | 2.50 |
| grid=1024x1024, threads=16 | 10 | 42.22 | 2.59 | 39.51–164.45 | 231.39 | 11.97 | ja | 95.39 | 2.26 |
| grid=2048x2048, threads=1 | 10 | 600.39 | 37.46 | 573.42–704.62 | 593.99 | 27.80 | ja | 613.03 | 1.02 |
| grid=2048x2048, threads=2 | 10 | 376.44 | 122.38 | 295.94–474.34 | 712.66 | 147.42 | ja | 595.66 | 1.58 |
| grid=2048x2048, threads=4 | 10 | 350.40 | 20.28 | 295.49–458.05 | 1243.24 | 43.81 | ja | 626.15 | 1.79 |
| grid=2048x2048, threads=8 | 10 | 289.95 | 39.36 | 245.17–344.53 | 1537.35 | 107.41 | ja | 587.33 | 2.03 |
| grid=2048x2048, threads=10 | 10 | 297.39 | 60.14 | 246.24–394.43 | 1725.25 | 117.79 | ja | 594.88 | 2.00 |
| grid=2048x2048, threads=16 | 10 | 319.58 | 28.57 | 301.65–363.40 | 2029.80 | 56.42 | ja | 589.88 | 1.85 |

## Aufgabe 5C – Spinlock vs. Mutex (10^5 Erhöhungen pro Thread)

| Konfiguration | n | Wall Median | Wall IQR | Wall Min–Max | CPU Median | CPU IQR | korrekt |
|---|---|---|---|---|---|---|---|
| spin, equal, threads=5 | 10 | 64.85 | 21.63 | 48.11–81.85 | 312.46 | 125.05 | ja |
| mutex, equal, threads=5 | 10 | 10.75 | 0.13 | 10.13–11.10 | 37.49 | 1.39 | ja |
| spin, equal, threads=10 | 10 | 275.81 | 165.06 | 25.61–384.63 | 2408.75 | 1494.94 | ja |
| mutex, equal, threads=10 | 10 | 14.86 | 0.78 | 13.22–17.10 | 106.92 | 6.20 | ja |
| spin, equal, threads=20 | 10 | 808.94 | 536.46 | 203.93–1329.23 | 6827.36 | 4648.68 | ja |
| mutex, equal, threads=20 | 10 | 27.85 | 2.12 | 26.45–32.69 | 226.30 | 7.36 | ja |
| spin, uneven, threads=5 | 10 | 160.10 | 73.11 | 61.30–204.92 | 659.46 | 296.89 | ja |
| mutex, uneven, threads=5 | 10 | 31.37 | 2.17 | 21.68–33.07 | 85.91 | 5.54 | ja |
| spin, uneven, threads=10 | 10 | 961.41 | 167.72 | 810.30–1140.96 | 6900.58 | 1130.79 | ja |
| mutex, uneven, threads=10 | 10 | 96.57 | 4.60 | 90.94–101.95 | 521.75 | 22.58 | ja |
| spin, uneven, threads=20 | 10 | 5992.31 | 1893.25 | 2783.23–7821.74 | 49914.28 | 16435.96 | ja |
| mutex, uneven, threads=20 | 10 | 303.47 | 19.47 | 287.23–322.39 | 2247.75 | 90.23 | ja |

## Aufgabe 5C – Spin Barrier vs. blockierende Barriere (100 Runden, synthetische Arbeit)

| Konfiguration | n | Wall Median | Wall IQR | Wall Min–Max | CPU Median | CPU IQR | korrekt |
|---|---|---|---|---|---|---|---|
| spin, work=1000, equal, threads=5 | 10 | 0.33 | 0.01 | 0.32–5.21 | 1.48 | 0.04 | ja |
| block, work=1000, equal, threads=5 | 10 | 2.64 | 0.44 | 2.26–2.76 | 4.50 | 0.52 | ja |
| spin, work=1000, equal, threads=10 | 10 | 135.66 | 143.10 | 9.07–512.43 | 1146.07 | 1012.48 | ja |
| block, work=1000, equal, threads=10 | 10 | 4.77 | 0.84 | 4.10–5.50 | 19.30 | 4.41 | ja |
| spin, work=1000, equal, threads=20 | 10 | 1290.08 | 96.90 | 1129.35–1414.51 | 10814.97 | 703.12 | ja |
| block, work=1000, equal, threads=20 | 10 | 8.44 | 0.18 | 8.08–8.55 | 41.89 | 2.48 | ja |
| spin, work=1000, uneven, threads=5 | 10 | 1.01 | 0.01 | 0.67–1.05 | 4.83 | 0.02 | ja |
| block, work=1000, uneven, threads=5 | 10 | 3.13 | 0.11 | 2.52–3.20 | 6.39 | 0.16 | ja |
| spin, work=1000, uneven, threads=10 | 10 | 147.24 | 27.95 | 82.01–203.21 | 1270.13 | 145.19 | ja |
| block, work=1000, uneven, threads=10 | 10 | 5.86 | 0.08 | 5.75–5.97 | 26.16 | 0.86 | ja |
| spin, work=1000, uneven, threads=20 | 10 | 1383.15 | 85.84 | 1218.26–1571.23 | 11462.08 | 493.42 | ja |
| block, work=1000, uneven, threads=20 | 10 | 11.70 | 0.24 | 11.52–12.84 | 58.46 | 2.35 | ja |
| spin, work=100000, equal, threads=5 | 10 | 18.29 | 0.07 | 18.12–18.39 | 91.07 | 0.39 | ja |
| block, work=100000, equal, threads=5 | 10 | 19.66 | 0.19 | 19.47–30.84 | 77.42 | 1.51 | ja |
| spin, work=100000, equal, threads=10 | 10 | 189.08 | 25.49 | 163.11–250.75 | 1555.51 | 193.03 | ja |
| block, work=100000, equal, threads=10 | 10 | 26.96 | 1.03 | 26.16–28.73 | 142.58 | 1.87 | ja |
| spin, work=100000, equal, threads=20 | 10 | 1527.83 | 167.10 | 1490.50–1708.26 | 12664.86 | 1247.99 | ja |
| block, work=100000, equal, threads=20 | 10 | 47.62 | 11.31 | 43.03–85.57 | 300.47 | 37.77 | ja |
| spin, work=100000, uneven, threads=5 | 10 | 80.28 | 6.20 | 76.87–103.59 | 394.50 | 24.61 | ja |
| block, work=100000, uneven, threads=5 | 10 | 89.81 | 2.64 | 87.07–96.42 | 227.76 | 13.27 | ja |
| spin, work=100000, uneven, threads=10 | 10 | 351.85 | 69.49 | 302.63–399.71 | 2879.22 | 321.80 | ja |
| block, work=100000, uneven, threads=10 | 10 | 183.52 | 11.90 | 180.56–222.27 | 767.16 | 16.99 | ja |
| spin, work=100000, uneven, threads=20 | 10 | 2288.08 | 133.31 | 2081.66–2408.12 | 19056.83 | 830.49 | ja |
| block, work=100000, uneven, threads=20 | 10 | 467.79 | 20.51 | 436.14–504.03 | 2670.21 | 6.15 | ja |

## Aufgabe 5B/C – Spin Barrier vs. blockierende Barriere im Gitter (200 Iterationen)

| Konfiguration | n | Wall Median | Wall IQR | Wall Min–Max | CPU Median | CPU IQR | korrekt |
|---|---|---|---|---|---|---|---|
| spin, grid=64x64, threads=5 | 10 | 0.52 | 0.01 | 0.50–10.43 | 2.40 | 0.08 | ja |
| block, grid=64x64, threads=5 | 10 | 7.52 | 0.41 | 6.41–8.27 | 12.25 | 0.48 | ja |
| spin, grid=64x64, threads=10 | 10 | 46.19 | 370.56 | 2.67–598.47 | 405.32 | 3021.99 | ja |
| block, grid=64x64, threads=10 | 10 | 14.67 | 1.55 | 14.05–16.52 | 48.86 | 3.62 | ja |
| spin, grid=64x64, threads=20 | 10 | 5763.31 | 1446.80 | 3679.93–6305.38 | 49092.01 | 16158.90 | ja |
| block, grid=64x64, threads=20 | 10 | 26.77 | 3.63 | 14.73–27.68 | 112.56 | 17.01 | ja |
| spin, grid=1024x1024, threads=5 | 10 | 23.26 | 0.11 | 20.79–43.48 | 115.86 | 0.44 | ja |
| block, grid=1024x1024, threads=5 | 10 | 34.30 | 9.12 | 30.28–130.23 | 114.81 | 22.92 | ja |
| spin, grid=1024x1024, threads=10 | 10 | 639.44 | 93.31 | 508.66–795.11 | 5442.62 | 561.35 | ja |
| block, grid=1024x1024, threads=10 | 10 | 34.18 | 2.05 | 33.41–53.07 | 194.64 | 11.15 | ja |
| spin, grid=1024x1024, threads=20 | 10 | 6583.76 | 334.75 | 5815.51–6937.22 | 55222.73 | 3059.39 | ja |
| block, grid=1024x1024, threads=20 | 10 | 38.98 | 5.77 | 36.95–64.00 | 247.35 | 23.74 | ja |

