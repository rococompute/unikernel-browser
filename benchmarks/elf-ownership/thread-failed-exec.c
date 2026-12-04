#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdatomic.h>
#include <sched.h>
#include <stdint.h>

/* Release both threads before each pair of exec attempts. The guest loader
 * reports ENOEXEC for an absent interpreter. Linux reports ENOENT. */

static atomic_uint ready, done;
static int control, expected_errno;
static void *worker(void *arg)
{
    unsigned id = (uintptr_t)arg;
    volatile unsigned cookie = 0xcafe00 + id;
    for (unsigned i = 0; i < 8; i++) {
        atomic_fetch_add(&ready, 1);
        while (atomic_load(&ready) < 2 * (i + 1)) sched_yield();
        if (!control) {
            char *args[] = {"/usr/bin/incomplete", NULL};
            execve(args[0], args, (char *[]){NULL});
            if (errno != expected_errno) {
                perror("execve missing interpreter");
                _Exit(1);
            }
        }
        if (cookie != 0xcafe00 + id) _Exit(1);
        atomic_fetch_add(&done, 1);
    }
    return NULL;
}
int main(int argc, char **argv)
{
    control = argc == 2 && !strcmp(argv[1], "control");
    expected_errno = argc == 2 && !strcmp(argv[1], "race-enoexec") ? ENOEXEC : ENOENT;
    pthread_t thread;
    int rc = pthread_create(&thread, NULL, worker, (void *)1);
    if (rc) { fprintf(stderr, "pthread_create: %s\n", strerror(rc)); return 1; }
    if (worker(NULL)) return 2;
    void *result;
    if (pthread_join(thread, &result) || result || atomic_load(&done) != 16) return 3;
    puts("both threads completed eight rounds");
    return 0;
}
