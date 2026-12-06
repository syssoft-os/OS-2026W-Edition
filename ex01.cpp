/**
 * @file ex01.cpp
 * Aufgabe 1: Gemeinsamer Zähler ohne Schutz, mit Mutex, mit Spinlock und mit lokalen Zählern.
 *
 * Aufruf: ex01 --unprotected|--mutex|--spinlock|--local <Threadzahl> <N> [-r <Wiederholungen>]
 * Pro Aufruf wird genau eine Variante gemessen (Testreihen: run_ex01.sh).
 */

#include <iostream>
#include <sstream>
#include <string>

#include "sync.hpp"
#include "timing.hpp"
#include "util.hpp"

/**
 * Ergebnis eines Laufs; wird erst nach der Zeitmessung ausgegeben.
 */
struct CounterResult {
    long long value;     ///< tatsächlicher Endstand
    long long expected;  ///< Threadzahl * N

    void print() const {
        std::cout << "Endstand: " << value << " (erwartet: " << expected << ")\n";
    }
};

/**
 * Gemeinsame Daten aller Threads für Variante 1, 2 und 2b.
 */
struct SharedData {
    long long increments;  ///< Erhöhungen pro Thread
    long long value = 0;   ///< gemeinsamer Zähler
    Mutex lock;            ///< schützt value (nur Variante 2)
    SpinLock spinLock;     ///< schützt value (nur Variante 2b)
};

/**
 * Variante 1: Erhöht den gemeinsamen Zähler ungeschützt (Data Race, undefiniertes
 * Verhalten). Die Sperren werden absichtlich nicht benutzt.
 *
 * Der Zugriff läuft über volatile, damit der Compiler die Schleife nicht zu einem
 * einzigen "value += increments" zusammenfasst.
 * volatile macht den Zugriff NICHT atomar: Jede Iteration bleibt load/add/store.
 *
 * @param arg Zeiger auf SharedData.
 * @return nullptr.
 */
void* unprotectedWorker(void* arg) {
    auto* shared = static_cast<SharedData*>(arg);
    volatile long long* value = &shared->value;
    for (long long i = 0; i < shared->increments; i++)
        *value = *value + 1;
    return nullptr;
}

/**
 * Variante 2: Erhöht den gemeinsamen Zähler, jede Erhöhung unter dem Mutex.
 *
 * @param arg Zeiger auf SharedData.
 * @return nullptr.
 */
void* mutexWorker(void* arg) {
    auto* shared = static_cast<SharedData*>(arg);
    for (long long i = 0; i < shared->increments; i++) {
        LockGuard guard(shared->lock);
        shared->value++;
    }
    return nullptr;
}

/**
 * Variante 2b: Wie Variante 2, aber mit Spinlock (aktives Warten statt Schlafen).
 *
 * @param arg Zeiger auf SharedData.
 * @return nullptr.
 */
void* spinLockWorker(void* arg) {
    auto* shared = static_cast<SharedData*>(arg);
    for (long long i = 0; i < shared->increments; i++) {
        LockGuard guard(shared->spinLock);
        shared->value++;
    }
    return nullptr;
}

/**
 * Variante 1, 2 und 2b: Startet threadCount Threads auf einem gemeinsamen Zähler.
 *
 * @param worker      unprotectedWorker, mutexWorker oder spinLockWorker.
 * @param threadCount Anzahl Threads.
 * @param increments  Erhöhungen pro Thread.
 * @return Endstand und erwarteter Wert (threadCount * increments).
 */
CounterResult runSharedData(void* (*worker)(void*), int threadCount, long long increments) {
    SharedData shared{increments, 0, {}, {}};
    joinAll(spawn(worker, &shared, threadCount));
    return {shared.value, static_cast<long long>(threadCount) * increments};
}

/**
 * Threadlokale Daten für Variante 3.
 */
struct LocalCounter {
    long long increments;  ///< Erhöhungen dieses Threads
    long long result;      ///< lokaler Endstand, erst nach dem Join gelesen
};

/**
 * Variante 3: Zählt in einer lokalen Variable und schreibt das Ergebnis einmal
 * zurück. So gibt es während der Schleife keinen gemeinsamen Speicherzugriff
 * (auch kein False Sharing benachbarter LocalCounter-Einträge).
 *
 * @param arg Zeiger auf LocalCounter.
 * @return nullptr.
 */
void* localCounterWorker(void* arg) {
    auto* me = static_cast<LocalCounter*>(arg);
    long long count = 0;
    for (long long i = 0; i < me->increments; i++)
        count++;
    me->result = count;
    return nullptr;
}

/**
 * Variante 3: Startet die Threads und führt die lokalen Zähler nach dem Join
 * zusammen (pthread_join garantiert die Sichtbarkeit von result).
 *
 * @param threadCount Anzahl Threads.
 * @param increments  Erhöhungen pro Thread.
 * @return Summe und erwarteter Wert (threadCount * increments).
 */
CounterResult runLocalCounters(int threadCount, long long increments) {
    std::vector<LocalCounter> locals(threadCount, LocalCounter{increments, 0});
    joinAll(spawn(localCounterWorker, locals));
    long long total = 0;  // Zusammenführung gehört zur Variante und wird mitgemessen
    for (const LocalCounter& local : locals)
        total += local.result;
    return {total, static_cast<long long>(threadCount) * increments};
}

/**
 * Führt die gewählte Variante wiederholt aus und misst sie.
 *
 * @return 0 (1 nur bei falschem Aufruf).
 */
int main(int argc, char* argv[]) {
    int repetitions = takeRepetitions(argc, argv);
    std::string variant = argc == 4 ? argv[1] : "";
    if (variant != "--unprotected" && variant != "--mutex" && variant != "--spinlock" &&
        variant != "--local") {
        std::cerr << "Usage: " << argv[0]
                  << " --unprotected|--mutex|--spinlock|--local <Threadzahl> <N>"
                     " [-r <Wiederholungen>]\n";
        return 1;
    }
    int threadCount = parseNumber(argv[2]);
    long long increments = parseNumber<long long>(argv[3]);

    std::ostringstream name;
    name << variant.substr(2) << " Threads=" << threadCount << " N=" << increments;
    Measurement measurement(name.str(), repetitions);
    if (variant == "--local") {
        measurement.execute([&] { return runLocalCounters(threadCount, increments); });
    } else {
        void* (*worker)(void*) = variant == "--mutex"      ? mutexWorker
                                 : variant == "--spinlock" ? spinLockWorker
                                                           : unprotectedWorker;
        measurement.execute([&] { return runSharedData(worker, threadCount, increments); });
    }
    measurement.printSummary();
    return 0;
}
