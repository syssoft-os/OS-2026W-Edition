#include "barrier.h"
#include "common/common.h"

void barrier_init(barrier_t *b, long participants)
{
    if (participants <= 0)
        die("barrier_init: Teilnehmerzahl muss positiv sein");
    b->participants = participants;
    PT_CHECK(pthread_mutex_init(&b->lock, NULL));
    PT_CHECK(pthread_cond_init(&b->cond, NULL));
    b->arrived = 0;
    b->generation = 0;
}

void barrier_wait(barrier_t *b)
{
    PT_CHECK(pthread_mutex_lock(&b->lock));
    unsigned long my_generation = b->generation;
    b->arrived +=1;

    if(b->arrived == b->participants){
        b->arrived = 0;
        b->generation +=1;
        PT_CHECK(pthread_cond_broadcast(&b->cond));
    }else{
        while(my_generation == b->generation)
            PT_CHECK(pthread_cond_wait(&b->cond, &b->lock));
    }

    PT_CHECK(pthread_mutex_unlock(&b->lock));
}

void barrier_destroy(barrier_t *b)
{
    PT_CHECK(pthread_cond_destroy(&b->cond));
    PT_CHECK(pthread_mutex_destroy(&b->lock));
}
