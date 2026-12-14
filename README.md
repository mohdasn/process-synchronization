# Process Synchronization with POSIX Semaphores

Shows a race condition between processes that share a counter, then fixes it with a POSIX named semaphore. Team project for CS330 Operating Systems at Prince Sultan University (Fall 2026).

## How it works

Several child processes are created with `fork()`. Each one adds 1 to a counter in shared memory (`mmap`) many times.

| Program | What it does | Result |
|---|---|---|
| `src/nosync.c` | No synchronization | Updates get lost because processes overwrite each other |
| `src/sync.c` | Each update is inside a critical section guarded by a named semaphore (`sem_open`, `sem_wait`, `sem_post`) | The final count is always correct |

Example run with 4 processes × 1,000,000 updates:

```
nosync:  Final counter 2,409,051   Lost updates 1,590,949 (39.8%)
sync:    Final counter 4,000,000   Lost updates 0 (0%)
```

The correct version is slower, because the processes wait for each other. That trade-off is what the experiments measure.

## Run it (Linux)

```bash
cd src
gcc -O0 -Wall -pthread nosync.c -o nosync
gcc -O0 -Wall -pthread sync.c -o sync

./nosync 4 100000
./sync 4 100000
```

`run_experiments.sh` runs seven experiments (E1–E7) that change the number of processes and updates. Each one gets a warm-up run and 3 recorded runs, and the results are written to `results/results.csv`:

```bash
chmod +x run_experiments.sh
./run_experiments.sh
```

## Tech

C, `fork`, `waitpid`, shared memory with `mmap`, POSIX named semaphores, Bash, Linux
