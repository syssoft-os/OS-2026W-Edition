#!/usr/bin/env python3

# Workflow:
# 1. Build all programs into out/ with given build args
# 2. Run experiments with specified config
# 3. Write data into /data:
#   <group>_raw.csv                     raw data collected from cpp experiments
#   <group>_summary.csv                 aggregated results
#   environment.txt                     experiment configuration: hardware, OS, compiler
#
# Arguments:
#   --runs N      runs per parameter set (default 5)
#   --only a,b    run only these groups, e.g. a1_counter,a5_grid
#   --tsan        instead of measuring: build with ThreadSanitizer into out/tsan/,
#                 run each variant once with small parameters, write data/tsan.csv


import argparse
import csv
import datetime
import os
import platform
import statistics
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))   # eval.py sits in the project root
BIN_DIR = os.path.join(ROOT, "out")
DATA_DIR = os.path.join(ROOT, "data")

CXX = "g++"
CXXFLAGS = ["-std=c++20", "-Wall", "-Wextra", "-pthread"]
TIMEOUT_S = 120            # longer than this is considered a timeout

# program name -> (optimization level, source file(s))
# counter uses -O0 instead -O2: optimizations hide the race conditions
PROGRAMS = {
    "counter":   ("-O0", ["a1/counter.cpp"]),
    "buffer":    ("-O2", ["a2/buffer.cpp"]),
    "transfers": ("-O2", ["a3/transfers.cpp"]),
    "barrier":   ("-O2", ["a4/main.cpp", "a4/a_barrier_test.cpp", "a4/b_grid.cpp"]),
    "spin":      ("-O2", ["a5/main.cpp", "a5/a_counter.cpp", "a5/b_grid.cpp"]),
}


# ---------------------------------------------------------------------------
# Experiments
#
# group -> (program, parameter names, metrics, list of argument lists)
#   parameter names: identify a parameter set in the summary
#   metrics:         result keys in the summary; "time" gets median + min/max,
#                    all others only the median. Empty: correctness check only.

def experiments():
    exp = {}

    # Aufgabe 1: mutex vs. local counter for several thread counts;
    # race only as error demonstration: counter median shows the lost updates
    exp["a1_counter"] = ("counter", ["variant", "threads", "n"], ["time", "counter"], [
        [variant, t, 1_000_000]
        for variant in ["race", "mutex", "local"]
        for t in [1, 2, 4, 8, 16]
    ])

    # Aufgabe 2: capacity 1 and several producer/consumer combinations
    exp["a2_buffer"] = ("buffer", ["capacity", "producers", "consumers", "items_per_producer"], [], [
        [cap, prod, cons, 20_000]
        for cap, prod, cons in [(1, 1, 1), (1, 4, 2), (1, 2, 4), (4, 4, 4), (16, 8, 2), (64, 2, 8)]
    ])

    # Aufgabe 3: few accounts to many accounts
    exp["a3_transfers"] = ("transfers", ["accounts", "threads", "transfers_per_thread"], [], [
        [acc, t, 100_000]
        for acc in [2, 10, 100]
        for t in [1, 4, 8]
    ])

    # Aufgabe 4 A: barrier test, many short rounds, uneven speeds, 1 participant
    exp["a4_barrier_test"] = ("barrier", ["threads", "rounds"], [], [
        ["test", t, 2_000]
        for t in [1, 2, 4, 8, 16]
    ])

    # Aufgabe 4 B: speedup for several grid sizes and thread counts
    exp["a4_grid"] = ("barrier", ["threads", "size", "iterations"], ["time", "speedup"], [
        ["grid", t, size, iters]
        for size, iters in [(100, 2_000), (500, 200), (1_000, 50)]
        for t in [1, 2, 4, 8]
    ])

    # Aufgabe 5 A/C: spinlock vs. mutex, below / at / above nproc
    exp["a5_counter"] = ("spin", ["variant", "threads", "n"], ["time", "cpu_time"], [
        ["counter", variant, t, 200_000]
        for variant in ["spin", "mutex"]
        for t in [1, 2, 4, 8, 12, 16]
    ])

    # Aufgabe 5 B/C: spin vs. blocking barrier
    #   short compute phase: small grid, many iterations
    #   long compute phase:  large grid, few iterations
    exp["a5_grid"] = ("spin", ["variant", "threads", "size", "iterations", "work"], ["time", "cpu_time", "speedup"], [
        ["grid", variant, t, size, iters, work]
        for variant in ["spin", "block"]
        for work in ["even", "uneven"]
        for size, iters in [(64, 2_000), (1_000, 30)]
        for t in [2, 4, 8, 12]
    ])

    return exp


# ThreadSanitizer check: (program, args, race expected?), small parameters
TSAN_RUNS = [
    ("counter",   ["race", 4, 100_000], True),
    ("counter",   ["mutex", 4, 100_000], False),
    ("counter",   ["local", 4, 100_000], False),
    ("buffer",    [1, 4, 2, 2_000], False),
    ("buffer",    [4, 2, 4, 2_000], False),
    ("transfers", [10, 4, 10_000], False),
    ("barrier",   ["test", 4, 200], False),
    ("barrier",   ["grid", 4, 100, 50], False),
    ("spin",      ["counter", "spin", 4, 20_000], False),
    ("spin",      ["counter", "mutex", 4, 20_000], False),
    ("spin",      ["grid", "spin", 4, 100, 50, "even"], False),
    ("spin",      ["grid", "block", 4, 100, 50, "uneven"], False),
]


def run_tsan():
    tsan_dir = os.path.join(BIN_DIR, "tsan")
    os.makedirs(tsan_dir, exist_ok=True)
    for name, (opt, sources) in PROGRAMS.items():
        print("build (tsan):", name)
        subprocess.run([CXX, *CXXFLAGS, opt, "-g", "-fsanitize=thread",
                        *[os.path.join(ROOT, s) for s in sources],
                        "-o", os.path.join(tsan_dir, name)], check=True)

    rows = []
    for program, args, expected in TSAN_RUNS:
        cmd = [os.path.join(tsan_dir, program), *[str(a) for a in args]]
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=TIMEOUT_S)
        reported = "ThreadSanitizer: data race" in proc.stderr
        rows.append({"program": program, "args": " ".join(map(str, args)),
                     "race_expected": int(expected), "race_reported": int(reported),
                     "as_expected": int(expected == reported)})
        print(f"tsan  {program:10} {rows[-1]['args']:28} race reported: {reported}")

    os.makedirs(DATA_DIR, exist_ok=True)
    write_csv(os.path.join(DATA_DIR, "tsan.csv"), rows)
    print("wrote", os.path.join("data", "tsan.csv"))


# ---------------------------------------------------------------------------
# Build and run

def build():
    os.makedirs(BIN_DIR, exist_ok=True)
    for name, (opt, sources) in PROGRAMS.items():
        cmd = [CXX, *CXXFLAGS, opt, *[os.path.join(ROOT, s) for s in sources],
               "-o", os.path.join(BIN_DIR, name)]
        print("build:", name, opt)
        subprocess.run(cmd, check=True)

# Read in output of task files. parse lines between BEGIN RESULT and END RESULT as useful data
def parse_result(output):
    result = {}
    inside = False
    for line in output.splitlines():
        line = line.strip()
        if line == "BEGIN RESULT":
            inside = True
        elif line == "END RESULT":
            break
        elif inside and "=" in line:
            key, value = line.split("=", 1)
            result[key] = value
    return result

# Run compiled program once with given args.
# Parse and return the result
def run_once(program, args):
    cmd = [os.path.join(BIN_DIR, program), *[str(a) for a in args]]
    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return {"status": "timeout"}
    if proc.returncode != 0:
        return {"status": f"exit {proc.returncode}: {proc.stderr.strip()}"}
    result = parse_result(proc.stdout)
    result["status"] = "ok" if result else "no result block"
    return result


# ---------------------------------------------------------------------------
# Statistics and output

def summarize(rows, params, metrics):
    """One summary row per parameter set: all_ok, failed runs, metrics."""
    groups = {}
    for row in rows:
        key = tuple(row.get(p, "") for p in params)
        groups.setdefault(key, []).append(row)

    summary = []
    for key, group in groups.items():
        out = dict(zip(params, key))
        done = [r for r in group if r["status"] == "ok"]
        out["all_ok"] = int(bool(done) and all(r.get("ok") == "1" for r in done))
        out["failed_runs"] = len(group) - len(done)

        for metric in metrics:
            values = sorted(float(r[metric]) for r in done if metric in r)
            if not values:
                continue
            out[f"{metric}_median"] = round(statistics.median(values), 6)
            if metric == "time":
                out["time_min"] = values[0]
                out["time_max"] = values[-1]
        summary.append(out)
    return summary


def write_csv(path, rows):
    columns = []
    for row in rows:
        for key in row:
            if key not in columns:
                columns.append(key)
    with open(path, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=columns)
        writer.writeheader()
        writer.writerows(rows)


def command_output(cmd):
    try:
        return subprocess.run(cmd, capture_output=True, text=True).stdout.strip()
    except OSError:
        return "(not available)"


# CPU description lines and number of logical CPUs (Linux: lscpu/nproc, macOS: sysctl)
def cpu_info():
    if platform.system() == "Darwin":
        # perflevel0 = performance cores, perflevel1 = efficiency cores (Apple Silicon)
        keys = ["machdep.cpu.brand_string", "hw.physicalcpu", "hw.logicalcpu",
                "hw.perflevel0.physicalcpu", "hw.perflevel1.physicalcpu"]
        cpu_lines = [f"{key}: {command_output(['sysctl', '-n', key])}" for key in keys]
        return cpu_lines, command_output(["sysctl", "-n", "hw.logicalcpu"])

    lscpu = command_output(["lscpu"])
    cpu_lines = [line for line in lscpu.splitlines()
                 if line.split(":")[0].strip() in
                 ("Model name", "CPU(s)", "Thread(s) per core", "Core(s) per socket", "Socket(s)")]
    return cpu_lines, command_output(["nproc"])


def write_environment(runs):
    cpu_lines, nproc = cpu_info()
    lines = [
        f"date:      {datetime.datetime.now().isoformat(timespec='seconds')}",
        f"os:        {platform.system()} {platform.release()}",
        f"compiler:  {command_output([CXX, '--version']).splitlines()[0]}",
        f"flags:     {' '.join(CXXFLAGS)}",
        *[f"  {name:10} {opt}" for name, (opt, _) in PROGRAMS.items()],
        f"runs:      {runs} per parameter set",
        f"timeout:   {TIMEOUT_S} s per run",
        f"nproc:     {nproc}",
        "cpu:",
        *[f"  {line}" for line in cpu_lines],
    ]
    with open(os.path.join(DATA_DIR, "environment.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")


# ---------------------------------------------------------------------------

def main():
    parser = argparse.ArgumentParser(description="Run all experiments repeatedly and store the data in data/.")
    parser.add_argument("--runs", type=int, default=5, help="runs per parameter set (default 5)")
    parser.add_argument("--only", default="", help="comma-separated groups, e.g. a1_counter,a5_grid")
    parser.add_argument("--tsan", action="store_true", help="only run the ThreadSanitizer check")
    options = parser.parse_args()

    if options.tsan:
        run_tsan()
        return

    all_exp = experiments()
    selected = options.only.split(",") if options.only else list(all_exp)
    unknown = [g for g in selected if g not in all_exp]
    if unknown:
        sys.exit(f"unknown group(s): {', '.join(unknown)}; available: {', '.join(all_exp)}")

    build()
    os.makedirs(DATA_DIR, exist_ok=True)
    write_environment(options.runs)

    raw = {group: [] for group in selected}
    for run in range(1, options.runs + 1):
        for group in selected:
            program, _, _, arg_lists = all_exp[group]
            for args in arg_lists:
                result = run_once(program, args)
                result["run"] = run
                raw[group].append(result)
                print(f"run {run}/{options.runs}  {group:16} {' '.join(map(str, args)):32} "
                      f"{result['status']}  time={result.get('time', '-')}")

    for group in selected:
        _, params, metrics, _ = all_exp[group]
        write_csv(os.path.join(DATA_DIR, f"{group}_raw.csv"), raw[group])
        write_csv(os.path.join(DATA_DIR, f"{group}_summary.csv"), summarize(raw[group], params, metrics))
        print("wrote", os.path.join("data", f"{group}_summary.csv"))


if __name__ == "__main__":
    main()
