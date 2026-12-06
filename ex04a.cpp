/**
 * @file ex04a.cpp
 * Aufgabe 4 Teil A: Wiederverwendbare Barriere, blockierend (Mutex + Bedingungsvariable)
 * oder mit aktivem Warten (SpinBarrier, nur Atomics)
 *
 * Aufruf: ex04a --block|--spin <Teilnehmer> <Runden> [--uneven] [-r <Wiederholungen>]
 *   --block     Barrier (Mutex und Bedingungsvariable)
 *   --spin      SpinBarrier (aktives Warten)
 *   Teilnehmer  Anzahl Threads an der Barriere (1 = einzelner Teilnehmer)
 *   Runden      Anzahl Barrierenrunden (viele kurze Runden testen die Rundentrennung)
 *   --uneven    jeder zweite Teilnehmer ist langsam (ungleich schnelle Teilnehmer)
 *   -r          Anzahl Wiederholungen des Tests (Median/Streuung der Laufzeit)
 * Pro Aufruf genau eine Konfiguration (Testreihen: run.sh).
 *
 * Testablauf pro Runde: (1) eigenen Slot beschreiben, Barriere, (2) alle Slots lesen,
 * Barriere. Schreiben und Lesen sind so durch Barrieren getrennt (kein Data Race).
 * Läuft die Barriere zu früh durch, sieht ein Thread einen alten Slot-Wert.
 */

#include <iostream>
#include <string>
#include <vector>

#include "sync.hpp"
#include "timing.hpp"
#include "util.hpp"

/**
 * Gemeinsame Daten des Barrieretests.
 *
 * @tparam BarrierType Barrier oder SpinBarrier.
 */
template <class BarrierType>
struct BarrierTestShared {
    int participants;
    int rounds;
    BarrierType* barrier;
    std::vector<long> slots;  ///< Ein Slot pro Teilnehmer, enthält dessen aktuelle Runde
};

/**
 * Threadlokale Daten des Barrieretests.
 *
 * @tparam BarrierType Barrier oder SpinBarrier.
 */
template <class BarrierType>
struct BarrierTestThread {
    BarrierTestShared<BarrierType>* shared;
    int id;
    int delayUs;  ///< Verzögerung in µs; > 0: dieser Teilnehmer ist langsam
    long errors;  ///< Anzahl gelesener veralteter Slots
};

/**
 * Schreibt pro Runde den eigenen Slot und prüft danach alle Slots.
 *
 * @tparam BarrierType Barrier oder SpinBarrier.
 * @param arg Zeiger auf BarrierTestThread<BarrierType>.
 * @return nullptr.
 */
template <class BarrierType>
void* barrierTestWorker(void* arg) {
    auto* me = static_cast<BarrierTestThread<BarrierType>*>(arg);
    BarrierTestShared<BarrierType>* shared = me->shared;

    for (long round = 1; round <= shared->rounds; round++) {
        if (me->delayUs > 0 && round % 10 == 0)
            sleepUs(me->delayUs);

        shared->slots[me->id] = round;
        shared->barrier->wait();

        for (int i = 0; i < shared->participants; i++) {
            if (shared->slots[i] != round)
                me->errors++;
        }
        shared->barrier->wait();
    }
    return nullptr;
}

/**
 * Ergebnis eines Barrieretests; wird erst nach der Zeitmessung ausgegeben.
 */
struct BarrierResult {
    long errors;       ///< gelesene veraltete Slots
    long long checks;  ///< Anzahl Slot-Prüfungen insgesamt

    void print() const {
        std::cout << "Veraltete Slots: " << errors << " von " << checks
                  << " Prüfungen (erwartet: 0)\n";
    }
};

/**
 * Führt einen Barrieretest aus.
 *
 * @tparam BarrierType Barrier oder SpinBarrier.
 * @param participants Anzahl Threads.
 * @param rounds       Anzahl Runden.
 * @param unevenSpeed  Jeder zweite Teilnehmer wird künstlich verlangsamt.
 * @return Wie viele veraltete Slots gelesen wurden (erwartet: 0).
 */
template <class BarrierType>
BarrierResult runBarrierTest(int participants, int rounds, bool unevenSpeed) {
    BarrierType barrier(participants);
    BarrierTestShared<BarrierType> shared{participants, rounds, &barrier,
                                          std::vector<long>(participants, 0)};

    std::vector<BarrierTestThread<BarrierType>> locals(participants);
    for (int i = 0; i < participants; i++) {
        // Bei ungleicher Geschwindigkeit ist jeder zweite Teilnehmer langsam.
        locals[i] = {&shared, i, (unevenSpeed && i % 2 == 0) ? 100 : 0, 0};
    }
    joinAll(spawn(barrierTestWorker<BarrierType>, locals));

    long errors = 0;
    for (const auto& t : locals)
        errors += t.errors;
    return {errors, static_cast<long long>(rounds) * participants * participants};
}

/**
 * Führt den Barrieretest mit der gewählten Barriere wiederholt aus und misst ihn.
 *
 * @return 0 (1 nur bei falschem Aufruf).
 */
int main(int argc, char* argv[]) {
    int repetitions = takeRepetitions(argc, argv);
    std::string variant = argc >= 2 ? argv[1] : "";
    bool uneven = argc == 5 && std::string(argv[4]) == "--uneven";
    if ((variant != "--block" && variant != "--spin") || (argc != 4 && !uneven)) {
        std::cerr << "Usage: " << argv[0]
                  << " --block|--spin <Teilnehmer> <Runden> [--uneven] [-r <Wiederholungen>]\n";
        return 1;
    }
    bool spin = variant == "--spin";
    int participants = parseNumber(argv[2]);
    int rounds = parseNumber(argv[3]);

    Measurement measurement(std::string(spin ? "Spin Barrier" : "Blockierende Barriere") +
                            ": Teilnehmer=" + std::to_string(participants) +
                            " Runden=" + std::to_string(rounds) +
                            (uneven ? " (ungleich schnell)" : ""),
                            repetitions);
    if (spin)
        measurement.execute([&] { return runBarrierTest<SpinBarrier>(participants, rounds, uneven); });
    else
        measurement.execute([&] { return runBarrierTest<Barrier>(participants, rounds, uneven); });
    measurement.printSummary();
    return 0;
}
