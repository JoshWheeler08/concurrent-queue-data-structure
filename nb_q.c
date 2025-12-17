/**
 * @file nb_q.c
 * @brief Non-blocking lock-free concurrent queue implementation
 * 
 * This file implements a thread-safe, bounded queue using atomic operations
 * and Compare-And-Swap (CAS) instructions. The implementation is lock-free,
 * guaranteeing system-wide progress even if individual threads may retry.
 * 
 * Implementation Strategy:
 * - Uses atomic pointers and CAS operations instead of mutex locks
 * - Implements lazy evaluation: operations split into sub-tasks
 * - Threads help complete each other's incomplete operations
 * - No deadlock risk (resilient to thread crashes)
 * - System-wide progress guaranteed (at least one thread makes progress)
 * 
 * Key Algorithm Features:
 * 1. Enqueue: Split into physical insertion and logical addition (lazy)
 * 2. Dequeue: Checks for incomplete enqueues and helps complete them
 * 3. Helping Mechanism: Threads cooperate to ensure system-wide progress
 * 
 * @date 2022
 */

#include <stdlib.h> 
#include <stdio.h>
#include <stdatomic.h>
#include <stdbool.h>
#include "Queue_nb.h"

#define ERROR(_s) fprintf(stderr, "%s\n", _s)
#define SUCCESS 1
#define FAILURE NULL

/**
 * @brief Destroy the queue and free all resources
 * 
 * Unlike the blocking implementation, this iterates from very_beginning
 * (the original sentinel node) rather than freeing nodes immediately on
 * dequeue. This avoids a rare race condition where the sentinel node is
 * freed while another thread is accessing it.
 * 
 * @param queue Pointer to queue to destroy
 */
void
destroyQueue_nb(Queue_nb_t *queue){
    while(queue->very_beginning != NULL){
        ListNode_nb_t *head = queue->very_beginning;
        queue->very_beginning = head->next;
        head->destroyListNode(head);
    }
    free(queue);
}

/**
 * @brief Check if queue is full (atomic read)
 * 
 * @param this Pointer to queue
 * @return 1 if full, 0 otherwise
 */
int
isFull_nb(Queue_nb_t *this){
    return (this->max_size == this->current_size);
}

/**
 * @brief Add an element to the back of the queue (lock-free)
 * 
 * Lock-Free Enqueue Algorithm:
 * This implements a lazy two-step enqueue process:
 * 
 * Step 1 (Physical): Link new node to the list (change last->next)
 * Step 2 (Logical): Update back pointer to new node
 * 
 * Key insight: Another thread may be scheduled between these steps, so
 * threads check for incomplete enqueues (back->next != NULL) and help
 * complete them by advancing the back pointer.
 * 
 * CAS (Compare-And-Swap) Usage:
 * - atomic_compare_exchange_weak checks if a pointer changed since last read
 * - If unchanged, atomically updates the pointer
 * - If changed (another thread modified it), retry the operation
 * 
 * Progress Guarantee:
 * If this thread's CAS fails, it means another thread succeeded, so
 * system-wide progress is always made. Thread may retry, but no deadlock.
 * 
 * Note: Modified to loop infinitely when queue is full (for testing consistency
 * with blocking implementation). Original would return NULL on failure.
 * 
 * @param this Pointer to queue
 * @param payload Pointer to data to enqueue
 */
void
enqueue_nb(Queue_nb_t *this, void *payload){
    _Atomic(ListNode_nb_t *) new_list_node;
    atomic_init(&new_list_node, createListNode_nb(payload, NULL)); // create node to be added
    
    while(true){
        // Atomically load current queue state
        ListNode_nb_t *last = atomic_load(&this->back);       // ptr to logical last node (may not actually be last due to lazy impl)
        ListNode_nb_t *next = atomic_load(&this->back->next); // ptr to logical last node's successor (should be NULL if truly last)
        
        if(last == atomic_load(&this->back)){                 // Verify back pointer hasn't changed (another thread enqueued)
            if(next == NULL){                                 // Verify 'last' is actually the last node (no incomplete enqueue)
                if(!isFull_nb(this)){
                    // Step 1: Try to physically link new node to the list (FAST PATH)
                    if(atomic_compare_exchange_weak(&last->next, &next, new_list_node)){ 
                        // Step 2: Try to advance back pointer (SLOW PATH - may fail, but that's OK)
                        atomic_compare_exchange_weak(&this->back, &last, new_list_node);
                        this->current_size++; // atomic increment
                        return; // Success! (Even if Step 2 failed, another thread will help)
                    }
                }
            }else{
                // HELPING: Another thread started enqueue but didn't complete Step 2
                // Help by advancing back pointer to the actual last node
                atomic_compare_exchange_weak(&this->back, &last, next);
            }
        }
        // If we reach here, another thread modified the queue, so retry
    }
}

/**
 * @brief Remove an element from the front of the queue (lock-free)
 * 
 * Lock-Free Dequeue Algorithm:
 * This operation removes the sentinel node and makes the next node the new sentinel.
 * 
 * Key Challenge: Must handle incomplete enqueue operations
 * - If back->next != NULL, an enqueue started but didn't complete
 * - Dequeue helps by advancing the back pointer before proceeding
 * - This prevents back pointer from pointing to freed memory
 * 
 * Edge Cases:
 * 1. Empty queue: front == back and front->next == NULL
 * 2. Size-1 queue: front == back but front->next != NULL (incomplete enqueue)
 * 
 * Progress Guarantee:
 * If dequeue's CAS fails, another dequeue succeeded, ensuring system-wide progress.
 * If dequeue is helping an incomplete enqueue, that enqueue makes progress.
 * 
 * Memory Management:
 * Unlike blocking version, sentinel nodes are NOT freed immediately to avoid
 * a rare race condition. Instead, all nodes are freed when queue is destroyed.
 * 
 * Note: Modified to loop infinitely when queue is empty (for testing).
 * 
 * @param this Pointer to queue
 * @return Pointer to dequeued data
 */
void*
dequeue_nb(Queue_nb_t *this){
    while(true){
        // Atomically load current queue state
        ListNode_nb_t *first = atomic_load(&this->front); // ptr to logical first node (sentinel)
        ListNode_nb_t *last = atomic_load(&this->back);   // ptr to logical last node 
        ListNode_nb_t *next = atomic_load(&first->next);  // ptr to first node's successor (element to dequeue)
        
        if(first == atomic_load(&this->front)){           // Verify front hasn't changed (another thread dequeued)
            if(first == last){                            // Check if queue appears empty (front == back)
                if(next == NULL){                         // Confirm truly empty (not just incomplete enqueue)
                    // Queue is empty - loop until enqueue occurs (modified for testing)
                    // Original: return NULL;
                }else{
                    // HELPING: Incomplete enqueue detected (back not advanced but node exists)
                    // Help complete the enqueue by advancing back pointer
                    atomic_compare_exchange_weak(&this->back, &last, next);
                }
            }else{
                // Queue has at least one element - proceed with dequeue
                void *payload = next->payload;
                
                // Try to atomically advance front pointer (removes sentinel)
                if(atomic_compare_exchange_weak(&this->front, &first, next)){
                    this->current_size--; // atomic decrement
                    // Note: NOT freeing 'first' here due to rare race condition (see report)
                    // All nodes freed in destroyQueue_nb() instead
                    return payload; // Success!
                }
            }
        }
        // If we reach here, another thread modified the queue, so retry
    }
}


/**
 * @brief Create a new lock-free queue with specified capacity
 * 
 * Allocates and initializes a new queue structure with:
 * - A sentinel node at the front (pointed to by both front and back initially)
 * - Atomic pointers for front and back
 * - very_beginning pointer for safe memory cleanup
 * - Atomic size counter initialized to 0
 * - Function pointers set to lock-free implementations
 * 
 * The sentinel node approach is crucial for lock-free implementation:
 * - Simplifies CAS operations (always have a node to point to)
 * - Eliminates special empty queue handling
 * - Enables lazy evaluation pattern
 * 
 * @param max_size Maximum number of elements the queue can hold
 * @return Pointer to newly created queue, or NULL on failure
 */
// Unbounded lock-free Queue
Queue_nb_t*
createQueue_nb(int max_size){    
    Queue_nb_t *new_queue = (Queue_nb_t *)malloc(sizeof(Queue_nb_t));
    if(new_queue == NULL){
        fprintf(stderr, "createQueue(); malloc failed; \n");
        return FAILURE;
    }

    // local variables
    atomic_store(&new_queue->front, createListNode_nb(NULL, NULL)); // sentinel, place holder node with a meaningless value
    new_queue->back = new_queue->front;
    new_queue->very_beginning = new_queue->front;

    // Counters
    new_queue->current_size = 0;
    new_queue->max_size = max_size;
    
    // function pointers
    new_queue->enqueue = enqueue_nb;
    new_queue->dequeue = dequeue_nb;
    new_queue->destroyQueue = destroyQueue_nb;
    return new_queue;
}

