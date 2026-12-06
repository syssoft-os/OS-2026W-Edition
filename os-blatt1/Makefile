# Betriebssysteme WS 2026/27 - Übungsblatt 1
#
#   make            Release-Build (-O2) nach build/release/   -> für Messungen
#   make debug      -O0 -g nach build/debug/                  -> für gdb, Helgrind, DRD
#   make tsan       ThreadSanitizer nach build/tsan/          -> Race-Erkennung
#   make check      kurze Korrektheitsläufe mit TSan
#   make helgrind   kurze Läufe unter Valgrind Helgrind
#   make sysinfo    Hardware/Compiler-Infos nach results/sysinfo.txt
#   make report     Bericht bauen (report/main.pdf)
#   make clean

CC      ?= gcc
STD     := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
CFLAGS_COMMON := $(STD) $(WARN) -pthread -Isrc
LDLIBS  := -pthread -lm

OPT_release := -O2 -DNDEBUG
OPT_debug   := -O0 -g3
OPT_tsan    := -O1 -g -fsanitize=thread -fno-omit-frame-pointer
LDF_tsan    := -fsanitize=thread

MODE ?= release
BUILD := build/$(MODE)
CFLAGS  := $(CFLAGS_COMMON) $(OPT_$(MODE))
LDFLAGS := $(LDF_$(MODE))

PROGS := a1_counter a2_buffer a3_transfers a4_barrier a5_spin
BINS  := $(addprefix $(BUILD)/,$(PROGS))

COMMON_OBJ := $(BUILD)/common/common.o
OBJ_a1_counter   := $(COMMON_OBJ)
OBJ_a2_buffer    := $(COMMON_OBJ)
OBJ_a3_transfers := $(COMMON_OBJ)
OBJ_a4_barrier   := $(COMMON_OBJ) $(BUILD)/barrier.o $(BUILD)/grid.o
OBJ_a5_spin      := $(COMMON_OBJ) $(BUILD)/barrier.o $(BUILD)/grid.o $(BUILD)/spin.o

.PHONY: all release debug tsan check helgrind sysinfo report clean
.SECONDEXPANSION:

all: $(BINS)

release: ; @$(MAKE) --no-print-directory MODE=release
debug:   ; @$(MAKE) --no-print-directory MODE=debug
tsan:    ; @$(MAKE) --no-print-directory MODE=tsan

$(BUILD)/%: $(BUILD)/%.o $$(OBJ_$$*)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: src/%.c $(wildcard src/*.h src/common/*.h)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

.PRECIOUS: $(BUILD)/%.o $(BUILD)/common/%.o

# Kurze Läufe mit TSan. A1 "unsafe" ist bewusst ausgelassen (Race ist gewollt).
# setarch -R schaltet ASLR für den Lauf ab; neuere Kernel vertragen sich sonst nicht mit TSan.
TSAN_RUN := setarch $(shell uname -m) -R
check: tsan
	$(TSAN_RUN) ./build/tsan/a1_counter -t 4 -n 10000 -v mutex
	$(TSAN_RUN) ./build/tsan/a1_counter -t 4 -n 10000 -v local
	$(TSAN_RUN) ./build/tsan/a2_buffer -c 1 -p 3 -k 2 -n 2000
	$(TSAN_RUN) ./build/tsan/a2_buffer -c 8 -p 1 -k 4 -n 2000
	$(TSAN_RUN) ./build/tsan/a3_transfers -a 5 -t 4 -n 5000
	$(TSAN_RUN) ./build/tsan/a4_barrier -m barrier -t 4 -r 2000 -u
	$(TSAN_RUN) ./build/tsan/a4_barrier -m barrier -t 1 -r 1000
	$(TSAN_RUN) ./build/tsan/a4_barrier -m grid -t 3 -R 40 -C 40 -i 50
	$(TSAN_RUN) ./build/tsan/a5_spin -m counter -s spin -t 4 -n 10000
	$(TSAN_RUN) ./build/tsan/a5_spin -m grid -s spin -t 3 -R 40 -C 40 -i 50
	$(TSAN_RUN) ./build/tsan/a5_spin -m grid -s block -t 3 -R 40 -C 40 -i 50


HELGRIND := valgrind --tool=helgrind --error-exitcode=1 -q
helgrind: debug
	$(HELGRIND) ./build/debug/a1_counter -t 3 -n 2000 -v mutex
	$(HELGRIND) ./build/debug/a2_buffer -c 1 -p 2 -k 2 -n 500
	$(HELGRIND) ./build/debug/a3_transfers -a 5 -t 3 -n 1000
	$(HELGRIND) ./build/debug/a4_barrier -m barrier -t 3 -r 200

sysinfo:
	@mkdir -p results
	./scripts/sysinfo.sh > results/sysinfo.txt
	@cat results/sysinfo.txt

report:
	$(MAKE) -C report

clean:
	rm -rf build
