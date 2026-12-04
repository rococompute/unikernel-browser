#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

extern unsigned char archive_data[];
__asm__(".pushsection .rodata.fork_probe,\"a\",%progbits\n"
        ".balign 4096\n.global archive_data\narchive_data:\n"
        ".fill 67108864,1,90\n.popsection");

static int wait_success(pid_t child)
{
    int status;
    if (child <= 0) return 0;
    pid_t got;
    do got = waitpid(child, &status, 0); while (got < 0 && errno == EINTR);
    return got == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int replace_page(volatile unsigned char *page, unsigned char value)
{
    if (mmap((void *)page, 4096, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != (void *)page) return 0;
    *page = value;
    return *page == value;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 4;
    const int depth = argv[1][0] - '0';
    if (depth < 2 || depth > 4 || argv[1][1]) return 4;
    volatile unsigned char *a = archive_data + 5 * 1048576;
    volatile unsigned char *b = a + 4096;
    for (int i = 0; i < 3; ++i) {
        pid_t child = fork();
        if (!child) {
            if (depth == 2) _exit(*a != 90 || !replace_page(a, 17));
            pid_t nested = fork();
            if (!nested) {
                if (*a != 90 || !replace_page(a, 17) || *b != 90) _exit(1);
                if (depth == 3) _exit(*a != 17 || *b != 90);
                pid_t leaf = fork();
                if (!leaf) _exit(*a != 17 || *b != 90 || !replace_page(b, 41));
                _exit(!wait_success(leaf) || *a != 17 || *b != 90);
            }
            if (!wait_success(nested) || *a != 90 || *b != 90) _exit(2);
            _exit(!replace_page(b, 23) || *a != 90);
        }
        if (!wait_success(child) || *a != 90 || *b != 90) return 3;
        a += 8192;
        b += 8192;
    }
    printf("PASS isolated archive pages across %d generations\n", depth);
    return 0;
}
