MPICC = mpicc
# Flags COMPILER 
CFLAGS = -O3 -Wall

# Flags RUNNER 
RUN_FLAGS = --oversubscribe

PROG_MPI_1 = poly_mpi
PROG_MPI_2 = sparse_mpi

all: $(PROG_MPI_1) $(PROG_MPI_2)

$(PROG_MPI_1): poly_mpi.c
	$(MPICC) $(CFLAGS) poly_mpi.c -o $(PROG_MPI_1)

$(PROG_MPI_2): sparse_mpi.c
	$(MPICC) $(CFLAGS) sparse_mpi.c -o $(PROG_MPI_2)


# 3.1: Polynomials (MPI)
run_mpi_poly: $(PROG_MPI_1)
	@echo "\n [3.1]"
	
	@echo "\n Experiment A: N=49,999 (50k)"
	@echo "[1 Process - Serial Baseline]"
	mpirun $(RUN_FLAGS) -np 1 ./$(PROG_MPI_1) 49999
	@echo "[2 Processes]"
	mpirun $(RUN_FLAGS) -np 2 ./$(PROG_MPI_1) 49999
	@echo "[4 Processes]"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_1) 49999
	@echo "[8 Processes]"
	mpirun $(RUN_FLAGS) -np 8 ./$(PROG_MPI_1) 49999

	@echo "\n Experiment B: N=99,999 (100k)"
	@echo "[1 Process - Serial Baseline]"
	mpirun $(RUN_FLAGS) -np 1 ./$(PROG_MPI_1) 99999
	@echo "[2 Processes]"
	mpirun $(RUN_FLAGS) -np 2 ./$(PROG_MPI_1) 99999
	@echo "[4 Processes]"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_1) 99999
	@echo "[8 Processes]"
	mpirun $(RUN_FLAGS) -np 8 ./$(PROG_MPI_1) 99999

	@echo "\n Experiment C: N=199,999 (200k)"
	@echo "[4 Processes]"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_1) 199999
	@echo "[8 Processes]"
	mpirun $(RUN_FLAGS) -np 8 ./$(PROG_MPI_1) 199999
# 3.2: Sparse Matrix CSR (MPI)
run_mpi_sparse: $(PROG_MPI_2)
	@echo "\n[3.2] MPI Sparse Matrix CSR (Full Comparison)"
	
	@echo "\nExperiment 1: Sparsity Impact (N=10000, 10 Iter, 4 Procs)"
	@echo "0% (Dense):"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.0 10
	@echo "50% (Semi-Sparse):"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.5 10
	@echo "90% (Sparse):"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.9 10
	@echo "99% (Very Sparse):"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.99 10

	@echo "\nExperiment 2: Iterations Impact (N=10000, Sparsity 90%, 4 Procs)"
	@echo "1 Iteration:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.9 1
	@echo "5 Iterations:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.9 5
	@echo "10 Iterations:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.9 10
	@echo "20 Iterations:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.9 20

	@echo "\nExperiment 3: Scaling (N=10000, Sparsity 90%) "
	@echo "1 Proc (Baseline):"
	mpirun $(RUN_FLAGS) -np 1 ./$(PROG_MPI_2) 10000 0.9 10
	@echo "2 Procs:"
	mpirun $(RUN_FLAGS) -np 2 ./$(PROG_MPI_2) 10000 0.9 10
	@echo "4 Procs:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.9 10
	@echo "8 Procs:"
	mpirun $(RUN_FLAGS) -np 8 ./$(PROG_MPI_2) 10000 0.9 10

	@echo "\nExperiment 4: Size Impact (Sparsity 90%, 4 Procs, 10 Iter) "
	@echo "N=1000:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 1000 0.9 10
	@echo "N=5000:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 5000 0.9 10
	@echo "N=10000:"
	mpirun $(RUN_FLAGS) -np 4 ./$(PROG_MPI_2) 10000 0.9 10

run_all: run_mpi_poly run_mpi_sparse

clean:
	rm -f $(PROG_MPI_1) $(PROG_MPI_2)