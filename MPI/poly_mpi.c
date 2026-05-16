#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <mpi.h>

int main(int argc, char *argv[])
{
    int rank, size;
    int n;
    long long *A = NULL, *B = NULL, *C = NULL; // Master structures (Rank 0)
    long long *local_A = NULL, *local_C = NULL; // Worker structures
    long long *B_local = NULL; // Broadcasted structure for all ranks

    // Initialize MPI Environment
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (argc != 2)
    {
        if (rank == 0)
            printf("Usage: %s <Degree N>", argv[0]);
        MPI_Finalize();
        return 1;
    }

    n = atoi(argv[1]);
    int poly_size = n + 1;
    int res_size = 2 * n + 1;

    // Validate that the workload can be distributed evenly across processes.
    if (poly_size % size != 0)
    {
        if (rank == 0)
        {
            printf("Error: Polynomial size + 1 (%d) must be divisible by the number of processes (%d).", poly_size, size);
            printf("Suggestion: Try N=%d or adjust the process count.", size * (poly_size / size) - 1);
        }
        MPI_Finalize();
        return 1;
    }

    int chunk_size = poly_size / size;

    // Data generation restricted to Master (Rank 0)
    if (rank == 0)
    {
        A = (long long *)malloc(poly_size * sizeof(long long));
        B = (long long *)malloc(poly_size * sizeof(long long));
        C = (long long *)calloc(res_size, sizeof(long long));

        srand(time(NULL));
        for (int i = 0; i < poly_size; i++)
        {
            A[i] = (rand() % 10) + 1;
            B[i] = (rand() % 10) + 1;
        }
    }

    // Allocate requisite local memory for all participating processes.
    local_A = (long long *)malloc(chunk_size * sizeof(long long));
    B_local = (long long *)malloc(poly_size * sizeof(long long));
    local_C = (long long *)calloc(res_size, sizeof(long long));

    // Synchronize processes before starting the main timers.
    MPI_Barrier(MPI_COMM_WORLD);
    double start_total = MPI_Wtime();

    // Communication Phase: Data Distribution 
    double start_comm = MPI_Wtime();

    // Scatter chunks of Polynomial A from Master to all processes.
    MPI_Scatter(A, chunk_size, MPI_LONG_LONG,
                local_A, chunk_size, MPI_LONG_LONG,
                0, MPI_COMM_WORLD);

    // Master primes its local B array before the broadcast.
    if (rank == 0)
    {
        for (int i = 0; i < poly_size; i++)
            B_local[i] = B[i];
    }
    
    // Broadcast the entirety of Polynomial B to all processes.
    MPI_Bcast(B_local, poly_size, MPI_LONG_LONG, 0, MPI_COMM_WORLD);

    MPI_Barrier(MPI_COMM_WORLD);
    double end_comm = MPI_Wtime();

    // Computation Phase
    double start_calc = MPI_Wtime();

    int global_offset = rank * chunk_size;

    // Each process computes the partial products for its assigned chunk of A against the full B array.
    for (int i = 0; i < chunk_size; i++)
    {
        for (int j = 0; j < poly_size; j++)
        {
            local_C[(global_offset + i) + j] += local_A[i] * B_local[j];
        }
    }

    MPI_Barrier(MPI_COMM_WORLD);
    double end_calc = MPI_Wtime();

    // Communication Phase: Data Aggregation 
    double start_recv = MPI_Wtime();

    // Aggregate overlapping partial results utilizing MPI_Reduce with the MPI_SUM operation.
    // MPI_Gather cannot be used here due to the overlapping indices inherent in polynomial multiplication.
    MPI_Reduce(local_C, C, res_size, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    MPI_Barrier(MPI_COMM_WORLD);
    double end_recv = MPI_Wtime();
    double end_total = MPI_Wtime();

    // Output performance metrics exclusively from the Master process.
    if (rank == 0)
    {
        printf("MPI Polynomial Multiplication (N=%d, Processes=%d)", n, size);
        printf("Comm Time (Scatter/Bcast): %.6f sec", end_comm - start_comm);
        printf("Calculation Time:          %.6f sec", end_calc - start_calc);
        printf("Receive Time (Reduce):     %.6f sec", end_recv - start_recv);
        printf("Total Execution Time:      %.6f sec", end_total - start_total);

        // Free Master-specific memory blocks.
        free(A);
        free(B);
        free(C);
    }

    // Free local memory blocks shared by all processes.
    free(local_A);
    free(B_local);
    free(local_C);

    MPI_Finalize();
    return 0;
}