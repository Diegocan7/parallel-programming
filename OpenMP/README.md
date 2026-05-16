# OpenMP Programming

## System Specifications

| | |
|---|---|
| **CPU** | AMD Ryzen 5 9600X · 6 cores / 12 threads |
| **OS** | Windows 11 via WSL: Ubuntu 24.04.1 |
| **Compiler** | gcc 13.3.0 |


## Repository Structure

```text
.
├── poly.c                # Exercise 2.1 — Polynomial Multiplication
├── sparse.c              # Exercise 2.2 — Sparse Matrix-Vector Multiplication
├── msort.c               # Exercise 2.3 — Merge Sort
└── Makefile              # Build and execution commands
 
```

## Build & Run

```bash
# Build all programs
make

# Run tests per exercise
make run_poly
make run_sparse
make run_msort

```

## Exercise 2.1 — Polynomial Multiplication

### Description

Parallel multiplication of polynomials utilizing OpenMP threads. Each thread calculates its designated index pairs and accumulates the partial results into a local, isolated array (`R_local`). Once the highly intensive inner computation loops finish, a `#pragma omp critical` section ensures that the local arrays are safely reduced and merged into the final global array (`R_parallel`) without data corruption.

```bash
./poly <degree> <num_threads>
# e.g.
./poly 100000 8

```

### Results

| Size (N) | Threads | Serial (s) | Parallel (s) | Speedup |
| --- | --- | --- | --- | --- |
| 50,000 | 1 | 0.863 | 0.532 | 1.62x |
| 50,000 | 8 | 0.873 | 0.119 | 7.34x |
| 100,000 | 4 | 3.405 | 0.630 | 5.40x |
| 100,000 | 8 | 3.431 | 0.467 | 7.35x |
| 200,000 | 4 | 13.79 | 2.827 | 4.88x |
| 200,000 | 8 | 13.91 | 1.818 | **7.65x** |

### Analysis

* **Scaling:** The application maps exceptionally well to multi-core architectures, demonstrating near-ideal linear scaling by reaching a 7.65x speedup using 8 threads on a 200,000-element array. Since the polynomial multiplication scales quadratically ($O(n^2)$), the computational gains vastly outweigh the static thread-management overhead.
* **Pthreads vs. OpenMP:** For 100,000 elements across 8 threads, this OpenMP structure completes the task in 0.462s, making it approximately 2.6 times faster than the previous Pthreads implementation from Assignment 1 (which took 1.219s).
* **Memory Optimization:** The primary driver of this immense performance jump is the `R_local` implementation. Keeping partial sums confined to the specific core's L1/L2 cache prevents the false sharing and RAM bus bottlenecks that throttled the direct-write approach. Furthermore, the OpenMP compiler implicitly applies intelligent loop scheduling optimizations that are inherently difficult to replicate manually via pure Pthreads.

## Exercise 2.2 — Sparse Matrix-Vector Multiplication

### Description

Implementation and optimization of Matrix-Vector multiplication comparing a standard Dense matrix format against a Compressed Sparse Row (CSR) format. The algorithm relies on dynamic scheduling (`#pragma omp parallel for schedule(dynamic)`) for the primary computations to correct potential thread load imbalances caused by unequal amounts of non-zero elements across matrix rows.

```bash
./sparse <N> <Sparsity (0.0-1.0)> <Iterations> <Threads>
# e.g.
./sparse 10000 0.9 20 8

```

### Results (N=10,000 / 8 Threads)

| Sparsity | CSR Total (s) | Dense Total (s) | Winner | Observation |
| --- | --- | --- | --- | --- |
| **0%** | 0.795 | 0.395 | Dense | Dense is 2x faster |
| **50%** | 0.418 | 0.400 | Dense | Negligible difference |
| **90%** | 0.110 | 0.396 | CSR | **~3.6x Speedup** |
| **99%** | 0.048 | 0.404 | CSR | **~8.4x Speedup** |

### Analysis

* **Algorithmic Efficiency:** The standard Dense matrix iterates through all $N^2$ elements indiscriminately, severely wasting CPU cycles by continuously multiplying zeros. When matrix sparsity exceeds 50%, CSR skips these redundant loops, unlocking massive execution gains.
* **Amortization Factor:** Pre-calculating and building the internal arrays for the CSR structure carries a heavy initial time penalty. Executing the operation only once renders the CSR setup useless; however, by the 5th iteration, the time investment pays off completely, yielding overall faster execution times than Dense arrays.
* **Memory Bound Saturation:** Due to the low arithmetic density of the SpMV operations, scaling threads strictly hits a plateau after 4 parallel threads. The CPU processes the values much faster than the memory bus can retrieve them from RAM. Moving to 8 threads actually degrades or stalls performance due to fierce bus contention that overrides any minor computational split.


## Exercise 2.3 — Merge Sort

### Description

Parallelization of the classic Mergesort recursive sort relying on the OpenMP Tasks paradigm. To navigate the heavy operating system tax of generating thousands of tiny tasks, the code dictates that any sub-array containing fewer than 32,768 elements defaults directly to serial sorting. A `#pragma omp taskwait` barrier synchronizes the recursion tree, ensuring both lower halves are verified as completely sorted prior to initializing the merge phase.

```bash
./msort <N> <Mode: 0=Serial, 1=Parallel> <Threads>
# e.g.
./msort 100000000 1 8

```

### Results (100,000,000 integers)

| Threads | Serial Time (s) | Parallel Time (s) | Speedup |
| --- | --- | --- | --- |
| **2** | 8.357 | 4.979 | 1.68x |
| **4** | 8.357 | 4.217 | 1.98x |
| **8** | 8.357 | 2.903 | **2.88x** |

### Analysis

* **Execution Reduction:** Large-scale list sorting exhibits great parallel potential, managing to process an array of 100 million unordered integers in 2.9 seconds via 8 threads (down from 8.36 seconds linearly).
* **Data Bus Limitations:** While overall execution drops heavily, pure speedup scaling exhibits non-linear, sub-optimal scaling patterns. Re-writing the combined lists back to system memory locations causes continuous memory-bus saturation, forcing threads to idle while they await RAM transactions.
* **Algorithmic Thread Starvation:** The merge process intrinsically serializes toward the end. When combining the final two blocks of 50 million integers, all subordinate parallel threads drop to an idle state as a single thread handles the master merge.

## Key Takeaways

| Technique | When to use it |
| --- | --- |
| **Local Memory Accumulation** | Avoiding high traffic or cache line invalidation inside heavy parallel loops writing to a shared target. |
| **CSR Structure** | Traversing dense matrices containing immense pockets of identical redundant data, specifically when the operation iterations exceed the setup cost. |
| **Dynamic Work Scheduling** | Dispersing calculations involving unequal structural workload times (like unpredictable line spans) across parallel threads. |
| **Task Threshold Stops** | Implementing recursive parallelism structures where granularly fracturing instructions drops them beneath the threshold of pure overhead costs. |
