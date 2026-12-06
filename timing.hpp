#pragma once
/**
 * @file timing.hpp
 * Zeitmessung: Measurement führt eine Funktion so oft aus wie im Konstruktor
 * angegeben, misst jeden Lauf (Wand- und CPU-Zeit), gibt seine Zeit aus und
 * fasst alle Läufe mit printSummary() zusammen. Jede Zeitmessungszeile beginnt mit
 * "[TimeMeasurement] ".
 *
 * Liefert die gemessene Funktion ein Ergebnis zurück, wird erst NACH dem Stoppen
 * der Uhr dessen print() aufgerufen. Konsolenausgaben (und die Auswertung in
 * print()) gehen so nicht in die Zeit ein.
 *
 * Beispiel:
 *     Measurement m("mutex", repetitions);
 *     m.execute([&] { return runCounter(threads, n); });  // Ergebnis wird nach der Messung ausgegeben
 *     m.execute(run, [&] { resetInput(); });              // mit ungemessenem Setup vor jedem Lauf
 *     m.printSummary();
 */

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string>
#include <type_traits>
#include <vector>

#include "util.hpp"

class Measurement {
public:
    Measurement(std::string name, int repetitions) : name(std::move(name)), repetitions(repetitions) {
        require(repetitions >= 1, "Wiederholungen müssen mindestens 1 sein");
    }

    /// Wie execute(function, setup), aber ohne Setup.
    template <class Function>
    void execute(Function&& function) {
        execute(std::forward<Function>(function), [] {});
    }

    /**
     * Führt function() repetitions-mal aus und misst jeden Lauf; setup() läuft ungemessen davor.
     * Liefert function() ein Ergebnis, wird dessen print() erst nach dem Stoppen der Uhr aufgerufen.
     */
    template <class Function, class Setup>
    void execute(Function&& function, Setup&& setup) {
        for (int i = 0; i < repetitions; i++) {
            setup();
            out() << name << " Lauf " << i + 1 << "\n";
            double wallStart = now(CLOCK_MONOTONIC), cpuStart = now(CLOCK_PROCESS_CPUTIME_ID);
            auto stop = [&] {
                wallMs.push_back(now(CLOCK_MONOTONIC) - wallStart);
                cpuMs.push_back(now(CLOCK_PROCESS_CPUTIME_ID) - cpuStart);
            };
            if constexpr (std::is_void_v<std::invoke_result_t<Function&>>) {
                function();
                stop();
            } else {
                auto result = function();
                stop();
                result.print();  // Ausgabe erst nach der Messung
            }
            out() << "Dauer: " << wallMs.back() << " ms (CPU " << cpuMs.back() << " ms)\n\n";
        }
    }

    /// Gibt Median und Streuung (Max - Min) der Wandzeit sowie den CPU-Median aus.
    void printSummary() const {
        if (repetitions == 1) {
            // Kein Summary nötig
            return;
        }
        const std::string rule(60, '-');
        out() << rule << '\n';
        out() << "Zusammenfassung: " << name << '\n';
        if (wallMs.empty()) {
            out() << "  keine Messungen\n";
        } else {
            auto [lo, hi] = std::minmax_element(wallMs.begin(), wallMs.end());
            out() << "  " << wallMs.size() << " Läufe | Median " << medianMs() << " ms | Streuung "
                  << *hi - *lo << " ms | CPU-Median " << median(cpuMs) << " ms\n";
        }
        out() << rule << "\n\n\n\n";
    }

    /// Median der Wandzeit aller bisherigen Läufe in ms.
    double medianMs() const { return median(wallMs); }

private:
    static double now(clockid_t clock) {
        timespec t;
        clock_gettime(clock, &t);
        return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
    }

    static std::ostream& out() {
        return std::cout << std::fixed << std::setprecision(2) << "[TimeMeasurement] ";
    }

    static double median(std::vector<double> values) {
        if (values.empty())
            return 0.0;
        std::sort(values.begin(), values.end());
        size_t n = values.size();
        return n % 2 == 1 ? values[n / 2] : (values[n / 2 - 1] + values[n / 2]) / 2.0;
    }

    std::string name;
    int repetitions;
    std::vector<double> wallMs, cpuMs;
};

/**
 * Liest das optionale "-r <Wiederholungen>" am Ende der Argumente und entfernt es.
 *
 * @return Anzahl Wiederholungen, ohne Angabe 1.
 */
inline int takeRepetitions(int& argc, char* argv[]) {
    if (argc < 3 || std::string(argv[argc - 2]) != "-r")
        return 1;
    argc -= 2;
    return parseNumber(argv[argc + 1]);
}
