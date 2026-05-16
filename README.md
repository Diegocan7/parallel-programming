# Parallel Programming

The goal of these projects is to analyze the performance, scalability, and bottlenecks of Shared Memory architectures (**Pthreads**, **OpenMP**) versus Distributed Memory architectures (**MPI**).

## System Specifications
All tests and benchmarks were executed on the following setup:
| | |
|---|---|
| **CPU** | AMD Ryzen 5 9600X · 6 cores / 12 threads |
| **OS** | Windows 11 via WSL: Ubuntu 24.04.1 |
| **Compiler** | gcc 13.3.0 / mpicc |

---

## Part 1: POSIX Threads (Pthreads)

**Brief Analysis:** Working directly with Pthreads highlighted the raw cost of manual thread management and OS-level synchronization. The biggest takeaway here was the devastating impact of **False Sharing** (where threads invalidate each other's cache lines), which caused massive slowdowns until I manually padded the structs to 64 bytes. Additionally, this section proved that for highly granular operations, hardware-level **Atomic Operations** absolutely crush standard OS Mutexes and Read-Write Locks in terms of speed.

### Experiments

* **Polynomial Multiplication:** Parallelized degree-N polynomial multiplication. Achieved a peak speedup of **4.23x** with 8 threads on 100k elements. Performance degraded at 200k elements due to memory bandwidth bottlenecks.
* **Shared Counter:** Compared synchronization methods. Atomic operations (`__atomic_add_fetch`) were consistently **2.2x–2.8x faster** than standard Mutexes. Read-Write locks performed the worst due to heavy kernel overhead.
* **False Sharing:** Investigated cache-line invalidation. By padding shared counters to 56 bytes (giving each its own 64-byte cache line), the execution went from a ~2x slowdown to a **3.6x speedup**.
* **Bank Simulation:** Simulated concurrent transfers. Fine-grained Mutexes (one per account) outperformed a global coarse Mutex by **~3.1x** in write-heavy workloads.
* **Barrier Implementations:** Built a custom userspace "Sense Reversal" barrier that spun without sleeping. It executed **~80x faster** than the standard `pthread_barrier`, though it scaled poorly when thread counts exceeded physical cores.

**[Read the full Pthreads Report & Benchmarks](./pthreads/README.md)**


## Part 2: OpenMP

**Brief Analysis:** OpenMP abstracted away the heavy thread management, allowing me to focus on loop scheduling and memory scoping. The main lesson here was how efficient local memory accumulation is; by having each thread write to a `local_array` and only merging at the very end with a `#pragma omp critical`, the code naturally avoided the False Sharing traps from Part 1. Furthermore, using `schedule(dynamic)` proved essential for keeping threads busy when dealing with irregular data structures like Sparse Matrices.

### Experiments

* **Polynomial Multiplication:** Implemented using `#pragma omp parallel`. By isolating partial sums in thread-local caches (`R_local`), this approach was **~2.6x faster** than the direct-write Pthreads version, achieving a near-ideal **7.65x speedup** on 8 threads.
* **Sparse Matrix-Vector Multiplication (SpMV):** Compared standard Dense matrices against Compressed Sparse Row (CSR) formats. While CSR has a heavy initial setup cost, it yielded an **8.4x speedup** on matrices with 99% sparsity, completely paying off the setup cost after just 5 iterations. 
* **Merge Sort:** Parallelized a recursive Mergesort using OpenMP Tasks. To prevent task-creation overhead from ruining performance, sub-arrays smaller than 32,768 elements were forced to sort sequentially. Reached a **2.88x speedup** on 100 million integers before hitting memory-bus limitations.  

**[Read the full OpenMP Report & Benchmarks](./OpenMP/README.md)**

## Part 3: Message Passing Interface (MPI)

**Brief Analysis:** Moving to MPI shifted the architecture from shared memory to distributed, isolated memory spaces. The immediate benefit was that False Sharing completely disappeared natively. The trade-off, however, was the overhead of packaging and sending data across processes. Dealing with irregular data (like distributing the CSR arrays) required complex `MPI_Scatterv` logic. Ultimately, MPI matched OpenMP's speeds for most tasks, only falling slightly behind at massive scales due to communication overhead.

### Experiments

* **Polynomial Multiplication:** Utilized `MPI_Scatter` to distribute chunks of Polynomial A and `MPI_Bcast` to send the entirety of Polynomial B to all processes. Because the partial results overlapped, `MPI_Reduce` with `MPI_SUM` was used to safely aggregate the final array. Achieved a **4.14x speedup** on 8 processes.
* **Sparse Matrix-Vector Multiplication (SpMV):** Distributed a CSR matrix across processes using `MPI_Scatterv` (since processes received equal rows but unequal non-zero values), followed by `MPI_Allgather` to reconstruct the vector after each iteration. The CSR format ran **~1.33x faster** than the Dense format on highly sparse data, though scaling past 4 processes caused a slight slowdown due to RAM bus saturation.

**[Read the full MPI Report & Benchmarks](./MPI/README.md)**
  
---

## How to Build & Run
Each section is contained within its own directory with a dedicated `Makefile`. 
