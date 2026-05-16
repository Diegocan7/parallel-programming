/* Counts the number of non-zero elements in each of four integer arrays
using three approaches: serial, parallel with false sharing, and
parallel with cache-line padding. */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>

// Data structures

/*
 * Naive layout: four long long counters packed consecutively.
 * On a 64-byte cache line this fits easily, so all four counters
 * will share one or two cache lines — causing false sharing when
 * four threads write to them simultaneously.
 */
struct array_stats_s {
    long long info_array_0;
    long long info_array_1;
    long long info_array_2;
    long long info_array_3;
} array_stats;

/* Padded layout: each counter is followed by 56 bytes of padding,
aligning every counter to its own 64-byte cache line.
sizeof(long long) = 8 bytes
padding           = 64 - 8 = 56 bytes
total per counter = 64 bytes  (one full cache line) */
struct array_stats_optimized_s {
    long long info_array_0; char padding0[56];
    long long info_array_1; char padding1[56];
    long long info_array_2; char padding2[56];
    long long info_array_3; char padding3[56];
} array_stats_optimized;

// Globals

#define NUM_ARRAYS 4

int *arrays[NUM_ARRAYS]; // The four input arrays
int  array_size;         // Number of elements in each array

// Argument struct for worker threads.
typedef struct {
    int thread_id;     // Index in [0, NUM_ARRAYS), one thread per array
    int use_optimized; // 0 = naive layout, 1 = padded layout
} thread_args_t;

// Forward declarations
double  get_time(void);
void    initialize_arrays(void);
void    serial_analysis(long long *results);
void   *parallel_analysis_thread(void *args);
double  run_parallel_analysis(int use_optimized, long long *results);
int     verify_results(long long *serial_results, long long *parallel_results);

// main
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <array_size>\n", argv[0]);
        return 1;
    }

    array_size = atoi(argv[1]);

    printf("False Sharing Benchmark — %d arrays x %d elements\n",
           NUM_ARRAYS, array_size);
    printf("\n\n");

    srand(42);

    double start_init = get_time();
    initialize_arrays();
    double end_init = get_time();
    printf("Initialization time : %.6f s\n", end_init - start_init);

    // Serial baseline
    long long serial_results[NUM_ARRAYS];
    double start_serial = get_time();
    serial_analysis(serial_results);
    double end_serial = get_time();

    printf("Serial time         : %.6f s\n", end_serial - start_serial);
    printf("Serial results      : [%lld, %lld, %lld, %lld]\n\n",
           serial_results[0], serial_results[1],
           serial_results[2], serial_results[3]);

    // Parallel: naive (with false sharing)
    printf("PARALLEL — Naive layout (false sharing present)\n");
    long long parallel_results[NUM_ARRAYS];
    double time_fs = run_parallel_analysis(0, parallel_results);

    printf("  Time         : %.6f s\n", time_fs);
    printf("  Results      : [%lld, %lld, %lld, %lld]\n",
           parallel_results[0], parallel_results[1],
           parallel_results[2], parallel_results[3]);
    printf("  Verification : %s\n",
           verify_results(serial_results, parallel_results) ? "PASSED" : "FAILED");
    printf("  Speedup      : %.2fx\n\n",
           (end_serial - start_serial) / time_fs);

    // Parallel: optimized (with padding)
    printf("PARALLEL — Padded layout (false sharing eliminated)\n");
    long long parallel_results_opt[NUM_ARRAYS];
    double time_opt = run_parallel_analysis(1, parallel_results_opt);

    printf("  Time         : %.6f s\n", time_opt);
    printf("  Results      : [%lld, %lld, %lld, %lld]\n",
           parallel_results_opt[0], parallel_results_opt[1],
           parallel_results_opt[2], parallel_results_opt[3]);
    printf("  Verification : %s\n",
           verify_results(serial_results, parallel_results_opt) ? "PASSED" : "FAILED");
    printf("  Speedup      : %.2fx\n\n",
           (end_serial - start_serial) / time_opt);

    // Summary
    printf("SUMMARY\n");
    printf("Serial                    : %.6f s\n", end_serial - start_serial);
    printf("Parallel (false sharing)  : %.6f s  (%.2fx speedup)\n",
           time_fs,  (end_serial - start_serial) / time_fs);
    printf("Parallel (padded)         : %.6f s  (%.2fx speedup)\n",
           time_opt, (end_serial - start_serial) / time_opt);
    printf("Improvement from padding  : %.2fx faster\n", time_fs / time_opt);

    for (int i = 0; i < NUM_ARRAYS; i++)
        free(arrays[i]);

    return 0;
}

// Utility

// Returns the current wall-clock time in seconds.
double get_time(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

// Fills each of the four arrays with random values in [0, 9].
void initialize_arrays(void) {
    for (int i = 0; i < NUM_ARRAYS; i++) {
        arrays[i] = (int *)malloc(array_size * sizeof(int));
        for (int j = 0; j < array_size; j++)
            arrays[i][j] = rand() % 10;
    }
}

// Serial analysis

// Counts non-zero elements in each array sequentially.
void serial_analysis(long long *results) {
    for (int i = 0; i < NUM_ARRAYS; i++) {
        results[i] = 0;
        for (int j = 0; j < array_size; j++)
            if (arrays[i][j] != 0)
                results[i]++;
    }
}

// Parallel analysis

/* Worker thread function.
Each thread processes one array (thread_id == array index) and writes
its count to the corresponding field in either the naive or padded
struct. The only difference between the two runs is where in memory
the counter lives — on a shared cache line, or on its own. */
void *parallel_analysis_thread(void *args) {
    thread_args_t *t = (thread_args_t *)args;
    long long *target = NULL;

    if (t->use_optimized) {
        switch (t->thread_id) {
            case 0: target = &array_stats_optimized.info_array_0; break;
            case 1: target = &array_stats_optimized.info_array_1; break;
            case 2: target = &array_stats_optimized.info_array_2; break;
            case 3: target = &array_stats_optimized.info_array_3; break;
            default: return NULL;
        }
    } else {
        switch (t->thread_id) {
            case 0: target = &array_stats.info_array_0; break;
            case 1: target = &array_stats.info_array_1; break;
            case 2: target = &array_stats.info_array_2; break;
            case 3: target = &array_stats.info_array_3; break;
            default: return NULL;
        }
    }

    *target = 0;
    for (int j = 0; j < array_size; j++)
        if (arrays[t->thread_id][j] != 0)
            (*target)++;

    return NULL;
}

/* Spawns NUM_ARRAYS threads, waits for completion, collects results,
and returns elapsed wall time.
use_optimized: 0 = naive struct, 1 = padded struct */
double run_parallel_analysis(int use_optimized, long long *results) {
    pthread_t     threads[NUM_ARRAYS];
    thread_args_t thread_args[NUM_ARRAYS];

    // Zero out the target struct before each run.
    if (use_optimized) {
        array_stats_optimized.info_array_0 = 0;
        array_stats_optimized.info_array_1 = 0;
        array_stats_optimized.info_array_2 = 0;
        array_stats_optimized.info_array_3 = 0;
    } else {
        array_stats.info_array_0 = 0;
        array_stats.info_array_1 = 0;
        array_stats.info_array_2 = 0;
        array_stats.info_array_3 = 0;
    }

    double start = get_time();
    for (int i = 0; i < NUM_ARRAYS; i++) {
        thread_args[i].thread_id    = i;
        thread_args[i].use_optimized = use_optimized;
        pthread_create(&threads[i], NULL, parallel_analysis_thread, &thread_args[i]);
    }
    for (int i = 0; i < NUM_ARRAYS; i++)
        pthread_join(threads[i], NULL);
    double end = get_time();

    // Collect results from whichever struct was used.
    if (use_optimized) {
        results[0] = array_stats_optimized.info_array_0;
        results[1] = array_stats_optimized.info_array_1;
        results[2] = array_stats_optimized.info_array_2;
        results[3] = array_stats_optimized.info_array_3;
    } else {
        results[0] = array_stats.info_array_0;
        results[1] = array_stats.info_array_1;
        results[2] = array_stats.info_array_2;
        results[3] = array_stats.info_array_3;
    }

    return end - start;
}

// Verification

// Returns 1 if all four counts match the serial reference, 0 otherwise.
int verify_results(long long *serial_results, long long *parallel_results) {
    for (int i = 0; i < NUM_ARRAYS; i++)
        if (serial_results[i] != parallel_results[i])
            return 0;
    return 1;
}
