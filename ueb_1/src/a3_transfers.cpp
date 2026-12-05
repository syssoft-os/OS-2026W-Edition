#include <iostream>
#include <string>
#include <vector>
#include <random>
#include <pthread.h>

#include "experiment_runner.h"
#include "helpers.h"

using namespace std;

const int INITIAL_BALANCE = 1000;

struct Account
{
    int id;
    int balance;
    pthread_mutex_t mutex;
};

vector<Account> bank;

bool canDeduct( int balance, int toDeduct ) 
{
    return toDeduct <= balance;
}

void accountInit( Account *a, int id, int balance )
{
    a->id = id;
    a->balance = balance;
    check( pthread_mutex_init( &a->mutex, NULL ), "pthread_mutex_init" );
}

void accountDestroy( Account *a )
{
    check( pthread_mutex_destroy( &a->mutex ), "pthread_mutex_destroy" );
}

bool accountDeduct( Account *a, int amount )
{
    // only allow deduction if balance is sufficient 
    if ( !canDeduct( a->balance, amount )) 
    {
        return false;
    }

    a->balance -= amount;
    return true;
}

void accountAdd( Account *a, int amount )
{
    a->balance += amount;
}

// obtain both account mutexes, lock them, deduct money from sender, add money to receiver, unlock both mutexes
bool transfer( Account *sender, Account *receiver, int amount )
{
    // the account with the smaller id is always locked first then the other account.
    Account *first = sender->id < receiver->id ? sender : receiver;
    Account *second = sender->id < receiver->id ? receiver : sender;

    // obtain the mutexes and lock them
    check( pthread_mutex_lock( &first->mutex ), "pthread_mutex_lock" );
    check( pthread_mutex_lock( &second->mutex ), "pthread_mutex_lock" );

    // safe space starts
    bool ok = accountDeduct( sender, amount );
    if ( ok )
    {
        accountAdd( receiver, amount );
    }
    // safe space ends
    
    // unlock mutexes
    check( pthread_mutex_unlock( &first->mutex ), "pthread_mutex_unlock" );
    check( pthread_mutex_unlock( &second->mutex ), "pthread_mutex_unlock" );
    return ok;
}

// WRONG on purpose: locks sender first, then receiver
// thread 1 does 0 -> 1 (holds 0, waits for 1), thread 2 does 1 -> 0 (holds 1, waits for 0) -> deadlock
bool transferUnordered( Account *sender, Account *receiver, int amount )
{
    check( pthread_mutex_lock( &sender->mutex ), "pthread_mutex_lock" );
    check( pthread_mutex_lock( &receiver->mutex ), "pthread_mutex_lock" );

    bool ok = accountDeduct( sender, amount );
    if ( ok )
    {
        accountAdd( receiver, amount );
    }

    check( pthread_mutex_unlock( &receiver->mutex ), "pthread_mutex_unlock" );
    check( pthread_mutex_unlock( &sender->mutex ), "pthread_mutex_unlock" );
    return ok;
}

// consistent total while transfers are still running: lock ALL accounts in the same id order as transfer() -> no deadlock with running transfers, and no transfer can be half done while we sum up
long long totalBalanceSnapshot()
{
    for ( size_t i = 0; i < bank.size(); ++i )
    {
        check( pthread_mutex_lock( &bank[i].mutex ), "pthread_mutex_lock" );
    }

    long long total = 0;
    for ( size_t i = 0; i < bank.size(); ++i )
    {
        total += bank[i].balance;
    }

    for ( size_t i = bank.size(); i > 0; --i )
    {
        check( pthread_mutex_unlock( &bank[i - 1].mutex ), "pthread_mutex_unlock" );
    }

    return total;
}

struct TransferArgs
{
    int threadId;
    int proposals;          // fixed number of transfer proposals for this thread
    bool ordered;           // true = transfer(), false = transferUnordered()
    long long succeeded;    // only written by this thread
    long long rejected;     // only written by this thread
};

void *transferWorker( void *args )
{
    TransferArgs *t = static_cast<TransferArgs*>( args );

    // own generator per thread with a fixed seed derived from the thread number
    mt19937 rng( t->threadId + 1 );

    int numAccounts = bank.size();
    uniform_int_distribution<int> pickSender( 0, numAccounts - 1 );
    uniform_int_distribution<int> pickOther( 0, numAccounts - 2 );
    uniform_int_distribution<int> pickAmount( 1, INITIAL_BALANCE );

    for ( int i = 0; i < t->proposals; ++i )
    {
        int from = pickSender( rng );
        int to = pickOther( rng );
        if ( to >= from )
        {
            // skip the sender -> two different accounts
            to++;
        }
        int amount = pickAmount( rng );

        bool ok = t->ordered ? transfer( &bank[from], &bank[to], amount )
                             : transferUnordered( &bank[from], &bank[to], amount );

        if ( ok )
            t->succeeded++;
        else
            t->rejected++;
    }

    return NULL;
}

struct RunResult
{
    long long succeeded;
    long long rejected;
    bool invariantsOk;
};

// runs one setup; if showSnapshot is set the main thread prints a consistent total while the workers run
RunResult runTransfers( int numThreads, int proposals, int numAccounts, bool ordered, bool showSnapshot )
{
    bank = vector<Account>( numAccounts );
    for ( int i = 0; i < numAccounts; ++i )
    {
        accountInit( &bank[i], i, INITIAL_BALANCE );
    }
    long long expectedTotal = static_cast<long long>( numAccounts ) * INITIAL_BALANCE;

    vector<pthread_t> threads( numThreads );
    vector<TransferArgs> args( numThreads );

    for ( int n = 0; n < numThreads; ++n )
    {
        args[n] = { n, proposals, ordered, 0, 0 };
        check( pthread_create( &threads[n], NULL, transferWorker, &args[n] ), "pthread_create" );
    }

    if ( showSnapshot )
    {
        cout << "Snapshot while running: " << totalBalanceSnapshot() << endl;
    }

    for ( int n = 0; n < numThreads; ++n )
    {
        check( pthread_join( threads[n], NULL ), "pthread_join" );
    }

    // after the joins no locks are needed: join makes all writes of the workers visible here
    RunResult r = { 0, 0, true };
    for ( int n = 0; n < numThreads; ++n )
    {
        r.succeeded += args[n].succeeded;
        r.rejected += args[n].rejected;
    }

    long long total = 0;
    for ( int i = 0; i < numAccounts; ++i )
    {
        if ( bank[i].balance < 0 )
            r.invariantsOk = false;
        total += bank[i].balance;
    }
    if ( total != expectedTotal )
        r.invariantsOk = false;

    for ( int i = 0; i < numAccounts; ++i )
    {
        accountDestroy( &bank[i] );
    }

    return r;
}

// returns #proposals handled if all invariants hold, otherwise -1 -> the runner compares against t * n
long long runVariant( int numThreads, int proposals, int numAccounts )
{
    RunResult r = runTransfers( numThreads, proposals, numAccounts, true, false );
    return r.invariantsOk ? r.succeeded + r.rejected : -1;
}

int runExperiments( int iterations, int repetitions, const std::string &reportPath )
{
    ExperimentRunner runner( repetitions, iterations, { 1, 2, 4, 8, 16 } );

    // few accounts = high contention on the same mutexes, many accounts = little contention
    runner.addVariant( "acc=2",    []( int t, int n ) { return runVariant( t, n, 2 ); } );
    runner.addVariant( "acc=16",   []( int t, int n ) { return runVariant( t, n, 16 ); } );
    runner.addVariant( "acc=128",   []( int t, int n ) { return runVariant( t, n, 128 ); } );
    runner.addVariant( "acc=1024", []( int t, int n ) { return runVariant( t, n, 1024 ); } );

    runner.run();
    runner.report();

    bool written = runner.writeReport( reportPath );
    if ( written )
        cout << "\nReport written to " << reportPath << endl;
    else
        cerr << "\nCould not write " << reportPath << endl;

    return written ? 0 : 1;
}

int main( int argc, char *argv[] )
{
    // usage: a3_transfers --experiments [proposals per thread] [repetitions] [report path]
    // the default report path assumes the program is started from ueb_1/src
    if ( argc > 1 && std::string( argv[1] ) == "--experiments" )
    {
        int iterations = argc > 2 ? std::stoi( argv[2] ) : 10000;
        int repetitions = argc > 3 ? std::stoi( argv[3] ) : 10;
        std::string reportPath = argc > 4 ? argv[4] : "../out/a3_report.txt";
        return runExperiments( iterations, repetitions, reportPath );
    }

    // usage: a3_transfers --deadlock
    // 2 accounts, 4 threads, sender-first locking -> almost always hangs, stop with Ctrl+C
    if ( argc > 1 && std::string( argv[1] ) == "--deadlock" )
    {
        cout << "Transfers WITHOUT lock order on 2 accounts with 4 threads." << endl;
        cout << "If nothing happens now, the threads are deadlocked (Ctrl+C to stop)." << endl;
        runTransfers( 4, 1000000, 2, false, false );
        cout << "Finished without deadlock this time (it is still possible)." << endl;
        return 0;
    }
    // manual code from here on
    int numThreads, iterations, accounts;

    cout << "How many Threads do you want? ";
    cin >> numThreads;

    cout << "How many iterations do you want? ";
    cin >> iterations;

    cout << "How many Accounts do you want? ";
    cin >> accounts;

    cout << "\nProposals should be #threads * #iterations = " << numThreads * iterations << endl;
    cout << "Total should stay #accounts * " << INITIAL_BALANCE << " = "
         << static_cast<long long>( accounts ) * INITIAL_BALANCE << endl;

    RunResult r = runTransfers( numThreads, iterations, accounts, true, true );

    cout << "\nSucceeded: " << r.succeeded << ", rejected: " << r.rejected
         << ", sum: " << r.succeeded + r.rejected << endl;
    cout << "Invariants (total kept, no negative balance): " << ( r.invariantsOk ? "OK" : "WRONG" ) << endl;

    return 0;
}