/* Simulates a multi-threaded banking system where threads concurrently
perform two types of transactions:
- Transfer : move a random amount between two distinct accounts (write)
- Balance  : read the balance of a single account (read)

Four synchronization strategies are compared:
1. Mutex Coarse   — one global mutex covering all accounts
2. Mutex Fine     — one mutex per account (higher concurrency)
3. RWLock Coarse  — one global rwlock (readers can run in parallel)
4. RWLock Fine    — one rwlock per account

Fine-grained locking acquires locks in a canonical order (lower index
first) to prevent deadlocks when two accounts must be locked together.

Correctness invariant: the total balance across all accounts must be
identical before and after the simulation (money is only transferred,
never created or destroyed). */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>
#include <unistd.h>

// Lock-type identifiers
#define LOCK_MUTEX_COARSE  1
#define LOCK_MUTEX_FINE    2
#define LOCK_RWLOCK_COARSE 3
#define LOCK_RWLOCK_FINE   4

// Globals

int  *accounts;                    // Array of account balances
int   num_accounts;                // Total number of accounts
int   num_threads;                 // Number of worker threads
long  transactions_per_thread;     // Transactions each thread executes
int   balance_query_percent;       // % of transactions that are reads
int   lock_type;                   // Selected synchronization strategy
int   delay_microseconds = 0;      // Artificial delay inside read ops

// Coarse-grained primitives (one per program)
pthread_mutex_t  global_mutex;
pthread_rwlock_t global_rwlock;

// Fine-grained primitives (one per account, allocated dynamically)
pthread_mutex_t  *account_mutexes;
pthread_rwlock_t *account_rwlocks;

// Per-thread argument and result struct
typedef struct {
    int       thread_id;
    long long total_balance_read; // Accumulated balance from read ops (informational)
} thread_args_t;

// Forward declarations
double   get_time(void);
void     initialize_accounts(void);
long long get_total_balance(void);

void transfer_money_mutex_coarse (int from, int to, int amount);
void query_balance_mutex_coarse  (int account, long long *sum);
void transfer_money_mutex_fine   (int from, int to, int amount);
void query_balance_mutex_fine    (int account, long long *sum);
void transfer_money_rwlock_coarse(int from, int to, int amount);
void query_balance_rwlock_coarse (int account, long long *sum);
void transfer_money_rwlock_fine  (int from, int to, int amount);
void query_balance_rwlock_fine   (int account, long long *sum);
void *thread_function(void *args);

// main
int main(int argc, char *argv[]) {
    if (argc != 6 && argc != 7) {
        fprintf(stderr,
            "Usage: %s <num_accounts> <txns_per_thread> <query_pct> "
            "<lock_type> <num_threads> [delay_us]\n"
            "  lock_type: 1=Mutex Coarse  2=Mutex Fine  "
            "3=RWLock Coarse  4=RWLock Fine\n", argv[0]);
        return 1;
    }

    num_accounts           = atoi(argv[1]);
    transactions_per_thread = atol(argv[2]);
    balance_query_percent  = atoi(argv[3]);
    lock_type              = atoi(argv[4]);
    num_threads            = atoi(argv[5]);
    if (argc == 7)
        delay_microseconds = atoi(argv[6]);

    const char *lock_names[] = {
        "", "Mutex Coarse", "Mutex Fine", "RWLock Coarse", "RWLock Fine"
    };

    printf("Bank System Simulation\n");
    printf("Accounts             : %d\n",   num_accounts);
    printf("Transactions/thread  : %ld\n",  transactions_per_thread);
    printf("Balance query %%      : %d%%\n", balance_query_percent);
    printf("Lock type            : %s\n",   lock_names[lock_type]);
    printf("Threads              : %d\n",   num_threads);
    if (delay_microseconds > 0)
        printf("Balance query delay  : %d μs\n", delay_microseconds);
    printf("\n");

    // Initialization
    srand(42);
    accounts = (int *)malloc(num_accounts * sizeof(int));
    initialize_accounts();

    long long initial_total = get_total_balance();
    printf("Initial total balance : %lld\n", initial_total);

    // Lock initialization
    pthread_mutex_init(&global_mutex, NULL);
    pthread_rwlock_init(&global_rwlock, NULL);

    if (lock_type == LOCK_MUTEX_FINE) {
        account_mutexes = (pthread_mutex_t *)malloc(
            num_accounts * sizeof(pthread_mutex_t));
        for (int i = 0; i < num_accounts; i++)
            pthread_mutex_init(&account_mutexes[i], NULL);
    }

    if (lock_type == LOCK_RWLOCK_FINE) {
        account_rwlocks = (pthread_rwlock_t *)malloc(
            num_accounts * sizeof(pthread_rwlock_t));
        for (int i = 0; i < num_accounts; i++)
            pthread_rwlock_init(&account_rwlocks[i], NULL);
    }

    // Thread launch
    pthread_t    *threads     = (pthread_t    *)malloc(num_threads * sizeof(pthread_t));
    thread_args_t *thread_args = (thread_args_t *)malloc(num_threads * sizeof(thread_args_t));

    double start = get_time();
    for (int i = 0; i < num_threads; i++) {
        thread_args[i].thread_id = i;
        pthread_create(&threads[i], NULL, thread_function, &thread_args[i]);
    }
    for (int i = 0; i < num_threads; i++)
        pthread_join(threads[i], NULL);
    double end = get_time();

    // Verification
    long long final_total = get_total_balance();
    printf("\nFinal total balance   : %lld\n", final_total);

    if (initial_total == final_total)
        printf("Verification          : PASSED — total balance unchanged\n");
    else
        printf("Verification          : FAILED — balance changed by %lld\n",
               final_total - initial_total);

    printf("\nExecution time        : %.6f s\n", end - start);
    printf("Transactions/second   : %.0f\n",
           (num_threads * transactions_per_thread) / (end - start));

    // Cleanup
    pthread_mutex_destroy(&global_mutex);
    pthread_rwlock_destroy(&global_rwlock);

    if (lock_type == LOCK_MUTEX_FINE) {
        for (int i = 0; i < num_accounts; i++)
            pthread_mutex_destroy(&account_mutexes[i]);
        free(account_mutexes);
    }
    if (lock_type == LOCK_RWLOCK_FINE) {
        for (int i = 0; i < num_accounts; i++)
            pthread_rwlock_destroy(&account_rwlocks[i]);
        free(account_rwlocks);
    }

    free(accounts);
    free(threads);
    free(thread_args);

    return 0;
}

// Utility

double get_time(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

// Assigns a random initial balance in [100, 1099] to each account.
void initialize_accounts(void) {
    for (int i = 0; i < num_accounts; i++)
        accounts[i] = rand() % 1000 + 100;
}

// Returns the sum of all account balances (used for invariant checks).
long long get_total_balance(void) {
    long long total = 0;
    for (int i = 0; i < num_accounts; i++)
        total += accounts[i];
    return total;
}

// Coarse-grained Mutex

/* Transfers amount from account from to account to under a single
global mutex. No other thread can touch any account during this window. */
void transfer_money_mutex_coarse(int from, int to, int amount) {
    pthread_mutex_lock(&global_mutex);
    accounts[from] -= amount;
    accounts[to]   += amount;
    pthread_mutex_unlock(&global_mutex);
}

void query_balance_mutex_coarse(int account, long long *sum) {
    pthread_mutex_lock(&global_mutex);
    int balance = accounts[account];
    if (delay_microseconds > 0) usleep(delay_microseconds);
    *sum += balance;
    pthread_mutex_unlock(&global_mutex);
}

// Fine-grained Mutex

/* Locks both accounts in ascending index order to prevent deadlocks.
his allows concurrent transfers on disjoint account pairs. */
void transfer_money_mutex_fine(int from, int to, int amount) {
    int first  = (from < to) ? from : to;
    int second = (from < to) ? to   : from;

    pthread_mutex_lock(&account_mutexes[first]);
    pthread_mutex_lock(&account_mutexes[second]);

    accounts[from] -= amount;
    accounts[to]   += amount;

    pthread_mutex_unlock(&account_mutexes[second]);
    pthread_mutex_unlock(&account_mutexes[first]);
}

void query_balance_mutex_fine(int account, long long *sum) {
    pthread_mutex_lock(&account_mutexes[account]);
    int balance = accounts[account];
    if (delay_microseconds > 0) usleep(delay_microseconds);
    *sum += balance;
    pthread_mutex_unlock(&account_mutexes[account]);
}

// Coarse-grained RWLock

// Transfers require an exclusive write lock on the global rwlock.
void transfer_money_rwlock_coarse(int from, int to, int amount) {
    pthread_rwlock_wrlock(&global_rwlock);
    accounts[from] -= amount;
    accounts[to]   += amount;
    pthread_rwlock_unlock(&global_rwlock);
}

/* Balance queries only need a shared read lock, allowing multiple
readers to proceed concurrently when no writer is active. */
void query_balance_rwlock_coarse(int account, long long *sum) {
    pthread_rwlock_rdlock(&global_rwlock);
    int balance = accounts[account];
    if (delay_microseconds > 0) usleep(delay_microseconds);
    *sum += balance;
    pthread_rwlock_unlock(&global_rwlock);
}

// Fine-grained RWLock

// Same canonical ordering as the mutex variant to avoid deadlocks.
void transfer_money_rwlock_fine(int from, int to, int amount) {
    int first  = (from < to) ? from : to;
    int second = (from < to) ? to   : from;

    pthread_rwlock_wrlock(&account_rwlocks[first]);
    pthread_rwlock_wrlock(&account_rwlocks[second]);

    accounts[from] -= amount;
    accounts[to]   += amount;

    pthread_rwlock_unlock(&account_rwlocks[second]);
    pthread_rwlock_unlock(&account_rwlocks[first]);
}

void query_balance_rwlock_fine(int account, long long *sum) {
    pthread_rwlock_rdlock(&account_rwlocks[account]);
    int balance = accounts[account];
    if (delay_microseconds > 0) usleep(delay_microseconds);
    *sum += balance;
    pthread_rwlock_unlock(&account_rwlocks[account]);
}

// Worker thread

/* Each thread executes transactions_per_thread iterations.
Each iteration is randomly a balance query (with probability
balance_query_percent/100) or a money transfer (otherwise).
rand_r() is used with a per-thread seed to avoid contention on
the global rand() state. */
void *thread_function(void *args) {
    thread_args_t *t = (thread_args_t *)args;
    t->total_balance_read = 0;

    unsigned int seed = (unsigned int)t->thread_id;

    for (long i = 0; i < transactions_per_thread; i++) {
        int rand_val = rand_r(&seed) % 100;

        if (rand_val < balance_query_percent) {
            // Read transaction: balance query
            int account = rand_r(&seed) % num_accounts;

            switch (lock_type) {
                case LOCK_MUTEX_COARSE:  query_balance_mutex_coarse (account, &t->total_balance_read); break;
                case LOCK_MUTEX_FINE:    query_balance_mutex_fine   (account, &t->total_balance_read); break;
                case LOCK_RWLOCK_COARSE: query_balance_rwlock_coarse(account, &t->total_balance_read); break;
                case LOCK_RWLOCK_FINE:   query_balance_rwlock_fine  (account, &t->total_balance_read); break;
            }
        } else {
            // Write transaction: money transfer
            int from = rand_r(&seed) % num_accounts;
            int to;
            do { to = rand_r(&seed) % num_accounts; } while (to == from);
            int amount = (rand_r(&seed) % 50) + 1; // [1, 50]

            switch (lock_type) {
                case LOCK_MUTEX_COARSE:  transfer_money_mutex_coarse (from, to, amount); break;
                case LOCK_MUTEX_FINE:    transfer_money_mutex_fine   (from, to, amount); break;
                case LOCK_RWLOCK_COARSE: transfer_money_rwlock_coarse(from, to, amount); break;
                case LOCK_RWLOCK_FINE:   transfer_money_rwlock_fine  (from, to, amount); break;
            }
        }
    }

    return NULL;
}
