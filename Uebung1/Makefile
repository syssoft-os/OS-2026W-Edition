# Übungsblatt 1 – Nebenläufigkeit mit POSIX Threads
#
#   make          normaler Build (optimiert, für Laufzeitmessungen)  -> build/opt/
#   make tsan     Build mit ThreadSanitizer (nur Fehlersuche)        -> build/tsan/
#   make clean    alle Builds löschen

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE -pthread
TSFLAGS ?= -O1 -g -fno-omit-frame-pointer -fsanitize=thread -Wall -std=c11 -D_DEFAULT_SOURCE -pthread
LDLIBS  ?= -lm

# Programmname : Quelldatei
PROGS = a1 a2 a3 a4a a4b a5a a5b a5c
SRC_a1  = Aufgabe1/main.c
SRC_a2  = Aufgabe2/main.c
SRC_a3  = Aufgabe3/main.c
SRC_a4a = Aufgabe4/mainA.c
SRC_a4b = Aufgabe4/mainB.c
SRC_a5a = Aufgabe5/mainA.c
SRC_a5b = Aufgabe5/mainB.c
SRC_a5c = Aufgabe5/mainC.c

all: $(addprefix build/opt/,$(PROGS))
tsan: $(addprefix build/tsan/,$(PROGS))

.SECONDEXPANSION:
build/opt/%: $$(SRC_$$*) common/check.h | build/opt
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

build/tsan/%: $$(SRC_$$*) common/check.h | build/tsan
	$(CC) $(TSFLAGS) $< -o $@ $(LDLIBS)

build/opt build/tsan:
	mkdir -p $@

clean:
	rm -rf build

.PHONY: all tsan clean
