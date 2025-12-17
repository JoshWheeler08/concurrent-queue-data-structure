# Concurrent Queue Data Structures

[![Language](https://img.shields.io/badge/language-C-blue.svg)](<https://en.wikipedia.org/wiki/C_(programming_language)>)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)

A project implementing and comparing two concurrent queue data structures in C: a **blocking implementation** using mutex locks and a **lock-free non-blocking implementation** using atomic operations.

## 📋 Table of Contents

- [Overview](#overview)
- [Features](#features)
- [Implementation Details](#implementation-details)
  - [Blocking Queue](#blocking-queue)
  - [Non-Blocking Lock-Free Queue](#non-blocking-lock-free-queue)
- [Building and Running](#building-and-running)
- [Testing](#testing)
- [Performance Analysis](#performance-analysis)
- [Project Structure](#project-structure)
- [Key Concepts](#key-concepts)
- [References](#references)

## 🎯 Overview

This project explores concurrent programming through the implementation of two thread-safe queue data structures capable of handling interleaved `enqueue()` and `dequeue()` operations from multiple threads. Both implementations provide **sequential consistency** guarantees while demonstrating different approaches to concurrency:

1. **Blocking Queue**: Uses mutex locks for thread synchronization
2. **Lock-Free Queue**: Uses atomic operations and Compare-And-Swap (CAS) instructions

## ✨ Features

- **Two concurrent queue implementations** with different synchronization strategies
- **Bounded queues** with configurable maximum size
- **Dynamically resizable** using linked list data structures
- **Deadlock-free** progress guarantee
- **Fine-grained concurrency** with separate locks for enqueue/dequeue operations (blocking version)
- **Lock-free algorithm** ensuring system-wide progress (non-blocking version)
- **Comprehensive test suite** with 13 test cases covering single-threaded and multi-threaded scenarios
- **Memory leak verification** using Valgrind

## 🔧 Implementation Details

### Blocking Queue

The blocking implementation uses mutex locks to provide thread safety:

- **Two mutex locks** (`enqueue_lock` and `dequeue_lock`) for fine-grained concurrency
- **Atomic size counter** (`current_size`) to track queue occupancy
- **Sentinel node** at the queue front for simplified implementation
- **Separate critical sections** for enqueue and dequeue operations, maximizing parallelism

**Key Design Decisions:**

- Enqueue and dequeue operations typically occur on opposite ends, minimizing contention
- Only one point of contention exists: the atomic `current_size` variable
- High-cost operations (e.g., node creation) performed outside critical sections

### Non-Blocking Lock-Free Queue

The lock-free implementation uses atomic operations and CAS instructions:

- **Atomic pointers** for front and back of queue
- **Lazy evaluation** pattern for completing operations
- **Compare-And-Swap (CAS)** for atomic pointer updates
- **Helping mechanism** where threads assist incomplete operations from other threads

**Key Design Decisions:**

- Enqueue split into two sub-tasks: physical insertion and logical addition
- Dequeue checks for incomplete enqueue operations and assists completion
- System-wide progress guaranteed even if individual threads may retry
- More resilient to thread crashes (no deadlock risk)

## 🚀 Building and Running

### Prerequisites

- GCC compiler
- POSIX threads library (pthread)
- Make

### Build

```bash
make
```

This will compile all source files and create the test executable.

### Run Tests

```bash
make test
```

Or run the executable directly:

```bash
./tests
```

### Memory Leak Analysis

```bash
make memcheck
```

Or manually:

```bash
valgrind --leak-check=full --show-leak-kinds=all ./tests
```

### Clean Build Artifacts

```bash
make clean
```

## 🧪 Testing

The project includes 13 comprehensive test cases:

### Single-Threaded Tests

1. `testEnqueueFromEmpty` - Enqueue on empty queue
2. `testEnqueueFromMultiple` - Multiple sequential enqueues
3. `testEnqueueFromMaxSize` - Fill queue to capacity
4. `testSingleDequeue` - Single dequeue operation
5. `testDequeueMultiple` - Multiple sequential dequeues
6. `testDequeueFullQueue` - Dequeue entire queue
7. `testInterleaveEnqueueAndDequeue` - Interleaved operations
8. `testInterleaveEnqueueAndDequeueOnQueueOfSizeOne` - Edge case with size-1 queue

### Multi-Threaded Tests

9. `testMultipleEnqueuersFillQueue` - Concurrent enqueuers
10. `testMultipleDequeuersEmptyQueue` - Concurrent dequeuers
11. `testMultipleDequeueEnqueueOnQueueOfSizeOne` - High contention scenario
12. `testInterleaveMultipleEnqueuersDequeuers` - Mixed concurrent operations
13. `testInterleaveMultipleEnqueuersDequeuersManyThreads` - Stress test with many threads

Each test is repeated **1000 times** to explore different thread scheduling permutations.

## 📊 Performance Analysis

### Results Summary

The blocking implementation outperformed the lock-free implementation in all test cases. Key findings:

- **Blocking advantages**: Simpler implementation, lower overhead for bounded queues
- **Lock-free trade-offs**: Higher complexity, more atomic operations, slower when operations frequently fail
- **High contention**: Test 11 showed the largest performance gap (2.76s vs 0.04s)

### Why Lock-Free Was Slower

1. **Bounded queue constraint**: Modified to loop on failed operations, losing non-blocking advantages
2. **Atomic overhead**: Atomic variable access slower than normal read/writes
3. **CAS retry loops**: Contention causes frequent retries
4. **Test design**: Tests may favor blocking implementation patterns

### When to Use Each Implementation

**Blocking Queue:**

- Clearer, more maintainable code
- Better performance for bounded queues
- Simpler debugging

**Lock-Free Queue:**

- No deadlock risk
- Resilient to thread crashes
- Better for unbounded queues or low contention scenarios
- Essential for real-time/time-critical systems

## 📁 Project Structure

```
.
├── README.md                          # This file
├── Makefile                           # Build configuration
├── tests.c                            # Test suite
├── myassert.h                         # Custom assertion macros
│
├── Queue.h                            # Blocking queue interface
├── mutex_q.c                          # Blocking queue implementation
│
├── Queue_nb.h                         # Non-blocking queue interface
├── nb_q.c                             # Non-blocking queue implementation
│
├── ListNode.h                         # Blocking list node interface
├── ListNode.c                         # Blocking list node implementation
│
├── ListNode_nb.h                      # Non-blocking list node interface
├── ListNode_nb.c                      # Non-blocking list node implementation
│
├── QueueSwapper.h                     # Queue type abstraction interface
├── QueueSwapper.c                     # Queue type abstraction implementation
│
└── Scripts/
    ├── memoryAnalysisOfTests.sh       # Valgrind test script
    └── MemoryLeakageResultsForTests.txt  # Memory analysis results
```

## 🔑 Key Concepts

### Sequential Consistency

Both implementations guarantee that operations appear to execute in some sequential order, even when executed concurrently.

### Deadlock Freedom

No combination of enqueue/dequeue calls will result in operations waiting indefinitely for each other.

### Lock-Free Progress

The non-blocking implementation guarantees system-wide progress: at least one thread will complete its operation if threads continue taking steps.

### Fine-Grained Concurrency

Maximizing parallelism by:

- Reducing time spent in critical sections
- Reducing frequency of entering critical sections
- Using separate locks for independent operations

### Amdahl's Law

Performance improvements limited by the serial fraction of the code. Both implementations attempt to maximize the parallelizable fraction.

## 📚 References

1. [Wait-Free Synchronization - Microsoft Research](https://www.microsoft.com/en-us/research/wp-content/uploads/2016/02/paper-18.pdf)
2. Maurice Herlihy and Nir Shavit. 2012. _The Art of Multiprocessor Programming, Revised Reprint_ (1st ed.). Morgan Kaufmann Publishers Inc.
3. Stack Overflow: [Do lock-free algorithms really perform better?](https://stackoverflow.com/questions/5680869/do-lock-free-algorithms-really-perform-better-than-their-lock-full-counterparts)
4. Stack Overflow: [When are lock-free data structures less performant?](https://stackoverflow.com/questions/1585818/when-are-lock-free-data-structures-less-performant-than-mutual-exclusion-mutexe)
5. [Non-blocking algorithm - Wikipedia](https://en.wikipedia.org/wiki/Non-blocking_algorithm)
