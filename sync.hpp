#pragma once
/**
 * @file sync.hpp
 * Gemeinsam genutzte Synchronisationsprimitive.
 * Alle Klassen prüfen die Rückgabewerte der pthread-Funktionen mit check (Exit bei Fehler) und
 * sind nicht kopierbar.
 */

#include <atomic>
#include <cerrno>
#include <ctime>
#include <pthread.h>

#include "util.hpp"

/**
 * Einfacher Mutex (Wrapper um pthread_mutex_t).
 */
class Mutex : private NoCopy {
public:
    Mutex() { check(pthread_mutex_init(&mutex, nullptr), "pthread_mutex_init"); }

    /**
     * Gibt den Mutex frei. Er darf nicht mehr gesperrt sein.
     */
    ~Mutex() { check(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy"); }

    /**
     * Wartet, bis der Mutex frei ist, und sperrt ihn.
     */
    void lock() { check(pthread_mutex_lock(&mutex), "pthread_mutex_lock"); }

    /**
     * Gibt den Mutex frei. Darf nur vom sperrenden Thread aufgerufen werden.
     */
    void unlock() { check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock"); }

    /**
     * Versucht zu sperren und gibt nach einem Timeout auf.
     * Nicht zur Synchronisation, nur zur Erkennung von Deadlocks.
     *
     * @param timeoutMs Maximale Wartezeit in Millisekunden.
     * @return true, wenn der Mutex gesperrt wurde; false bei Timeout.
     */
    bool timedLock(long timeoutMs) {
        timespec deadline;
        clock_gettime(CLOCK_REALTIME, &deadline);  // timedlock erwartet CLOCK_REALTIME
        deadline.tv_sec += timeoutMs / 1000;
        deadline.tv_nsec += (timeoutMs % 1000) * 1000000L;
        if (deadline.tv_nsec >= 1000000000L) {
            deadline.tv_sec++;
            deadline.tv_nsec -= 1000000000L;
        }

        int rc = pthread_mutex_timedlock(&mutex, &deadline);
        if (rc == ETIMEDOUT)
            return false;
        check(rc, "pthread_mutex_timedlock");
        return true;
    }

private:
    friend class CondVar;  // CondVar braucht das pthread_mutex_t für pthread_cond_wait
    pthread_mutex_t mutex;
};

/**
 * Sperrt eine Sperre für die Lebensdauer des Objekts (RAII).
 * Die Sperre wird auf jedem Weg aus dem Block freigegeben, auch bei return.
 *
 * @tparam LockType Typ mit lock()/unlock(), z. B. Mutex oder SpinLock.
 */
template <class LockType>
class LockGuard : private NoCopy {
public:
    /**
     * @param toLock Die zu sperrende Sperre; muss länger leben als der Guard.
     */
    explicit LockGuard(LockType& toLock) : lock(toLock) { lock.lock(); }

    ~LockGuard() { lock.unlock(); }

private:
    LockType& lock;
};

/**
 * POSIX-Bedingungsvariable (Wrapper um pthread_cond_t).
 * Wird immer zusammen mit einem Mutex benutzt, der das Warteprädikat schützt.
 */
class CondVar : private NoCopy {
public:
    CondVar() { check(pthread_cond_init(&cond, nullptr), "pthread_cond_init"); }

    /**
     * Es darf niemand mehr warten.
     */
    ~CondVar() { check(pthread_cond_destroy(&cond), "pthread_cond_destroy"); }

    /**
     * Wartet auf signal() oder broadcast().
     * Der Mutex muss gesperrt sein; er wird beim Warten freigegeben und vor
     * der Rückkehr wieder gesperrt. Immer in einer while-Schleife über dem
     * Prädikat aufrufen (spurious wakeups, der Zustand kann sich nach dem
     * Aufwachen geändert haben).
     *
     * @param mutex Der Mutex, der das Prädikat schützt (vom Aufrufer gesperrt).
     */
    void wait(Mutex& mutex) { check(pthread_cond_wait(&cond, &mutex.mutex), "pthread_cond_wait"); }

    /**
     * Weckt einen wartenden Thread (falls vorhanden).
     */
    void signal() { check(pthread_cond_signal(&cond), "pthread_cond_signal"); }

    /**
     * Weckt alle wartenden Threads.
     */
    void broadcast() { check(pthread_cond_broadcast(&cond), "pthread_cond_broadcast"); }

private:
    pthread_cond_t cond;
};

/**
 * Wiederverwendbare Barriere mit Mutex und Bedingungsvariable.
 * Alle Teilnehmer rufen wait() pro Runde genau einmal auf.
 *
 * Trennung der Runden: Jede Runde hat eine Nummer (generation). Ein wartender
 * Thread merkt sich die Nummer seiner Runde und wartet, bis sie sich ändert.
 * Der letzte eintreffende Thread setzt den Zähler zurück und erhöht die Nummer.
 * Ein schneller Thread, der sofort wieder in die Barriere läuft, zählt dann
 * zur neuen Runde (neuer Zähler, neue Nummer) und wird von den Nachzüglern der
 * alten Runde nicht mitgezählt. Das Prädikat "generation == meineRunde" schützt
 * außerdem vor spurious wakeups.
 */
class Barrier : private NoCopy {
public:
    /**
     * @param count Anzahl der Teilnehmer; muss größer als 0 sein.
     */
    explicit Barrier(int count) : participants(count) {
        require(count > 0, "Barriere braucht mindestens einen Teilnehmer");
    }

    /**
     * Blockiert, bis alle Teilnehmer der aktuellen Runde angekommen sind.
     */
    void wait() {
        LockGuard guard(mutex);  // C++17: Typ wird abgeleitet
        unsigned long myGeneration = generation;

        if (++waiting == participants) {
            // Letzter Thread: Runde abschließen und alle aufwecken
            waiting = 0;
            generation++;
            allArrived.broadcast();
        } else {
            while (myGeneration == generation)
                allArrived.wait(mutex);
        }
    }

private:
    const int participants;
    int waiting = 0;                // geschützt durch mutex
    unsigned long generation = 0;   // geschützt durch mutex
    Mutex mutex;
    CondVar allArrived;
};

/**
 * Spinlock mit aktivem Warten (Test-and-Test-and-Set, nur Atomics).
 *
 * Wechselseitiger Ausschluss: exchange(true) ist eine atomare Lese-Schreib-
 * Operation; genau ein Thread sieht den Wert false und erhält die Sperre.
 * Sichtbarkeit: exchange (seq_cst) wirkt als acquire, store im unlock (seq_cst)
 * als release. Alles, was ein Thread vor unlock() schreibt, ist für den
 * nächsten Thread sichtbar, der lock() erfolgreich abschließt.
 * Die innere Schleife liest nur (load), damit die Cache-Zeile nicht ständig
 * durch Schreibzugriffe zwischen den Kernen wandert.
 */
class SpinLock : private NoCopy {
public:
    /**
     * Dreht aktiv, bis die Sperre erworben ist (acquire).
     */
    void lock() {
        while (locked.exchange(true)) {
            while (locked.load()) {
                // aktiv warten
            }
        }
    }

    /**
     * Gibt die Sperre frei (release).
     */
    void unlock() { locked.store(false); }

private:
    std::atomic<bool> locked{false};
};

/**
 * Wiederverwendbare Barriere mit aktivem Warten (nur Atomics).
 * Gleiche Schnittstelle wie Barrier, wartet aber ohne zu schlafen.
 *
 * Der letzte Thread setzt waiting auf 0 und erhöht danach generation. Wer
 * wartet, dreht auf generation. Alle Operationen sind sequenziell konsistent
 * (Standard bei std::atomic): Einfach zu begründen, und fetch_add bzw. der
 * Anstieg von generation bilden eine release/acquire-Kante. Alle
 * Schreibzugriffe eines Threads vor wait() (Gitterzellen) sind nach wait() bei
 * jedem Teilnehmer sichtbar; ebenso der Puffertausch, den ein Thread zwischen
 * zwei Barrieren durchführt.
 */
class SpinBarrier : private NoCopy {
public:
    /**
     * @param count Anzahl der Teilnehmer; muss größer als 0 sein.
     */
    explicit SpinBarrier(int count) : participants(count) {
        require(count > 0, "Barriere braucht mindestens einen Teilnehmer");
    }

    /**
     * Dreht aktiv, bis alle Teilnehmer der aktuellen Runde angekommen sind.
     */
    void wait() {
        // Die Runde kann erst enden, wenn auch dieser Thread angekommen ist,
        // daher ist die hier gelesene Rundennummer garantiert die eigene.
        unsigned long myGeneration = generation.load();

        if (waiting.fetch_add(1) + 1 == participants) {
            waiting.store(0);         // zuerst zurücksetzen ...
            generation.fetch_add(1);  // ... dann Runde freigeben
        } else {
            while (generation.load() == myGeneration) {
                // aktiv warten
            }
        }
    }

private:
    const int participants;
    std::atomic<int> waiting{0};
    std::atomic<unsigned long> generation{0};
};
