#!/bin/bash
# Funktionstests aller Aufgaben (optimierter Build).
#   ./test.sh   -> results/tests.txt
set -u
cd "$(dirname "$0")"
make -s all || exit 1
mkdir -p results
OUT=results/tests.txt
: > "$OUT"
fail=0

# run NAME ERWARTETER_EXITCODE BEFEHL...
run() {
    name="$1"; want="$2"; shift 2
    out=$("$@" 2>&1); rc=$?
    { echo "### $name  (\$ ${*})"; echo "$out" | tail -4; echo; } >> "$OUT"
    if [ "$rc" -eq "$want" ]; then res="ok"; else res="FEHLER (exit $rc, erwartet $want)"; fail=1; fi
    printf "%-45s %s\n" "$name" "$res"
}

echo "Aufgabe 1"
for t in 1 2 4 10 20; do
    run "a1 Mutex, $t Threads"       0 build/opt/a1 2 "$t" 100000
    run "a1 lokale Zaehler, $t Threads" 0 build/opt/a1 3 "$t" 100000
done

echo "Aufgabe 2 (Kapazitaet Produzenten Konsumenten Elemente)"
for cfg in "1 1 1 1000" "1 4 1 1000" "1 1 4 1000" "1 4 4 1000" "2 8 2 1000" "4 2 8 1000" "16 8 8 10000" "1 3 5 1"; do
    run "a2 $cfg" 0 build/opt/a2 $cfg
done

echo "Aufgabe 3"
run "a3 sicher, 10 Transfers/Thread"      0 build/opt/a3 -q
run "a3 sicher, 100000 Transfers/Thread"  0 build/opt/a3 100000 -q
run "a3 deadlock (Exit 2 = Deadlock erkannt)" 2 build/opt/a3 deadlock 1000 -q

echo "Aufgabe 4A (Threads Runden Verzoegerung_us)"
run "a4a einzelner Teilnehmer"           0 build/opt/a4a 1 1000 0 -q
run "a4a viele kurze Runden, 8 Threads"  0 build/opt/a4a 8 100000 0 -q
run "a4a viele kurze Runden, 20 Threads" 0 build/opt/a4a 20 10000 0 -q
run "a4a ungleich schnell, 4 Threads"    0 build/opt/a4a 4 20 2000 -q

echo "Aufgabe 4B (Gitter vs. sequenzielle Referenz)"
run "a4b 100x100, 4 Threads"             0 build/opt/a4b 100 100 4 500
run "a4b 10x10, 16 Threads (leere Threads)" 0 build/opt/a4b 10 10 16 100
run "a4b 3x3, 1 Thread"                  0 build/opt/a4b 3 3 1 10

echo "Aufgabe 5"
run "a5a Spinlock-Zaehler"               0 build/opt/a5a
run "a5b Spin-Gitter 100x100, 4 Threads" 0 build/opt/a5b 100 100 4 500 spin
run "a5b Spin-Gitter 10x10, 16 Threads"  0 build/opt/a5b 10 10 16 100 spin
run "a5c Spinlock uneven"                0 build/opt/a5c counter spin 4 100000 uneven

echo
[ $fail -eq 0 ] && echo "Alle Tests bestanden. Details: $OUT" || echo "Es gab Fehler. Details: $OUT"
exit $fail
