#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define CHECK(condition) do { if (!(condition)) { perror(#condition); _exit(1); } } while (0)

int main(int argc, char **argv)
{
    char byte;
    if (argc == 4 && !strcmp(argv[1], "child")) {
        CHECK(setpgid(0, 0) == 0);
        CHECK(write(atoi(argv[2]), "!", 1) == 1);
        CHECK(read(atoi(argv[3]), &byte, 1) == 1);
        return 23;
    }
    int status;
    if (argc == 3 && !strcmp(argv[1], "sibling")) {
        CHECK(waitpid(atoi(argv[2]), &status, WNOHANG) == -1 && errno == ECHILD);
        return 42;
    }
    int ready[2], gate[2];
    CHECK(pipe(ready) == 0 && pipe(gate) == 0);
    char writer[24], reader[24], target[24];
    snprintf(writer, sizeof writer, "%d", ready[1]);
    snprintf(reader, sizeof reader, "%d", gate[0]);
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        execl(argv[0], argv[0], "child", writer, reader, (char *)NULL);
        _exit(2);
    }
    CHECK(read(ready[0], &byte, 1) == 1);
    snprintf(target, sizeof target, "%d", child);
    pid_t sibling = fork();
    CHECK(sibling >= 0);
    if (sibling == 0) {
        execl(argv[0], argv[0], "sibling", target, (char *)NULL);
        _exit(2);
    }
    CHECK(waitpid(sibling, &status, 0) == sibling && WIFEXITED(status) && WEXITSTATUS(status) == 42);
    CHECK(waitpid(sibling, &status, 0) == -1 && errno == ECHILD);
    CHECK(waitpid(900000, &status, WNOHANG) == -1 && errno == ECHILD);
    CHECK(waitpid(child, &status, WNOHANG) == 0);
    CHECK(waitpid(-child, &status, WNOHANG) == 0);
    CHECK(waitpid(0, &status, WNOHANG) == -1 && errno == ECHILD);
    CHECK(write(gate[1], "x", 1) == 1);
    CHECK(waitpid(-child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 23);
    CHECK(waitpid(-1, &status, WNOHANG) == -1 && errno == ECHILD);
    puts("positive and process-group waits passed");
    return 0;
}
