#!/usr/bin/env bash
# Teil A: Barriere, Teil B: Gitter gegen sequentielle Referenz, danach TSan
set -uo pipefail

gcc -O2 -pthread aufgabe4.c -o aufgabe4 || exit 1

verdict() { ./aufgabe4 "$@" | grep "^Ergebnis"; }

# Threads Runden Verzoegerung_us
echo "Barrierentests: Threads | Runden | Verzoegerung | Ergebnis"
for setup in "8 20000 0" "8 1000 20" "1 100000 0" "32 5000 0"; do
    read -r threads rounds delay <<< "$setup"
    result=$(verdict test "$threads" "$rounds" "$delay") || exit 1
    echo "$threads | $rounds | $delay us | $result"
done

# Threads n Iterationen; "16 10 100" hat nur 8 innere Zeilen -> 8 Threads ohne Zeilen
echo
echo "Gittertests: Threads | n | Iterationen | Ergebnis"
for setup in "1 64 100" "4 64 100" "16 10 100" "7 100 333" "32 256 50"; do
    read -r threads size steps <<< "$setup"
    result=$(verdict gitter "$threads" "$size" "$steps") || exit 1
    echo "$threads | $size | $steps | $result"
done

# Eigener TSan-Build, nicht fuer Zeitmessungen
gcc -O1 -g -fsanitize=thread -pthread aufgabe4.c -o aufgabe4_tsan || exit 1

echo
echo "ThreadSanitizer: Aufruf | Warnungen | Exit-Code"
for call in "test 4 1000 0" "test 4 200 20" "test 1 1000 0" "gitter 4 64 100" "gitter 8 6 100"; do
    tsan_log=$(./aufgabe4_tsan $call 2>&1)
    status=$?
    races=$(grep -c "WARNING: ThreadSanitizer" <<< "$tsan_log")
    echo "./aufgabe4_tsan $call | $races | $status"
done
