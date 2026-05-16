#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <mpi.h>
#include <string.h>

int main(int argc, char *argv[])
{
    int rank, size;
    
    // Initialize MPI Environment
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    int N = 0;
    double sparsity = 0.0;
    int iterations = 0;

    // Command-line argument parsing and validation on Master (Rank 0)
    if (rank == 0)
    {
        if (argc != 4)
        {
            printf("Usage: %s <N> <Sparsity 0.0-1.0> <Iterations>\n", argv[0]);
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        N = atoi(argv[1]);
        sparsity = atof(argv[2]);
        iterations = atoi(argv[3]);

        // Enforce workload divisibility constraint
        if (N % size != 0)
        {
            printf("Error: Matrix dimension N (%d) must be strictly divisible by the process count (%d).\n", N, size);
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
    }

    // Broadcast configuration parameters to all worker processes
    MPI_Bcast(&N, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&sparsity, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Bcast(&iterations, 1, MPI_INT, 0, MPI_COMM_WORLD);

    int local_N = N / size; // Rows allocated per process

    // Pointers for Master structures
    long *dense_matrix = NULL;
    long *csr_values = NULL;
    int *csr_col_ind = NULL;
    int *row_lengths_global = NULL; 

    double start_creation = MPI_Wtime();

    // Matrix Generation and CSR Construction (Rank 0)
    if (rank == 0)
    {
        srand(time(NULL));
        dense_matrix = (long *)malloc(N * N * sizeof(long));
        row_lengths_global = (int *)malloc(N * sizeof(int));

        int total_nnz = 0;
        int threshold = sparsity * RAND_MAX;

        // Populate dense matrix while simultaneously counting non-zero elements
        for (int i = 0; i < N; i++)
        {
            int row_nnz = 0;
            for (int j = 0; j < N; j++)
            {
                if (rand() > threshold)
                {
                    dense_matrix[i * N + j] = (rand() % 10) + 1;
                    row_nnz++;
                }
                else
                {
                    dense_matrix[i * N + j] = 0.0;
                }
            }
            row_lengths_global[i] = row_nnz;
            total_nnz += row_nnz;
        }

        csr_values = (long *)malloc(total_nnz * sizeof(long));
        csr_col_ind = (int *)malloc(total_nnz * sizeof(int));

        // Compress the dense format into standard CSR representation
        int current_idx = 0;
        for (int i = 0; i < N; i++)
        {
            for (int j = 0; j < N; j++)
            {
                if (dense_matrix[i * N + j] != 0.0)
                {
                    csr_values[current_idx] = dense_matrix[i * N + j];
                    csr_col_ind[current_idx] = j;
                    current_idx++;
                }
            }
        }
    }

    double end_creation = MPI_Wtime();

    // CSR Distribution Preparations 
    int *local_row_lengths = (int *)malloc(local_N * sizeof(int));

    // Scatter the row length mapping so each process knows its data footprint
    MPI_Scatter(row_lengths_global, local_N, MPI_INT,
                local_row_lengths, local_N, MPI_INT,
                0, MPI_COMM_WORLD);

    // Calculate local non-zero counts and establish local row pointers
    int local_nnz = 0;
    int *local_row_ptr = (int *)malloc((local_N + 1) * sizeof(int));
    local_row_ptr[0] = 0;

    for (int i = 0; i < local_N; i++)
    {
        local_nnz += local_row_lengths[i];
        local_row_ptr[i + 1] = local_nnz;
    }

    // Prepare variables for the irregular Scatterv operation
    int *sendcounts = NULL;
    int *displs = NULL;
    long *local_values = (long *)malloc(local_nnz * sizeof(long));
    int *local_col_ind = (int *)malloc(local_nnz * sizeof(int));

    double start_comm_csr = MPI_Wtime();

    // Master calculates offsets and displacement maps for Scatterv
    if (rank == 0)
    {
        sendcounts = (int *)malloc(size * sizeof(int));
        displs = (int *)malloc(size * sizeof(int));

        int offset = 0;
        for (int i = 0; i < size; i++)
        {
            int proc_nnz = 0;
            for (int k = 0; k < local_N; k++)
            {
                proc_nnz += row_lengths_global[i * local_N + k];
            }
            sendcounts[i] = proc_nnz;
            displs[i] = offset;
            offset += proc_nnz;
        }
    }

    // Distribute irregular CSR arrays using MPI_Scatterv
    MPI_Scatterv(csr_values, sendcounts, displs, MPI_DOUBLE,
                 local_values, local_nnz, MPI_DOUBLE,
                 0, MPI_COMM_WORLD);

    MPI_Scatterv(csr_col_ind, sendcounts, displs, MPI_INT,
                 local_col_ind, local_nnz, MPI_INT,
                 0, MPI_COMM_WORLD);

    double end_comm_csr = MPI_Wtime();

    // CSR Vector Operations 
    long *vector_x = (long *)malloc(N * sizeof(long));
    long *local_y = (long *)malloc(local_N * sizeof(long)); 

    // Initialize the target vector
    if (rank == 0)
    {
        for (int i = 0; i < N; i++)
            vector_x[i] = 1.0; 
    }
    
    // Broadcast target vector to all workers
    MPI_Bcast(vector_x, N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    double start_calc_csr = MPI_Wtime();

    for (int iter = 0; iter < iterations; iter++)
    {
        // Execute SpMV calculation on local data chunks
        for (int i = 0; i < local_N; i++)
        {
            double sum = 0.0;
            int start = local_row_ptr[i];
            int end = local_row_ptr[i + 1];
            for (int k = start; k < end; k++)
            {
                sum += local_values[k] * vector_x[local_col_ind[k]];
            }
            local_y[i] = sum;
        }

        // Aggregate results utilizing Allgather, as every process requires the full vector for sequential loops
        MPI_Allgather(local_y, local_N, MPI_DOUBLE,
                      vector_x, local_N, MPI_DOUBLE,
                      MPI_COMM_WORLD);
    }

    double end_calc_csr = MPI_Wtime();
    double total_time_csr = (end_creation - start_creation) + (end_comm_csr - start_comm_csr) + (end_calc_csr - start_calc_csr);


    // Baseline: Dense Matrix Multiplication 
    long *local_dense = (long *)malloc(local_N * N * sizeof(long));

    // Scatter standard Dense matrix chunks
    double start_comm_dense = MPI_Wtime();
    MPI_Scatter(dense_matrix, local_N * N, MPI_DOUBLE,
                local_dense, local_N * N, MPI_DOUBLE,
                0, MPI_COMM_WORLD);
    double end_comm_dense = MPI_Wtime();

    // Reset target vector for baseline test
    if (rank == 0)
    {
        for (int i = 0; i < N; i++)
            vector_x[i] = 1.0;
    }
    MPI_Bcast(vector_x, N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    double start_calc_dense = MPI_Wtime();

    for (int iter = 0; iter < iterations; iter++)
    {
        // Compute standard inner loop multiplication
        for (int i = 0; i < local_N; i++)
        {
            double sum = 0.0;
            for (int j = 0; j < N; j++)
            {
                sum += local_dense[i * N + j] * vector_x[j];
            }
            local_y[i] = sum;
        }
        
        // Aggregate dense results
        MPI_Allgather(local_y, local_N, MPI_DOUBLE,
                      vector_x, local_N, MPI_DOUBLE,
                      MPI_COMM_WORLD);
    }
    
    double end_calc_dense = MPI_Wtime();
    double total_time_dense = (end_creation - start_creation) + (end_comm_dense - start_comm_dense) + (end_calc_dense - start_calc_dense);

    if (rank == 0)
    {
        printf("MPI Sparse Matrix (N=%d, Sparsity=%.2f, Iterations=%d, Processes=%d)\n", N, sparsity, iterations, size);
        printf("[CSR Format] Build Time:      %.6f sec\n", end_creation - start_creation);
        printf("[CSR Format] Comm Time:       %.6f sec\n", end_comm_csr - start_comm_csr);
        printf("[CSR Format] Calc Time:       %.6f sec\n", end_calc_csr - start_calc_csr);
        printf("[CSR Format] TOTAL Time:      %.6f sec\n", total_time_csr);
        printf("[Dense Format] Comm Time:     %.6f sec\n", end_comm_dense - start_comm_dense);
        printf("[Dense Format] Calc Time:     %.6f sec\n", end_calc_dense - start_calc_dense);
        printf("[Dense Format] TOTAL Time:    %.6f sec\n", total_time_dense);


        // Free Master-specific allocations
        free(dense_matrix);
        free(csr_values);
        free(csr_col_ind);
        free(row_lengths_global);
        free(sendcounts);
        free(displs);
    }

    // Free shared worker allocations
    free(local_row_lengths);
    free(local_row_ptr);
    free(local_values);
    free(local_col_ind);
    free(vector_x);
    free(local_y);
    free(local_dense);

    MPI_Finalize();
    return 0;
}