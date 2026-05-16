CC      = gcc
CFLAGS  = -Wall -O2 -pthread
LDFLAGS = -pthread -lm

TARGETS = polynomial_mult shared_counter array_stats bank_simulation barriers

all: $(TARGETS)

# Exercise 1.1 — Polynomial Multiplication
polynomial_mult: polynomial_mult.c
	$(CC) $(CFLAGS) -o polynomial_mult polynomial_mult.c $(LDFLAGS)

# Exercise 1.2 — Shared Counter
shared_counter: shared_counter.c
	$(CC) $(CFLAGS) -o shared_counter shared_counter.c $(LDFLAGS)

# Exercise 1.3 — False Sharing (Array Stats)
array_stats: array_stats.c
	$(CC) $(CFLAGS) -o array_stats array_stats.c $(LDFLAGS)

# Exercise 1.4 — Bank System Simulation
bank_simulation: bank_simulation.c
	$(CC) $(CFLAGS) -o bank_simulation bank_simulation.c $(LDFLAGS)

# Exercise 1.5 — Barriers
barriers: barriers.c
	$(CC) $(CFLAGS) -o barriers barriers.c $(LDFLAGS)

# Test targets

test1.1: polynomial_mult
	@echo "Exercise 1.1 — Polynomial Multiplication"
	@echo "Small (degree=50,000)"
	./polynomial_mult 50000 1
	./polynomial_mult 50000 2
	./polynomial_mult 50000 4
	./polynomial_mult 50000 8
	@echo "Medium (degree=100,000)"
	./polynomial_mult 100000 1
	./polynomial_mult 100000 2
	./polynomial_mult 100000 4
	./polynomial_mult 100000 8
	@echo "Large (degree=200,000)"
	./polynomial_mult 200000 4
	./polynomial_mult 200000 8

test1.2: shared_counter
	@echo "Exercise 1.2 — Shared Counter"
	@echo "10M iterations"
	./shared_counter 10000000 2
	./shared_counter 10000000 4
	@echo "50M iterations"
	./shared_counter 50000000 4
	./shared_counter 50000000 8

test1.3: array_stats
	@echo "Exercise 1.3 — False Sharing"
	@echo "10M elements"
	./array_stats 10000000
	@echo ""
	@echo "50M elements"
	./array_stats 50000000
	@echo ""
	@echo "100M elements"
	./array_stats 100000000
	@echo ""

test1.4: bank_simulation
	@echo "Exercise 1.4 — Bank Simulation"
	@echo "Write Heavy (10% reads): Coarse vs Fine Mutex"
	./bank_simulation 1000 1000000 10 1 4
	./bank_simulation 1000 1000000 10 2 4
	@echo "Read Heavy (90% reads): Mutex vs RWLock Coarse"
	./bank_simulation 1000 500000 90 1 4
	./bank_simulation 1000 500000 90 3 4
	@echo "Mixed (50% reads): Fine Mutex vs Fine RWLock"
	./bank_simulation 1000 1000000 50 2 4
	./bank_simulation 1000 1000000 50 4 4
	@echo "Delay 100us (read heavy): RWLock Coarse vs Fine"
	./bank_simulation 1000 10000 90 3 4 100
	./bank_simulation 1000 10000 90 4 4 100
	@echo "Scaling: 8 threads"
	./bank_simulation 1000 1000000 20 2 8
	./bank_simulation 1000 1000000 20 4 8

test1.5: barriers
	@echo "Exercise 1.5 — Barriers"
	@echo "4 threads, 100,000 iterations"
	./barriers 4 100000 1
	./barriers 4 100000 2
	./barriers 4 100000 3
	@echo "8 threads, 100,000 iterations"
	./barriers 8 100000 1
	./barriers 8 100000 2
	./barriers 8 100000 3

test-all: test1.1 test1.2 test1.3 test1.4 test1.5
	@echo "All tests completed."

clean:
	rm -f $(TARGETS) *.o

.PHONY: all clean test1.1 test1.2 test1.3 test1.4 test1.5 test-all
