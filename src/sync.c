/*
 * sync.c - Version B: shared counter WITH a POSIX named semaphore
 * CS330 Course Project
 *
 * Usage:   ./sync <processes> <updates_per_process>
 * Compile: gcc -O0 -Wall -pthread sync.c -o sync
 */
#define _GNU_SOURCE         /* needed for MAP_ANONYMOUS with strict -std= flags */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>          /* O_CREAT, O_EXCL */
#include <semaphore.h>      /* sem_open, sem_wait, sem_post, sem_close, sem_unlink */
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>

#define SEM_NAME "/cs330_counter_sem"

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

    /* Shared counter in shared memory, same as Version A. */
    volatile long *counter = mmap(NULL, sizeof(long), PROT_READ | PROT_WRITE,
                                  MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (counter == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    *counter = 0;                              /* every run starts from zero */

    /* Create a fresh named semaphore with initial value 1 (binary semaphore).
       sem_unlink first removes any semaphore left over from an earlier crashed run.
       This is done BEFORE the timer starts, so it is not part of the measured time. */
    sem_unlink(SEM_NAME);
    sem_t *sem = sem_open(SEM_NAME, O_CREAT | O_EXCL, 0644, 1);
    if (sem == SEM_FAILED) {
        perror("sem_open");
        munmap((void *)counter, sizeof(long));
        return 1;
    }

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
            /* Child: only the counter update is inside the critical section. */
            for (long j = 0; j < updates; j++) {
                sem_wait(sem);                 /* enter: blocks if another process holds it */
                (*counter)++;                  /* critical section */
                sem_post(sem);                 /* leave: lets one waiting process continue */
            }
            sem_close(sem);                    /* child closes its handle */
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

    /* Clean up the semaphore (outside the timed region). */
    sem_close(sem);
    sem_unlink(SEM_NAME);

    if (created != processes) {
        fprintf(stderr, "Only %d of %d processes were created\n", created, processes);
        munmap((void *)counter, sizeof(long));
        return 1;
    }

    double elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    long final = *counter;
    long lost = expected - final;

    printf("Version:         with synchronization\n");
    printf("Processes:       %d\n", processes);
    printf("Updates/Process: %ld\n", updates);
    printf("Expected total:  %ld\n", expected);
    printf("Final counter:   %ld\n", final);
    printf("Lost updates:    %ld (%.2f%%)\n", lost, 100.0 * lost / expected);
    printf("Time (s):        %.6f\n", elapsed);

    munmap((void *)counter, sizeof(long));
    return 0;
}
