# Bauen:            make
# Mit ThreadSanitizer: make tsan   (danach Programme wie gewohnt starten)
# Aufraeumen:       make clean
CC     = gcc
CFLAGS = -O2 -Wall -pthread
LDLIBS = -lm

PROGRAMME = aufgabe1/counter_unsafe aufgabe1/counter_mutex aufgabe1/counter_local \
            aufgabe2/puffer aufgabe3/konto \
            aufgabe4/barriere_test aufgabe4/gitter \
            aufgabe5/spin_zaehler aufgabe5/spin_barriere_test aufgabe5/gitter_spin

all: $(PROGRAMME)

%: %.c common.h
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

aufgabe4/barriere_test aufgabe4/gitter: aufgabe4/barriere.h
aufgabe5/spin_zaehler: aufgabe5/spinlock.h
aufgabe5/spin_barriere_test aufgabe5/gitter_spin: aufgabe5/spin_barriere.h

tsan: clean
	$(MAKE) CFLAGS="-O1 -g -Wall -pthread -fsanitize=thread"

clean:
	rm -f $(PROGRAMME)

.PHONY: all tsan clean
