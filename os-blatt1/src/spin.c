#include "spin.h"
#include "common/common.h"

void spinlock_init(spin_lock_t *l)
{
    atomic_init(&l->locked, 0);
}

void spinlock_lock(spin_lock_t *l)
{
    while(atomic_exchange(&l->locked, 1) == 1)
        ;
}

void spinlock_unlock(spin_lock_t *l)
{
    atomic_store(&l->locked, 0);
}

void spin_barrier_init(spin_barrier_t *b, long participants)
{
    if (participants <= 0)
        die("spin_barrier_init: Teilnehmerzahl muss positiv sein");
    b->participants = participants;
    atomic_init(&b->arrived, 0);
    atomic_init(&b->generation, 0);
}

void spin_barrier_wait(spin_barrier_t *b)
{
    unsigned long my_generation = atomic_load(&b->generation);

    long old = atomic_fetch_add(&b->arrived, 1);

    if(old + 1 == b->participants){
        atomic_store(&b->arrived, 0);
        atomic_fetch_add(&b->generation, 1);
    }else{
        while(atomic_load(&b->generation) == my_generation){
            /*aktiv warten*/
        }
    }
}

void spin_barrier_destroy(spin_barrier_t *b)
{
    (void)b;  /* nur atomare Variablen, keine Ressourcen freizugeben */
}
