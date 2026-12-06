#!/bin/bash
# Hardware und Software fuer den Bericht dokumentieren
echo "Logische Prozessoren: $(nproc)"
lscpu | grep -E "Model name|Modellname|^CPU\(s\)|Thread\(s\) per core|Core\(s\) per socket|Socket\(s\)"
echo "Betriebssystem: $(uname -sr)"; grep PRETTY_NAME /etc/os-release
gcc --version | head -1
echo "Compiler-Optionen: -O2 -Wall -pthread"
