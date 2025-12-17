/**
 * @file mutex_q.c
 * @brief Blocking concurrent queue implementation using mutex locks
 * 
 * This file implements a thread-safe, bounded queue using mutex locks for
 * synchronization. The implementation provides sequential consistency and
 * deadlock freedom through fine-grained locking.
 * 
 * Implementation Strategy:
 * - Uses two separate mutex locks (enqueue_lock, dequeue_lock) to maximize
 *   parallelism between enqueuers and dequeuers
 * - Atomic size counter prevents race conditions when checking queue capacity
 * - Sentinel node simplifies edge case handling
 * - High-cost operations (node creation) performed outside critical sections
 * 
 * @date 2022
 */

#include <stdlib.h> 
#include <stdio.h>
#include "Queue.h"

#define ERROR(_s) fprintf(stderr, "%s\n", _s)
#define SUCCESS 1
#define FAILURE NULL

// Prototype Declarations
int isFull(Queue_t *this);
int isEmpty(Queue_t *this);
int lockMutex(pthread_mutex_t *mutex);
int unlockMutex(pthread_mutex_t *mutex);
int initialiseMutexLocks(Queue_t *queue);

/**
 * @brief Destroy the queue and free all resources
 * 
 * Iterates through all remaining nodes, frees them, destroys mutex locks,
 * and frees the queue structure itself.
 * 
 * @param queue Pointer to queue to destroy
 */
void
destroyQueue(Queue_t *queue){
    while(queue->front != NULL){ // iterate through remaining nodes in queue and free
        ListNode_t *head = queue->front;
        queue->front = queue->front->next;
        head->destroyListNode(head);
    }
    pthread_mutex_destroy(&(queue->enqueue_lock));
	pthread_mutex_destroy(&(queue->dequeue_lock));
    free(queue);
}

/**
 * @brief Check if queue is full (atomic read)
 * 
 * @param this Pointer to queue
 * @return 1 if full, 0 otherwise
 */
int
isFull(Queue_t *this){ // check if full 
    return (this->max_size == this->current_size);
}

/**
 * @brief Check if queue is empty (atomic read)
 * 
 * @param this Pointer to queue
 * @return 1 if empty, 0 otherwise
 */
int
isEmpty(Queue_t *this){ // check if empty
    return (this->current_size == 0);
}

/**
 * @brief Add an element to the back of the queue (blocking)
 * 
 * This operation acquires the enqueue_lock to prevent race conditions between
 * multiple enqueuers. It blocks (busy waits) if the queue is full until a
 * dequeue operation makes space available.
 * 
 * Critical Section Design:
 * - Node creation happens OUTSIDE the critical section (high-cost, zero contention)
 * - Only pointer updates and size increment happen inside
 * - Minimizes time spent holding the lock
 * 
 * @param this Pointer to queue
 * @param payload Pointer to data to enqueue
 */
void
enqueue(Queue_t *this, void *payload){
    ListNode_t *new_list_node = createListNode(payload, NULL);

    lockMutex(&this->enqueue_lock); // __START OF CRITICAL SECTION__

    while(isFull(this)){ // atomic read of current_size   
    } // wait for dequeue

    this->back->next = new_list_node; // logically append to list
    this->back = this->back->next; // update tail to point at new last element

    this->current_size++; // atomic increment
    unlockMutex(&this->enqueue_lock); // __END OF CRITICAL SECTION__
}

/**
 * @brief Remove an element from the front of the queue (blocking)
 * 
 * This operation acquires the dequeue_lock to prevent race conditions between
 * multiple dequeuers. It blocks (busy waits) if the queue is empty until an
 * enqueue operation adds an element.
 * 
 * Sentinel Node Design:
 * - Queue always maintains a sentinel node at the front
 * - Dequeue removes the sentinel and makes the next node the new sentinel
 * - This simplifies edge case handling (no special checks for empty queue)
 * 
 * Memory Management:
 * - Node deallocation happens OUTSIDE critical section (safe because no other
 *   thread can access the removed node)
 * 
 * @param this Pointer to queue
 * @return Pointer to dequeued data
 */
void* 
dequeue(Queue_t *this){
    lockMutex(&this->dequeue_lock); // __START OF CRITICAL SECTION__

    while(isEmpty(this)){
    } // wait for enqueue

    void *payload = this->front->next->payload; // get value
    ListNode_t *old_head = this->front; // keep memory reference for reclaiming
    this->front = this->front->next;    // change head (new sentinel)
    this->current_size--; // atomic decrement

    unlockMutex(&this->dequeue_lock); // __END OF CRITICAL SECTION__
    old_head->destroyListNode(old_head); // not needed inside critical region because no other thread can access it.
    return payload;
}

// ============================================================================
// Mutex Helper Functions
// ============================================================================

/**
 * @brief Acquire a mutex lock with error handling
 * 
 * @param mutex Pointer to mutex to lock
 * @return SUCCESS (1) on success, 0 on failure
 */
int
lockMutex(pthread_mutex_t *mutex){
    int err_num;
    if((err_num = pthread_mutex_lock(mutex)) != 0){
        fprintf(stderr, "lockMutex(); failed, (err_num = %i) \n", err_num);
        return 0;
    }
    return SUCCESS;
}

/**
 * @brief Release a mutex lock with error handling
 * 
 * @param mutex Pointer to mutex to unlock
 * @return SUCCESS (1) on success, 0 on failure
 */
int 
unlockMutex(pthread_mutex_t *mutex){
    int err_num;
    if((err_num = pthread_mutex_unlock(mutex)) != 0){
        fprintf(stderr, "unlockMutex(); failed, (err_num = %i) \n", err_num);
        return 0;
    }
    return SUCCESS;
}

/**
 * @brief Initialize both mutex locks for the queue
 * 
 * @param queue Pointer to queue
 * @return SUCCESS (1) on success, 0 on failure
 */
int
initialiseMutexLocks(Queue_t *queue){
    int err_num;
    if((err_num = pthread_mutex_init(&queue->enqueue_lock, NULL)) != 0){
        fprintf(stderr, "initialiseMutexLocks(); failed, couldn't initialise enqueue_lock (err_num = %i) \n", err_num);
        return 0;
    }
    if((err_num = pthread_mutex_init(&queue->dequeue_lock, NULL)) != 0){
        fprintf(stderr, "initialiseMutexLocks(); failed, couldn't initialise dequeue_lock (err_num = %i) \n", err_num);
        return 0;
    }
    return SUCCESS;
}


/**
 * @brief Create a new blocking queue with specified capacity
 * 
 * Allocates and initializes a new queue structure with:
 * - A sentinel node at the front (simplifies edge case handling)
 * - Two mutex locks (enqueue_lock, dequeue_lock) for fine-grained concurrency
 * - Atomic size counter initialized to 0
 * - Function pointers set to appropriate implementations
 * 
 * The sentinel node approach means the queue is never truly empty from a
 * linked list perspective, which eliminates special case handling in enqueue/dequeue.
 * 
 * @param max_size Maximum number of elements the queue can hold (must be > 0)
 * @return Pointer to newly created queue, or NULL on failure
 */
// Create bounded queue
Queue_t*
createQueue(int max_size){
    if(max_size <= 0){ // safe programming
        fprintf(stderr, "Queue can't have a max size of %i\n", max_size);
        return NULL;
    }
    
    Queue_t *new_queue = (Queue_t *)malloc (sizeof(Queue_t));
    if(new_queue == NULL){
        fprintf(stderr, "createQueue(); malloc failed; \n");
        return FAILURE;
    }
    // local variables
    new_queue->front = createListNode(NULL, NULL); // sentinel, place holder node with a meaningless value
    new_queue->back = new_queue->front;
    new_queue->current_size = 0;
    new_queue->max_size = max_size;
    
    // Mutex variables
    if(initialiseMutexLocks(new_queue) != SUCCESS){
        fprintf(stderr, "createQueue(); failed, couldn't set up mutex locks; \n");
        return FAILURE;
    }
    
    // function pointers
    new_queue->enqueue = enqueue;
    new_queue->dequeue = dequeue;
    new_queue->destroyQueue = destroyQueue;
    return new_queue;
}

