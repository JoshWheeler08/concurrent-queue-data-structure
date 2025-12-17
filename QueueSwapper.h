#ifndef _queue_swapper_
#define _queue_swapper_

#include "Queue_nb.h"
#include "Queue.h"

enum type {MUTEX, LOCK_FREE};
typedef enum type Type;

typedef struct queue_swapper{
  Type type_of_queue;
  union{ // switch between the two queue implementations
    Queue_t *mutex_queue;
    Queue_nb_t *lock_free_queue;
  }Queue;
  void (*enqueue)(struct queue_swapper *this, void *payload);
  void*  (*dequeue)(struct queue_swapper *this);
  void (*destroyQueue)(struct queue_swapper *this);
} QueueSwapper;

QueueSwapper* new_Queue(int max_size, Type type_of_queue);

#endif
