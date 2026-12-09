/* arm64 benchmark wrapper. Apply the browser guest's memfd flag policy on Linux. */
#define _GNU_SOURCE
#include <errno.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 3 || (strcmp(argv[1], "allow") && strcmp(argv[1], "restrict")))
        return 2;
    int restrict_flags = !strcmp(argv[1], "restrict");
    struct sock_filter insns[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_memfd_create, 0, 3),
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, args[1])),
        BPF_JUMP(BPF_JMP | BPF_JSET | BPF_K, ~1u, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, restrict_flags ? SECCOMP_RET_ERRNO | EINVAL : SECCOMP_RET_ALLOW),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
    };
    struct sock_fprog program = { sizeof(insns) / sizeof(insns[0]), insns };
    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) ||
        prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program)) {
        perror("seccomp");
        return 1;
    }
    unsigned flags[] = {1, 3, 11};
    for (unsigned i = 0; i < sizeof(flags)/sizeof(flags[0]); i++) {
        int fd = syscall(SYS_memfd_create, "probe", flags[i]);
        if (restrict_flags && flags[i] != 1) {
            if (fd >= 0 || errno != EINVAL) return 3;
        } else if (fd < 0 || close(fd)) return 4;
    }
    execvp(argv[2], argv + 2);
    perror("exec");
    return 1;
}
