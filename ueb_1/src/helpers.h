#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <pthread.h>
#include <cmath>
#include <time.h>

using namespace std;

// every pthread call returns 0 on success, otherwise we stop right away
void check( int returnCode, const char *what )
{
    if ( returnCode != 0 )
    {
        cerr << what << " failed with code " << returnCode << endl;
        exit( 1 );
    }
}

// starts numThreads threads with ids 0 .. numThreads - 1 as argument and waits for all of them
void createThreads( int *numThreads, void *(*function)( void * ) )
{
    pthread_t threads[*numThreads];

    for ( long n = 0; n < *numThreads; ++n )
    {
        check( pthread_create( &threads[n], NULL, function, (void *)(intptr_t)n ), "pthread_create" );
    }

    // destroy threads after they have finished
    for ( long n = 0; n < *numThreads; ++n )
    {
        check( pthread_join( threads[n], NULL ), "pthread_join" );
    }
}

// current time in milliseconds, only differences are meaningful
double nowMs()
{
    return chrono::duration<double, milli>( chrono::steady_clock::now().time_since_epoch() ).count();
}

double median( vector<double> values )
{
    sort( values.begin(), values.end() );
    size_t n = values.size();
    return n % 2 == 1 ? values[n / 2] : ( values[n / 2 - 1] + values[n / 2] ) / 2.0;
}

// writes median, min and max of repeated measurements separated by tabs
void writeTimes( ostream &out, vector<double> times )
{
    sort( times.begin(), times.end() );
    out << median( times ) << "\t" << times.front() << "\t" << times.back();
}

// largest difference between a result and the reference
double maxDiff( const double *result, const vector<double> &reference )
{
    double worst = 0.0;
    for ( size_t i = 0; i < reference.size(); ++i )
    {
        worst = max( worst, fabs( result[i] - reference[i] ) );
    }
    return worst;
}

// reads a POSIX clock in milliseconds: CLOCK_MONOTONIC = wall time, CLOCK_PROCESS_CPUTIME_ID = cpu time of all threads
double clockMs( clockid_t clock )
{
    struct timespec ts;
    clock_gettime( clock, &ts );
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

// ---------- Barrier ----------
struct Barrier
{
    pthread_mutex_t mutex;
    pthread_cond_t participants;

    int total;
    int arrived;
    unsigned long round;
};

void barrierInit( Barrier *b, int total ) 
{
    b->total = total;
    b->arrived = 0;
    b->round = 0;

    check( pthread_mutex_init( &b->mutex, NULL ), "pthread_mutex_init");
    check( pthread_cond_init( &b->participants, NULL ), "pthread_cond_init");
}

void barrierDestroy( Barrier *b )
{
    check( pthread_cond_destroy( &b->participants ), "pthread_cond_destroy" );
    check( pthread_mutex_destroy( &b->mutex ), "pthread_mutex_destroy" );
}

void barrierWait( Barrier *b )
{
    check( pthread_mutex_lock( &b->mutex ), "pthread_mutex_lock" );

    unsigned long myRound = b->round;
    b->arrived++;

    if ( b->arrived == b->total )
    {
        // last one: reset for the next round and wake everybody
        b->arrived = 0;
        b->round++;
        check( pthread_cond_broadcast( &b->participants ), "pthread_cond_broadcast" );
    }
    else
    {
        // wait for the round number to change, fast threads may already count for the next round
        while ( b->round == myRound )
        {
            check( pthread_cond_wait( &b->participants, &b->mutex ), "pthread_cond_wait" );
        }
    }

    check( pthread_mutex_unlock( &b->mutex ), "pthread_mutex_unlock" );
}

// --------- Grid helpers ----------
// constant boundary: top row 100, everything else 0
void initGrid( vector<double> &g, int n )
{
    g.assign( n * n, 0.0 );
    for ( int c = 0; c < n; ++c )
    {
        g[c] = 100.0;
    }
}

void computeRows( const double *in, double *out, int n, int rowBegin, int rowEnd )
{
    for ( int r = rowBegin; r < rowEnd; ++r )
    {
        for ( int c = 1; c < n - 1; ++c )
        {
            out[r * n + c] = ( in[( r - 1 ) * n + c] + in[( r + 1 ) * n + c] + in[r * n + c - 1] + in[r * n + c + 1] ) / 4.0;
        }
    }
}

vector<double> sequentialGrid( int n, int iterations )
{
    vector<double> a, b;
    initGrid( a, n );
    initGrid( b, n );

    for ( int k = 0; k < iterations; ++k )
    {
        computeRows( a.data(), b.data(), n, 1, n - 1 );
        swap( a, b );
    }
    return a;
}