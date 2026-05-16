#include <stdio.h>
#include <stdlib.h>
#include <omp.h>
#include <time.h>

double get_time();

int main(int argc, char *argv[]) {
    if (argc != 5) {
        printf("Usage: %s <N> <Sparsity (0.0-1.0)> <Iterations> <Threads>\n", argv[0]);
        return 1;
    }

    int N = atoi(argv[1]);              
    double sparsity = atof(argv[2]);    
    int iterations = atoi(argv[3]);     
    int threads = atoi(argv[4]);        

    if (sparsity < 0.0 || sparsity > 1.0) {
        fprintf(stderr, "Error: Sparsity must be a value between 0.0 and 1.0\n");
        return 1;
    }

    omp_set_num_threads(threads);
    srand(time(NULL));

    printf("\nConfiguration\n");
    printf("N: %d, Sparsity: %.2f, Iterations: %d, Threads: %d\n", N, sparsity, iterations, threads);

    // Allocate memory for the dense matrix format and standard vectors.
    long *dense_mat = (long*) malloc(N * N * sizeof(long));
    long *vec_in = (long*) malloc(N * sizeof(long));
    long *vec_out = (long*) malloc(N * sizeof(long));
    long *vec_temp; 

    // Initialize the input vector with random integers.
    for (int i = 0; i < N; i++) {
        vec_in[i] = (rand() % 10) + 1; 
    }

    // Populate the dense matrix, enforcing the requested sparsity ratio.
    int threshold = sparsity * RAND_MAX;
    for (int i = 0; i < N * N; i++) {
        if (rand() < threshold) {
            dense_mat[i] = 0.0;
        } else {
            dense_mat[i] = (rand() % 10) + 1;
        }
    }


    // Compressed Sparse Row (CSR) Construction Phase 
    double start_csr_build = get_time();

    int *row_ptr = (int*) malloc((N + 1) * sizeof(int));
    row_ptr[0] = 0;

    // Determine the number of non-zero elements present in each row.
    #pragma omp parallel for
    for (int i = 0; i < N; i++) {
        int count = 0;
        for (int j = 0; j < N; j++) {
            if (dense_mat[i * N + j] != 0.0) {
                count++;
            }
        }
        row_ptr[i + 1] = count;
    }

    // Compute the prefix sum to establish the starting indices for the CSR arrays.
    for (int i = 0; i < N; i++) {
        row_ptr[i + 1] += row_ptr[i];
    }
    
    int nnz = row_ptr[N]; // Total non-zero count
    printf("Non-zero elements: %d (%.2f%% density)\n", nnz, (double)nnz/(N*N)*100.0);

    long *csr_values = (long*) malloc(nnz * sizeof(long));
    int *csr_col_ind = (int*) malloc(nnz * sizeof(int));

    // Populate the CSR values and column indices arrays based on the computed row pointers.
    #pragma omp parallel for
    for (int i = 0; i < N; i++) {
        int dest_idx = row_ptr[i];
        for (int j = 0; j < N; j++) {
            long val = dense_mat[i * N + j];
            if (val != 0.0) {
                csr_values[dest_idx] = val;
                csr_col_ind[dest_idx] = j;
                dest_idx++;
            }
        }
    }

    double end_csr_build = get_time();
    printf("CSR Construction Time: %.6f sec\n", end_csr_build - start_csr_build);


    // CSR Sparse Matrix-Vector Multiplication (SpMV)
    // Retain a baseline copy of the input vector for subsequent Dense processing.
    long *vec_start = (long*) malloc(N * sizeof(long));
    for(int i = 0; i < N; i++) vec_start[i] = vec_in[i];

    double start_spmv = get_time();

    for (int iter = 0; iter < iterations; iter++) {
        // Execute SpMV using dynamic scheduling to handle potentially unbalanced row loads.
        #pragma omp parallel for schedule(dynamic)
        for (int i = 0; i < N; i++) {
            long sum = 0.0;
            int row_start = row_ptr[i];
            int row_end = row_ptr[i+1];
            
            for (int k = row_start; k < row_end; k++) {
                sum += csr_values[k] * vec_in[csr_col_ind[k]];
            }
            vec_out[i] = sum;
        }
 
        // Cycle the vector pointers for the next iteration.
        vec_temp = vec_in;
        vec_in = vec_out;
        vec_out = vec_temp;
    }

    double end_spmv = get_time();
    printf("CSR SpMV Time (%d iterations): %.6f sec\n", iterations, end_spmv - start_spmv);


    // Dense Matrix Multiplication 
    // Restore the input vector to its original state.
    for(int i = 0; i < N; i++) vec_in[i] = vec_start[i];

    double start_dense = get_time();

    for (int iter = 0; iter < iterations; iter++) {
        #pragma omp parallel for
        for (int i = 0; i < N; i++) {
            long sum = 0.0;
            for (int j = 0; j < N; j++) {
                sum += dense_mat[i * N + j] * vec_in[j];
            }
            vec_out[i] = sum;
        }
        
        vec_temp = vec_in;
        vec_in = vec_out;
        vec_out = vec_temp;
    }

    double end_dense = get_time();
    printf("Dense Matrix Multiplication Time (%d iterations): %.6f sec\n", iterations, end_dense - start_dense);

    // Performance Evaluation
    double total_csr_time = (end_csr_build - start_csr_build) + (end_spmv - start_spmv);
    printf("\nOverall Time Comparison\n");
    printf("Total CSR (Build + SpMV): %.6f sec\n", total_csr_time);
    printf("Total Dense:              %.6f sec\n", end_dense - start_dense);
    
    if (total_csr_time < (end_dense - start_dense)) {
        printf("Result: CSR implementation is faster.\n");
    } else {
        printf("Result: Dense implementation is faster.\n");
    }

    // Clean up allocated memory blocks.
    free(dense_mat);
    free(vec_in); 
    if (vec_out != vec_in) free(vec_out); 
    free(vec_start);
    free(row_ptr);
    free(csr_values);
    free(csr_col_ind);

    return 0;
}

double get_time() {
    return omp_get_wtime();
}