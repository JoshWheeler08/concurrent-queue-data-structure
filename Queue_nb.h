/**
 * @file Queue_nb.h
 * @brief Non-blocking lock-free concurrent queue interface using atomic operations
 * 
 * This header defines a thread-safe, bounded queue data structure that uses
 * atomic operations and Compare-And-Swap (CAS) instructions for synchronization.
 * The queue is lock-free, guaranteeing system-wide progress even if individual
 * threads may retry operations.
 * 
 * Key Features:
 * - Lock-free algorithm ensuring system-wide progress
 * - No deadlock risk (resilient to thread crashes)
 * - Atomic pointers for front and back of queue
 * - Lazy evaluation pattern with helping mechanism
 * - Bounded capacity with configurable maximum size
 * 
 * @date 2022
 */

 #ifndef _queue_nb_h_ 
 #define _queue_nb_h_

#include <stdatomic.h>
#include <pthread.h>
#include "ListNode_nb.h"

/**
 * @struct queue_nb_t
 * @brief Non-blocking lock-free queue structure with atomic operations
 * 
 * Uses atomic pointers and CAS operations to achieve lock-free synchronization.
 * Implements a lazy evaluation pattern where operations are split into sub-tasks,
 * and threads can help complete each other's operations.
 */
typedef struct queue_nb_t{
    // Atomic pointers to queue boundaries
    _Atomic(ListNode_nb_t *) front;     /**< Atomic pointer to front of queue (sentinel node) */
    _Atomic(ListNode_nb_t *) back;      /**< Atomic pointer to back of queue */
    ListNode_nb_t *very_beginning;      /**< Pointer to original sentinel (for memory cleanup) */

    // Size counters
    int max_size;                       /**< Maximum capacity of the queue */
    atomic_int current_size;            /**< Current number of elements (atomic for thread safety) */

    // Function pointers for queue operations
    void (*enqueue)(struct queue_nb_t *this, void *payload);   /**< Lock-free add to back */
    void*  (*dequeue)(struct queue_nb_t *this);                /**< Lock-free remove from front */
    void (*destroyQueue)(struct queue_nb_t *this);             /**< Free all queue resources */
} Queue_nb_t;

/**
 * @brief Create a new lock-free queue with specified maximum size
 * 
 * Initializes a bounded lock-free queue with atomic pointers and a sentinel node.
 * Operations use CAS instructions and may retry, but system-wide progress is guaranteed.
 * 
 * @param max_size Maximum number of elements the queue can hold
 * @return Pointer to newly created queue, or NULL on failure
 */
Queue_nb_t* createQueue_nb(int max_size);

#endif /* _queue_h_ */