/**
 * @file ex03.cpp
 * Aufgabe 3: Kontotransfers
 *
 * Aufruf: ex03 <Threadzahl> <Konten> <Überweisungen pro Thread> [-r <Wiederholungen>]
 *         ex03 --deadlock [-r <Wiederholungen>]   (Demonstration: Deadlock bei ungeeigneter
 *         Sperrreihenfolge)
 * -r wiederholt den Lauf und misst ihn (Median/Streuung der Laufzeit, Standard 1).
 */

#include <algorithm>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "sync.hpp"
#include "timing.hpp"
#include "util.hpp"

constexpr long long INITIAL_BALANCE = 1000;
constexpr long long MAX_AMOUNT = 300;
constexpr int SNAPSHOTS = 100;  ///< Gesamtübersichten während laufender Transfers

/**
 * Ein Konto mit eigenem Mutex.
 */
struct Account {
    long long balance;
    Mutex mutex;  ///< eigener Mutex pro Konto
};

/**
 * Menge aller Konten.
 */
struct Bank {
    /**
     * Mutex ist nicht kopierbar, daher wird der Vektor sofort in der
     * gewünschten Größe angelegt (kein resize/push_back).
     *
     * @param accountCount   Anzahl Konten.
     * @param initialBalance Startguthaben jedes Kontos.
     */
    Bank(int accountCount, long long initialBalance) : accounts(accountCount) {
        for (Account& account : accounts)
            account.balance = initialBalance;
    }

    std::vector<Account> accounts;
};

/**
 * Ein Überweisungsvorschlag.
 */
struct TransferProposal {
    int from;
    int to;
    long long amount;
};

/**
 * Zieht einen zufälligen Vorschlag. Der Generator ist rein lokal (kein rand()),
 * und pro Vorschlag werden immer genau drei Zahlen gezogen, egal ob die
 * Überweisung gelingt. Damit ist die Vorschlagsfolge pro Thread reproduzierbar.
 * Modulo statt std::uniform_int_distribution, weil Letztere je nach Standardbibliothek
 * andere Zahlen liefert.
 *
 * @param rng          Threadlokaler Zufallsgenerator.
 * @param accountCount Anzahl Konten (mindestens 2).
 * @return Vorschlag mit from != to und Betrag in [1, MAX_AMOUNT].
 */
TransferProposal nextProposal(std::mt19937_64& rng, int accountCount) {
    int from = static_cast<int>(rng() % accountCount);
    int to = static_cast<int>(rng() % (accountCount - 1));
    if (to >= from)
        to++;  // garantiert to != from
    long long amount = static_cast<long long>(1 + rng() % MAX_AMOUNT);
    return {from, to, amount};
}

/**
 * Deadlockfreie Überweisung.
 * Strategie: Sperrreihenfolge nach Kontonummer (immer erst das Konto mit dem
 * kleineren Index). Damit gibt es keinen Zyklus im Wartegraph: Wer ein Konto
 * mit Nummer i hält, wartet nur auf Konten mit Nummer > i. Ein Zyklus
 * (A wartet auf B, B wartet auf A) würde eine Ordnung mit i < j < i erfordern.
 * Prüfung und beide Buchungen liegen im selben kritischen Abschnitt.
 *
 * @param bank Die Bank.
 * @param p    Auszuführender Vorschlag.
 * @return true, wenn gebucht wurde; false bei fehlender Deckung.
 */
bool transfer(Bank& bank, const TransferProposal& p) {
    Account& from = bank.accounts[p.from];
    Account& to = bank.accounts[p.to];
    LockGuard lockFirst(bank.accounts[std::min(p.from, p.to)].mutex);
    LockGuard lockSecond(bank.accounts[std::max(p.from, p.to)].mutex);

    if (from.balance < p.amount)
        return false;
    from.balance -= p.amount;
    to.balance += p.amount;
    return true;
}

/**
 * Daten eines Überweisungs-Threads inklusive Statistik.
 */
struct TransferThread {
    Bank* bank;
    int id;
    int proposalCount;
    long long successful;
    long long rejected;
};

/**
 * Führt proposalCount zufällige Überweisungen aus (Seed aus Threadnummer).
 *
 * @param arg Zeiger auf TransferThread.
 * @return nullptr.
 */
void* transferWorker(void* arg) {
    TransferThread* me = static_cast<TransferThread*>(arg);
    std::mt19937_64 rng(1000 + me->id);  // fester Seed aus der Threadnummer
    int accountCount = static_cast<int>(me->bank->accounts.size());

    for (int i = 0; i < me->proposalCount; i++) {
        TransferProposal p = nextProposal(rng, accountCount);
        if (transfer(*me->bank, p))
            me->successful++;
        else
            me->rejected++;
    }
    return nullptr;
}

/**
 * Konsistente Gesamtübersicht bei laufenden Transfers: Alle Konten in
 * aufsteigender Reihenfolge sperren (dieselbe Ordnung wie bei transfer, also
 * kein Deadlock), summieren, wieder freigeben. Solange alle Mutexe gehalten
 * werden, läuft keine Überweisung, der Schnappschuss ist also konsistent.
 *
 * @param bank Die Bank.
 * @return Summe aller Guthaben.
 */
long long lockedTotal(Bank& bank) {
    long long sum = 0;
    for (Account& account : bank.accounts)
        account.mutex.lock();
    for (Account& account : bank.accounts)
        sum += account.balance;
    for (size_t i = bank.accounts.size(); i-- > 0;)
        bank.accounts[i].mutex.unlock();
    return sum;
}

/**
 * Daten eines Threads der Deadlock-Demonstration.
 */
struct DeadlockThread {
    Mutex* first;
    Mutex* second;
    Barrier* barrier;
    bool deadlocked;  ///< true, wenn das zweite Konto nicht erworben wurde
};

/**
 * Sperrt first, wartet an der Barriere und versucht dann second mit Timeout.
 *
 * @param arg Zeiger auf DeadlockThread.
 * @return nullptr.
 */
void* deadlockWorker(void* arg) {
    DeadlockThread* me = static_cast<DeadlockThread*>(arg);

    me->first->lock();
    me->barrier->wait();  // beide halten jetzt ihr erstes Konto

    if (me->second->timedLock(1000))
        me->second->unlock();
    else
        me->deadlocked = true;

    me->barrier->wait();  // erst loslassen, wenn beide Versuche beendet sind
    me->first->unlock();
    return nullptr;
}

/**
 * Ergebnis der Deadlock-Demonstration; wird erst nach der Zeitmessung ausgegeben.
 */
struct DeadlockResult {
    bool aDeadlocked;  ///< Thread A (0->1) lief in den Timeout
    bool bDeadlocked;  ///< Thread B (1->0) lief in den Timeout

    void print() const {
        std::cout << "Thread A (0->1): " << (aDeadlocked ? "Timeout" : "beide Konten erworben")
                  << ", Thread B (1->0): " << (bDeadlocked ? "Timeout" : "beide Konten erworben")
                  << " (erwartet: beide Timeout)\n";
    }
};

/**
 * Deadlock-Demonstration mit ungeeigneter Reihenfolge.
 * Thread A sperrt Konto 0 dann 1, Thread B sperrt Konto 1 dann 0. Die Barriere
 * garantiert, dass beide ihr erstes Konto halten, bevor sie das zweite anfordern,
 * der Deadlock tritt also deterministisch auf. Damit das Programm nicht hängen
 * bleibt, wird das zweite Konto mit pthread_mutex_timedlock angefordert. Das
 * Timeout dient nur dazu, den Deadlock zu erkennen und aufzulösen.
 *
 * @return Welche Threads in den Timeout gelaufen sind (erwartet: beide).
 */
DeadlockResult demonstrateDeadlock() {
    Mutex accountA, accountB;
    Barrier barrier(2);

    std::vector<DeadlockThread> threads = {{&accountA, &accountB, &barrier, false},
                                           {&accountB, &accountA, &barrier, false}};
    joinAll(spawn(deadlockWorker, threads));
    return {threads[0].deadlocked, threads[1].deadlocked};
}

/**
 * Rohdaten eines Überweisungslaufs. Endsumme und negative Konten werden erst
 * bei der Ausgabe nach der Zeitmessung berechnet.
 */
struct TransferResult {
    std::vector<long long> balances;  ///< Endguthaben (nach dem Join kopiert)
    long long expectedTotal;          ///< Konten * Startguthaben
    int badSnapshots;                 ///< falsche Gesamtübersichten während der Transfers
    long long successful;             ///< gebuchte Überweisungen
    long long rejected;               ///< mangels Deckung abgelehnte Überweisungen

    /// Prüft die Invarianten (Endsumme, keine negativen Konten) und gibt sie aus.
    void print() const {
        long long total = 0, negative = 0;
        for (long long balance : balances) {
            total += balance;
            if (balance < 0)
                negative++;
        }
        std::cout << "Summe: " << total << " (erwartet: " << expectedTotal
                  << "), negative Konten: " << negative << ", falsche Übersichten: "
                  << badSnapshots << "/" << SNAPSHOTS << ", vorgeschlagen "
                  << successful + rejected << " (erfolgreich " << successful
                  << ", mangels Deckung abgelehnt " << rejected << ")\n";
    }
};

/**
 * Führt einen Überweisungslauf aus.
 *
 * @param threadCount   Anzahl Threads.
 * @param accountCount  Anzahl Konten (mindestens 2).
 * @param proposalCount Überweisungsvorschläge pro Thread.
 * @return Rohdaten für die Prüfung der Invarianten (Endsumme, keine negativen
 *         Konten, keine falschen Gesamtübersichten) und die Zähler.
 */
TransferResult runTransfers(int threadCount, int accountCount, int proposalCount) {
    Bank bank(accountCount, INITIAL_BALANCE);
    long long expectedTotal = static_cast<long long>(accountCount) * INITIAL_BALANCE;

    std::vector<TransferThread> locals(threadCount);
    for (int i = 0; i < threadCount; i++)
        locals[i] = {&bank, i, proposalCount, 0, 0};
    std::vector<pthread_t> threads = spawn(transferWorker, locals);

    // Konsistente Gesamtübersicht, während die Transfers noch laufen
    int badSnapshots = 0;
    for (int i = 0; i < SNAPSHOTS; i++) {
        if (lockedTotal(bank) != expectedTotal)
            badSnapshots++;
    }
    joinAll(threads);

    // Nach dem Join laufen keine Transfers mehr (pthread_join garantiert die
    // Sichtbarkeit); Endguthaben nur kopieren, die Invarianten werden nach der
    // Zeitmessung bei der Ausgabe geprüft.
    TransferResult result{{}, expectedTotal, badSnapshots, 0, 0};
    result.balances.reserve(bank.accounts.size());
    for (const Account& account : bank.accounts)
        result.balances.push_back(account.balance);
    for (const TransferThread& t : locals) {
        result.successful += t.successful;
        result.rejected += t.rejected;
    }
    return result;
}

/**
 * Führt die Überweisungen wiederholt aus und misst sie, oder zeigt mit
 * --deadlock den Deadlock bei ungeeigneter Sperrreihenfolge.
 *
 * @return 0 (1 nur bei falschem Aufruf).
 */
int main(int argc, char* argv[]) {
    int repetitions = takeRepetitions(argc, argv);
    if (argc == 2 && std::string(argv[1]) == "--deadlock") {
        Measurement measurement("Deadlock-Demo (Sperrreihenfolge 0->1 gegen 1->0)", repetitions);
        measurement.execute(demonstrateDeadlock);
        measurement.printSummary();
        return 0;
    }
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0]
                  << " <Threadzahl> <Konten> <Überweisungen pro Thread> [-r <Wiederholungen>]\n"
                  << "       " << argv[0] << " --deadlock [-r <Wiederholungen>]\n";
        return 1;
    }
    int threadCount = parseNumber(argv[1]);
    int accountCount = parseNumber(argv[2]);
    int proposalCount = parseNumber(argv[3]);
    require(accountCount >= 2, "mindestens 2 Konten");

    std::ostringstream name;
    name << "Threads=" << threadCount << " Konten=" << accountCount
         << " Überweisungen/Thread=" << proposalCount;
    Measurement measurement(name.str(), repetitions);
    measurement.execute([&] { return runTransfers(threadCount, accountCount, proposalCount); });
    measurement.printSummary();
    return 0;
}
