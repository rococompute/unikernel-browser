#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* BSS consumes a large address range while keeping the ELF fixture small. */
static volatile unsigned char image[48u << 20];

static int spawn(const char *path)
{
    for (int iteration = 1; iteration <= 64; iteration++) {
        pid_t child = fork();
        if (child == 0) {
            execl(path, path, "child", "0", (char *)NULL);
            _exit(3);
        }
        int status;
        if (child < 0 || waitpid(child, &status, 0) != child ||
            !WIFEXITED(status) || WEXITSTATUS(status))
            return 4;
        printf("SPAWN %d\n", iteration);
        fflush(stdout);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 1;
    if (image[0] || image[sizeof image - 1])
        return 2;
    image[0] = image[sizeof image - 1] = 42;
    if (!strcmp(argv[1], "child"))
        return 0;
    if (!strcmp(argv[1], "spawn"))
        return spawn(argv[0]);
    int iteration = atoi(argv[2]);
    printf("EXEC %d pid=%d\n", iteration, (int)getpid());
    fflush(stdout);
    if (iteration == 64)
        return 0;
    char next[16];
    snprintf(next, sizeof next, "%d", iteration + 1);
    execl(argv[0], argv[0], "exec", next, (char *)NULL);
    perror("exec");
    return 5;
}
