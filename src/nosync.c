/*
 * nosync.c - Version A: shared counter WITHOUT synchronization
 * CS330 Course Project
 *
 * Usage:   ./nosync <processes> <updates_per_process>
 * Compile: gcc -O0 -Wall nosync.c -o nosync
 */
#define _GNU_SOURCE         /* needed for MAP_ANONYMOUS with strict -std= flags */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <processes> <updates_per_process>\n", argv[0]);
        return 1;
    }

    int processes = atoi(argv[1]);
    long updates = atol(argv[2]);
    if (processes < 1 || updates < 1) {
        fprintf(stderr, "Both arguments must be positive integers\n");
        return 1;
    }
    long expected = (long)processes * updates;

    /* Shared counter in shared memory. MAP_SHARED makes the same memory
       visible to every child after fork(). volatile forces each ++ to
       read and write memory, so the race condition can actually happen. */
    volatile long *counter = mmap(NULL, sizeof(long), PROT_READ | PROT_WRITE,
                                  MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (counter == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    *counter = 0;                              /* every run starts from zero */

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);    /* timer starts before the first fork */

    int created = 0;
    for (int i = 0; i < processes; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            break;
        }
        if (pid == 0) {
            /* Child: critical section is NOT protected.
               (*counter)++ is read -> add 1 -> write, which is not atomic,
               so two processes can read the same value and one update is lost. */
            for (long j = 0; j < updates; j++)
                (*counter)++;
            _exit(0);
        }
        created++;
    }

    /* Parent: wait for every child it created, so no zombies are left. */
    for (int i = 0; i < created; i++) {
        if (waitpid(-1, NULL, 0) < 0)
            perror("waitpid");
    }

    clock_gettime(CLOCK_MONOTONIC, &end);      /* timer stops after the last waitpid */

    if (created != processes) {
        fprintf(stderr, "Only %d of %d processes were created\n", created, processes);
        munmap((void *)counter, sizeof(long));
        return 1;
    }

    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    long final = *counter;
    long lost = expected - final;

    printf("Version:         without synchronization\n");
    printf("Processes:       %d\n", processes);
    printf("Updates/Process: %ld\n", updates);
    printf("Expected total:  %ld\n", expected);
    printf("Final counter:   %ld\n", final);
    printf("Lost updates:    %ld (%.2f%%)\n", lost, 100.0 * lost / expected);
    printf("Time (s):        %.6f\n", elapsed);

    munmap((void *)counter, sizeof(long));
    return 0;
}
