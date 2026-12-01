// Exercise disk-backed ELF text before and after fork. The padding also
// separates the child's first instruction fetch from pages used by startup.
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

extern int cold_function(void);
extern const char cold_message[];
extern unsigned char replaced_page[];
#ifdef CHECK_REPLACED_TEXT
extern const char cold_data[];
extern unsigned char replaced_data[];
__asm__(".pushsection .rodata.cold_probe,\"a\",%progbits\n"
        ".balign 4096\n.space 33554432\n"
        "replaced_data: .space 4096\n"
        "cold_data: .ascii \"disk data\"\n"
        ".space 4096\n.popsection");
#endif
__asm__(".pushsection .text.cold_probe,\"ax\",%progbits\n"
        ".balign 4096\n.space 33554432\n"
        "replaced_page: .space 4096\n"
        "cold_function: mov w0, #42\nret\n"
        ".balign 4096\ncold_message: .ascii \"disk text\"\n"
        ".space 4096\n.popsection");

int main(void)
{
    int pipefd[2], status;
    char bytes[9];
#ifdef CHECK_REPLACED_TEXT
    if (mmap(replaced_page, 4096, PROT_READ | PROT_WRITE,
             MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) != replaced_page)
        return 6;
    replaced_page[0] = 91;
    if (mmap(replaced_data, 4096, PROT_READ | PROT_WRITE,
             MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) != replaced_data)
        return 9;
    replaced_data[0] = 73;
#endif
    if (pipe(pipefd)) return 1;
    pid_t child = fork();
    if (child < 0) return 2;
    if (!child) {
        close(pipefd[0]);
        pid_t grandchild = fork();
        if (grandchild < 0) _exit(3);
        if (!grandchild) {
#ifdef CHECK_REPLACED_TEXT
            if (replaced_page[0] != 91) _exit(7);
            replaced_page[0] = 17;
            if (replaced_data[0] != 73 || write(pipefd[1], cold_data, 9) != 9) _exit(10);
            replaced_data[0] = 31;
#endif
            _exit(cold_function() == 42 && write(pipefd[1], cold_message, 9) == 9 ? 0 : 4);
        }
        if (waitpid(grandchild, &status, 0) != grandchild || !WIFEXITED(status) ||
            WEXITSTATUS(status) || cold_function() != 42)
            _exit(5);
        _exit(0);
    }
    close(pipefd[1]);
#ifdef CHECK_REPLACED_TEXT
    if (read(pipefd[0], bytes, sizeof(bytes)) != sizeof(bytes) ||
        memcmp(bytes, "disk data", sizeof(bytes))) return 11;
#endif
    if (read(pipefd[0], bytes, sizeof(bytes)) != sizeof(bytes) ||
        memcmp(bytes, "disk text", sizeof(bytes)) ||
        waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
        WEXITSTATUS(status) || cold_function() != 42)
        return 4;
#ifdef CHECK_REPLACED_TEXT
    if (replaced_page[0] != 91 || replaced_data[0] != 73) return 8;
#endif
    puts("Disk-backed ELF text survived fork");
    return 0;
}
