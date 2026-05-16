// Computes the product of two degree-N polynomials using pthreads.

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>
#include <string.h>

// Argument struct passed to each worker thread. 
typedef struct {
    int *poly1;       // Pointer to the first polynomial's coefficients 
    int *poly2;       // Pointer to the second polynomial's coefficients 
    int *result;      // Pointer to the output coefficient array         
    int  degree;      // Degree of both input polynomials                
    int  thread_id;   // Thread index (0-based), used for index striping 
    int  num_threads; // Total number of worker threads                  
} thread_args_t;

// Global arrays shared across functions.
int *poly1, *poly2, *result_serial, *result_parallel;
int  degree, num_threads;

// Forward declarations 
double  get_time(void);
void    initialize_polynomials(void);
void    serial_polynomial_multiply(void);
void   *parallel_polynomial_multiply(void *args);
int     verify_results(void);

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <degree> <num_threads>\n", argv[0]);
        return 1;
    }

    degree      = atoi(argv[1]);
    num_threads = atoi(argv[2]);

    printf("Polynomial Multiplication — degree: %d, threads: %d\n", degree, num_threads);
    printf("\n");

    //Allocation & initialization 
    double start_init = get_time();

    poly1           = (int *)malloc((degree + 1)     * sizeof(int));
    poly2           = (int *)malloc((degree + 1)     * sizeof(int));
    result_serial   = (int *)malloc((2 * degree + 1) * sizeof(int));
    result_parallel = (int *)malloc((2 * degree + 1) * sizeof(int));

    if (!poly1 || !poly2 || !result_serial || !result_parallel) {
        fprintf(stderr, "Error: memory allocation failed.\n");
        return 1;
    }

    srand(42); // Fixed seed for reproducible results 
    initialize_polynomials();

    double end_init = get_time();
    printf("Initialization time : %.6f s\n", end_init - start_init);

    // Serial execution 
    double start_serial = get_time();
    serial_polynomial_multiply();
    double end_serial = get_time();
    printf("Serial time         : %.6f s\n", end_serial - start_serial);

    // Parallel execution 
    pthread_t    *threads     = (pthread_t    *)malloc(num_threads * sizeof(pthread_t));
    thread_args_t *thread_args = (thread_args_t *)malloc(num_threads * sizeof(thread_args_t));

    double start_parallel = get_time();

    for (int i = 0; i < num_threads; i++) {
        thread_args[i] = (thread_args_t){
            .poly1       = poly1,
            .poly2       = poly2,
            .result      = result_parallel,
            .degree      = degree,
            .thread_id   = i,
            .num_threads = num_threads
        };
        pthread_create(&threads[i], NULL, parallel_polynomial_multiply, &thread_args[i]);
    }

    for (int i = 0; i < num_threads; i++)
        pthread_join(threads[i], NULL);

    double end_parallel = get_time();
    printf("Parallel time       : %.6f s\n", end_parallel - start_parallel);

    // Results 
    double speedup = (end_serial - start_serial) / (end_parallel - start_parallel);
    printf("\nSpeedup             : %.2fx\n", speedup);

    if (verify_results())
        printf("Verification        : PASSED\n");
    else
        printf("Verification        : FAILED — results do not match!\n");

    // Cleanup 
    free(poly1);
    free(poly2);
    free(result_serial);
    free(result_parallel);
    free(threads);
    free(thread_args);

    return 0;
}

// Utility 

// Returns the current wall-clock time in seconds.
double get_time(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

// Fills both polynomials with random coefficients in [1, 10]. 
void initialize_polynomials(void) {
    for (int i = 0; i <= degree; i++) {
        poly1[i] = (rand() % 10) + 1;
        poly2[i] = (rand() % 10) + 1;
    }
}

/ Serial multiplication 

/* Computes result_serial = poly1 * poly2 using the standard O(N^2)
convolution: result[i+j] += poly1[i] * poly2[j]. */
void serial_polynomial_multiply(void) {
    int result_degree = 2 * degree;

    for (int i = 0; i <= result_degree; i++)
        result_serial[i] = 0;

    for (int i = 0; i <= degree; i++)
        for (int j = 0; j <= degree; j++)
            result_serial[i + j] += poly1[i] * poly2[j];
}

/* Parallel multiplication */

/* Worker thread function. 
Each thread is responsible for computing a disjoint subset of output
coefficients, selected via interleaved (striped) partitioning:
Thread t handles indices: t, t + T, t + 2T, ...
For each output index k, the k-th coefficient is:
result[k] = Σ poly1[i] * poly2[k-i] for all valid i
Because each thread writes to a unique set of indices, no locking
or atomic operations are required. */
void *parallel_polynomial_multiply(void *args) {
    thread_args_t *t = (thread_args_t *)args;
    int result_degree = 2 * t->degree;

    for (int k = t->thread_id; k <= result_degree; k += t->num_threads) {
        t->result[k] = 0;

        for (int i = 0; i <= t->degree; i++) {
            int j = k - i;
            if (j >= 0 && j <= t->degree)
                t->result[k] += t->poly1[i] * t->poly2[j];
        }
    }

    return NULL;
}

// Verification 

// Returns 1 if serial and parallel results are identical, 0 otherwise.
int verify_results(void) {
    int result_degree = 2 * degree;
    for (int i = 0; i <= result_degree; i++)
        if (result_serial[i] != result_parallel[i])
            return 0;
    return 1;
}
