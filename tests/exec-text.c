// Exercise disk-backed ELF text before and after fork. The padding also
// separates the child's first instruction fetch from pages used by startup.
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern int cold_function(void);
extern const char cold_message[];
__asm__(".pushsection .text.cold_probe,\"ax\",%progbits\n"
        ".balign 4096\n.space 33554432\n"
        "cold_function: mov w0, #42\nret\n"
        ".balign 4096\ncold_message: .ascii \"disk text\"\n"
        ".space 4096\n.popsection");

int main(void)
{
    int pipefd[2], status;
    char bytes[9];
    if (pipe(pipefd)) return 1;
    pid_t child = fork();
    if (child < 0) return 2;
    if (!child) {
        close(pipefd[0]);
        pid_t grandchild = fork();
        if (grandchild < 0) _exit(3);
        if (!grandchild)
            _exit(cold_function() == 42 && write(pipefd[1], cold_message, 9) == 9 ? 0 : 4);
        if (waitpid(grandchild, &status, 0) != grandchild || !WIFEXITED(status) ||
            WEXITSTATUS(status) || cold_function() != 42)
            _exit(5);
        _exit(0);
    }
    close(pipefd[1]);
    if (read(pipefd[0], bytes, sizeof(bytes)) != sizeof(bytes) ||
        memcmp(bytes, "disk text", sizeof(bytes)) ||
        waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
        WEXITSTATUS(status) || cold_function() != 42)
        return 4;
    puts("Disk-backed ELF text survived fork");
    return 0;
}
