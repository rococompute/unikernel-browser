#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

/* Install a dynamically linked PIE at /usr/bin/incomplete and omit its
 * interpreter from the guest image. Pass "control" to skip only execv. */
int main(int argc, char **argv)
{
    int control = argc == 2 && strcmp(argv[1], "control") == 0;
    volatile unsigned char *page = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (page == MAP_FAILED)
        return 1;
    *page = 31;
    pid_t child = fork();
    if (child < 0)
        return 2;
    if (child == 0) {
        *page = 87;
        if (!control) {
            char *const args[] = {"/usr/bin/incomplete", NULL};
            execv(args[0], args);
        }
        if (*page != 87)
            return 3;
        *page = 107;
        return 0;
    }
    int status;
    if (waitpid(child, &status, 0) != child)
        return 4;
    if (!WIFEXITED(status) || WEXITSTATUS(status)) {
        fprintf(stderr, "child wait status %#x\n", status);
        return 4;
    }
    if (*page != 31)
        return 5;
    puts("parent and child retained their private bytes");
    return 0;
}
