#include <iostream>
#include <string>
#include <vector>
#include <pthread.h>
#include <time.h>
#include <random>
#include <atomic>
#include <fstream>

#include "experiment_runner.h"
#include "helpers.h"

using namespace std;

// ---------- part A: Spinlock ----------

struct Spinlock
{
    atomic<bool> locked{ false };
};

void spinLock( Spinlock *s )
{
    // exchange sets true and returns the old value in one indivisible step
    // old value false -> we got the lock, true -> somebody else has it, try again
    while ( s->locked.exchange( true ) ) {}
}

void spinUnlock( Spinlock *s )
{
    s->locked.store( false );
}

Spinlock spin;
long long counter = 0;
int iterations;

void *incrementWithSpinlock( void * )
{
    for ( int i = 0; i < iterations; ++i )
    {
        spinLock( &spin );
        counter++;
        spinUnlock( &spin );
    }
    return NULL;
}

// mutex counter from task 1, for the comparison in part C
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

void *incrementWithMutex( void * )
{
    for ( int i = 0; i < iterations; ++i )
    {
        check( pthread_mutex_lock( &mutex ), "pthread_mutex_lock" );
        counter++;
        check( pthread_mutex_unlock( &mutex ), "pthread_mutex_unlock" );
    }
    return NULL;
}

long long runCounter( int threads, int n, void *(*increment)( void * ) )
{
    counter = 0;
    iterations = n;
    createThreads( &threads, increment );
    return counter;
}

// ---------- part B: spin barrier ----------

struct SpinBarrier
{
    int total;                          // fixed number of participants
    atomic<int> arrived{ 0 };           // arrived in the current round
    atomic<unsigned long> round{ 0 };   // +1 every time the barrier opens
};

void spinBarrierInit( SpinBarrier *b, int total )
{
    b->total = total;
    b->arrived.store( 0 );
    b->round.store( 0 );
}

void spinBarrierWait( SpinBarrier *b )
{
    // read the round BEFORE arriving: it cannot change until we have arrived ourselves
    unsigned long myRound = b->round.load();

    // fetch_add returns the old value -> old + 1 is our arrival number
    if ( b->arrived.fetch_add( 1 ) + 1 == b->total )
    {
        // last one: FIRST reset the counter, THEN open the barrier
        b->arrived.store( 0 );
        b->round.store( myRound + 1 );
    }
    else
    {
        while ( b->round.load() == myRound )
        {
        }
    }
}

// grid as in task 4, only the barrier can be switched
int gridSize;               // rows = columns, boundary included
int gridIterations;
int gridThreads;
vector<double> bufferA, bufferB;
double *src;                // u(k), only read
double *dst;                // u(k+1), each thread writes only its own rows
bool useSpin;               // true = spin barrier, false = blocking barrier from task 4
bool unevenWork;            // true = thread 0 does UNEVEN_FACTOR times the work of the others
const int UNEVEN_FACTOR = 4;
SpinBarrier spinBarrier;
Barrier blockingBarrier;

void gridBarrier()
{
    if ( useSpin )
        spinBarrierWait( &spinBarrier );
    else
        barrierWait( &blockingBarrier );
}

void *gridWorker( void *arg )
{
    long id = (intptr_t)arg;

    // inner rows 1 .. n-2 split into blocks, with more threads than rows some blocks are empty
    int inner = gridSize - 2;
    int rowBegin = 1 + id * inner / gridThreads;
    int rowEnd = 1 + ( id + 1 ) * inner / gridThreads;

    // uneven: thread 0 computes its rows several times, same values, just more work
    int repeat = ( unevenWork && id == 0 ) ? UNEVEN_FACTOR : 1;

    for ( int k = 0; k < gridIterations; ++k )
    {
        for ( int i = 0; i < repeat; ++i )
        {
            computeRows( src, dst, gridSize, rowBegin, rowEnd );
        }

        // all rows of dst are written
        gridBarrier();

        if ( id == 0 )
        {
            swap( src, dst );
        }

        // swap is done, next iteration may start
        gridBarrier();
    }

    return NULL;
}

// result is in src afterwards
void parallelGrid( int n, int iterations, int threads, bool spinning, bool uneven )
{
    gridSize = n;
    gridIterations = iterations;
    gridThreads = threads;
    useSpin = spinning;
    unevenWork = uneven;
    initGrid( bufferA, n );
    initGrid( bufferB, n );
    src = bufferA.data();
    dst = bufferB.data();

    spinBarrierInit( &spinBarrier, threads );
    barrierInit( &blockingBarrier, threads );
    createThreads( &gridThreads, gridWorker );
    barrierDestroy( &blockingBarrier );
}

// ---------- part C: measurements ----------

const int REPETITIONS = 5;

// runs a variant REPETITIONS times, run() does one complete run and returns true if the result is correct
// writes correct runs, then median/min/max of wall time and of process cpu time
void measure( ostream &out, const string &name, int threads, function<bool()> run )
{
    vector<double> wall, cpu;
    int correct = 0;

    for ( int rep = 0; rep < REPETITIONS; ++rep )
    {
        double wallStart = clockMs( CLOCK_MONOTONIC );
        double cpuStart = clockMs( CLOCK_PROCESS_CPUTIME_ID );
        if ( run() )
        {
            correct++;
        }
        cpu.push_back( clockMs( CLOCK_PROCESS_CPUTIME_ID ) - cpuStart );
        wall.push_back( clockMs( CLOCK_MONOTONIC ) - wallStart );
    }

    out << name << "\t" << threads << "\t" << correct << "/" << REPETITIONS << "\t";
    writeTimes( out, wall );
    out << "\t";
    writeTimes( out, cpu );
    out << "\n";
}

int main()
{
    const int ITERATIONS = 1000000;
    const int GRID_ITERATIONS = 200;
    const double TOLERANCE = 1e-9;
    vector<int> threadCounts = { 1, 2, 4, 8, 16, 32 };
    vector<int> cThreads = { 2, 4, 8, 16 };

    ofstream out( "../out/a5_report.txt" );

    // part A: counter must be threads * iterations
    out << "Part A, spinlock counter, " << ITERATIONS << " iterations per thread\n";
    out << "threads\tcounter\texpected\n";
    for ( int threads : threadCounts )
    {
        long long result = runCounter( threads, ITERATIONS, incrementWithSpinlock );
        long long expected = (long long)threads * ITERATIONS;
        out << threads << "\t" << result << "\t" << expected << ( result == expected ? "\n" : "\tWRONG\n" );
    }

    // part B: spin barrier grid must match the sequential reference
    // size 8: many short rounds, some threads without rows; 1 thread = single participant
    out << "\nPart B, spin barrier grid, " << GRID_ITERATIONS << " iterations, tolerance " << TOLERANCE << "\n";
    out << "size\tthreads\tmaxDiff\n";
    for ( int n : { 8, 256 } )
    {
        vector<double> reference = sequentialGrid( n, GRID_ITERATIONS );
        for ( int threads : { 1, 2, 4, 8 } )
        {
            parallelGrid( n, GRID_ITERATIONS, threads, true, false );
            double diff = maxDiff( src, reference );
            out << n << "\t" << threads << "\t" << diff << ( diff <= TOLERANCE ? "\n" : "\tWRONG\n" );
        }
    }

    // part C: times in ms, correct = result matches the reference
    out << "\nPart C, " << REPETITIONS << " repetitions, times in ms\n";
    out << "variant\tthreads\tcorrect\twall median\tmin\tmax\tcpu median\tmin\tmax\n";

    // spinlock vs. mutex counter, result must be threads * iterations
    for ( int threads : cThreads )
    {
        long long expected = (long long)threads * ITERATIONS;
        measure( out, "counter mutex", threads, [&]() { return runCounter( threads, ITERATIONS, incrementWithMutex ) == expected; } );
        measure( out, "counter spin", threads, [&]() { return runCounter( threads, ITERATIONS, incrementWithSpinlock ) == expected; } );
    }

    // spin vs. blocking barrier: short (64) and long (1024) phases, even and uneven work
    for ( int n : { 64, 1024 } )
    {
        vector<double> reference = sequentialGrid( n, GRID_ITERATIONS );
        string phase = n == 64 ? "short" : "long";

        for ( bool uneven : { false, true } )
        {
            string work = uneven ? "uneven" : "even";

            for ( int threads : cThreads )
            {
                for ( bool spinning : { false, true } )
                {
                    string name = string( spinning ? "spin" : "block" ) + " " + phase + " " + work;
                    measure( out, name, threads, [&]() {
                        parallelGrid( n, GRID_ITERATIONS, threads, spinning, uneven );
                        return maxDiff( src, reference ) <= TOLERANCE;
                    } );
                }
            }
        }
    }

    check( pthread_mutex_destroy( &mutex ), "pthread_mutex_destroy" );

    cout << "Report written to ../out/a5_report.txt" << endl;
    return 0;
}