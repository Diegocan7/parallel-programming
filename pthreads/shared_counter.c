/* Exercise 1.2 — Shared Counter Synchronization
Benchmarks three synchronization strategies for safely incrementing
a shared counter from multiple concurrent threads:
1. Mutex              — pthread_mutex_lock / unlock
2. Read-Write Lock    — pthread_rwlock_wrlock / unlock
3. Atomic Operations  — __atomic_add_fetch (hardware-level) */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>

// Shared state 
long long shared_counter = 0;
int       num_threads;
long long iterations_per_thread;

// Synchronization primitives
pthread_mutex_t mutex;
pthread_rwlock_t rwlock;

//Forward declarations
double  get_time(void);
void   *thread_function_mutex(void *arg);
void   *thread_function_rwlock(void *arg);
void   *thread_function_atomic(void *arg);
double  run_experiment(int method);
 
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <iterations_per_thread> <num_threads>\n", argv[0]);
        return 1;
    }

    iterations_per_thread = atoll(argv[1]);
    num_threads           = atoi(argv[2]);

    long long expected = iterations_per_thread * num_threads;

    printf("Shared Counter Update Benchmark\n");
    printf("Iterations per thread : %lld\n", iterations_per_thread);
    printf("Number of threads     : %d\n",   num_threads);
    printf("Expected final value  : %lld\n", expected);
    printf("\n\n");

    pthread_mutex_init(&mutex, NULL);
    pthread_rwlock_init(&rwlock, NULL);

    // Method 1: Mutex
    printf("METHOD 1: Mutex\n");
    double time_mutex = run_experiment(1);
    printf("  Final value    : %lld\n", shared_counter);
    printf("  Time           : %.6f s\n", time_mutex);
    printf("  Result         : %s\n\n",
           shared_counter == expected ? "CORRECT" : "WRONG");

    // Method 2: Read-Write Lock
    printf("METHOD 2: Read-Write Lock\n");
    double time_rwlock = run_experiment(2);
    printf("  Final value    : %lld\n", shared_counter);
    printf("  Time           : %.6f s\n", time_rwlock);
    printf("  Result         : %s\n\n",
           shared_counter == expected ? "CORRECT" : "WRONG");

    // Method 3: Atomic Operations
    printf("METHOD 3: Atomic Operations\n");
    double time_atomic = run_experiment(3);
    printf("  Final value    : %lld\n", shared_counter);
    printf("  Time           : %.6f s\n", time_atomic);
    printf("  Result         : %s\n\n",
           shared_counter == expected ? "CORRECT" : "WRONG");

    // Comparison
    printf("COMPARATIVE ANALYSIS\n");

    printf("Mutex     : %.6f s  (baseline)\n", time_mutex);
    printf("RW Lock   : %.6f s  (%.2fx %s vs mutex)\n",
           time_rwlock, time_mutex / time_rwlock,
           time_rwlock < time_mutex ? "faster" : "slower");
    printf("Atomic    : %.6f s  (%.2fx %s vs mutex)\n",
           time_atomic, time_mutex / time_atomic,
           time_atomic < time_mutex ? "faster" : "slower");

    pthread_mutex_destroy(&mutex);
    pthread_rwlock_destroy(&rwlock);

    return 0;
}

// Utility

// Returns the current wall-clock time in seconds.
double get_time(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

// Thread functions

/* Method 1: Mutex
Each increment is protected by a mutex lock/unlock pair.
Correct but incurs a system call on every iteration.*/
void *thread_function_mutex(void *arg) {
    for (long long i = 0; i < iterations_per_thread; i++) {
        pthread_mutex_lock(&mutex);
        shared_counter++;
        pthread_mutex_unlock(&mutex);
    }
    return NULL;
}

/* Method 2: Read-Write Lock
Uses a write lock for every increment. In a write-only workload this
behaves like a mutex but with significantly higher kernel overhead
for managing the reader/writer state machine. */
void *thread_function_rwlock(void *arg) {
    for (long long i = 0; i < iterations_per_thread; i++) {
        pthread_rwlock_wrlock(&rwlock);
        shared_counter++;
        pthread_rwlock_unlock(&rwlock);
    }
    return NULL;
}

/* Method 3: Atomic Operations
Uses a GCC built-in atomic fetch-and-add with sequential consistency.
Executes as a single hardware instruction avoiding any system call or context switch overhead. */
void *thread_function_atomic(void *arg) {
    for (long long i = 0; i < iterations_per_thread; i++)
        __atomic_add_fetch(&shared_counter, 1, __ATOMIC_SEQ_CST);
    return NULL;
}

// Experiment runner

/* Resets the counter, spawns num_threads threads using the chosen
method, waits for all to finish, and returns elapsed wall time.
method: 1 = mutex, 2 = rwlock, 3 = atomic */
double run_experiment(int method) {
    pthread_t *threads = (pthread_t *)malloc(num_threads * sizeof(pthread_t));
    shared_counter = 0;

    void *(*fn)(void *) = NULL;
    if      (method == 1) fn = thread_function_mutex;
    else if (method == 2) fn = thread_function_rwlock;
    else                  fn = thread_function_atomic;

    double start = get_time();
    for (int i = 0; i < num_threads; i++)
        pthread_create(&threads[i], NULL, fn, NULL);
    for (int i = 0; i < num_threads; i++)
        pthread_join(threads[i], NULL);
    double end = get_time();

    free(threads);
    return end - start;
}
