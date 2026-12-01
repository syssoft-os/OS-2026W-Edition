#!/bin/bash
# Führt alle Programme mit ThreadSanitizer aus und speichert die Berichte.
#   ./tsan.sh   -> results/tsan/<programm>.txt und eine Zusammenfassung
# Erwartung: nur a1 Variante 1 (absichtlich ungeschützt) meldet ein Data Race.
set -u
cd "$(dirname "$0")"
make -s tsan || exit 1
mkdir -p results/tsan
export TSAN_OPTIONS="halt_on_error=0"

run() {
    name="$1"; shift
    # Subshell: unter macOS beendet sich TSan nach einer Meldung per abort();
    # die Shell-Meldung dazu soll die Zusammenfassung nicht stören.
    { ( "$@" ) > "results/tsan/$name.txt" 2>&1; } 2>/dev/null
    n=$(grep -c "WARNING: ThreadSanitizer" "results/tsan/$name.txt")
    printf "%-28s %s Warnung(en)\n" "$name" "$n"
}

run a1_v1_ungeschuetzt   build/tsan/a1 1 4 100000
run a1_v2_mutex          build/tsan/a1 2 4 100000
run a1_v3_lokal          build/tsan/a1 3 4 100000
run a2_kap1_1p1c         build/tsan/a2 1 1 1 1000
run a2_kap1_4p2c         build/tsan/a2 1 4 2 1000
run a2_kap4_2p8c         build/tsan/a2 4 2 8 1000
run a3_konten            build/tsan/a3 1000 -q
run a4a_einzeln          build/tsan/a4a 1 100 0 -q
run a4a_kurze_runden     build/tsan/a4a 8 2000 0 -q
run a4a_ungleich         build/tsan/a4a 4 10 1000 -q
run a4b_gitter           build/tsan/a4b 64 64 8 100
run a5a_spinlock         build/tsan/a5a
run a5b_spin_gitter      build/tsan/a5b 64 64 8 100 spin
run a5b_block_gitter     build/tsan/a5b 64 64 8 100 block
run a5c_spinlock         build/tsan/a5c counter spin 4 10000 equal
run a5c_spinbarrier      build/tsan/a5c barrier spin 4 100 1000 uneven
