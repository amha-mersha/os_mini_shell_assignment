/*
 * Lab 2A: Shared Counter Race Condition
 * Demonstrates a race condition on a shared counter with multiple threads.
 * Compile: gcc -o counter counter.c -lpthread
 * Run (unsafe): ./counter
 * Run (safe):   ./counter safe
 */

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#define NUM_THREADS 4
#define ITERATIONS 100000

long shared_counter = 0;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
int use_lock = 0; /* set to 1 for the safe version */

void *increment_counter(void *arg) {
  for (int i = 0; i < ITERATIONS; i++) {
    if (use_lock) {
      pthread_mutex_lock(&mutex);
      shared_counter = shared_counter + 1;
      pthread_mutex_unlock(&mutex);
    } else {
      /* UNSAFE: read-add-write is not atomic */
      shared_counter = shared_counter + 1;
    }
  }
  return NULL;
}

int main(int argc, char *argv[]) {
  if (argc > 1 && strcmp(argv[1], "safe") == 0) {
    use_lock = 1;
    printf("Mode: SAFE (mutex protected)\n");
  } else {
    printf("Mode: UNSAFE (no synchronization)\n");
  }

  pthread_t threads[NUM_THREADS];
  long expected = (long)NUM_THREADS * ITERATIONS;

  for (int i = 0; i < NUM_THREADS; i++)
    pthread_create(&threads[i], NULL, increment_counter, NULL);
  for (int i = 0; i < NUM_THREADS; i++)
    pthread_join(threads[i], NULL);

  printf("Expected : %ld\n", expected);
  printf("Actual   : %ld\n", shared_counter);
  printf("Lost     : %ld\n", expected - shared_counter);
  printf("Result   : %s\n",
         (shared_counter == expected) ? "CORRECT" : "RACE DETECTED");

  pthread_mutex_destroy(&mutex);
  return 0;
}
