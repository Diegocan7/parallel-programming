#include <stdio.h>
#include <stdlib.h>
#include <omp.h>
#include <time.h>

// Threshold to mitigate OpenMP task creation overhead for small sub-arrays.
#define TASK_THRESHOLD 32768 

double get_time();
void merge(int *arr, int n);
void mergesort_recursive(int *arr, int n, int mode);

int main(int argc, char *argv[]) {
    if (argc != 4) {
        printf("Usage: %s <N> <Mode: 0=Serial, 1=Parallel> <Threads>\n", argv[0]);
        return 1;
    }

    int N = atoi(argv[1]);
    int mode = atoi(argv[2]);
    int threads = atoi(argv[3]);

    omp_set_num_threads(threads);

    // Allocate memory and initialize the array with random integers.
    int *arr = (int*) malloc(N * sizeof(int));
    srand(42); 
    for (int i = 0; i < N; i++) {
        arr[i] = rand();
    }

    printf("--- Configuration ---\n");
    printf("N: %d, Mode: %s, Threads: %d\n", N, (mode == 1 ? "Parallel" : "Serial"), threads);

    // Execute the sorting algorithm based on the selected mode.
    double start_time = get_time();

    if (mode == 1) {
        #pragma omp parallel
        {
            // A single master thread initiates the recursive sorting process.
            #pragma omp single
            {
                mergesort_recursive(arr, N, mode);
            }
        }
    } else {
        // Standard serial execution.
        mergesort_recursive(arr, N, mode);
    }

    double end_time = get_time();
    printf("Sorting Time: %.6f sec\n", end_time - start_time);

    // Validate that the array is sorted correctly in ascending order.
    int sorted = 1;
    for (int i = 0; i < N - 1; i++) {
        if (arr[i] > arr[i+1]) {
            sorted = 0;
            break;
        }
    }
    
    if (sorted) {
        printf("Validation: SUCCESS (Array is correctly sorted).\n");
    } else {
        printf("Validation: FAILED (Array is not sorted).\n");
    }

    free(arr);
    return 0;
}

double get_time() {
    return omp_get_wtime();
}

// Helper function to merge two sorted halves of an array.
void merge(int *arr, int n) {
    int mid = n / 2;
    int i = 0, j = mid, k = 0;
    
    // Allocate temporary array for the merge process.
    int *temp = (int*) malloc(n * sizeof(int));
    if (!temp) {
        fprintf(stderr, "Fatal error: Memory allocation failed in merge function!\n");
        exit(1);
    }

    while (i < mid && j < n) {
        if (arr[i] <= arr[j]) {
            temp[k++] = arr[i++];
        } else {
            temp[k++] = arr[j++];
        }
    }
    
    // Copy any remaining elements from the left or right sub-arrays.
    while (i < mid) temp[k++] = arr[i++];
    while (j < n)   temp[k++] = arr[j++];

    // Transfer the merged elements back to the original array.
    for (i = 0; i < n; i++) {
        arr[i] = temp[i];
    }

    free(temp);
}

// Recursive mergesort implementation.
// mode: 0 = serial execution, 1 = parallel execution using tasks.
void mergesort_recursive(int *arr, int n, int mode) {
    if (n < 2) return;

    if (mode == 1) {
        // Spawn OpenMP tasks if the sub-array size exceeds the threshold.
        // Otherwise, fall back to sequential execution to avoid overhead.
        #pragma omp task shared(arr) if(n > TASK_THRESHOLD)
        mergesort_recursive(arr, n/2, mode);

        #pragma omp task shared(arr) if(n > TASK_THRESHOLD)
        mergesort_recursive(arr + n/2, n - n/2, mode);

        // Enforce synchronization to ensure both halves are sorted prior to merging.
        #pragma omp taskwait
    } else {
        // Standard recursive calls for sequential sorting.
        mergesort_recursive(arr, n/2, mode);
        mergesort_recursive(arr + n/2, n - n/2, mode);
    }

    // Merge operation executed sequentially by the assigned thread.
    merge(arr, n);
}