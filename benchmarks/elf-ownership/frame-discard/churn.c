#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

enum { page_size = 4096, live_pages = 512, work_pages = 4096 };

static int allocate_and_fill(unsigned char salt) {
    size_t size = (size_t)work_pages * page_size;
    unsigned char *work = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (work == MAP_FAILED) return 1;
    for (int p = 0; p < work_pages; ++p) {
        unsigned char *page = work + (size_t)p * page_size;
        for (int i = 0; i < page_size; ++i) if (page[i] != 0) return 2;
        memset(page, (unsigned char)(salt + p), page_size);
    }
    for (int p = 0; p < work_pages; ++p) {
        const unsigned char *page = work + (size_t)p * page_size;
        for (int i = 0; i < page_size; ++i) if (page[i] != (unsigned char)(salt + p)) return 3;
    }
    return munmap(work, size) != 0;
}

int main(void) {
    size_t size = (size_t)live_pages * page_size;
    unsigned char *live = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (live == MAP_FAILED) return 4;
    memset(live, 0x3c, size);
    for (int round = 0; round < 16; ++round) {
        pid_t pid = fork();
        if (pid == 0) _exit(allocate_and_fill((unsigned char)(round + 1)));
        int status;
        if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status))
            return 5;
        for (size_t i = 0; i < size; ++i) if (live[i] != 0x3c) return 6;
    }
    if (munmap(live, size)) return 7;
    puts("FRAME CHURN 16");
    return 0;
}
