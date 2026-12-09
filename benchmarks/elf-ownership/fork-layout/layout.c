#define _GNU_SOURCE
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { page = 4096, count = 4096 };
static volatile uint64_t image[count * page / sizeof(uint64_t)] __attribute__((aligned(4096)));
static uint64_t ns(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) _exit(2);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
static uint64_t value(unsigned page_index, unsigned round, int distinct)
{
    return 1 + round * count + (distinct ? page_index : 0);
}

static int measure(void *arguments)
{
    char **argv = arguments;
    int anon = !strcmp(argv[1], "anon"), distinct = !strcmp(argv[2], "unique");
    if ((!anon && strcmp(argv[1], "image")) || (!distinct && strcmp(argv[2], "same"))) return 1;
    volatile uint64_t *data = image;
    if (anon) data = mmap(NULL, sizeof(image), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (data == MAP_FAILED) return 2;
    printf("LAYOUT %s %s %p\n", argv[1], argv[2], (void *)data);
    fflush(stdout);
    for (unsigned r = 0; r < 6; r++) {
        unsigned generation = r / 2;
        if (!(r % 2))
            for (unsigned j = 0; j < count; ++j) data[j * page / 8] = value(j, generation, distinct);
        int gate[2];
        if (pipe(gate)) return 3;
        uint64_t start = ns();
        pid_t child = fork();
        if (child < 0) return 4;
        if (!child) {
            char byte;
            close(gate[1]);
            if (read(gate[0], &byte, 1) != 1 || byte != 42) _exit(5);
            for (unsigned j = 0; j < count; j += 32) {
                if (data[j * page / 8] != value(j, generation, distinct)) _exit(6);
                data[j * page / 8] = 0;
            }
            _exit(0);
        }
        uint64_t returned = ns();
        close(gate[0]);
        char byte = 42;
        if (write(gate[1], &byte, 1) != 1 || close(gate[1])) return 7;
        int status;
        if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status)) return 8;
        uint64_t finished = ns();
        for (unsigned j = 0; j < count; ++j)
            if (data[j * page / 8] != value(j, generation, distinct)) return 9;
        printf("LAYOUT_FORK %u %llu %llu\n", r, (unsigned long long)(returned-start),
               (unsigned long long)(finished-start));
    }
    return 0;
}


int main(int argc, char **argv)
{
    static unsigned char stack[131072] __attribute__((aligned(16)));
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 4) return 1;
    if (!strcmp(argv[3], "initial")) return measure(argv);
    if (strcmp(argv[3], "nested")) return 1;
    pid_t child = clone(measure, stack + sizeof(stack), CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, argv);
    int status;
    if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status)) return 10;
    return WEXITSTATUS(status);
}
