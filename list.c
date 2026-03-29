/*
 * Lab 2B: Shared Linked List Race Condition
 * Demonstrates structural corruption in a linked list accessed by
 * multiple threads without synchronization.
 * Compile: gcc -o list list.c -lpthread
 * Run (unsafe): ./list
 * Run (safe):   ./list safe
 */

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NUM_THREADS 4
#define INSERTS_EACH 10000

/* --- Linked list definition --- */
typedef struct Node {
  int value;
  struct Node *next;
} Node;

typedef struct {
  Node *head;
  int size;
} List;

List shared_list = {NULL, 0};
pthread_mutex_t list_mutex = PTHREAD_MUTEX_INITIALIZER;
int use_lock = 0;

/* Check invariant: recorded size == reachable node count */
int check_invariant(List *lst) {
  int count = 0;
  Node *cur = lst->head;
  while (cur) {
    count++;
    cur = cur->next;
  }
  return count == lst->size;
}

void list_insert(List *lst, int value) {
  Node *n = malloc(sizeof(Node));
  n->value = value;
  if (use_lock)
    pthread_mutex_lock(&list_mutex);

  /* UNSAFE path: two threads can read stale head simultaneously */
  n->next = lst->head;
  lst->head = n;
  lst->size++; /* not atomic: read-add-write */

  if (use_lock)
    pthread_mutex_unlock(&list_mutex);
}

void *worker(void *arg) {
  int id = *(int *)arg;
  for (int i = 0; i < INSERTS_EACH; i++)
    list_insert(&shared_list, id * INSERTS_EACH + i);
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
  int ids[NUM_THREADS];
  long expected = (long)NUM_THREADS * INSERTS_EACH;

  for (int i = 0; i < NUM_THREADS; i++) {
    ids[i] = i;
    pthread_create(&threads[i], NULL, worker, &ids[i]);
  }
  for (int i = 0; i < NUM_THREADS; i++)
    pthread_join(threads[i], NULL);

  /* Count reachable nodes */
  int reachable = 0;
  Node *cur = shared_list.head;
  while (cur) {
    reachable++;
    cur = cur->next;
  }

  printf("Expected nodes : %ld\n", expected);
  printf("Recorded size  : %d\n", shared_list.size);
  printf("Reachable nodes: %d\n", reachable);
  printf("Invariant holds: %s\n",
         check_invariant(&shared_list) ? "YES" : "NO - CORRUPTION");

  /* Free list */
  cur = shared_list.head;
  while (cur) {
    Node *tmp = cur;
    cur = cur->next;
    free(tmp);
  }

  pthread_mutex_destroy(&list_mutex);
  return 0;
}
