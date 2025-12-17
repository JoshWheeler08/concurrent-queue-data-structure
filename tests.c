#include "QueueSwapper.h"
#include "myassert.h"

#include <stdio.h> 
#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>

#define MAX_QUEUE_SIZE 10000
#define INT2VOIDP(i) (void*)(uintptr_t)(i) // <-  https://stackoverflow.com/questions/22751762/how-to-make-compiler-not-show-int-to-void-pointer-cast-warnings

int success_count = 0; // num of successful tests
int total_count = 0; // num of tests performed (may be greater than number_of_tests due to repeats)

Type type_of_queue_being_tested; // MUTEX | LOCK_FREE

QueueSwapper *queue_object;

pthread_t enqueuer_thread, dequeuer_thread;

char* enqueuer_error_message = "Failed to create enqueuer thread";
char* dequeuer_error_message = "Failed to create dequeuer thread";

void
teardown(){
    queue_object->destroyQueue(queue_object);
}

// Basic single thread queue tests

void 
setup(){
    queue_object = new_Queue(MAX_QUEUE_SIZE, type_of_queue_being_tested);
    if(queue_object == NULL){
        fprintf(stderr, "setup(); createQueue failed; \n");
        exit(1);
    }
    total_count++; // counts the number of tests run
}


// Helpful methods

int
checkQueueCurrentSize(QueueSwapper *queue_obj, int expectedSize){
    if(type_of_queue_being_tested == MUTEX){
		assert(queue_obj->Queue.mutex_queue->current_size == expectedSize);
	} else{
		assert(queue_obj->Queue.lock_free_queue->current_size == expectedSize);
	}
	return TEST_SUCCESS;
}

#define assertCurrentSize(queue_obj, expected_current_size) do{\
	if(checkQueueCurrentSize(queue_obj, expected_current_size) != TEST_SUCCESS){\
		printf("Caller Function %s (%s line %d)\n", __FUNCTION__, __FILE__, __LINE__);\
		return ASSERTION_FAILURE;\
	}\
}while(0)

#define createThread(name, start_function, argument, error_message) do{\
		if(pthread_create(name, NULL, start_function, argument)) threadError(error_message);\
} while(0)

// -- Single Thread Correctness Tests -- 

// Try enqueuing to an empty queue
int
testEnqueueFromEmpty(){
    int value = 2;
    queue_object->enqueue(queue_object, INT2VOIDP(value));
    assertCurrentSize(queue_object, 1);                     // Check for size increase
    if(type_of_queue_being_tested == MUTEX){                // Check that the pointers have changed
        assert(queue_object->Queue.mutex_queue->front != NULL);
        assert(queue_object->Queue.mutex_queue->back != NULL);
    }else{
        assert(queue_object->Queue.lock_free_queue->front != NULL);
        assert(queue_object->Queue.lock_free_queue->back != NULL);
    }
    return TEST_SUCCESS;
}

// Try multiple enqueue operations 
int
testEnqueueMultiple(){
    int arbritrary_number_of_enqueues = 150;
    for(int i = 0; i < arbritrary_number_of_enqueues; i++){ // check multiple elements can be enqueued
        queue_object->enqueue(queue_object, INT2VOIDP(i));
        assertCurrentSize(queue_object, i + 1);             // check for current_size variable is tracking number of enqueues
    }
    if(type_of_queue_being_tested == MUTEX){                // Check that the pointers have changed
        assert(queue_object->Queue.mutex_queue->front != NULL);
        assert(queue_object->Queue.mutex_queue->back != NULL);
    }else{
        assert(queue_object->Queue.lock_free_queue->front != NULL);
        assert(queue_object->Queue.lock_free_queue->back != NULL);
    }

    // Assert that values have been enqueued in the correct order
    int counter = 0;
    if(type_of_queue_being_tested == MUTEX){
        ListNode_t *head = queue_object->Queue.mutex_queue->front->next;            // accessing the front pointer for mutex implementation
        while(head != NULL){ // iterate through the queue
            assert((int)head->payload == counter++);
            head = head->next;
        }
    }else{
        ListNode_nb_t *head = queue_object->Queue.lock_free_queue->front->next;     // accessing the front pointer for non-blocking implementation
        while(head != NULL){ // iterate through the queue
            assert((int)head->payload == counter++);
            head = head->next;
        }
    }
    
    return TEST_SUCCESS;
}

// Try filling the queue (also checks that enqueue won't overflow queue for non-blocking implementation)
int
testEnqueueMaxSize(){
    int new_max = 50;
    QueueSwapper *new_queue = new_Queue(new_max, type_of_queue_being_tested);

    if(new_queue == NULL){  // safety check
        fprintf(stderr, "testEnqueueMaxSize(); new_Queue failed; \n");
        return ASSERTION_FAILURE;
    }
    
    for(int i = 0; i < new_max; i++){               // fill the queue
        new_queue->enqueue(new_queue, INT2VOIDP(i));
    }
    assertCurrentSize(new_queue, new_max);          // check current size is equal to new_max

    if(type_of_queue_being_tested == MUTEX){        // check that the values have been enqueued in the correct order
        ListNode_t *head = new_queue->Queue.mutex_queue->front->next;
        for(int j = 0; j < new_max; j++){
            assert((int)head->payload == j);
            head = head->next;
        }
    }else{                                          // check that the values have been enqueued in the correct order
        ListNode_nb_t *head = new_queue->Queue.lock_free_queue->front->next;
        for(int j = 0; j < new_max; j++){
            assert((int)head->payload == j);
            head = head->next;
        }
    }
    new_queue->destroyQueue(new_queue);             // memory reclamation
    return TEST_SUCCESS;
}

// Try dequeuing from a queue containing one element
int
testSingleDequeue(){
    int value = 100;
    queue_object->enqueue(queue_object, INT2VOIDP(value));      // enqueue
    assertCurrentSize(queue_object, 1);                         // check size has increased
    int ret_val = (int)queue_object->dequeue(queue_object);     // dequeue
    assert(ret_val == value);                                   // check returned value is correct
    assertCurrentSize(queue_object, 0);                         // check size has decreased
    if(type_of_queue_being_tested == MUTEX){                    // check the front pointer has been modified correctly
        assert(queue_object->Queue.mutex_queue->front->next == NULL);
    }else{
        assert(queue_object->Queue.lock_free_queue->front->next == NULL);
    }
    return TEST_SUCCESS;
}

// Try performing multiple dequeue operations
int
testDequeueMultiple(){
    int arbritrary_max = 150;
    for(int i = 0; i < arbritrary_max; i++){ // fill using enqueue and then perform multiple dequeue operations
        queue_object->enqueue(queue_object, INT2VOIDP(i));
        assertCurrentSize(queue_object, (i + 1));
    }
    for(int j = 0; j < arbritrary_max; j++){
        int ret_val = (int)queue_object->dequeue(queue_object);
        assert(ret_val == j);                   // Checking that the values are being dequeued in the correct order
    }
    assertCurrentSize(queue_object, 0);         // Check that all elements have been removed
    return TEST_SUCCESS;
}

// Try emptying a full queue (includes check that dequeue will fail successfully when dequeuing on an empty queue for non-blocking implementation)
int
testDequeueFullQueue(){
    for(int i = 0; i < MAX_QUEUE_SIZE; i++){
        queue_object->enqueue(queue_object, INT2VOIDP(i));
    }
    int ret_val;
    for(int j = 0; j < MAX_QUEUE_SIZE; j++){ 
        ret_val = (int)queue_object->dequeue(queue_object);
        assert(ret_val == j); // FIFO, checking order of elements being dequeued
    }

    return TEST_SUCCESS;
}

// Try interleaving enqueue and dequeue operations to check for any irregular behaviour
int
testInterleaveEnqueueAndDequeue(){
    int ret_val;
    for(int i = 0; i < MAX_QUEUE_SIZE; i++){
        queue_object->enqueue(queue_object, INT2VOIDP(i));
        assertCurrentSize(queue_object, 1);
        ret_val = (int)queue_object->dequeue(queue_object);
        assert(ret_val == i);                            
        assertCurrentSize(queue_object, 0);
    }
    return TEST_SUCCESS;
}

// Try interleaving enqueue and dequeue operations on a queue of size 1
int
testInterleaveEnqueueAndDequeueOnQueueOfSizeOne(){

    // Create new queue of size 1
    queue_object->destroyQueue(queue_object);                // Stop memory loss
    queue_object = new_Queue(1, type_of_queue_being_tested); // Creating new queue of size 1

    int number_of_values_to_enq_deq = 10000;    
    int ret_val;
    for(int i = 0; i < number_of_values_to_enq_deq; i++){
        queue_object->enqueue(queue_object, INT2VOIDP(i));
        assertCurrentSize(queue_object, 1);
        ret_val = (int)queue_object->dequeue(queue_object);
        assert(ret_val == i);                            
        assertCurrentSize(queue_object, 0);
    }
    return TEST_SUCCESS;
}


// -- Helper functions for concurrent testing -- 


// Outputs error message when there is an issue with thread creation
void
threadError(char *message){
	perror(message);
	fprintf(stderr, "errno = %i\n", errno);
}

// The method which can be passed to a thread for performing a single enqueue operation 
void*
thread_enqueue(void* arg){
	nanosleep((const struct timespec[]){{0, 50000L}}, NULL); // give other threads a chance
	queue_object->enqueue(queue_object, arg);
    return NULL;                                            // have to return something for it to be a valid thread function
}

// The method which can be passed to a thread for performing a single dequeue operation 
void*
thread_dequeue(void* arg){
	nanosleep((const struct timespec[]){{0, 50000L}}, NULL); // give other threads a chance
	void* value = queue_object->dequeue(queue_object);
	return value;
}

// The method which can be passed to a thread for performing multiple enqueue operations
void*
enqueuer(void *arg){
    int *arr = (int *)arg;
    //fprintf(stderr, " Start  = %i, End = %i \n", arr[0], arr[1]);
    for(int i = arr[0]; i < arr[1]; i++){
        thread_enqueue(INT2VOIDP(i));
        //fprintf(stderr, "enqueued  -> %d\n", i);
    }
    return NULL; // need to return something
}

// The method which can be passed to a thread for performing multiple dequeue operations
void*
dequeuer(void *arg){
    int num_iter = (int)arg;
    int total = 0;
    for(int i = 0; i < num_iter; i++){
        int value = (int)thread_dequeue(NULL);
        //fprintf(stderr, "dequeued  <- %d\n", value);
        total += value;
    }
    return INT2VOIDP(total); // should be equal to sum of values up to 'arg'
}



// -- Multi-threaded Correctness and Performance Tests -- 

// Multiple enqueuers try to fill the queue
int
testMultipleEnqueuersFillQueue(){
    int number_of_threads = 20;
	int number_of_values_to_enqueue = MAX_QUEUE_SIZE / number_of_threads;            // number of values to enqueue per thread
	pthread_t threads[number_of_threads];
    int arr [number_of_threads][2];
	for(int i = 0; i < number_of_threads; i++){
        arr[i][0] = i * number_of_values_to_enqueue;                                 // the value to start enqueuing from
        arr[i][1] = (i * number_of_values_to_enqueue) + number_of_values_to_enqueue; // the value to end enqueuing from
        createThread(&threads[i], enqueuer, (void*)arr[i], enqueuer_error_message);
	}
    for(int j = 0; j < number_of_threads; j++){
        pthread_join(threads[j], NULL);                                              // wait for threads to finish
    }
    int total;
    // values from 0-MAX_QUEUE_SIZE should be in the queue
    if(type_of_queue_being_tested == MUTEX){
        ListNode_t *head = queue_object->Queue.mutex_queue->front->next;
        total = 0;
        while(head != NULL){
            total += (int)head->payload;    // iterate through queue elements to calculate a total
            head = head->next;
        }
    }else{
        ListNode_nb_t *head = queue_object->Queue.lock_free_queue->front->next;
        total = 0;
        while(head != NULL){                // iterate through queue elements to calculate a total
            total += (int)head->payload;
            head = head->next;
        }
    }
    int expected_total = (MAX_QUEUE_SIZE * (MAX_QUEUE_SIZE - 1)) / 2; // series formula
    assert(total == expected_total);                                  // check that the correct values are in the queue
    assertCurrentSize(queue_object, MAX_QUEUE_SIZE);                  // check that the queue is full
	return TEST_SUCCESS;
}

// Test multiple dequeuers trying to empty the queue
int 
testMultipleDequeuersEmptyQueue(){
    // local variables
    int number_of_threads = 4;
	int number_of_values_to_enqueue = MAX_QUEUE_SIZE / number_of_threads;   // number of values to enqueue per thread
    pthread_t enqueuer_threads[number_of_threads];
    pthread_t dequeuer_threads[number_of_threads];
    int arr [number_of_threads][2];
    
    // filling the queue
	for(int i = 0; i < number_of_threads; i++){
        arr[i][0] = (i * number_of_values_to_enqueue);
        arr[i][1] = (i * number_of_values_to_enqueue) + number_of_values_to_enqueue;
        createThread(&enqueuer_threads[i], enqueuer, (void*)arr[i], enqueuer_error_message);
	}
    
    // wait for enqueuers to finish
    for(int j = 0; j < number_of_threads; j++){
        pthread_join(enqueuer_threads[j], NULL);
    }

    // empty the queue
    for(int z = 0; z < number_of_threads; z++){
        createThread(&dequeuer_threads[z], dequeuer, INT2VOIDP(number_of_values_to_enqueue), dequeuer_error_message);
    }

    // Check the final state of queue 
    int total = 0;
    void *ret_val;
    // Calculate total, which is the sum of all the dequeued values
    for(int w = 0; w < number_of_threads; w++){ 
        pthread_join(dequeuer_threads[w], &ret_val);
        total += (int)ret_val;
    }
    assertCurrentSize(queue_object, 0);
    int expected_sum_value = ((MAX_QUEUE_SIZE - 1) * MAX_QUEUE_SIZE)  / 2; // series formula
    assert(total == expected_sum_value);
	return TEST_SUCCESS;
}

// Test multiple enqueuers and dequeuers on a queue of size 1 (high contention)
int
testMultipleDequeueEnqueueOnQueueOfSizeOne(){
    int number_of_threads = 10;
	pthread_t enqueuer_threads[number_of_threads];  // 10 dequeuers
    pthread_t dequeuer_threads[number_of_threads];  // 10 enqueuers
    int number_of_values_to_enqueue = 500;          // number of values to enqueue and dequeue per thread
    
    // Create new queue of size 1
    queue_object->destroyQueue(queue_object);                // Stop memory loss
    queue_object = new_Queue(1, type_of_queue_being_tested); // Creating new queue of size 1
    int arr[] = {0, number_of_values_to_enqueue};            // Each thread will enqueue the values 0-4, or in the case of dequeue, remove 5 elements

    for(int i = 0; i < number_of_threads; i++){
        createThread(&enqueuer_threads[i], enqueuer, (void*)arr, enqueuer_error_message);
        createThread(&dequeuer_threads[i], dequeuer, INT2VOIDP(number_of_values_to_enqueue), enqueuer_error_message);
    }

    // Calculate total and review final state of queue
    int total = 0;
    void *ret_val;
    for(int j = 0; j < number_of_threads; j++){
        pthread_join(enqueuer_threads[j], NULL);
        pthread_join(dequeuer_threads[j], &ret_val);
        total += (int)ret_val;
    }
	assertCurrentSize(queue_object, 0);
    int expected_sum_value = number_of_threads * ((number_of_values_to_enqueue - 1) * number_of_values_to_enqueue)  / 2; // series formula
    assert(total == expected_sum_value);
	return TEST_SUCCESS;
}

// Try interleaving multiple enqueuers and dequeuers on a normal queue  
int
testInterleaveMultipleEnqueuersDequeuers(){
    int number_of_threads = 10;
	int number_of_values_to_enqueue = MAX_QUEUE_SIZE / number_of_threads;            // Number of values to enqueue per thread
	pthread_t enqueuer_threads[number_of_threads];                          
    pthread_t dequeuer_threads[number_of_threads];
    int arr [number_of_threads][2];
	for(int i = 0; i < number_of_threads; i++){                                      // Start enqueue and dequeue threads
        arr[i][0] = (i * number_of_values_to_enqueue);                               // Trying to enqueue values from 0 to MAX_QUEUE_SIZE, so each enqueue will handle a range of these values
        arr[i][1] = (i * number_of_values_to_enqueue) + number_of_values_to_enqueue; // Upper bound
        createThread(&enqueuer_threads[i], enqueuer, (void*)arr[i], enqueuer_error_message);
        createThread(&dequeuer_threads[i], dequeuer, INT2VOIDP(number_of_values_to_enqueue), dequeuer_error_message);
	}
    // Check final queue state
    int total = 0;
    void *ret_val;
    for(int j = 0; j < number_of_threads; j++){
        pthread_join(enqueuer_threads[j], NULL);
        pthread_join(dequeuer_threads[j], &ret_val);
        total += (int)ret_val;
    }
    assertCurrentSize(queue_object, 0);
    int expected_sum_value = ((MAX_QUEUE_SIZE - 1) * MAX_QUEUE_SIZE)  / 2; // series formula
    assert(total == expected_sum_value);
	return TEST_SUCCESS;
}

// Try interleaving multiple enqueuers and dequeuers on a normal queue using MANY threads
int
testInterleaveMultipleEnqueuersDequeuersManyThreads(){
    int number_of_threads = 100;
	int number_of_values_to_enqueue = MAX_QUEUE_SIZE / number_of_threads;               // Number of values to enqueue per thread
	pthread_t enqueuer_threads[number_of_threads];
    pthread_t dequeuer_threads[number_of_threads];
    int arr [number_of_threads][2];
	for(int i = 0; i < number_of_threads; i++){
        arr[i][0] = (i * number_of_values_to_enqueue);
        arr[i][1] = (i * number_of_values_to_enqueue) + number_of_values_to_enqueue;    // Same strategy as explained in above function
        // printf("START = %i, END = %i\n", arr[i][0], arr[i][1]);
        createThread(&enqueuer_threads[i], enqueuer, (void*)arr[i], enqueuer_error_message);
        createThread(&dequeuer_threads[i], dequeuer, INT2VOIDP(number_of_values_to_enqueue), dequeuer_error_message);
	}
    // Check queue final state
    int total = 0;
    void *ret_val;
    for(int j = 0; j < number_of_threads; j++){
        pthread_join(enqueuer_threads[j], NULL);
        pthread_join(dequeuer_threads[j], &ret_val);
        total += (int)ret_val;
    }
	assertCurrentSize(queue_object, 0);
    int expected_sum_value = ((MAX_QUEUE_SIZE - 1) * MAX_QUEUE_SIZE)  / 2; // series formula
    assert(total == expected_sum_value);
	return TEST_SUCCESS;
}


// Runs each unit test
void 
runTest(int (*testFunction)(), char *test_name, int index, double *test_times) {
	setup();
    clock_t start = clock();
	if (testFunction()){
        clock_t end = clock();
        double time_spent = (double)(end - start) / CLOCKS_PER_SEC;
        printf("%s,%f\n", test_name, time_spent);
        test_times[index] += time_spent;
        success_count++; // counting the number of successful tests
    }
	teardown();
}

// Executes the correctness and performance tests
int 
runTests(double *test_times){
    if(type_of_queue_being_tested == MUTEX){
        printf("\n\n----- Testing locking implementation -----\n\n");
    }else{
        printf("\n\n----- Testing lock-free implementation -----\n\n");
    }
    
    // ----- Single threaded correctness tests ----- 

	    // Check enqueue works
    char *test_name = "testEnqueueFromEmpty";
    runTest(testEnqueueFromEmpty, test_name, 0, test_times);
    test_name = "testEnqueueMultiple";
    runTest(testEnqueueMultiple, test_name, 1, test_times);
    test_name = "testEnqueueMaxSize";
    runTest(testEnqueueMaxSize, test_name, 2, test_times);

        // Check dequeue works
    test_name = "testSingleDequeue";
    runTest(testSingleDequeue, test_name, 3, test_times);
    test_name = "testDequeueMultiple";
    runTest(testDequeueMultiple, test_name, 4, test_times);
    test_name = "testDequeueFullQueue";
    runTest(testDequeueFullQueue, test_name, 5, test_times);

        // Interleave enqueue and dequeue
    test_name = "testInterleaveEnqueueAndDequeue";
    runTest(testInterleaveEnqueueAndDequeue, test_name, 6, test_times);
    test_name = "testInterleaveEnqueueAndDequeueOnQueueOfSizeOne";
    runTest(testInterleaveEnqueueAndDequeueOnQueueOfSizeOne, test_name, 7, test_times);

    // ----- Correctness and performance tests ----- 

        // Fill and emptying the queue
    test_name = "testMultipleEnqueuersFillQueue";
    runTest(testMultipleEnqueuersFillQueue, test_name, 8, test_times);
    test_name = "testMultipleDequeuersEmptyQueue";
    runTest(testMultipleDequeuersEmptyQueue, test_name, 9, test_times);

        // Interleaved operations
    test_name = "testMultipleDequeueEnqueueOnQueueOfSizeOne";
    runTest(testMultipleDequeueEnqueueOnQueueOfSizeOne, test_name, 10, test_times);
    test_name = "testInterleaveMultipleEnqueuersDequeuers";
    runTest(testInterleaveMultipleEnqueuersDequeuers, test_name, 11, test_times);
    test_name = "testInterleaveMultipleEnqueuersDequeuersManyThreads";
    runTest(testInterleaveMultipleEnqueuersDequeuersManyThreads, test_name, 12, test_times);

	printf("Tests complete: %d / %d tests successful.\n----------------\n", success_count, total_count);
	return success_count;
}

int 
main() {
    int number_of_repeat_tests = 1; // change as you see fit

    // Variables for calculating time measurements
    int number_of_tests = 13;
    int implementations = 2;
    double test_times[13] = {0}; // initialising to 0
    
    for(int i = 0; i < implementations; i++){
        // Resetting values
        total_count = 0;
        success_count = 0;

        type_of_queue_being_tested = i; // 0 = MUTEX, 1 = LOCK_FREE

        // Repeating the tests for better reliability of results
        for(int i = 0; i < number_of_repeat_tests; i++){
            runTests(test_times);
        }

        // Outputting results
        printf("\nEND OF TESTING\n");
        printf("Tests complete: %d / %d tests successful.\n----------------\n", success_count, total_count);
        printf("\nAverage time results (s)\n");
        for(int i = 0; i < number_of_tests; i++){
            double average_time = test_times[i] / number_of_repeat_tests;
            printf("%f\n", average_time);
        }
    }
}
