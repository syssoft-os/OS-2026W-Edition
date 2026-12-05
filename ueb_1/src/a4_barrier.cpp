#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <pthread.h>
#include <time.h>

#include "helpers.h"

using namespace std;

// ---------- part A: barrier test ----------

Barrier barrier;
int numParticipants;
int numRounds;
bool unevenWork;            // random 0..100 ms before every round
vector<int> arrivals;       // arrivals[r] = threads that reached the barrier in round r
int errors;                 // a thread left round r before all had arrived
pthread_mutex_t testMutex;  // protects arrivals and errors

// work just keeps the thread randomly busy to simulate varying execution times
void *work( void *arg )
{
    long id = (intptr_t)arg;

    // generate a random workload simulated by wait time between 0 and 100 ms
    // thanks claude for the seeding and sleeping :)
    unsigned int seed = time( NULL ) ^ ( id * 2654435761u );

    for ( int r = 0; r < numRounds; ++r )
    {
        if ( unevenWork )
        {
            seed = seed * 1103515245u + 12345u;
            long ms = ( seed >> 16 ) % 101;
            struct timespec ts = { 0, ms * 1000000L };
            nanosleep( &ts, NULL );
        }

        // enter barrier: each thread arrives at the barrier 
        check( pthread_mutex_lock( &testMutex ), "pthread_mutex_lock" );
        arrivals[r]++;
        check( pthread_mutex_unlock( &testMutex ), "pthread_mutex_unlock" );

        barrierWait( &barrier );

        // leave barrier
        check( pthread_mutex_lock( &testMutex ), "pthread_mutex_lock" );
        if ( arrivals[r] != numParticipants )
        {
            errors++;
        }
        check( pthread_mutex_unlock( &testMutex ), "pthread_mutex_unlock" );
    }

    return NULL;
}

// returns the number of early leaves, 0 = correct
int testBarrier( int threads, int rounds, bool uneven )
{
    numParticipants = threads;
    numRounds = rounds;
    unevenWork = uneven;
    arrivals.assign( rounds, 0 );
    errors = 0;

    check( pthread_mutex_init( &testMutex, NULL ), "pthread_mutex_init" );
    barrierInit( &barrier, threads );

    createThreads( &numParticipants, work );

    barrierDestroy( &barrier );
    check( pthread_mutex_destroy( &testMutex ), "pthread_mutex_destroy" );
    return errors;
}

// ---------- part B: grid ----------

int gridSize;               // rows = columns, boundary included
int gridIterations;
int gridThreads;
vector<double> bufferA, bufferB;
double *src;                // u(k), only read
double *dst;                // u(k+1), each thread writes only its own rows
Barrier gridBarrier;

void *gridWorker( void *arg )
{
    long id = (intptr_t)arg;

    // inner rows 1 .. n-2 split into blocks, with more threads than rows some blocks are empty
    int inner = gridSize - 2;
    int rowBegin = 1 + id * inner / gridThreads;
    int rowEnd = 1 + ( id + 1 ) * inner / gridThreads;

    for ( int k = 0; k < gridIterations; ++k )
    {
        computeRows( src, dst, gridSize, rowBegin, rowEnd );

        // all rows of dst are written
        barrierWait( &gridBarrier );

        if ( id == 0 )
        {
            swap( src, dst );
        }

        // swap is done, next iteration may start
        barrierWait( &gridBarrier );
    }

    return NULL;
}

void parallelGrid( int n, int iterations, int threads )
{
    gridSize = n;
    gridIterations = iterations;
    gridThreads = threads;
    initGrid( bufferA, n );
    initGrid( bufferB, n );
    src = bufferA.data();
    dst = bufferB.data();

    barrierInit( &gridBarrier, threads );
    createThreads( &gridThreads, gridWorker );
    barrierDestroy( &gridBarrier );
}

// ---------- experiments ----------

int main() 
{
    const int REPETITIONS = 5;
    const int SHORT_ROUNDS = 10000;
    const int UNEVEN_ROUNDS = 20;
    const int GRID_ITERATIONS = 200;
    const double TOLERANCE = 1e-9;
    vector<int> threadCounts = { 1, 2, 4, 8, 16, 32 };
    vector<int> gridSizes = { 8, 64, 256, 1024 };   // 8 has 6 inner rows -> some threads get none

    ofstream out( "../out/a4_report.txt" );
    if ( !out )
    {
        cerr << "Could not open ../out/a4_report.txt" << endl;
        return 1;
    }

    // part A: errors summed over all repetitions, 0 = no thread ever left a round too early
    out << "Part A, " << REPETITIONS << " repetitions\n";
    out << "test\tthreads\trounds\terrors\n";
    for ( int threads : threadCounts )
    {
        int shortErrors = 0, unevenErrors = 0;
        for ( int rep = 0; rep < REPETITIONS; ++rep )
        {
            shortErrors += testBarrier( threads, SHORT_ROUNDS, false );
            unevenErrors += testBarrier( threads, UNEVEN_ROUNDS, true );
        }
        out << "short\t" << threads << "\t" << SHORT_ROUNDS << "\t" << shortErrors << "\n";
        out << "uneven\t" << threads << "\t" << UNEVEN_ROUNDS << "\t" << unevenErrors << "\n";
    }

    // part B: times in ms, speedup = median sequential / median parallel
    out << "\nPart B, " << GRID_ITERATIONS << " iterations, " << REPETITIONS << " repetitions, tolerance " << TOLERANCE << "\n";
    out << "size\tthreads\tmedian\tmin\tmax\tspeedup\tmaxDiff\n";
    for ( int n : gridSizes )
    {
        vector<double> reference;
        vector<double> seqTimes;
        for ( int rep = 0; rep < REPETITIONS; ++rep )
        {
            double start = nowMs();
            reference = sequentialGrid( n, GRID_ITERATIONS );
            seqTimes.push_back( nowMs() - start );
        }
        out << n << "\tseq\t";
        writeTimes( out, seqTimes );
        out << "\t1\t0\n";

        for ( int threads : threadCounts )
        {
            vector<double> times;
            double worstDiff = 0.0;
            for ( int rep = 0; rep < REPETITIONS; ++rep )
            {
                double start = nowMs();
                parallelGrid( n, GRID_ITERATIONS, threads );
                times.push_back( nowMs() - start );

                for ( size_t i = 0; i < reference.size(); ++i )
                {
                    worstDiff = max( worstDiff, fabs( src[i] - reference[i] ) );
                }
            }
            out << n << "\t" << threads << "\t";
            writeTimes( out, times );
            out << "\t" << median( seqTimes ) / median( times ) << "\t" << worstDiff;
            out << ( worstDiff <= TOLERANCE ? "\n" : "\tWRONG\n" );
        }
    }

    cout << "Report written to ../out/a4_report.txt" << endl;
    return 0;
}