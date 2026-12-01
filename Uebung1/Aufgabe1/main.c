
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "../common/check.h"
#include <time.h>

// Standardwerte, können per Kommandozeile überschrieben werden:
//   ./main VARIANTE THREADS ITERATIONS
//   VARIANTE: 1 = ungeschützt, 2 = Mutex, 3 = lokale Zähler
#define THREAD_COUNT 4
#define ITERATIONS 1000000

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

long counter = 0;

long iterations = ITERATIONS;

   long *local_counters = NULL;

   /*arg ermöglicht Übergabe von Parametern*/

   // Ungeschützter Zugriff
void *worker1(void *arg){
    (void)arg;
    for (long i = 0; i < iterations; i++)
    {
       counter++;
    }
    return NULL;
}
// Mutex geschützt
void *worker2(void *arg){
    (void)arg;
    for (long i = 0; i < iterations; i++)
    {
       check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
       counter++;
       check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
    }
    return NULL;
}

// lokale erhöhung mit Zusammenführung
void *worker3(void *arg){
    int thread_id = *(int*)arg;

    for (long i = 0; i < iterations; i++)
    {
       local_counters[thread_id]++;
    }
    return NULL;
}


static double now(clockid_t clock_id) {
    struct timespec ts;
    clock_gettime(clock_id, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}


int main(int argc, char *argv[]) {
   int variant = 3;
   int thread_count = THREAD_COUNT;

   if (argc > 1) variant = atoi(argv[1]);
   if (argc > 2) thread_count = atoi(argv[2]);
   if (argc > 3) iterations = atol(argv[3]);

   if (variant < 1 || variant > 3 || thread_count < 1 || iterations < 1) {
       fprintf(stderr, "Verwendung: %s [1|2|3] [THREADS] [ITERATIONS]\n", argv[0]);
       return 1;
   }

   pthread_t *threads = malloc(sizeof(pthread_t) * thread_count);
   int *thread_ids = malloc(sizeof(int) * thread_count);
   local_counters = calloc(thread_count, sizeof(long));
   if (!threads || !thread_ids || !local_counters) {
       perror("malloc");
       return 1;
   }

   void *(*worker)(void *) = variant == 1 ? worker1 : variant == 2 ? worker2 : worker3;

   double wall_start = now(CLOCK_MONOTONIC);
   double cpu_start = now(CLOCK_PROCESS_CPUTIME_ID);

   for (int i = 0; i < thread_count; i++){
        thread_ids[i] = i;
        //           (%Adresse für Threadkennung, Standardattribute, Funktion für Thread, Parameter für Thread)
       int rc = pthread_create(&threads[i], NULL, worker, &thread_ids[i]);
       if (rc != 0) {
           fprintf(stderr, "pthread_create: %s\n", strerror(rc));
           return 1;
       }
   }

   for(int i=0; i < thread_count; i++)
   {
    int rc = pthread_join(threads[i], NULL);
    if (rc != 0) {
        fprintf(stderr, "pthread_join: %s\n", strerror(rc));
        return 1;
    }
   }

   long total = counter;

   // Variante 3: sichere Zusammenführung nach dem join
   if (variant == 3) {
    total = 0;
    for (int i = 0; i < thread_count; i++) {
    total += local_counters[i];
    }
   }

   double cpu_end = now(CLOCK_PROCESS_CPUTIME_ID);
   double wall_end = now(CLOCK_MONOTONIC);

   long expected = (long)thread_count * iterations;

  // printf("Ergebnis: %d\n", counter);
  // Ausgabe als eine CSV-Zeile (erst nach der Messung):
  // variante,threads,iterations,ergebnis,erwartet,korrekt,wall_s,cpu_s
  printf("%d,%d,%ld,%ld,%ld,%s,%.6f,%.6f\n",
         variant, thread_count, iterations, total, expected,
         total == expected ? "ja" : "nein",
         wall_end - wall_start, cpu_end - cpu_start);

   check(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");
   free(threads);
   free(thread_ids);
   free(local_counters);

   return 0;

}
