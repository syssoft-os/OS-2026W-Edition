#!/usr/bin/env bash
# Sammelt Angaben zu Hardware, Betriebssystem und Compiler für den Bericht.
set -u

echo "== Datum";            date -Iseconds
echo; echo "== Kernel";     uname -a
echo; echo "== Distribution"
[ -r /etc/os-release ] && grep -E '^(PRETTY_NAME|VERSION)=' /etc/os-release
grep -qi microsoft /proc/version 2>/dev/null && echo "Hinweis: läuft unter WSL"

echo; echo "== CPU"
if command -v lscpu >/dev/null; then
    lscpu | grep -E 'Model name|Socket\(s\)|Core\(s\) per socket|Thread\(s\) per core|^CPU\(s\)|L1d|L2|L3|MHz'
fi
echo "nproc (logische Prozessoren): $(nproc)"
if [ -r /proc/cpuinfo ]; then
    phys=$(grep -E '^(physical id|core id)' /proc/cpuinfo | paste - - | sort -u | wc -l)
    echo "physische Kerne (aus /proc/cpuinfo): $phys"
fi

echo; echo "== Speicher"
command -v free >/dev/null && free -h | head -2

echo; echo "== Compiler"
${CC:-gcc} --version | head -1
command -v clang >/dev/null && clang --version | head -1

echo; echo "== Werkzeuge"
command -v valgrind >/dev/null && valgrind --version
echo "CPU-Governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || echo 'nicht verfügbar')"
