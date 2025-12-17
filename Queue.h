/**
 * @file Queue.h
 * @brief Blocking concurrent queue interface using mutex locks
 * 
 * This header defines a thread-safe, bounded queue data structure that uses
 * mutex locks for synchronization. The queue provides sequential consistency
 * guarantees and deadlock freedom.
 * 
 * Key Features:
 * - Fine-grained concurrency with separate locks for enqueue/dequeue
 * - Atomic size counter to prevent race conditions
 * - Bounded capacity with configurable maximum size
 * - Linked list-based implementation with dynamic resizing
 * 
 * @date 2022
 */

 #ifndef _queue_h_ 
 #define _queue_h_

#include <stdatomic.h>
#include <pthread.h>
#include "ListNode.h"

/**
 * @struct queue_t
 * @brief Blocking queue structure with mutex-based synchronization
 * 
 * Uses two separate mutex locks to allow concurrent enqueue and dequeue
 * operations when they don't conflict (queue size > 1). The atomic size
 * counter is the only shared resource between enqueuers and dequeuers.
 */
typedef struct queue_t{
    // Pointers to queue boundaries
    ListNode_t *front;              /**< Pointer to front of queue (sentinel node) */
    ListNode_t *back;               /**< Pointer to back of queue */
    int max_size;                   /**< Maximum capacity of the queue */

    // Atomic size counter (shared between enqueue and dequeue)
    atomic_int current_size;        /**< Current number of elements in queue (atomic to prevent races) */
    
    // Mutex locks for fine-grained concurrency
    pthread_mutex_t enqueue_lock;   /**< Protects enqueue operations from each other */
    pthread_mutex_t dequeue_lock;   /**< Protects dequeue operations from each other */

    // Function pointers for queue operations
    void (*enqueue)(struct queue_t *this, void *payload);   /**< Add element to back of queue */
    void*  (*dequeue)(struct queue_t *this);                /**< Remove element from front of queue */
    void (*destroyQueue)(struct queue_t *this);             /**< Free all queue resources */
} Queue_t;

/**
 * @brief Create a new blocking queue with specified maximum size
 * 
 * Initializes a bounded queue with mutex locks and a sentinel node at the front.
 * The queue will block enqueue operations when full and dequeue operations when empty.
 * 
 * @param max_size Maximum number of elements the queue can hold
 * @return Pointer to newly created queue, or NULL on failure
 */
Queue_t* createQueue(int max_size);

#endif /* _queue_h_ */