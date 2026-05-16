/* Implements and benchmarks three thread synchronization barriers:
1. POSIX pthread_barrier   — system library implementation
2. Condition Variable      — mutex + pthread_cond_broadcast
3. Sense Reversal          — busy-wait, no system calls
A barrier forces all threads to wait at a synchronization point until
every thread has arrived, then releases them all simultaneously.
Each thread performs `num_iterations` barrier crossings. The benchmark
measures total wall time for all threads to complete all crossings. */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>
#include <unistd.h>

// Barrier type identifiers
#define BARRIER_PTHREAD 1
#define BARRIER_COND    2
#define BARRIER_SENSE   3

// Globals

int num_threads;
int num_iterations;
int barrier_type;

// 1. POSIX barrier
pthread_barrier_t p_barrier;

/* 2. Condition Variable Barrier
Uses a mutex to protect the arrival count and a condition variable
to block waiting threads. The last thread to arrive broadcasts to
wake all others. A crossing counter tracks how many threads have
been released to prevent spurious wakeup issues. */

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t  cond;
    int count;    // Threads that have arrived but not yet been released
    int crossing; // Threads still in the process of being released
    int total;    // Total number of participating threads
} cond_barrier_t;

cond_barrier_t c_barrier;

/* 3. Sense Reversal Barrier
Each thread maintains a local sense flag that alternates between 
0 and 1 on every barrier call. The global sense is updated by the 
last arriving thread. Non-last threads spin until the global sense  
matches their local sense — no system calls, no context switches.
The volatile qualifier on sense prevents the compiler from
caching its value in a register across loop iterations. */

typedef struct {
    int             count;          // Threads yet to arrive            
    volatile int    sense;          // Global phase flag (0 or 1)       
    int             total;          // Total number of participating threads 
    pthread_mutex_t lock;           // Protects the arrival count
} sense_barrier_t;

sense_barrier_t s_barrier;

// Forward declarations
double get_time(void);

void cond_barrier_init   (cond_barrier_t  *b, int n);
void cond_barrier_wait   (cond_barrier_t  *b);
void cond_barrier_destroy(cond_barrier_t  *b);

void sense_barrier_init   (sense_barrier_t *b, int n);
void sense_barrier_wait   (sense_barrier_t *b, int *local_sense);
void sense_barrier_destroy(sense_barrier_t *b);

void *thread_func(void *arg);

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr,
            "Usage: %s <num_threads> <iterations> <barrier_type>\n"
            "  barrier_type: 1=pthread  2=cond_var  3=sense_reversal\n",
            argv[0]);
        return 1;
    }

    num_threads    = atoi(argv[1]);
    num_iterations = atoi(argv[2]);
    barrier_type   = atoi(argv[3]);

    pthread_t *threads = malloc(num_threads * sizeof(pthread_t));

    // Initialize the selected barrier
    switch (barrier_type) {
        case BARRIER_PTHREAD:
            printf("Barrier type : POSIX pthread_barrier\n");
            pthread_barrier_init(&p_barrier, NULL, num_threads);
            break;
        case BARRIER_COND:
            printf("Barrier type : Condition Variable\n");
            cond_barrier_init(&c_barrier, num_threads);
            break;
        case BARRIER_SENSE:
            printf("Barrier type : Sense Reversal (busy-wait)\n");
            sense_barrier_init(&s_barrier, num_threads);
            break;
        default:
            fprintf(stderr, "Error: unknown barrier type %d\n", barrier_type);
            return 1;
    }

    double start = get_time();

    for (int i = 0; i < num_threads; i++)
        pthread_create(&threads[i], NULL, thread_func, NULL);
    for (int i = 0; i < num_threads; i++)
        pthread_join(threads[i], NULL);

    double end = get_time();

    printf("Threads      : %d\n",   num_threads);
    printf("Iterations   : %d\n",   num_iterations);
    printf("Time         : %.6f s\n", end - start);

    free(threads);

    if (barrier_type == BARRIER_PTHREAD) pthread_barrier_destroy(&p_barrier);
    if (barrier_type == BARRIER_COND)    cond_barrier_destroy(&c_barrier);
    if (barrier_type == BARRIER_SENSE)   sense_barrier_destroy(&s_barrier);

    return 0;
}

// Utility

double get_time(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

// Condition Variable Barrier

void cond_barrier_init(cond_barrier_t *b, int n) {
    pthread_mutex_init(&b->mutex, NULL);
    pthread_cond_init(&b->cond, NULL);
    b->count    = 0;
    b->crossing = 0;
    b->total    = n;
}

/* A thread arriving at the barrier increments the count.
If it is the last to arrive it resets the count, sets crossing = total,
and broadcasts to wake all waiting threads.
Otherwise it waits on the condition variable until crossing > 0.
Every released thread decrements crossing before unlocking. */
void cond_barrier_wait(cond_barrier_t *b) {
    pthread_mutex_lock(&b->mutex);

    b->count++;

    if (b->count == b->total) {
        // Last thread: release everyone
        b->crossing = b->total;
        b->count    = 0;
        pthread_cond_broadcast(&b->cond);
    } else {
        // Wait until the last thread opens the gate
        while (pthread_cond_wait(&b->cond, &b->mutex) == 0)
            if (b->crossing > 0) break;
    }

    b->crossing--;
    pthread_mutex_unlock(&b->mutex);
}

void cond_barrier_destroy(cond_barrier_t *b) {
    pthread_mutex_destroy(&b->mutex);
    pthread_cond_destroy(&b->cond);
}

// Sense Reversal Barrier

void sense_barrier_init(sense_barrier_t *b, int n) {
    b->count = n;
    b->sense = 0;
    b->total = n;
    pthread_mutex_init(&b->lock, NULL);
}

/* Each call flips the thread's local sense (0 to 1 or 1 to 0).
The thread decrements the shared count under a mutex.
Last thread: resets count and updates the global sense, releasing
all spinning threads in a single store.
Other threads: spin on the global sense until it matches their
local sense. No system calls — pure user-space busy-wait. */
void sense_barrier_wait(sense_barrier_t *b, int *local_sense) {
    *local_sense = !(*local_sense);
    int is_last = 0;

    pthread_mutex_lock(&b->lock);
    b->count--;
    if (b->count == 0) {
        b->count  = b->total;
        b->sense  = *local_sense; // Release all spinning threads
        is_last   = 1;
    }
    pthread_mutex_unlock(&b->lock);

    if (!is_last) {
        // Spin until the last thread updates the global sense
        while (b->sense != *local_sense)
            ; // busy-wait
    }
}

void sense_barrier_destroy(sense_barrier_t *b) {
    pthread_mutex_destroy(&b->lock);
}

// Worker thread

/* Each thread crosses the barrier num_iterations times.
local_sense starts at 0 and is flipped on every barrier call. */
void *thread_func(void *arg) {
    int local_sense = 0;

    for (int i = 0; i < num_iterations; i++) {
        switch (barrier_type) {
            case BARRIER_PTHREAD:
                pthread_barrier_wait(&p_barrier);
                break;
            case BARRIER_COND:
                cond_barrier_wait(&c_barrier);
                break;
            case BARRIER_SENSE:
                sense_barrier_wait(&s_barrier, &local_sense);
                break;
        }
    }

    return NULL;
}
