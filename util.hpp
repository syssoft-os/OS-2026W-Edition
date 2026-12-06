#pragma once
/**
 * @file util.hpp
 * Kleine Hilfsfunktionen, die in mehreren Aufgaben gebraucht werden:
 * Fehlerprüfung, Argumente und Threadverwaltung (Zeitmessung: timing.hpp).
 */

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <limits>
#include <pthread.h>
#include <string>
#include <vector>

/**
 * Bricht mit Meldung ab, wenn die Bedingung nicht erfüllt ist.
 *
 * @param condition Zu prüfende Bedingung.
 * @param message   Fehlermeldung.
 */
inline void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "Fehler: " << message << "\n";
        std::exit(1);
    }
}

/**
 * Bricht bei einem Fehlercode (wie ihn pthread_* zurückgeben) mit Meldung ab.
 *
 * @param returnCode Rückgabewert der Funktion; 0 bedeutet Erfolg.
 * @param what       Name der Funktion für die Fehlermeldung.
 */
inline void check(int returnCode, const char* what) {
    if (returnCode != 0) {
        std::cerr << "Fehler in " << what << ": " << std::strerror(returnCode) << "\n";
        std::exit(1);
    }
}

/**
 * Liest eine ganze Zahl >= minimum aus einem Kommandozeilenargument.
 * Bricht ab bei Text, Restzeichen ("5abc"), zu kleinen Werten oder Überlauf von T.
 *
 * @tparam T      Zieltyp (int, long long, ...).
 * @param text    Argument.
 * @param minimum Kleinster erlaubter Wert (Standard 1).
 * @return Der gelesene Wert.
 */
template <class T = int>
T parseNumber(const char* text, long long minimum = 1) {
    char* end = nullptr;
    errno = 0;
    long long value = std::strtoll(text, &end, 10);
    require(errno == 0 && end != text && *end == '\0' && value >= minimum &&
                static_cast<unsigned long long>(value) <=
                    static_cast<unsigned long long>(std::numeric_limits<T>::max()),
            "ungültiges Zahlenargument (Wert zu klein, zu groß oder keine ganze Zahl)");
    return static_cast<T>(value);
}

/**
 * Simuliert Arbeit bzw. unterschiedliche Ablaufgeschwindigkeit (nicht zur Synchronisation!).
 *
 * @param us Dauer in Mikrosekunden.
 */
inline void sleepUs(long us) {
    timespec duration{us / 1000000, (us % 1000000) * 1000};
    while (nanosleep(&duration, &duration) != 0 && errno == EINTR) {
        // nach Signal Restzeit weiterschlafen
    }
}

/**
 * Startet einen Thread pro Element von args; Thread i erhält &args[i].
 * args darf bis zum Join nicht verändert (z. B. vergrößert) werden.
 *
 * @param worker Threadfunktion.
 * @param args   Threadlokale Daten.
 * @return IDs der gestarteten Threads.
 */
template <class T>
std::vector<pthread_t> spawn(void* (*worker)(void*), std::vector<T>& args) {
    std::vector<pthread_t> threads(args.size());
    for (size_t i = 0; i < args.size(); i++)
        check(pthread_create(&threads[i], nullptr, worker, &args[i]), "pthread_create");
    return threads;
}

/**
 * Startet count Threads, die alle dasselbe Argument erhalten.
 *
 * @param worker Threadfunktion.
 * @param arg    Gemeinsames Argument.
 * @param count  Anzahl Threads.
 * @return IDs der gestarteten Threads.
 */
inline std::vector<pthread_t> spawn(void* (*worker)(void*), void* arg, int count) {
    std::vector<pthread_t> threads(count);
    for (pthread_t& thread : threads)
        check(pthread_create(&thread, nullptr, worker, arg), "pthread_create");
    return threads;
}

/**
 * Wartet auf das Ende aller Threads.
 *
 * @param threads IDs der Threads.
 */
inline void joinAll(const std::vector<pthread_t>& threads) {
    for (pthread_t thread : threads)
        check(pthread_join(thread, nullptr), "pthread_join");
}

/**
 * Verbietet Kopieren und Zuweisen in abgeleiteten Klassen.
 * Konstruktor und Destruktor sind protected, damit nur abgeleitete Klassen sie nutzen.
 */
class NoCopy {
protected:
    NoCopy() = default;
    ~NoCopy() = default;
    NoCopy(const NoCopy&) = delete;
    NoCopy& operator=(const NoCopy&) = delete;
};
