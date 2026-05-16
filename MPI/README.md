# MPI Programming

## System Specifications

| | |
|---|---|
| **CPU** | AMD Ryzen 5 9600X · 6 cores / 12 threads |
| **OS** | Windows 11 via WSL: Ubuntu 24.04.1 |
| **Compiler** | mpicc (gcc 13.3.0 under the hood) |


## Repository Structure

```text
.
├── poly_mpi.c            # Exercise 3.1 — Polynomial Multiplication using MPI
├── sparse_mpi.c          # Exercise 3.2 — Sparse Matrix-Vector Multiplication using MPI
└── Makefile              # Build and execution commands
 

```

## Build & Run

```bash
# Build all programs
make

# Run tests per exercise
make run_mpi_poly
make run_mpi_sparse


```

## Exercise 3.1 — Polynomial Multiplication

### Description

Parallel multiplication of polynomials utilizing the Message Passing Interface (MPI). The implementation partitions the coefficient array of Polynomial A, while fully duplicating Polynomial B across all processes. Process 0 distributes equal chunks of Polynomial A using `MPI_Scatter` and broadcasts the entirety of Polynomial B using `MPI_Bcast`. Each process calculates its partial products and stores them in a local results array (`local_C`). Because the partial products from different chunks overlap in their resulting indices, the `MPI_Reduce` function is used with the `MPI_SUM` operation to safely aggregate the scattered chunks back into the final result array on Process 0.

```bash
mpirun --oversubscribe -np <processes> ./poly_mpi <degree>
# e.g.
mpirun --oversubscribe -np 8 ./poly_mpi 49999


```

### Results

**Scaling (N = 49,999)**

| Processes | Send Time (s) | Calc Time (s) | Receive Time (s) | Total Time (s) | Speedup |
| --- | --- | --- | --- | --- | --- |
| **1 (Serial)** | 0.00013 | 0.5480 | 0.00015 | 0.5483 | 1.00x |
| **2** | 0.00021 | 0.2786 | 0.00022 | 0.2790 | 1.97x |
| **4** | 0.00045 | 0.1546 | 0.00105 | 0.1553 | 3.53x |
| **8** | 0.00095 | 0.1297 | 0.00231 | 0.1324 | 4.14x |

**Cross-Model Performance Comparison (8 Threads / Processes)**

| Size (N) | MPI | OpenMP (Ex 2) | Pthreads (Ex 1) | Observation |
| --- | --- | --- | --- | --- |
| **50k** | 0.132s | 0.119s | 0.293s | MPI is comparable to OpenMP, far faster than Pthreads. |
| **100k** | 0.473s | 0.467s | 1.219s | MPI and OpenMP maintain excellent, near-identical performance. |
| **200k** | 1.994s | 1.818s | 4.578s | OpenMP edges out MPI on massive workloads. |

### Analysis

* **Scaling:** We achieve near-linear speedup up to 4 processes (3.53x). At 8 processes, the performance gains diminish (4.14x). This ceiling is hit because the system physically possesses only 6 CPU cores, causing oversubscription overhead.
* **MPI vs. Shared Memory:** The MPI implementation completely outclasses the direct-write Pthreads approach (~2.5x faster at N=100k) because isolated memory spaces inherently prevent the False Sharing phenomenon that crippled Pthreads.
* **MPI vs. OpenMP:** Even with the added overhead of explicit network/memory communication (scattering and reducing data), MPI keeps pace with OpenMP almost perfectly. However, at extreme sizes (N=200k), OpenMP's zero-copy shared memory architecture pulls slightly ahead of MPI's message-passing overhead.
* **Communication Overhead:** The recorded send and receive communication times scale up as more processes are added, but they remain an incredibly negligible fraction of the overall execution time.

## Exercise 3.2 — Sparse Matrix-Vector Multiplication

### Description

Implementation and optimization of Matrix-Vector multiplication comparing a standard Dense matrix format against a Compressed Sparse Row (CSR) format using MPI. Process 0 generates the matrix and compresses it into CSR arrays. Because each process receives an equal number of rows but an *unequal* amount of non-zero values, `MPI_Scatterv` is utilized to distribute the `values` and `col_ind` arrays dynamically. After calculating the partial vector (`local_y`), `MPI_Allgather` is required to ensure every single process receives the fully updated result vector needed as the input for the next iteration loop.

```bash
mpirun --oversubscribe -np <processes> ./sparse_mpi <N> <Sparsity (0.0-1.0)> <Iterations>
# e.g.
mpirun --oversubscribe -np 4 ./sparse_mpi 10000 0.9 20


```

### Results

**Impact of Sparsity (N = 10,000 | 10 Iterations | 4 Processes)**

| Sparsity | CSR Total Time (s) | Dense Total Time (s) | Winner |
| --- | --- | --- | --- |
| **0%** | 3.522 | 3.486 | Dense |
| **50%** | 2.518 | 2.658 | CSR (Marginal) |
| **90%** | 1.290 | 1.602 | CSR (~1.24x faster) |
| **99%** | 1.100 | 1.467 | CSR (~1.33x faster) |

**Amortization of Construction Cost (N = 10,000 | 90% Sparsity)**

| Iterations | CSR Total (s) | Dense Total (s) | Observation |
| --- | --- | --- | --- |
| **1** | 1.259 | 1.559 | CSR is faster immediately due to Heavy Dense communication. |
| **5** | 1.261 | 1.545 | The difference begins to grow. |
| **10** | 1.258 | 1.636 | CSR lead solidifies. |
| **20** | 1.265 | 1.845 | The performance gap reaches its maximum. |

**Scaling & Performance (N = 10,000 | 90% Sparsity)**

| Processes | Calc Time (s) | Speedup |
| --- | --- | --- |
| **1** | 0.0620 | 1.00x |
| **2** | 0.0327 | 1.90x |
| **4** | 0.0284 | 2.18x |
| **8** | 0.0310 | 2.00x (Slowdown) |

### Analysis

* **Format Efficiency:** The CSR format is strictly beneficial for highly sparse matrices (>90%). It skips millions of zero-value multiplications. However, for dense matrices (0%), the indirect memory lookups required by CSR (`col_ind`) make it slower than standard Dense iteration.
* **Cost Amortization:** Building the CSR structure is an expensive, single-threaded bottleneck taking roughly ~1.2 seconds. However, this is a one-time penalty. The more iterations the algorithm runs, the more the initial cost is absorbed, drastically widening the gap against the Dense format.
* **Memory Bandwidth Saturation:** Parallel scaling works well up to 4 processes (2.18x speedup). Pushing to 8 processes causes execution times to regress. SpMV is an intrinsically memory-bound algorithm. At 8 processes, the CPU cores demand data faster than the system's RAM bus can supply it, causing a bottleneck that negates the extra compute power.

## Key Takeaways

| Technique | When to use it |
| --- | --- |
| **`MPI_Scatter` vs `MPI_Scatterv**` | Use `Scatter` for uniformly sized memory blocks (like splitting Polynomial A). Use `Scatterv` for irregular workloads where processes receive differing amounts of data (like non-zero CSR values). |
| **`MPI_Reduce`** | Crucial for combining overlapping partial results (like polynomial arrays) back into a master list securely using operations like `MPI_SUM`. |
| **`MPI_Allgather`** | Necessary when all distributed worker processes need the complete final output of an iteration to proceed to the next step. |
| **Data Partitioning** | Distributing arrays across isolated process memory naturally solves the cache invalidation (False Sharing) issues found in threaded environments. |
