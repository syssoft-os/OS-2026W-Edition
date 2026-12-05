#include <iostream>
#include <string>
#include <pthread.h>

#include "experiment_runner.h"

using namespace std;

// used reference https://www.cs.cmu.edu/afs/cs/academic/class/15492-f07/www/pthreads.html

// globally shared resources
int counter = 0;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

// function to be executed by the thread -> increment the counter n-times
void *incrementCounterUnprotected ( void *iterations )
{   
    int* iterationCount = static_cast<int*>( iterations );

    for ( int i = 0; i < *iterationCount; ++i ) 
    {
        counter++;
    };

    return NULL;
}

void *incrementCounterWithMutex ( void *iterations )
{
    int* iterationCount = static_cast<int*>( iterations );

    // scoped the lock wrong the first time by locking the entire loop
    for ( int i = 0; i < *iterationCount; ++i ) 
    {
        pthread_mutex_lock( &mutex );
        counter++;
        pthread_mutex_unlock( &mutex );
    };

    return NULL;
}

void *incrementCounterWithSafeJoin ( void *iterations )
{
    int *iterationCount = static_cast<int*>( iterations );
    int localCounter = 0;

    for ( int i = 0; i < *iterationCount; ++i ) 
    {
        localCounter++;
    };

    return new int(localCounter);
}

void createThreads( int *numThreads, int *iterations, int experiment )
{
    // originally i had int threads[numThreads] but chatgpt explained that this would only store the return code instead of the thread handle 
    pthread_t threads[*numThreads];

    for ( int n = 0; n < *numThreads; ++n )
    {
        // we dont care about the return value of the thread so we do not need to store it
        //threads[n] = pthread_create( &thread, NULL, *incrementCounter, &args );

        // instead we create threads directly
        switch ( experiment )
        {
            case 1:
                pthread_create( &threads[n], NULL, *incrementCounterUnprotected, iterations );
                break;
            case 2:
                pthread_create( &threads[n], NULL, *incrementCounterWithMutex, iterations );
                break;
            case 3:
                pthread_create( &threads[n], NULL, *incrementCounterWithSafeJoin, iterations );
                break;
        }

        // i had joining here first but this is a flaw since each thread is created and executed sequentially -> no race condition because each thread finishes before the next thread even starts
        // pthread_join( thread, NULL );
    };

    // joining happens only after all threads have been created
    switch ( experiment )
    {
        // join as usual for unprotected and mutex
        case 1:
        case 2:
            for ( int n = 0; n < *numThreads; n++ )
            {
                pthread_join( threads[n], NULL );
            }
            break;
        // collect localCounters for safe join
        case 3:
            for ( int n = 0; n < *numThreads; n++ )
            {
                // collect counters from each thread
                void *result;
                pthread_join( threads[n], &result );

                // need to cast the pointer to int
                counter += *static_cast<int*>( result );
                delete static_cast<int*>(result);
            }
            break;
    }
}

// resets the counter, runs one variant and returns the final counter value
long long runVariant( int experiment, int numThreads, int iterations )
{
    counter = 0;
    createThreads( &numThreads, &iterations, experiment );
    return counter;
}

int runExperiments( int iterations, int repetitions, const std::string &reportPath )
{
    ExperimentRunner runner( repetitions, iterations, { 1, 2, 4, 8, 16 } );

    runner.addVariant( "unprotected", []( int t, int n ) { return runVariant( 1, t, n ); }, false );
    runner.addVariant( "mutex",       []( int t, int n ) { return runVariant( 2, t, n ); } );
    runner.addVariant( "local+join",  []( int t, int n ) { return runVariant( 3, t, n ); } );

    runner.run();
    runner.report();

    bool written = runner.writeReport( reportPath );
    if ( written )
        cout << "\nReport written to " << reportPath << endl;
    else
        cerr << "\nCould not write " << reportPath << endl;

    pthread_mutex_destroy( &mutex );
    return written ? 0 : 1;
}

int main( int argc, char *argv[] )
{
    // usage: a1_counter --experiments [iterations] [repetitions] [report path]
    // the default report path assumes the program is started from ueb_1/src
    if ( argc > 1 && std::string( argv[1] ) == "--experiments" )
    {
        int iterations = argc > 2 ? std::stoi( argv[2] ) : 1000000;
        int repetitions = argc > 3 ? std::stoi( argv[3] ) : 10;
        std::string reportPath = argc > 4 ? argv[4] : "../out/a1_report.txt";
        return runExperiments( iterations, repetitions, reportPath );
    }

    // manual code from here on
    int numThreads, iterations;

    cout << "How many Threads do you want? ";
    cin >> numThreads;

    cout << "How many iterations do you want? ";
    cin >> iterations;

    cout << "\nCounter should be #threads * #iterations = " << numThreads * iterations << endl;

    // Access the counter unprotected
    cout << "\nAccessing the counter unprotected." << endl;
    createThreads( &numThreads, &iterations, 1 );
    cout << "Counter is: " << counter << endl;
    // cleanup
    counter = 0;

    // Access the counter with Mutex
    cout << "\nAccessing the counter with a Mutex." << endl;
    createThreads( &numThreads, &iterations, 2 );
    cout << "Counter is: " << counter << endl;
    // cleanup
    counter = 0;

    // Access the counter locally
    cout << "\nAccessing the counter locally and then safe joining." << endl;
    createThreads( &numThreads, &iterations, 3 );
    cout << "Counter is: " << counter << endl;
    // cleanup
    counter = 0;

    // final cleanup
    pthread_mutex_destroy( &mutex );
    return 0;
}