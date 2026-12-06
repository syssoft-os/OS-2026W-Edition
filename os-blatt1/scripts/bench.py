#!/usr/bin/env python3
"""
Führt ein Programm mehrfach aus, liest die RESULT-Zeile und berichtet
Median und Streuung (IQR, Min, Max) für alle Zeitwerte (*_s).

Beispiel:
  scripts/bench.py -r 15 -o results/a1.csv -- build/release/a1_counter -t 4 -n 1000000 -v mutex

Die Konfigurationsfelder (task, variant, threads, ...) werden aus der
RESULT-Zeile übernommen. Pro Aufruf wird eine Zeile an die CSV angehängt,
die direkt mit pgfplots im Bericht eingelesen werden kann.

Abbruch, wenn ein Lauf ok=0 meldet oder mit Fehlercode endet: Messungen
fehlerhafter Ergebnisse sind wertlos.
"""
import argparse
import csv
import os
import statistics
import subprocess
import sys


def parse_result(stdout: str) -> dict:
    for line in stdout.splitlines():
        if line.startswith("RESULT"):
            return dict(tok.split("=", 1) for tok in line.split()[1:])
    raise ValueError("keine RESULT-Zeile in der Ausgabe")


def quantile(xs, q):
    xs = sorted(xs)
    if len(xs) == 1:
        return xs[0]
    pos = (len(xs) - 1) * q
    lo, hi = int(pos), min(int(pos) + 1, len(xs) - 1)
    return xs[lo] + (xs[hi] - xs[lo]) * (pos - lo)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-r", "--reps", type=int, default=11, help="Wiederholungen (Standard 11)")
    ap.add_argument("-w", "--warmup", type=int, default=1, help="Aufwärmläufe ohne Wertung")
    ap.add_argument("-o", "--out", help="CSV-Datei zum Anhängen")
    ap.add_argument("-l", "--label", default="", help="freie Beschriftung, z. B. Experimentname")
    ap.add_argument("cmd", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    cmd = a.cmd[1:] if a.cmd and a.cmd[0] == "--" else a.cmd
    if not cmd:
        ap.error("Befehl fehlt (nach --)")

    runs = []
    for i in range(a.warmup + a.reps):
        p = subprocess.run(cmd, capture_output=True, text=True)
        if p.returncode != 0:
            sys.exit(f"Lauf {i} fehlgeschlagen (Code {p.returncode}):\n{p.stderr}{p.stdout}")
        r = parse_result(p.stdout)
        if r.get("ok") == "0":
            sys.exit(f"Lauf {i}: Ergebnis falsch: {r}")
        if i >= a.warmup:
            runs.append(r)

    first = runs[0]
    time_keys = [k for k in first if k.endswith("_s")]
    config = {k: v for k, v in first.items() if k not in time_keys and k != "ok"}

    row = {"label": a.label, "reps": a.reps, **config}
    for k in time_keys:
        xs = [float(r[k]) for r in runs]
        base = k[:-2]
        for name, val in (("median", statistics.median(xs)), ("q1", quantile(xs, 0.25)),
                          ("q3", quantile(xs, 0.75)), ("min", min(xs)), ("max", max(xs))):
            row[f"{base}_{name}"] = f"{val:.9g}"

    summary = " ".join(f"{k}={v}" for k, v in row.items())
    print(summary)

    if a.out:
        os.makedirs(os.path.dirname(a.out) or ".", exist_ok=True)
        new = not os.path.exists(a.out) or os.path.getsize(a.out) == 0
        if not new:
            with open(a.out, newline="") as f:
                header = next(csv.reader(f))
            if header != list(row):
                sys.exit(f"Spalten passen nicht zu bestehender Datei {a.out}; andere Datei verwenden.")
        with open(a.out, "a", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(row))
            if new:
                w.writeheader()
            w.writerow(row)


if __name__ == "__main__":
    main()
