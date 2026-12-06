#!/usr/bin/env bash
# A: Spinlock-Zaehler, B: Spin Barrier und Gitter mit Spin Barrier, danach TSan
set -uo pipefail

gcc -O2 -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler || exit 1
gcc -O2 -pthread aufgabe5_gitter.c -o aufgabe5_gitter || exit 1

echo "Zaehler: Sperre | Threads | Ergebnis"
for lock in mutex spin; do
    for threads in 1 4 16 32; do
        result=$(./aufgabe5_zaehler "$lock" "$threads" 100000 | grep "korrekt\|FEHLER") || exit 1
        echo "$lock | $threads | $result"
    done
done

# Threads Runden Verzoegerung_us
echo
echo "Spin Barrier: Threads | Runden | Verzoegerung | Ergebnis"
for setup in "8 20000 0" "8 1000 20" "1 100000 0" "32 500 0"; do
    read -r threads rounds delay <<< "$setup"
    result=$(./aufgabe5_gitter test spin "$threads" "$rounds" "$delay" | grep "^Ergebnis") || exit 1
    echo "$threads | $rounds | $delay us | $result"
done

# Threads n Iterationen ungleich
echo
echo "Gitter mit Spin Barrier: Threads | n | Iterationen | ungleich | Ergebnis"
for setup in "4 64 100 0" "16 10 100 0" "7 100 333 1" "16 256 50 1"; do
    read -r threads size steps skew <<< "$setup"
    result=$(./aufgabe5_gitter gitter spin "$threads" "$size" "$steps" "$skew" | grep "^Ergebnis") || exit 1
    echo "$threads | $size | $steps | $skew | $result"
done

# Eigene TSan-Builds, nicht fuer Zeitmessungen
gcc -O1 -g -fsanitize=thread -pthread aufgabe5_zaehler.c -o aufgabe5_zaehler_tsan || exit 1
gcc -O1 -g -fsanitize=thread -pthread aufgabe5_gitter.c -o aufgabe5_gitter_tsan || exit 1

# Gibt "Aufruf | Warnungen | Exit-Code" fuer einen TSan-Lauf aus
tsan_row() {
    local log status
    log=$("$@" 2>&1)
    status=$?
    echo "$* | $(grep -c "WARNING: ThreadSanitizer" <<< "$log") | $status"
}

echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for call in "mutex 4 10000" "spin 4 10000"; do
    tsan_row ./aufgabe5_zaehler_tsan $call
done
for call in "test spin 4 1000 0" "test spin 4 200 20" "gitter spin 4 64 100 0" "gitter spin 4 64 100 1" "gitter spin 8 6 100 0"; do
    tsan_row ./aufgabe5_gitter_tsan $call
done
