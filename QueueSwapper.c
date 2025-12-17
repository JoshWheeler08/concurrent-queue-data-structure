/*
    Generic data structure for swapping between the two queue implementations. 
    This structure allows me to write one set of tests which I can run both data structures on.

*/


#include <stdlib.h>
#include <stdio.h>

#include "QueueSwapper.h"


// Swap between the two enqueue methods
void
enq(QueueSwapper *this, void *payload){
    if(this->type_of_queue == MUTEX){
        return this->Queue.mutex_queue->enqueue(this->Queue.mutex_queue, payload);
    }else{
        return this->Queue.lock_free_queue->enqueue(this->Queue.lock_free_queue, payload);
    }
}

// Swap betweeen the two dequeue methods
void*
deq(QueueSwapper *this){
    if(this->type_of_queue == MUTEX){
        return this->Queue.mutex_queue->dequeue(this->Queue.mutex_queue);
    }else{
        return this->Queue.lock_free_queue->dequeue(this->Queue.lock_free_queue);
    }
}

// Swap between the two destory methods
void
destroy_q(QueueSwapper *this){
    if(this->type_of_queue == MUTEX){
        this->Queue.mutex_queue->destroyQueue(this->Queue.mutex_queue);
    }else{
        this->Queue.lock_free_queue->destroyQueue(this->Queue.lock_free_queue);
    }
    free(this);
}

//Creates a new QueueSwapper instance
QueueSwapper* new_Queue(int max_size, Type type_of_queue){
  QueueSwapper *this = (QueueSwapper*)malloc(sizeof(QueueSwapper));
  if(this == NULL){
    fprintf(stderr, "new_Queue(); malloc failed\n");
    return NULL;
  } else{
    if(type_of_queue == MUTEX){ // Decide which data type to use based on the TYPE flag
        this->Queue.mutex_queue = createQueue(max_size);
    } else{
        this->Queue.lock_free_queue = createQueue_nb(max_size);
    }
    this->type_of_queue = type_of_queue;
    this->enqueue = enq;
    this->dequeue = deq;
    this->destroyQueue = destroy_q;
    return this;
  }
}
