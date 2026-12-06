/**
 * @file ex04b.cpp
 * Aufgabe 4 Teil B: Parallele Gitterberechnung mit blockierender Barriere oder SpinBarrier
 *
 * Aufruf: ex04b --block|--spin <Zeilen> <Spalten> <Iterationen> <Threads> [-r <Wiederholungen>]
 *   --block          Barrier (Mutex und Bedingungsvariable)
 *   --spin           SpinBarrier (aktives Warten)
 *   Zeilen, Spalten  Gittergröße inklusive Rand (mindestens 3x3)
 *   Iterationen      Anzahl Rechenschritte (je zwei Barrieren pro Schritt)
 *   Threads          Anzahl Rechenthreads
 *   -r               Messläufe für Median/Streuung (Standard 1)
 * Misst sequenziell und parallel, prüft gegen die Referenz und gibt den Speedup aus.
 * Pro Aufruf genau eine Konfiguration (Testreihen: run.sh).
 */

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "sync.hpp"
#include "timing.hpp"
#include "util.hpp"

/// Erlaubte Abweichung zur sequenziellen Referenz (die Rechnung ist hier sogar bitgleich).
constexpr double TOLERANCE = 1e-12;

/**
 * Parameter einer Gitterberechnung.
 */
struct GridConfig {
    int rows;
    int cols;
    int iterations;
    int threads;
};

/**
 * Erzeugt ein Gitter mit festen Randwerten: oben 100, links 50, unten und rechts 0, innen 0.
 * Beide Puffer einer Berechnung entstehen als Kopie davon und haben so identische Ränder.
 *
 * @param rows Anzahl Zeilen.
 * @param cols Anzahl Spalten.
 * @return Gitter mit rows * cols Zellen (zeilenweise).
 */
std::vector<double> makeGrid(int rows, int cols) {
    std::vector<double> grid(static_cast<size_t>(rows) * cols, 0.0);
    for (int r = 0; r < rows; r++)
        grid[r * cols] = 50.0;               // linker Rand
    std::fill_n(grid.begin(), cols, 100.0);  // oberer Rand
    return grid;
}

/**
 * Berechnet die inneren Zeilen [firstRow, lastRow) von source nach target
 * (Mittelwert der vier Nachbarn).
 *
 * @param source   Quellgitter (nur gelesen).
 * @param target   Zielgitter.
 * @param cols     Anzahl Spalten.
 * @param firstRow Erste Zeile (inklusive).
 * @param lastRow  Letzte Zeile (exklusive).
 */
void computeRows(const double* source, double* target, int cols,
                        int firstRow, int lastRow) {
    for (int r = firstRow; r < lastRow; r++) {
        for (int c = 1; c < cols - 1; c++) {
            target[r * cols + c] = (source[(r - 1) * cols + c] + source[(r + 1) * cols + c] +
                                    source[r * cols + c - 1] + source[r * cols + c + 1]) / 4.0;
        }
    }
}

/**
 * Sequenzielle Referenzberechnung, so oft wie measurement vorgibt. Gemessen
 * werden nur die Iterationen; jeder Lauf startet mit frisch initialisiertem Gitter.
 *
 * @param cfg         Gitterparameter (threads wird ignoriert).
 * @param measurement Misst die Iterationen.
 * @return Endgitter (bei allen Läufen identisch, da deterministisch).
 */
std::vector<double> runSequential(const GridConfig& cfg, Measurement& measurement) {
    const std::vector<double> initial = makeGrid(cfg.rows, cfg.cols);
    std::vector<double> bufferA, bufferB;
    double* current = nullptr;
    double* next = nullptr;

    measurement.execute(
        [&] {
            for (int it = 0; it < cfg.iterations; it++) {
                computeRows(current, next, cfg.cols, 1, cfg.rows - 1);
                std::swap(current, next);
            }
        },
        [&] {
            bufferA = initial;
            bufferB = initial;
            current = bufferA.data();
            next = bufferB.data();
        });
    return std::vector<double>(current, current + cfg.rows * cfg.cols);
}

/**
 * Gemeinsame Daten aller Threads.
 */
struct GridShared {
    int cols;
    int iterations;
    double* current;  ///< Quellpuffer, wird nur von Thread 0 zwischen den Barrieren getauscht
    double* next;     ///< Zielpuffer
};

/**
 * Threadlokale Daten: zugewiesener Zeilenbereich.
 *
 * @tparam BarrierType Barrier oder SpinBarrier.
 */
template <class BarrierType>
struct GridThread {
    GridShared* shared;
    BarrierType* barrier;
    int id;
    int firstRow;  ///< inklusive
    int lastRow;   ///< exklusive (firstRow == lastRow: keine Zellen)
};

/**
 * Threadfunktion: Berechnet pro Iteration den eigenen Bereich, synchronisiert
 * per Barriere; Thread 0 tauscht die Puffer zwischen zwei Barrieren.
 *
 * @tparam BarrierType Barrier oder SpinBarrier.
 * @param arg Zeiger auf GridThread<BarrierType>.
 * @return nullptr.
 */
template <class BarrierType>
void* gridWorker(void* arg) {
    GridThread<BarrierType>* me = static_cast<GridThread<BarrierType>*>(arg);
    GridShared* shared = me->shared;

    for (int it = 0; it < shared->iterations; it++) {
        // 1. Eigenen Bereich im Zielpuffer berechnen
        computeRows(shared->current, shared->next, shared->cols,
                    me->firstRow, me->lastRow);

        // 2. Alle Threads sind fertig
        me->barrier->wait();

        // 3. Ein festgelegter Thread vertauscht die Puffer
        if (me->id == 0)
            std::swap(shared->current, shared->next);

        // 4. Tausch ist für alle sichtbar, nächste Iteration darf beginnen
        me->barrier->wait();
    }
    return nullptr;
}

/**
 * Größte elementweise Abweichung zweier Gitter.
 *
 * @param a Erstes Gitter.
 * @param b Zweites Gitter.
 * @return Maximum von |a[i] - b[i]|; unendlich bei unterschiedlicher Größe.
 */
double maxDifference(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.size() != b.size())
        return std::numeric_limits<double>::infinity();
    double diff = 0.0;
    for (size_t i = 0; i < a.size(); i++)
        diff = std::max(diff, std::fabs(a[i] - b[i]));
    return diff;
}

/**
 * Ergebnis eines parallelen Laufs: Zeiger auf das Endgitter (nur bis zum Setup
 * des nächsten Laufs gültig). Der Vergleich mit der Referenz passiert erst bei
 * der Ausgabe, also nach der Zeitmessung.
 */
struct GridResult {
    const double* grid;                    ///< Endgitter (rows * cols Zellen)
    const std::vector<double>* reference;  ///< sequenzielle Referenz

    /// Vergleicht das Endgitter mit der Referenz und gibt die größte Abweichung aus.
    void print() const {
        std::vector<double> result(grid, grid + reference->size());
        std::cout << std::scientific << std::setprecision(1)
                  << "Max. Abweichung zur Referenz: " << maxDifference(result, *reference)
                  << " (erlaubt: " << TOLERANCE << ")\n";
    }
};

/**
 * Führt die parallele Berechnung so oft aus wie measurement vorgibt. Gemessen
 * wird ab Threaderzeugung bis zum letzten Join (Allokation und Initialisierung
 * zählen nicht mit); jeder Lauf startet mit frisch initialisiertem Gitter.
 *
 * @tparam BarrierType Barrier oder SpinBarrier.
 * @param cfg         Gitterparameter.
 * @param measurement Misst Threaderzeugung bis Join.
 * @param reference   Erwartetes Endgitter.
 * Nach jedem Lauf wird die größte Abweichung zur Referenz ausgegeben (erlaubt: TOLERANCE).
 */
template <class BarrierType>
void runParallel(const GridConfig& cfg, Measurement& measurement,
                 const std::vector<double>& reference) {
    const std::vector<double> initial = makeGrid(cfg.rows, cfg.cols);
    std::vector<double> bufferA, bufferB;
    GridShared shared{cfg.cols, cfg.iterations, nullptr, nullptr};
    BarrierType barrier(cfg.threads);

    // Innere Zeilen gleichmäßig verteilen, die ersten 'extra' Threads bekommen eine mehr.
    int innerRows = cfg.rows - 2;
    int base = innerRows / cfg.threads;
    int extra = innerRows % cfg.threads;

    std::vector<GridThread<BarrierType>> locals(cfg.threads);
    for (int i = 0; i < cfg.threads; i++) {
        int rowCount = base + (i < extra ? 1 : 0);
        locals[i].shared = &shared;
        locals[i].barrier = &barrier;
        locals[i].id = i;
        locals[i].firstRow = 1 + i * base + std::min(i, extra);
        locals[i].lastRow = locals[i].firstRow + rowCount;
    }

    measurement.execute(
        [&] {
            joinAll(spawn(gridWorker<BarrierType>, locals));
            return GridResult{shared.current, &reference};
        },
        [&] {
            bufferA = initial;
            bufferB = initial;
            shared.current = bufferA.data();
            shared.next = bufferB.data();
        });
}

/**
 * Gitter sequenziell und parallel mit der angegebenen Threadzahl und Barriere,
 * inklusive Speedup und Ergebnisvergleich.
 *
 * @return 0 (1 nur bei falschem Aufruf).
 */
int main(int argc, char* argv[]) {
    int repetitions = takeRepetitions(argc, argv);
    std::string variant = argc >= 2 ? argv[1] : "";
    if ((variant != "--block" && variant != "--spin") || argc != 6) {
        std::cerr << "Usage: " << argv[0]
                  << " --block|--spin <Zeilen> <Spalten> <Iterationen> <Threads>"
                     " [-r <Wiederholungen>]\n";
        return 1;
    }
    bool spin = variant == "--spin";
    GridConfig cfg{parseNumber(argv[2]), parseNumber(argv[3]), parseNumber(argv[4]),
                   parseNumber(argv[5])};
    require(cfg.rows >= 3 && cfg.cols >= 3, "Gitter braucht mindestens 3x3 Zellen");

    std::ostringstream name;
    name << "Gitter " << cfg.rows << "x" << cfg.cols << " It=" << cfg.iterations;
    Measurement sequential(name.str() + " sequenziell", repetitions);
    Measurement parallel(name.str() + " parallel (" + (spin ? "Spin Barrier" : "blockierend") +
                         ") Threads=" + std::to_string(cfg.threads),
                         repetitions);

    std::vector<double> reference = runSequential(cfg, sequential);
    if (spin)
        runParallel<SpinBarrier>(cfg, parallel, reference);
    else
        runParallel<Barrier>(cfg, parallel, reference);

    sequential.printSummary();
    parallel.printSummary();
    std::cout << std::fixed << std::setprecision(2)
              << "Speedup " << sequential.medianMs() / parallel.medianMs() << "\n";
    return 0;
}
