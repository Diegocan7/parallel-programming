#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <omp.h>
#include <string.h>

// Helper function to fetch the current time accurately.
double get_time();

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s <polynomial degree n> <number of threads>\n", argv[0]);
        return 1;
    }

    int n = atoi(argv[1]);
    int num_threads = atoi(argv[2]);
    
    int poly_size = n + 1;
    int res_size = 2 * n + 1;

    printf("Configuration\n");
    printf("Degree (n): %d\n", n);
    printf("Threads: %d\n", num_threads);
    printf("\n");

    omp_set_num_threads(num_threads);

    // Memory allocation and initialization phase.
    double start_time = get_time();

    long long *P1 = (long long*) malloc(poly_size * sizeof(long long));
    long long *P2 = (long long*) malloc(poly_size * sizeof(long long));
    long long *R_serial = (long long*) calloc(res_size, sizeof(long long));
    long long *R_parallel = (long long*) calloc(res_size, sizeof(long long));

    if (!P1 || !P2 || !R_serial || !R_parallel) {
        fprintf(stderr, "Fatal error: Memory allocation failed!\n");
        return 1;
    }

    srand(time(NULL));
    
    // Populate the polynomials with random non-zero coefficients.
    for (int i = 0; i < poly_size; i++) {
        P1[i] = (rand() % 10) + 1;
        P2[i] = (rand() % 10) + 1;
    }

    double end_time = get_time();
    printf("Initialization Time: %.6f sec\n", end_time - start_time);

    // Serial Execution
    start_time = get_time();
    
    for (int i = 0; i < poly_size; i++) {
        for (int j = 0; j < poly_size; j++) {
            R_serial[i + j] += P1[i] * P2[j];
        }
    }

    end_time = get_time();
    double serial_time = end_time - start_time;
    printf("Serial Execution Time: %.6f sec\n", serial_time);

    // Parallel Execution
    start_time = get_time();

    #pragma omp parallel
    {
        // Allocate a thread-local array to accumulate partial results and prevent race conditions.
        long long *R_local = (long long*) calloc(res_size, sizeof(long long));
        
        // Distribute the iterations of the outer loop evenly across available threads.
        #pragma omp for schedule(static)
        for (int i = 0; i < poly_size; i++) {
            for (int j = 0; j < poly_size; j++) {
                // Compute and store the partial result in the local array.
                R_local[i + j] += P1[i] * P2[j];
            }
        }

        // Utilize a critical section to safely aggregate thread-local sums into the global result array.
        #pragma omp critical
        {
            for (int k = 0; k < res_size; k++) {
                R_parallel[k] += R_local[k];
            }
        }

        // Free the local memory assigned to the current thread.
        free(R_local);
    }

    end_time = get_time();
    double parallel_time = end_time - start_time;
    printf("Parallel Execution Time: %.6f sec\n", parallel_time);

    // Compare parallel results against the serial baseline to verify correctness.
    int correct = 1;
    for (int k = 0; k < res_size; k++) {
        if (R_serial[k] != R_parallel[k]) {
            correct = 0;
            printf("Mismatch at index %d: Serial=%lld, Parallel=%lld\n", k, R_serial[k], R_parallel[k]);
            break;
        }
    }

    if (correct) {
        printf("Validation: SUCCESS (Outputs are identical).\n");
    } else {
        printf("Validation: FAILED.\n");
    }

    // Calculate and display the achieved performance gain.
    if (parallel_time > 0) {
        printf("Achieved Speedup: %.2fx\n", serial_time / parallel_time);
    }

    free(P1);
    free(P2);
    free(R_serial);
    free(R_parallel);

    return 0;
}

double get_time() {
    return omp_get_wtime();
}