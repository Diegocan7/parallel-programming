# Pthreads Programming

## System Specifications

| | |
|---|---|
| **CPU** | AMD Ryzen 5 9600X · 6 cores / 12 threads |
| **OS** | Windows 11 via WSL: Ubuntu 24.04.1 |
| **Compiler** | gcc 13.3.0 |

---

## Repository Structure

```
.
├── polynomial_mult.c     # Exercise 1.1 — Polynomial Multiplication
├── shared_counter.c      # Exercise 1.2 — Shared Counter
├── array_stats.c         # Exercise 1.3 — False Sharing
├── bank_simulation.c     # Exercise 1.4 — Bank System Simulation
├── barriers.c            # Exercise 1.5 — Barrier Implementations
└── Makefile
```

---

## Build & Run

```bash
# Build all
make

# Run all tests
make test-all

# Or per exercise
make test1.1
make test1.2
make test1.3
make test1.4
make test1.5
```

---

## Exercise 1.1 — Polynomial Multiplication

### Description

Parallel multiplication of two degree-N polynomials using pthreads. Each thread is assigned an interleaved subset of indices in the result array, eliminating the need for synchronization since no two threads write to the same memory location.

```bash
./polynomial_mult <degree> <num_threads>
# e.g.
./polynomial_mult 100000 8
```

### Results

| Size (N) | Threads | Serial (s) | Parallel (s) | Speedup |
|:--------:|:-------:|:----------:|:------------:|:-------:|
| 50,000 | 1 | 0.570 | 1.390 | 0.41x |
| 50,000 | 4 | 0.567 | 0.364 | 1.56x |
| 50,000 | 8 | 0.562 | 0.293 | 1.92x |
| 100,000 | 4 | 2.341 | 1.826 | 1.28x |
| 100,000 | 8 | 5.155 | 1.219 | **4.23x** |
| 200,000 | 4 | 9.348 | 6.954 | 1.34x |
| 200,000 | 8 | 9.514 | 4.578 | 2.08x |

### Analysis

- With **1 thread**, overhead from thread creation causes a slowdown (0.41x) with no parallelism benefit.
- **Peak speedup (4.23x)** is achieved at N=100,000 with 8 threads the workload maps ideally onto the 8 logical cores.
- At N=200,000 the gains diminish due to a **memory bandwidth bottleneck** as threads contend for access to large arrays simultaneously.

---

## Exercise 1.2 — Shared Counter

### Description

Comparison of three synchronization methods for safely incrementing a shared counter from multiple threads concurrently:

1. **Mutex** — mutual exclusion (baseline)
2. **Read-Write Lock** — separate reader/writer paths
3. **Atomic Operations** — hardware-level atomics (`__atomic_add_fetch`)

```bash
./shared_counter <iterations_per_thread> <num_threads>
# e.g.
./shared_counter 10000000 4
```

### Results (speedup relative to Mutex)

| Method | 10M / 2 Threads | 10M / 4 Threads | 50M / 4 Threads | 50M / 8 Threads |
|--------|:---------------:|:---------------:|:---------------:|:---------------:|
| **Atomic** | 0.157s (2.8x) | 0.370s (2.7x) | 2.637s (1.9x) | 4.853s (2.2x) |
| **Mutex** | 0.446s (1.0x) | 1.011s (1.0x) | 5.094s (1.0x) | 10.693s (1.0x) |
| **RW Lock** | 0.988s (0.5x) | 2.656s (0.4x) | 15.145s (0.3x) | 35.164s (0.3x) |

### Analysis

- **Atomic operations** are consistently the fastest (2.2x–2.8x over mutex) since they execute at the hardware level, avoiding system call overhead entirely.
- **RW Locks** perform worst (0.3x–0.5x): in a write-only workload they behave like a mutex but carry far heavier kernel-level management overhead.

---

## Exercise 1.3 — False Sharing

### Description

Investigation of the **false sharing** performance penalty, which occurs when threads update independent variables that happen to share a cache line. Two struct layouts are compared:

- **Original:** 4 consecutive `long long` counters → false sharing
- **Optimized:** each counter padded to 56 bytes → each lives on its own 64-byte cache line

```bash
./array_stats <array_size>
# e.g.
./array_stats 100000000
```

### Results (4 Threads)

| Size | Serial (s) | Parallel w/ False Sharing (s) | Parallel Optimized (s) | Speedup (Opt.) |
|:----:|:----------:|:-----------------------------:|:----------------------:|:--------------:|
| 10M | 0.0268 | 0.0456 (0.59x) | 0.0077 | **3.48x** |
| 50M | 0.1387 | 0.2519 (0.55x) | 0.0378 | **3.67x** |
| 100M | 0.2730 | 0.4855 (0.56x) | 0.0761 | **3.59x** |

### Analysis

- The naive parallel version is **~2x slower than serial** due to continuous cache line invalidation across cores.
- With cache-line padding, speedup reaches **~3.6x**, approaching ideal linear scaling for 4 cores.

---

## Exercise 1.4 — Bank System Simulation

### Description

Simulation of a concurrent banking system with parallel money transfers and balance queries. Four synchronization strategies are compared:

| Type | Description |
|------|-------------|
| **Mutex Coarse** | Single global mutex for all accounts |
| **Mutex Fine** | One mutex per account (deadlock-safe ordered locking) |
| **RWLock Coarse** | Single global read-write lock |
| **RWLock Fine** | One read-write lock per account |

```bash
./bank_simulation <accounts> <txns_per_thread> <query_pct> <lock_type> <threads> [delay_us]
# lock_type: 1=Mutex Coarse, 2=Mutex Fine, 3=RWLock Coarse, 4=RWLock Fine
# e.g.
./bank_simulation 1000 1000000 10 2 4
```

### Results

| Scenario | Method A | Method B | Observation |
|----------|:--------:|:--------:|-------------|
| **Write Heavy** (10% reads) | Mutex Coarse: 0.149s | Mutex Fine: 0.048s | Fine is ~3.1x faster |
| **Read Heavy** (90% reads) | Mutex Coarse: 0.058s | RWLock Coarse: 0.267s | Mutex wins — RWLock overhead dominates |
| **Mixed** (50% reads) | Mutex Fine: 0.043s | RWLock Fine: 0.057s | Mutex Fine slightly better |
| **Delay 100μs** / query | RWLock Coarse: 3.305s | RWLock Fine: 1.470s | Fine is ~2.7x faster (concurrent reads) |
| **Scaling** (8 threads) | Mutex Fine: 0.100s | RWLock Fine: 0.143s | Slowdown vs 4 threads (oversubscription) |

### Analysis

- **Coarse vs Fine:** In write-heavy workloads, Fine-Grained Mutex allows concurrent transfers on different accounts 3.1x times faster.
- **Mutex vs RWLock (no delay):** For tiny critical sections, RWLock's reader/writer management overhead is never amortized and plain Mutex wins.
- **Delay scenario:** This is where Fine-Grained RWLock is best: multiple threads can read or write different accounts concurrently, absorbing the latency that would otherwise serialize under a coarse lock.

---

## Exercise 1.5 — Barrier Implementations

### Description

Implementation and comparison of three thread synchronization barriers:

1. **pthread_barrier** — POSIX library barrier
2. **Condition Variable Barrier** — mutex + `pthread_cond_broadcast`
3. **Sense Reversal Barrier** — busy-wait with no system calls

```bash
./barriers <num_threads> <iterations> <barrier_type>
# barrier_type: 1=pthread, 2=cond_var, 3=sense_reversal
# e.g.
./barriers 4 100000 3
```

### Results (100,000 iterations, average of 4 runs)

| Scenario | pthread_barrier | Cond Var Barrier | Sense Reversal |
|----------|:--------------:|:----------------:|:--------------:|
| **4 Threads** | 6.044s | 9.431s | **0.073s** |
| **8 Threads** | 12.260s | 21.803s | **0.610s** |

### Analysis

- The **Sense Reversal Barrier** is orders of magnitude faster (~80x vs pthread) by spinning in userspace and completely avoiding system calls and context switches.
- The **Cond Var Barrier** is the slowest in every barrier crossing requires the OS to sleep and wake all threads.
- At **8 threads**, Sense Reversal degrades from 0.073s to 0.610s due to CPU contention and spinning threads consume cycles while waiting, which hurts when thread count approaches or exceeds physical core count.

> **Note:** Busy-wait barriers are efficient for short waits but waste CPU cycles and **do not scale well** with oversubscription.

---

## Key Takeaways

| Technique | When to use it |
|-----------|----------------|
| **Atomic operations** | Single shared variable with frequent writes |
| **Fine-grained mutex** | High contention with small critical sections |
| **Fine-grained RWLock** | Read-heavy workloads with longer critical sections |
| **Cache-line padding** | Independent writes from different threads in the same struct |
| **Sense Reversal Barrier** | Tight loops with many barriers and thread count ≤ physical cores |
