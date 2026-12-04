#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) _exit(2);
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

int main(int argc, char **argv) {
    if (argc != 3 && (argc != 4 || strcmp(argv[3], "gated"))) return 1;
    int gated = argc == 4;
    unsigned mib = atoi(argv[1]), stride = atoi(argv[2]);
    if (!(mib == 0 || mib == 16 || mib == 64) || !(stride == 1 || stride == 16)) return 1;
    size_t len = (size_t)mib << 20;
    size_t step = 4096 * stride;
    volatile unsigned char *mem = NULL;
    if (len) {
        mem = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (mem == MAP_FAILED) return 3;
        for (size_t j = 0; j < len; j += step) mem[j] = 73;
    }
    for (unsigned i = 0; i < 7; i++) {
        int gate[2];
        if (gated && pipe(gate)) return 8;
        uint64_t start = now();
        pid_t child = fork();
        if (child < 0) return 4;
        if (!child) {
            if (gated) {
                char token;
                close(gate[1]);
                if (read(gate[0], &token, 1) != 1 || token != 1) _exit(9);
                close(gate[0]);
            }
            for (size_t j = 0; j < len; j += step) {
                if (mem[j] != 73) _exit(5);
                mem[j] = 117;
            }
            _exit(0);
        }
        uint64_t returned = now();
        if (gated) {
            char token = 1;
            close(gate[0]);
            if (write(gate[1], &token, 1) != 1) return 10;
            close(gate[1]);
        }
        int status;
        pid_t done;
        do done = waitpid(child, &status, 0); while (done < 0 && errno == EINTR);
        uint64_t waited = now();
        if (done != child || !WIFEXITED(status) || WEXITSTATUS(status)) return 6;
        for (size_t j = 0; j < len; j += step) if (mem[j] != 73) return 7;
        printf("FORK %u %llu %llu\n", i, (unsigned long long)(returned-start),
               (unsigned long long)(waited-start));
    }
    return 0;
}
