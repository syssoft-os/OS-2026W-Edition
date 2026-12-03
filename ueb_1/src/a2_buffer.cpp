#include <iostream>
#include <string>
#include <vector>
#include <pthread.h>

#include "experiment_runner.h"

using namespace std;

// bounded FIFO buffer as a ring: items are put at tail and taken from head
struct BoundedBuffer
{
    int *items;
    int capacity;
    int head;       // next slot to take from
    int tail;       // next slot to put into
    int count;      // how many items are currently stored
    bool closed;    // set once all producers are done

    pthread_mutex_t mutex;
    pthread_cond_t notFull;     // producers wait here while the buffer is full
    pthread_cond_t notEmpty;    // consumers wait here while the buffer is empty
};

// globally shared buffer, re-initialised for every run
BoundedBuffer buffer;

// every pthread call returns 0 on success, otherwise we stop right away
void check( int returnCode, const char *what )
{
    if ( returnCode != 0 )
    {
        cerr << what << " failed with code " << returnCode << endl;
        exit( 1 );
    }
}

void bufferInit( BoundedBuffer *b, int capacity )
{
    b->items = new int[capacity];
    b->capacity = capacity;
    b->head = 0;
    b->tail = 0;
    b->count = 0;
    b->closed = false;

    check( pthread_mutex_init( &b->mutex, NULL ), "pthread_mutex_init" );
    check( pthread_cond_init( &b->notFull, NULL ), "pthread_cond_init" );
    check( pthread_cond_init( &b->notEmpty, NULL ), "pthread_cond_init" );
}

void bufferDestroy( BoundedBuffer *b )
{
    check( pthread_cond_destroy( &b->notEmpty ), "pthread_cond_destroy" );
    check( pthread_cond_destroy( &b->notFull ), "pthread_cond_destroy" );
    check( pthread_mutex_destroy( &b->mutex ), "pthread_mutex_destroy" );
    delete[] b->items;
}

// returns false if the buffer is already closed -> the item is NOT inserted
bool bufferPut( BoundedBuffer *b, int item )
{
    check( pthread_mutex_lock( &b->mutex ), "pthread_mutex_lock" );

    // wait predicate: "buffer full and still open"
    // has to be a while and not an if: after waking up someone else may have filled the slot again
    // (or the wakeup was spurious), so the condition is checked again with the mutex held
    while ( b->count == b->capacity && !b->closed )
    {
        check( pthread_cond_wait( &b->notFull, &b->mutex ), "pthread_cond_wait" );
    }

    // decision: putting into a closed buffer is rejected
    if ( b->closed )
    {
        check( pthread_mutex_unlock( &b->mutex ), "pthread_mutex_unlock" );
        return false;
    }

    b->items[b->tail] = item;
    b->tail = ( b->tail + 1 ) % b->capacity;
    b->count++;

    // one more item -> wake one waiting consumer
    check( pthread_cond_signal( &b->notEmpty ), "pthread_cond_signal" );
    check( pthread_mutex_unlock( &b->mutex ), "pthread_mutex_unlock" );
    return true;
}

// returns false only if the buffer is closed AND empty -> the consumer can stop
bool bufferTake( BoundedBuffer *b, int *item )
{
    check( pthread_mutex_lock( &b->mutex ), "pthread_mutex_lock" );

    // wait predicate: "buffer empty and still open"
    while ( b->count == 0 && !b->closed )
    {
        check( pthread_cond_wait( &b->notEmpty, &b->mutex ), "pthread_cond_wait" );
    }

    // closed and nothing left -> done
    // closed but items left -> they are still handed out below
    if ( b->count == 0 )
    {
        check( pthread_mutex_unlock( &b->mutex ), "pthread_mutex_unlock" );
        return false;
    }

    *item = b->items[b->head];
    b->head = ( b->head + 1 ) % b->capacity;
    b->count--;

    // one free slot more -> wake one waiting producer
    check( pthread_cond_signal( &b->notFull ), "pthread_cond_signal" );
    check( pthread_mutex_unlock( &b->mutex ), "pthread_mutex_unlock" );
    return true;
}

void bufferClose( BoundedBuffer *b )
{
    check( pthread_mutex_lock( &b->mutex ), "pthread_mutex_lock" );
    b->closed = true;

    // broadcast instead of signal: ALL sleeping consumers have to see the closed flag,
    // otherwise some of them would wait forever on an empty buffer
    check( pthread_cond_broadcast( &b->notEmpty ), "pthread_cond_broadcast" );
    check( pthread_cond_broadcast( &b->notFull ), "pthread_cond_broadcast" );
    check( pthread_mutex_unlock( &b->mutex ), "pthread_mutex_unlock" );
}

// each producer gets its own range of ids -> every id exists exactly once
struct ProducerArgs
{
    int firstId;
    int itemCount;
};

void *producer( void *args )
{
    ProducerArgs *p = static_cast<ProducerArgs*>( args );

    for ( int i = 0; i < p->itemCount; ++i )
    {
        bufferPut( &buffer, p->firstId + i );
    }

    return NULL;
}

// each consumer writes only into its own list -> no shared data while checking
void *consumer( void *takenIds )
{
    vector<int> *taken = static_cast<vector<int>*>( takenIds );
    int item;

    while ( bufferTake( &buffer, &item ) )
    {
        taken->push_back( item );
    }

    return NULL;
}

// runs one producer/consumer setup and returns how many ids were taken exactly once
// if everything is correct this equals producers * itemsPerProducer
long long runBuffer( int capacity, int numProducers, int numConsumers, int itemsPerProducer )
{
    bufferInit( &buffer, capacity );

    vector<pthread_t> producers( numProducers );
    vector<pthread_t> consumers( numConsumers );
    vector<ProducerArgs> producerArgs( numProducers );
    vector<vector<int>> takenIds( numConsumers );

    for ( int c = 0; c < numConsumers; ++c )
    {
        check( pthread_create( &consumers[c], NULL, consumer, &takenIds[c] ), "pthread_create" );
    }

    for ( int p = 0; p < numProducers; ++p )
    {
        producerArgs[p].firstId = p * itemsPerProducer;
        producerArgs[p].itemCount = itemsPerProducer;
        check( pthread_create( &producers[p], NULL, producer, &producerArgs[p] ), "pthread_create" );
    }

    // first wait for all producers, only then close the buffer
    for ( int p = 0; p < numProducers; ++p )
    {
        check( pthread_join( producers[p], NULL ), "pthread_join" );
    }
    bufferClose( &buffer );

    // consumers empty the rest and then terminate on their own
    for ( int c = 0; c < numConsumers; ++c )
    {
        check( pthread_join( consumers[c], NULL ), "pthread_join" );
    }

    bufferDestroy( &buffer );

    // count how often every id was taken
    int totalItems = numProducers * itemsPerProducer;
    vector<int> seen( totalItems, 0 );

    for ( int c = 0; c < numConsumers; ++c )
    {
        for ( int id : takenIds[c] )
        {
            seen[id]++;
        }
    }

    long long exactlyOnce = 0;
    for ( int id = 0; id < totalItems; ++id )
    {
        if ( seen[id] == 1 )
            exactlyOnce++;
    }

    return exactlyOnce;
}

int runExperiments( int iterations, int repetitions, const std::string &reportPath )
{
    ExperimentRunner runner( repetitions, iterations, { 1, 2, 4, 8, 16 } );

    // t = thread count of the runner, n = items per producer
    // every variant moves t * n items in total, so the runner can check against t * n
    runner.addVariant( "cap1 P=t C=t",  []( int t, int n ) { return runBuffer( 1,  t, t, n ); } );
    runner.addVariant( "cap1 P=t C=1",  []( int t, int n ) { return runBuffer( 1,  t, 1, n ); } );
    runner.addVariant( "cap1 P=1 C=t",  []( int t, int n ) { return runBuffer( 1,  1, t, t * n ); } );
    runner.addVariant( "cap64 P=t C=t", []( int t, int n ) { return runBuffer( 64, t, t, n ); } );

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
    // usage: a2_buffer --experiments [items per producer] [repetitions] [report path]
    // the default report path assumes the program is started from ueb_1/src
    if ( argc > 1 && std::string( argv[1] ) == "--experiments" )
    {
        int iterations = argc > 2 ? std::stoi( argv[2] ) : 10000;
        int repetitions = argc > 3 ? std::stoi( argv[3] ) : 10;
        std::string reportPath = argc > 4 ? argv[4] : "../out/a2_report.txt";
        return runExperiments( iterations, repetitions, reportPath );
    }

    // manual code from here on
    int capacity, numProducers, numConsumers, itemsPerProducer;

    cout << "Buffer capacity? ";
    cin >> capacity;

    cout << "How many producers? ";
    cin >> numProducers;

    cout << "How many consumers? ";
    cin >> numConsumers;

    cout << "How many items per producer? ";
    cin >> itemsPerProducer;

    if ( capacity < 1 || numProducers < 1 || numConsumers < 1 || itemsPerProducer < 0 )
    {
        cerr << "All values have to be positive." << endl;
        return 1;
    }

    int totalItems = numProducers * itemsPerProducer;
    long long exactlyOnce = runBuffer( capacity, numProducers, numConsumers, itemsPerProducer );

    cout << "\nItems taken exactly once: " << exactlyOnce << " / " << totalItems << endl;
    cout << ( exactlyOnce == totalItems ? "OK" : "WRONG" ) << endl;

    // show what happens when putting into a closed buffer
    bufferInit( &buffer, capacity );
    bufferClose( &buffer );
    bool accepted = bufferPut( &buffer, 42 );
    cout << "\nPut after close accepted? " << ( accepted ? "yes" : "no" ) << endl;
    bufferDestroy( &buffer );

    return 0;
}
