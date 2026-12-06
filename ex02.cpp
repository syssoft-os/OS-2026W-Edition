/**
 * @file ex02.cpp
 * Aufgabe 2: Beschränkter Puffer (Bounded Buffer)
 *
 * Aufruf: ex02 <Produzenten> <Konsumenten> <Kapazität> <Elemente pro Produzent>
 *              [<Delay Produzent µs> <Delay Konsument µs>] [-r <Wiederholungen>]
 * Pro Aufruf wird genau eine Konfiguration geprüft und gemessen (Testreihe: run_ex02.sh).
 */

#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "sync.hpp"
#include "timing.hpp"
#include "util.hpp"

/**
 * FIFO-Ringpuffer. Ein Mutex schützt den gesamten Zustand (items, head, count, closed).
 *
 * Warteprädikate:
 *   Produzent wartet, solange  count == capacity && !closed   (Puffer voll)
 *   Konsument wartet, solange  count == 0        && !closed   (Puffer leer)
 * Die Prädikate stehen in einer while-Schleife: Nach dem Aufwachen wird neu geprüft,
 * weil ein anderer Thread den Zustand inzwischen verändert haben kann (z. B. nimmt
 * ein zweiter Konsument das einzige Element) und weil spurious wakeups erlaubt sind.
 *
 * close() setzt closed und weckt per Broadcast ALLE Wartenden auf, sonst würden
 * Konsumenten an einem leeren Puffer ewig schlafen.
 *
 * Verhalten nach dem Schließen: put() liefert false und fügt nichts ein.
 * take() liefert weiter Elemente, bis der Puffer leer ist, danach false.
 */
class BoundedBuffer {
public:
    /**
     * @param capacity Maximale Elementanzahl; muss größer als 0 sein.
     */
    explicit BoundedBuffer(size_t size) : items(size), capacity(size) {
        require(size > 0, "Kapazität muss > 0 sein");
    }

    /**
     * Fügt ein Element ein; blockiert, solange der Puffer voll ist.
     *
     * @param item Einzufügendes Element.
     * @return false, wenn der Puffer geschlossen ist (nichts eingefügt).
     */
    bool put(long long item) {
        LockGuard guard(mutex);
        while (count == capacity && !closed)
            notFull.wait(mutex);

        if (closed)
            return false;

        items[(head + count) % capacity] = item;
        count++;
        notEmpty.signal();
        return true;
    }

    /**
     * Entnimmt das älteste Element; blockiert, solange der Puffer leer ist.
     *
     * @param item Erhält das entnommene Element.
     * @return false, wenn der Puffer geschlossen und leer ist (Konsument soll terminieren).
     */
    bool take(long long& item) {
        LockGuard guard(mutex);
        while (count == 0 && !closed)
            notEmpty.wait(mutex);

        if (count == 0)  // nur möglich, wenn closed
            return false;

        item = items[head];
        head = (head + 1) % capacity;
        count--;
        notFull.signal();
        return true;
    }

    /**
     * Schließt den Puffer und weckt alle Wartenden.
     */
    void close() {
        LockGuard guard(mutex);
        closed = true;
        notFull.broadcast();
        notEmpty.broadcast();
    }

private:
    std::vector<long long> items;
    const size_t capacity;
    size_t head = 0;      // Index des ältesten Elements
    size_t count = 0;     // Anzahl belegter Plätze
    bool closed = false;
    Mutex mutex;
    CondVar notFull;
    CondVar notEmpty;
};

/**
 * Parameter eines Testlaufs.
 */
struct TestConfig {
    int producers;
    int consumers;
    size_t capacity;
    int itemsPerProducer;
    int producerDelayUs;  ///< in µs, simuliert langsame Produzenten (0 = keine Verzögerung)
    int consumerDelayUs;  ///< in µs, simuliert langsame Konsumenten
};

/**
 * Daten eines Produzenten-Threads.
 */
struct ProducerData {
    BoundedBuffer* buffer;
    int id;
    int itemCount;
    int delayUs;  ///< Verzögerung in µs (0 = keine)
    int rejected;  ///< Einfügeversuche, die abgelehnt wurden (darf hier nicht vorkommen)
};

/**
 * Daten eines Konsumenten-Threads.
 */
struct ConsumerData {
    BoundedBuffer* buffer;
    int delayUs;  ///< Verzögerung in µs (0 = keine)
    std::vector<long long> taken;  ///< nur von diesem Thread beschrieben
};

/**
 * Produzent: Fügt itemCount eindeutige Kennungen in den Puffer ein.
 *
 * @param arg Zeiger auf ProducerData.
 * @return nullptr.
 */
void* producerWorker(void* arg) {
    ProducerData* data = static_cast<ProducerData*>(arg);

    for (int i = 0; i < data->itemCount; i++) {
        // Eindeutige Kennung: Produzentennummer * Anzahl + laufende Nummer
        long long itemId = static_cast<long long>(data->id) * data->itemCount + i;
        if (!data->buffer->put(itemId))
            data->rejected++;
        if (data->delayUs > 0 && i % 8 == 0)
            sleepUs(data->delayUs);
    }
    return nullptr;
}

/**
 * Konsument: Entnimmt Elemente, bis der Puffer geschlossen und leer ist.
 *
 * @param arg Zeiger auf ConsumerData.
 * @return nullptr.
 */
void* consumerWorker(void* arg) {
    ConsumerData* data = static_cast<ConsumerData*>(arg);

    long long itemId;
    int n = 0;
    while (data->buffer->take(itemId)) {
        data->taken.push_back(itemId);
        if (data->delayUs > 0 && ++n % 8 == 0)
            sleepUs(data->delayUs);
    }
    return nullptr;
}

/**
 * Rohdaten eines Testlaufs. Die Auswertung (wie oft wurde jedes Element
 * entnommen?) passiert erst bei der Ausgabe, also nach der Zeitmessung.
 */
struct BufferResult {
    long long expected;                       ///< Anzahl erzeugter Elemente
    std::vector<std::vector<long long>> taken;  ///< entnommene Kennungen pro Konsument
    long long rejected;                       ///< abgelehnte Einfügeversuche
    bool putAfterClose;                       ///< put() nach close() erfolgreich?
    bool takeAfterClose;                      ///< take() nach close() erfolgreich?

    /// Zählt, wie oft jede Kennung entnommen wurde, und gibt das Ergebnis aus.
    void print() const {
        std::vector<int> seen(expected, 0);
        long long takenCount = 0, outOfRange = 0;
        for (const std::vector<long long>& consumerTaken : taken) {
            for (long long itemId : consumerTaken) {
                takenCount++;
                if (itemId < 0 || itemId >= expected)
                    outOfRange++;
                else
                    seen[itemId]++;
            }
        }
        long long missing = std::count(seen.begin(), seen.end(), 0);
        long long duplicates = std::count_if(seen.begin(), seen.end(), [](int n) { return n > 1; });

        std::cout << "Entnommen: " << takenCount << " (erwartet: " << expected
                  << "), fehlend: " << missing << ", mehrfach: " << duplicates
                  << ", ungültig: " << outOfRange << ", abgelehnt: " << rejected
                  << ", nach close put/take: " << (putAfterClose ? "true" : "false") << "/"
                  << (takeAfterClose ? "true" : "false") << " (erwartet: false/false)\n";
    }
};

/**
 * Führt einen Testlauf aus.
 *
 * @param cfg Testparameter.
 * @return Rohdaten für die Prüfung, ob jedes Element genau einmal entnommen wurde
 *         und ob der geschlossene Puffer nichts mehr annimmt/liefert.
 */
BufferResult runTest(const TestConfig& cfg) {
    BoundedBuffer buffer(cfg.capacity);

    std::vector<ConsumerData> consumers(cfg.consumers, ConsumerData{&buffer, cfg.consumerDelayUs, {}});
    std::vector<ProducerData> producers(cfg.producers);
    for (int i = 0; i < cfg.producers; i++)
        producers[i] = {&buffer, i, cfg.itemsPerProducer, cfg.producerDelayUs, 0};

    std::vector<pthread_t> consumerThreads = spawn(consumerWorker, consumers);
    std::vector<pthread_t> producerThreads = spawn(producerWorker, producers);

    // Erst wenn alle Produzenten fertig sind, wird geschlossen.
    joinAll(producerThreads);
    buffer.close();
    joinAll(consumerThreads);

    // Nur Rohdaten einsammeln (Vektoren verschieben statt kopieren); ausgewertet
    // wird erst bei der Ausgabe nach der Zeitmessung.
    BufferResult result{static_cast<long long>(cfg.producers) * cfg.itemsPerProducer, {}, 0,
                        false, false};
    for (ConsumerData& consumer : consumers)
        result.taken.push_back(std::move(consumer.taken));
    for (const ProducerData& producer : producers)
        result.rejected += producer.rejected;

    // Verhalten nach dem Schließen (der Puffer lebt nur hier, daher noch in der Messung;
    // zwei kurze Aufrufe, vernachlässigbar)
    long long dummy;
    result.putAfterClose = buffer.put(-1);
    result.takeAfterClose = buffer.take(dummy);
    return result;
}

/**
 * @param cfg Testparameter.
 * @return Einzeilige Beschreibung des Testlaufs.
 */
std::string describe(const TestConfig& cfg) {
    std::ostringstream text;
    text << "P=" << cfg.producers << " K=" << cfg.consumers << " Kapazität=" << cfg.capacity
         << " Elemente=" << static_cast<long long>(cfg.producers) * cfg.itemsPerProducer
         << " Delay(P/K)=" << cfg.producerDelayUs << "/" << cfg.consumerDelayUs;
    return text.str();
}

/**
 * Führt den Testlauf mit der angegebenen Konfiguration wiederholt aus und misst ihn.
 *
 * @return 0 (1 nur bei falschem Aufruf).
 */
int main(int argc, char* argv[]) {
    int repetitions = takeRepetitions(argc, argv);
    if (argc != 5 && argc != 7) {
        std::cerr << "Usage: " << argv[0]
                  << " <Produzenten> <Konsumenten> <Kapazität> <Elemente pro Produzent>"
                     " [<Delay Produzent µs> <Delay Konsument µs>] [-r <Wiederholungen>]\n";
        return 1;
    }
    TestConfig cfg{parseNumber(argv[1]), parseNumber(argv[2]), parseNumber<size_t>(argv[3]),
                   parseNumber(argv[4]), 0, 0};
    if (argc == 7) {
        cfg.producerDelayUs = parseNumber(argv[5], 0);  // 0 = keine Verzögerung
        cfg.consumerDelayUs = parseNumber(argv[6], 0);
    }

    Measurement measurement(describe(cfg), repetitions);
    measurement.execute([&] { return runTest(cfg); });
    measurement.printSummary();
    return 0;
}
