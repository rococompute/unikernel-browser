#define _GNU_SOURCE
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

enum { length = 2 * 1024 * 1024, cycles = 16 };

static int new_file(size_t size)
{
    int fd = memfd_create("shared-lifetime", MFD_CLOEXEC);
    if (fd >= 0 && ftruncate(fd, size) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

/* The child keeps its mapping while the creator replaces its address space.
 * The replacement creates more shared mappings before resuming the child. */
static int finish_inherited_view(int resume_fd, int result_fd, pid_t reader)
{
    for (int i = 0; i < 128; ++i) {
        int fd = new_file(4096);
        if (fd < 0) return 28;
        unsigned char *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (p == MAP_FAILED || close(fd)) return 29;
        p[0] = 0;
        if (munmap(p, 4096)) return 30;
    }
    unsigned char byte = 0;
    int status;
    if (write(resume_fd, &byte, 1) != 1 || read(result_fd, &byte, 1) != 1 ||
        byte != 42 || waitpid(reader, &status, 0) != reader ||
        !WIFEXITED(status) || WEXITSTATUS(status) != 0) return 31;
    puts("inherited mapping returned 42");
    return 0;
}

static int check_inherited_view(const char *program)
{
    int resume[2], result[2];
    if (pipe(resume) || pipe(result)) return 20;
    int fd = new_file(length);
    if (fd < 0) return 21;
    volatile unsigned char *p = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED || close(fd)) return 22;
    p[0] = 40;
    p[length - 1] = 2;
    pid_t reader = fork();
    if (reader < 0) return 23;
    if (!reader) {
        close(resume[1]);
        close(result[0]);
        unsigned char byte;
        if (read(resume[0], &byte, 1) != 1) _exit(24);
        byte = p[0] + p[length - 1];
        _exit(write(result[1], &byte, 1) == 1 ? 0 : 25);
    }
    close(resume[0]);
    close(result[1]);
    char wake[32], answer[32], pid[32];
    snprintf(wake, sizeof wake, "%d", resume[1]);
    snprintf(answer, sizeof answer, "%d", result[0]);
    snprintf(pid, sizeof pid, "%d", (int)reader);
    execl(program, program, "finish", wake, answer, pid, (char *)NULL);
    return 26;
}

/* A fresh executable creates the mapping and exits. Its child is the only
 * remaining user when the supervisor checks the registry. */
static int run_creator(int resume_fd, int result_fd)
{
    int fd = new_file(length);
    if (fd < 0) return 40;
    volatile unsigned char *p = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED || close(fd)) return 41;
    p[0] = 17;
    p[length - 1] = 25;
    pid_t child = fork();
    if (child < 0) return 42;
    if (child != 0) _exit(0);
    unsigned char byte;
    if (read(resume_fd, &byte, 1) != 1) return 43;
    byte = p[0] + p[length - 1];
    return write(result_fd, &byte, 1) == 1 ? 0 : 44;
}

static int check_creator_exit(const char *program, int report)
{
    int resume[2], result[2];
    if (pipe(resume) || pipe(result)) return 45;
    pid_t creator = fork();
    if (creator < 0) return 46;
    if (!creator) {
        char reader[32], writer[32];
        close(resume[1]);
        close(result[0]);
        snprintf(reader, sizeof reader, "%d", resume[0]);
        snprintf(writer, sizeof writer, "%d", result[1]);
        execl(program, program, "creator", reader, writer, (char *)NULL);
        _exit(47);
    }
    close(resume[0]);
    close(result[1]);
    int status;
    if (waitpid(creator, &status, 0) != creator || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) return 48;
    if (report && syscall(9998, 1) != 0) return 49;
    int fd = new_file(length);
    if (fd < 0) return 50;
    unsigned char *p = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED || close(fd)) return 51;
    p[0] = p[length - 1] = 0;
    unsigned char byte = 0;
    if (write(resume[1], &byte, 1) != 1 || read(result[0], &byte, 1) != 1 ||
        byte != 42) return 52;
    puts("orphan mapping returned 42");
    return 0;
}

/* A process sharing its parent's VM creates a mapping after clone. The
 * parent still uses the mapping after its creator closes the fd and exits. */
static int map_in_shared_vm(void *arg)
{
    int fd = new_file(length);
    if (fd < 0) return 53;
    unsigned char *mapping = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mapping == MAP_FAILED || close(fd)) return 54;
    mapping[0] = 40;
    mapping[length - 1] = 2;
    *(unsigned char **)arg = mapping;
    return 0;
}

static int check_shared_vm(int report)
{
    enum { stack_size = 65536 };
    void *stack = mmap(NULL, stack_size, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (stack == MAP_FAILED) return 55;
    unsigned char *mapping = NULL;
    pid_t child = clone(map_in_shared_vm, (char *)stack + stack_size, CLONE_VM | SIGCHLD, &mapping);
    int status;
    if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0 || !mapping) return 56;
    if (report && syscall(9998, 1) != 0) return 57;
    int fd = new_file(length);
    if (fd < 0) return 58;
    unsigned char *fresh = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (fresh == MAP_FAILED || close(fd)) return 59;
    fresh[0] = fresh[length - 1] = 0;
    if (mapping[0] + mapping[length - 1] != 42) return 60;
    if (munmap(fresh, length) || munmap(mapping, length) || munmap(stack, stack_size)) return 61;
    puts("shared VM mapping returned 42");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "creator"))
        return run_creator(atoi(argv[2]), atoi(argv[3]));
    if (argc == 5 && !strcmp(argv[1], "finish"))
        return finish_inherited_view(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]));
    if (argc < 2 || argc > 3) return 2;
    if (argc == 2 && !strcmp(argv[1], "inherit")) return check_inherited_view(argv[0]);
    if (!strcmp(argv[1], "orphan")) {
        if (argc == 3 && strcmp(argv[2], "report")) return 2;
        return check_creator_exit(argv[0], argc == 3);
    }
    if (!strcmp(argv[1], "shared-vm")) {
        if (argc == 3 && strcmp(argv[2], "report")) return 2;
        return check_shared_vm(argc == 3);
    }
    int reuse = !strcmp(argv[1], "reuse");
    int private = !strcmp(argv[1], "private");
    int children = !strcmp(argv[1], "children");
    if (!reuse && !private && !children && strcmp(argv[1], "unique")) return 2;
    int report = argc == 3 && !strcmp(argv[2], "report");
    if (argc == 3 && !report) return 2;
    int retained = reuse ? new_file(length) : -1;
    if (reuse && retained < 0) return 3;
    if (report && syscall(9998, 0) != 0) return 4;
    for (int i = 1; i <= cycles; i++) {
        if (children) {
            pid_t child = fork();
            if (child < 0) return 12;
            if (child > 0) {
                int status;
                if (waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
                    WEXITSTATUS(status) != 0) return 13;
                if (report && syscall(9998, i) != 0) return 10;
                continue;
            }
        }
        int fd = reuse ? retained : new_file(length);
        if (fd < 0) return 5;
        unsigned char *page = mmap(NULL, length, PROT_READ | PROT_WRITE,
                                   private ? MAP_PRIVATE : MAP_SHARED, fd, 0);
        if (page == MAP_FAILED) return 6;
        if (!reuse && close(fd) < 0) return 7;
        if (page[0] != (reuse ? i - 1 : 0)) return 8;
        page[0] = i;
        page[length - 1] = i + 1;
        if (children) _exit(0);
        if (munmap(page, length) != 0) return 9;
        if (report && syscall(9998, i) != 0) return 10;
    }
    if (reuse && close(retained) != 0) return 11;
    printf("%s completed %d mappings\n", argv[1], cycles);
    return 0;
}
