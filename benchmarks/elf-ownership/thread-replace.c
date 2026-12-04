#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static atomic_int ready;
static void synchronize(void)
{
    atomic_fetch_add(&ready, 1);
    while (atomic_load(&ready) != 2) sched_yield();
}

static void *attempt_invalid(void *unused)
{
    (void)unused;
    synchronize();
    char *args[] = {"/usr/bin/incomplete", NULL};
    execv(args[0], args);
    if (errno != ENOENT && errno != ENOEXEC) _exit(3);
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "replacement")) {
        puts("replacement image executed");
        return 0;
    }
    pthread_t peer;
    if (pthread_create(&peer, NULL, attempt_invalid, NULL)) return 1;
    synchronize();
    char *args[] = {"/usr/bin/mixed", "replacement", NULL};
    execv(args[0], args);
    perror("execv replacement");
    return 2;
}
