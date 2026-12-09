// Exercise the browser kernel's pathname IPC and namespace capability result.
#define _GNU_SOURCE
#include <errno.h>
#include <dirent.h>
#include <sched.h>
#include <linux/capability.h>
#include <sys/syscall.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <signal.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <sys/auxv.h>
#include <asm/hwcap.h>
#include <ucontext.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/eventfd.h>
#include <sys/epoll.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { perror(#expr); exit(1); } } while (0)

static long long nanoseconds(struct timespec value) {
    return value.tv_sec * 1000000000LL + value.tv_nsec;
}

static void *wake_clock_reader(void *state) {
    struct timespec delay = {.tv_nsec = 20000000};
    CHECK(nanosleep(&delay, NULL) == 0);
    atomic_store((atomic_int *)state, 1);
    return NULL;
}

static void check_allocated_file_range(void) {
    const char *path = "/tmp/fallocate-probe";
    int fd = open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    CHECK(fd >= 0 && write(fd, "unchanged", 9) == 9);
    CHECK(syscall(SYS_fallocate, fd, 0, 2LL, 7LL) == 0);
    char data[9];
    CHECK(lseek(fd, 0, SEEK_CUR) == 9 && pread(fd, data, 9, 0) == 9);
    CHECK(memcmp(data, "unchanged", 9) == 0);
    CHECK(syscall(SYS_fallocate, fd, 0, 0LL, 0LL) == -1);
    CHECK(syscall(SYS_fallocate, fd, 0, 0LL, INT64_MIN + 1) == -1);
    CHECK(syscall(SYS_fallocate, fd, 0, INT64_MIN, 1LL) == -1);
    CHECK(close(fd) == 0);
    fd = open(path, O_RDONLY);
    CHECK(fd >= 0 && syscall(SYS_fallocate, fd, 0, 0LL, 1LL) == -1);
    CHECK(close(fd) == 0 && unlink(path) == 0);
}

static void check_fd_directory(void) {
    int live = fcntl(STDIN_FILENO, F_DUPFD, 40);
    CHECK(live >= 40);
    int closed = fcntl(live, F_DUPFD, 80);
    CHECK(closed >= 80 && close(closed) == 0);
    DIR *dir = opendir("/proc/self/fd");
    CHECK(dir != NULL);
    char name[32];
    snprintf(name, sizeof(name), "%d", live);
    struct stat direct, through_dir;
    CHECK(fstat(live, &direct) == 0);
    CHECK(fstatat(dirfd(dir), name, &through_dir, 0) == 0);
    CHECK(through_dir.st_ino == direct.st_ino && through_dir.st_mode == direct.st_mode);
    snprintf(name, sizeof(name), "%d", closed);
    CHECK(fstatat(dirfd(dir), name, &through_dir, 0) == -1 && errno == ENOENT);
    int found_live = 0, found_directory = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        char *end;
        long number = strtol(entry->d_name, &end, 10);
        if (*end || end == entry->d_name) continue;
        if (number == live) found_live = 1;
        if (number == dirfd(dir)) found_directory = 1;
        CHECK(number != closed);
    }
    CHECK(found_live && found_directory);
    CHECK(closedir(dir) == 0 && close(live) == 0);
}

static void check_guest_clock(clockid_t clock) {
    CHECK(getauxval(AT_SYSINFO_EHDR) != 0);
    struct timespec before, now, after;
    for (int i = 0; i < 1000; ++i) {
        CHECK(syscall(SYS_clock_gettime, clock, &before) == 0);
        CHECK(clock_gettime(clock, &now) == 0);
        CHECK(syscall(SYS_clock_gettime, clock, &after) == 0);
        CHECK(nanoseconds(before) <= nanoseconds(now) && nanoseconds(now) <= nanoseconds(after));
    }
    CHECK(clock_gettime(CLOCK_REALTIME, &now) == 0 && now.tv_sec > 0);
}

static void check_runnable_timer(clockid_t clock) {
    struct timespec before, now;
    atomic_int awake = 0;
    pthread_t timer;
    CHECK(pthread_create(&timer, NULL, wake_clock_reader, &awake) == 0);
    CHECK(clock_gettime(clock, &before) == 0);
    while (!atomic_load(&awake)) {
        CHECK(clock_gettime(clock, &now) == 0);
        CHECK(nanoseconds(now) - nanoseconds(before) < 2000000000LL);
    }
    CHECK(pthread_join(timer, NULL) == 0);
}

static int write_control(const char *path, const char *value) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) return -1;
    int rc = write(fd, value, strlen(value));
    int saved = errno;
    close(fd);
    errno = saved;
    return rc;
}

static int control_equals(const char *path, const char *expected) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    char chunk[3];
    size_t remaining = strlen(expected);
    ssize_t n;
    while ((n = read(fd, chunk, sizeof(chunk))) > 0) {
        if ((size_t)n > remaining || memcmp(chunk, expected, n)) break;
        expected += n;
        remaining -= n;
    }
    close(fd);
    return n == 0 && remaining == 0;
}

static int namespace_child(void *inherited_fd) {
    int fd = *(int *)inherited_fd;
    volatile char *shared = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (shared == MAP_FAILED || shared[0] != 6) return 56;
    shared[1] = 7;
    if (getuid() != 65534 || getgid() != 65534) return 1;
    struct stat ns_meta, by_fd, tasks;
    int user_ns = open("/proc/self/ns/user", O_RDONLY);
    if (user_ns < 0 || fstat(user_ns, &by_fd) ||
        fstatat(AT_FDCWD, "/proc/self/ns/user", &ns_meta, 0) ||
        ns_meta.st_ino != by_fd.st_ino || ns_meta.st_mode != by_fd.st_mode ||
        ns_meta.st_nlink != 1 || close(user_ns)) return 63;
    if (fstatat(AT_FDCWD, "/proc/self/task", &tasks, 0) ||
        tasks.st_mode != (S_IFDIR | 0555) || tasks.st_nlink != 3) return 64;
    if (write_control("/proc/self/uid_map", "42 0 1") >= 0 || errno != EPERM) return 2;
    if (write_control("/proc/self/gid_map", "43 1000 1") >= 0 || errno != EPERM) return 3;
    if (write_control("/proc/self/setgroups", "deny") != 4) return 4;
    if (write_control("/proc/self/gid_map", "43 1000 1") != 9) return 5;
    if (write_control("/proc/self/uid_map", "42 1000 1") != 9) return 6;
    if (write_control("/proc/self/uid_map", "0 1000 1") >= 0 || errno != EPERM) return 7;
    if (getuid() != 42 || getgid() != 43) return 8;
    uid_t ruid, euid, suid;
    gid_t rgid, egid, sgid;
    if (getresuid(&ruid, &euid, &suid) || ruid != 42 || euid != 42 || suid != 42 ||
        getresgid(&rgid, &egid, &sgid) || rgid != 43 || egid != 43 || sgid != 43)
        return 62;
    if (!control_equals("/proc/self/uid_map", "42 1000 1\n") ||
        !control_equals("/proc/self/gid_map", "43 1000 1\n") ||
        !control_equals("/proc/self/setgroups", "deny\n")) return 61;
    struct __user_cap_header_struct hdr = {.version = _LINUX_CAPABILITY_VERSION_3};
    struct __user_cap_data_struct caps[2] = {0};
    if (syscall(SYS_capset, &hdr, caps) || syscall(SYS_capget, &hdr, caps)) return 9;
    if (caps[0].effective || caps[0].permitted) return 10;
    caps[0].permitted = 1 << CAP_SETUID;
    if (syscall(SYS_capset, &hdr, caps) >= 0 || errno != EPERM) return 11;
    if (prctl(PR_SET_NO_NEW_PRIVS, 1L, 0L, 0L, 0L)) return 14;
    if (unshare(CLONE_NEWUSER) || getuid() != 65534) return 12;
    if (write_control("/proc/self/uid_map", "7 42 1") != 6 || getuid() != 7) return 13;
    char *args[] = {"/usr/bin/probe", "--check-namespace-exec", NULL};
    char *env[] = {NULL};
    execve(args[0], args, env);
    return 15;
}

static volatile sig_atomic_t saved_mode = -1;

static void inspect_context(int signum, siginfo_t *info, void *context) {
    (void)signum;
    (void)info;
    ucontext_t *uc = context;
    saved_mode = uc->uc_mcontext.pstate & 0x1f;
}

static void check_guest_mode(void) {
    struct sigaction action = {.sa_sigaction = inspect_context, .sa_flags = SA_SIGINFO};
    CHECK(sigemptyset(&action.sa_mask) == 0);
    CHECK(sigaction(SIGUSR1, &action, NULL) == 0);
    saved_mode = -1;
    CHECK(kill(getpid(), SIGUSR1) == 0);
    CHECK(saved_mode == 0);
}

static void check_shared_file_views(void) {
    int fd = memfd_create("views", 0);
    CHECK(fd >= 0 && ftruncate(fd, 12288) == 0);
    volatile char *first = mmap(NULL, 12288, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    volatile char *second = mmap(NULL, 12288, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    CHECK(first != MAP_FAILED && second != MAP_FAILED && first != second);
    first[4096] = 40;
    CHECK(second[4096] == 40);
    second[4097] = 2;
    CHECK(first[4096] + first[4097] == 42);
    int pair[2];
    char byte = 0;
    CHECK(pipe(pair) == 0 && write(pair[1], (const void *)(second+4097), 1) == 1 &&
          read(pair[0], &byte, 1) == 1 && byte == 2);
    close(pair[0]); close(pair[1]);
    CHECK(munmap((void *)(second + 4096), 4096) == 0);
    first[0] = 7;
    first[8192] = 11;
    CHECK(second[0] == 7 && second[8192] == 11);
    second[8193] = 19;
    CHECK(first[8193] == 19 && first[4097] == 2);
    CHECK(munmap((void *)second, 4096) == 0);
    CHECK(second[8192] == 11 && munmap((void *)(second + 8192), 4096) == 0);
    CHECK(munmap((void *)first, 12288) == 0);
    close(fd);
}

/* Pipes order the writes so scheduling cannot hide a shared frame. */
static void check_private_pages(void) {
    int ready[2], resume[2], status;
    char byte = 'x';
    CHECK(pipe(ready) == 0 && pipe(resume) == 0);
    void *inherited_address = (void *)(17UL << 30);
    volatile unsigned char *inherited = mmap(inherited_address, 8192, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    CHECK(inherited == inherited_address);
    inherited[0] = 61;
    inherited[4096] = 62;
    pid_t pid = fork();
    CHECK(pid >= 0);
    void *address = (void *)(16UL << 30);
    volatile unsigned char *page = mmap(address, 4096, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    CHECK(page == address && page[0] == 0);
    if (pid == 0) {
        close(ready[0]);
        close(resume[1]);
        CHECK(inherited[0] == 61 && inherited[4096] == 62);
        CHECK(mmap(inherited_address, 4096, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == inherited_address);
        CHECK(inherited[0] == 0 && inherited[4096] == 62);
        inherited[0] = 13;
        for (int turn = 0; turn < 8; ++turn) {
            page[0] = 17 + turn;
            CHECK(write(ready[1], &byte, 1) == 1);
            CHECK(read(resume[0], &byte, 1) == 1);
            CHECK(page[0] == 17 + turn);
            if (turn == 3) {
                CHECK(munmap(address, 4096) == 0);
                CHECK(mmap(address, 4096, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == address);
                CHECK(page[0] == 0);
            }
        }
        _exit(0);
    }
    close(ready[1]);
    close(resume[0]);
    for (int turn = 0; turn < 8; ++turn) {
        CHECK(read(ready[0], &byte, 1) == 1);
        CHECK(page[0] == (turn ? 28 + turn : 0));
        page[0] = 29 + turn;
        CHECK(write(resume[1], &byte, 1) == 1);
    }
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(page[0] == 36 && inherited[0] == 61 && inherited[4096] == 62);
    CHECK(munmap(inherited_address, 8192) == 0);
    CHECK(munmap(address, 4096) == 0);
    close(ready[0]);
    close(resume[1]);
    puts("Independent contents at the same private virtual address passed");
}

/* Each child needs a CoW chunk. Cumulative demand exceeds the frame
 * pool on the standard guest, but at most one child is live at a time. */
static void check_frame_reuse(void) {
    for (int n = 0; n < 512; ++n) {
        pid_t pid = fork();
        CHECK(pid >= 0);
        if (pid == 0) {
            void *address = (void *)(20UL << 30);
            volatile unsigned char *page = mmap(address, 4096, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
            static const unsigned char zeros[4096];
            CHECK(page == address && memcmp((const void *)page, zeros, sizeof zeros) == 0);
            memset((void *)page, 99, sizeof zeros);
            if (n == 0) {
                CHECK(munmap(address, sizeof zeros) == 0);
                page = mmap(address, sizeof zeros, PROT_READ | PROT_WRITE,
                    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
                CHECK(page == address && memcmp((const void *)page, zeros, sizeof zeros) == 0);
                memset((void *)page, 99, sizeof zeros);
            }
            _exit(0);
        }
        int status;
        CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    puts("Private frames reclaimed across 512 child exits");
}

static int seal_filesystem(void *unused) {
    (void)unused;
    return chroot("/proc/self/fdinfo") || chdir("/");
}

static int nested_pid_init(void *unused) {
    (void)unused;
    return getpid() == 1 && getppid() == 0 ? 0 : 1;
}

static int pid_namespace_init(void *arg) {
    int sock = *(int *)arg;
    if (getpid() != 1 || getppid() != 0 || syscall(SYS_gettid) != 1) return 1;
    char data[128];
    int fd = open("/proc/self/stat", O_RDONLY);
    if (fd < 0 || read(fd, data, sizeof(data)) < 3 || memcmp(data, "1 (", 3)) return 2;
    close(fd);
    int procfd = open("/proc", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (procfd < 0) return 11;
    static _Alignas(16) char stack[65536];
    int flags = CLONE_FS | CLONE_VM | CLONE_VFORK | SIGCHLD;
    int child = clone(seal_filesystem, stack + sizeof(stack), flags, NULL);
    int status;
    if (child <= 1 || waitpid(child, &status, 0) != child || status) return 4;
    if (open("/usr/bin/probe", O_RDONLY) >= 0 || errno != ENOENT) return 5;
    if (access("/proc", F_OK) == 0 || errno != ENOENT) return 6;
    int reopened = openat(procfd, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (reopened < 0 || reopened == procfd || fcntl(reopened, F_GETFD) != FD_CLOEXEC) return 12;
    close(procfd);
    struct stat st;
    if (fstatat(reopened, "self/task/", &st, 0) || !S_ISDIR(st.st_mode) || st.st_nlink != 3)
        return 13;
    if (openat(reopened, "../usr/bin/probe", O_RDONLY) >= 0 || errno != ENOENT) return 14;
    close(reopened);
    struct __user_cap_header_struct hdr = {.version = _LINUX_CAPABILITY_VERSION_3};
    struct __user_cap_data_struct caps[2] = {0};
    caps[0].effective = caps[0].permitted = 1U << CAP_SYS_ADMIN;
    if (syscall(SYS_capset, &hdr, caps)) return 7;
    child = clone(nested_pid_init, stack + sizeof(stack), CLONE_NEWPID | SIGCHLD, NULL);
    if (child <= 2 || waitpid(child, &status, 0) != child || status) return 8;
    caps[0].effective = caps[0].permitted = 0;
    if (syscall(SYS_capset, &hdr, caps)) return 9;
    if (clone(nested_pid_init, stack + sizeof(stack), CLONE_NEWPID | SIGCHLD, NULL) != -1 ||
        errno != EPERM) return 10;
    struct iovec iov = {.iov_base = data, .iov_len = 1};
    struct msghdr msg = {.msg_iov = &iov, .msg_iovlen = 1};
    return sendmsg(sock, &msg, 0) == 1 ? 0 : 3;
}

/* A peek across different vector boundaries must leave the queued bytes intact. */
static void check_endpoint_replacement(void) {
    int a[2], b[2];
    CHECK(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, a) == 0);
    CHECK(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, b) == 0);
    int alias = fcntl(a[0], F_DUPFD_CLOEXEC, 128);
    CHECK(alias >= 128);
    int collide = fcntl(b[0], F_DUPFD_CLOEXEC, alias + 128);
    CHECK(collide == alias + 128);
    CHECK(write(alias, "a", 1) == 1 && write(collide, "b", 1) == 1);
    CHECK(dup2(b[0], alias) == alias);
    CHECK(write(alias, "c", 1) == 1);
    char c;
    CHECK(recv(a[1], &c, 1, MSG_DONTWAIT) == 1 && c == 'a');
    CHECK(recv(b[1], &c, 1, MSG_DONTWAIT) == 1 && c == 'b');
    CHECK(recv(b[1], &c, 1, MSG_DONTWAIT) == 1 && c == 'c');
    close(alias); close(collide);
    close(a[0]); close(a[1]); close(b[0]); close(b[1]);
}

static void check_packet_vectors(int kind) {
    int sv[2];
    CHECK(socketpair(AF_UNIX, kind, 0, sv) == 0);
    char input[8193], output[sizeof(input) + 2];
    for (size_t i = 0; i < sizeof(input); ++i)
        input[i] = (char)(i * 37);
    struct iovec send[] = {{NULL, 0}, {input, 4093}, {input + 4093, 4100}};
    struct msghdr message = {.msg_iov = send, .msg_iovlen = 3};
    CHECK(sendmsg(sv[0], &message, 0) == sizeof(input));
    struct iovec receive[] = {{output + 1, 4101}, {NULL, 0}, {output + 4102, 4092}};
    message.msg_iov = receive;
    memset(output, 'G', sizeof(output));
    CHECK(recvmsg(sv[1], &message, MSG_PEEK) == sizeof(input));
    CHECK(output[0] == 'G' && output[sizeof(output)-1] == 'G');
    CHECK(memcmp(output + 1, input, sizeof(input)) == 0);
    if (kind == SOCK_STREAM) {
        CHECK(read(sv[1], output, 17) == 17 && memcmp(output, input, 17) == 0);
        CHECK(read(sv[1], output, sizeof(input)) == sizeof(input) - 17);
        CHECK(memcmp(output, input + 17, sizeof(input) - 17) == 0);

        _Alignas(4096) char batch[6];
        struct iovec vector = {batch, 4};
        struct msghdr header = {.msg_iov = &vector, .msg_iovlen = 1};
        CHECK(write(sv[0], "abc", 3) == 3 && write(sv[0], "def", 3) == 3);
        CHECK(recvmsg(sv[1], &header, MSG_DONTWAIT) == 4 && !memcmp(batch, "abcd", 4));
        CHECK(read(sv[1], batch, sizeof(batch)) == 2 && !memcmp(batch, "ef", 2));
    } else {
        CHECK(read(sv[1], output, sizeof(input)) == sizeof(input));
        CHECK(memcmp(output, input, sizeof(input)) == 0);
    }
    close(sv[0]);
    close(sv[1]);
}

static void check_descriptor_packet(int kind) {
    int sv[2], fds[2], received = -1;
    CHECK(socketpair(AF_UNIX, kind, 0, sv) == 0 && pipe(fds) == 0);
    union { struct cmsghdr align; char bytes[CMSG_SPACE(sizeof(int))]; } ctrl = {0};
    char byte = 'R';
    struct iovec iov = {&byte, 1};
    struct msghdr msg = {.msg_iov = &iov, .msg_iovlen = 1, .msg_control = ctrl.bytes,
                         .msg_controllen = sizeof(ctrl)};
    struct cmsghdr *h = CMSG_FIRSTHDR(&msg);
    h->cmsg_len = CMSG_LEN(sizeof(int));
    h->cmsg_level = SOL_SOCKET;
    h->cmsg_type = SCM_RIGHTS;
    memcpy(CMSG_DATA(h), &fds[1], sizeof(int));
    CHECK(sendmsg(sv[0], &msg, 0) == 1);
    close(fds[1]);
    CHECK(recvmsg(sv[1], &msg, MSG_CMSG_CLOEXEC) == 1);
    h = CMSG_FIRSTHDR(&msg);
    CHECK(h && h->cmsg_len == CMSG_LEN(sizeof(int)) && h->cmsg_type == SCM_RIGHTS);
    memcpy(&received, CMSG_DATA(h), sizeof(int));
    CHECK(fcntl(received, F_GETFD) == FD_CLOEXEC && write(received, "X", 1) == 1);
    close(received);
    CHECK(read(fds[0], &byte, 1) == 1 && byte == 'X' && read(fds[0], &byte, 1) == 0);
    close(fds[0]); close(sv[0]); close(sv[1]);
}

/* Keep less than 5 MiB live, but create more distinct nonzero snapshots
 * than the entire 766 MiB frame pool over the lifetime of this process. */
static int check_snapshot_reclamation(void) {
    const size_t pages = 1024, stride = 4096 / sizeof(unsigned);
    volatile unsigned *words = mmap(NULL, pages * 4096, PROT_READ | PROT_WRITE,
                                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (words == MAP_FAILED) return 20;
    for (unsigned round = 1; round <= 196; ++round) {
        /* Start with distinct pages whose sampled words are all zero. */
        size_t offset = round == 1 ? 9 : 0;
        for (size_t i = 0; i < pages; ++i)
            words[i * stride + offset] = round * pages + i;
        pid_t child = fork();
        if (child < 0) return 21;
        if (!child) {
            for (size_t i = 0; i < pages; ++i)
                if (words[i * stride + offset] != round * pages + i) _exit(1);
            _exit(0);
        }
        int status;
        if (waitpid(child, &status, 0) != child || status != 0) return 22;
    }
    munmap((void *)words, pages * 4096);
    return 0;
}

static int check_data_limit(void) {
    struct rlimit limit = {0, RLIM_INFINITY}, old, got;
    void *reserved = mmap(NULL, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (reserved == MAP_FAILED || prlimit(0, RLIMIT_DATA, &limit, &old)) return 23;
    if (old.rlim_cur != RLIM_INFINITY || getrlimit(RLIMIT_DATA, &got) || got.rlim_cur != 0)
        return 24;
    struct rlimit invalid = {UINT64_C(1) << 63, 7};
    got = (struct rlimit){11, 12};
    if (prlimit(0, RLIMIT_DATA, &invalid, &got) != -1 || errno != EINVAL ||
        got.rlim_cur != 11 || got.rlim_max != 12) return 67;
    if (syscall(SYS_prlimit64, 0, RLIMIT_DATA, &old, (void *)(uintptr_t)1) != -1 || errno != EFAULT ||
        getrlimit(RLIMIT_DATA, &got) || got.rlim_cur != 0) return 68;
    if (mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)
        != MAP_FAILED || errno != ENOMEM) return 25;
    if (mprotect(reserved, 4096, PROT_READ | PROT_WRITE) == 0 || errno != ENOMEM) return 26;
    long heap = syscall(SYS_brk, 0);
    if (syscall(SYS_brk, heap + 4096) != heap) return 27;
    limit.rlim_cur = RLIM_INFINITY - 1;
    if (prlimit(0, RLIMIT_DATA, &limit, &got) || got.rlim_cur != 0 ||
        getrlimit(RLIMIT_DATA, &got) || got.rlim_cur != limit.rlim_cur) return 28;
    if (mprotect(reserved, 4096, PROT_READ | PROT_WRITE) || munmap(reserved, 4096)) return 29;
    pid_t child = fork();
    if (child == 0) {
        if (getrlimit(RLIMIT_DATA, &got) || got.rlim_cur != limit.rlim_cur) _exit(30);
        struct rlimit ceiling = {0, 0};
        if (setrlimit(RLIMIT_DATA, &ceiling) || setrlimit(RLIMIT_DATA, &old) == 0 ||
            errno != EPERM) _exit(31);
        _exit(0);
    }
    int status;
    if (child < 0 || waitpid(child, &status, 0) != child || status ||
        getrlimit(RLIMIT_DATA, &got) || got.rlim_max != RLIM_INFINITY) return 32;
    return setrlimit(RLIMIT_DATA, &old) ? 33 : 0;
}

static void *record_tid(void *arg) {
    *(long *)arg = syscall(SYS_gettid);
    return getpid() == 1 ? arg : NULL;
}

static int check_ppoll_mask(void) {
    struct sigaction action = {.sa_sigaction = inspect_context, .sa_flags = SA_SIGINFO};
    sigset_t blocked, original, during, restored;
    sigemptyset(&blocked); sigaddset(&blocked, SIGUSR1);
    if (sigaction(SIGUSR1, &action, NULL) || sigprocmask(SIG_BLOCK, &blocked, &original))
        return 52;
    during = original;
    sigdelset(&during, SIGUSR1);
    struct timespec now = {0};
    if (syscall(SYS_ppoll, NULL, 0, &now, &during, 8) != 0 ||
        sigprocmask(SIG_SETMASK, NULL, &restored) || !sigismember(&restored, SIGUSR1))
        return 59;
    if (syscall(SYS_tgkill, getpid(), 0x7fffffff, SIGUSR1) != -1 || errno != ESRCH)
        return 60;
    saved_mode = -1;
    if (syscall(SYS_tgkill, getpid(), syscall(SYS_gettid), SIGUSR1)) return 53;
    if (syscall(SYS_ppoll, NULL, 0, &now, &during, 8) != -1 ||
        errno != EINTR || saved_mode != 0) return 54;
    if (sigprocmask(SIG_SETMASK, &original, &restored) || !sigismember(&restored, SIGUSR1))
        return 55;
    return 0;
}

static int check_namespace_events(void) {
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) || fcntl(pair[0], F_SETFL, O_NONBLOCK))
        return 38;
    char byte;
    if (read(pair[0], &byte, 1) != -1 || errno != EAGAIN) return 39;
    close(pair[0]); close(pair[1]);
    int ep = epoll_create1(EPOLL_CLOEXEC);
    int event = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    struct epoll_event watch = {.events = EPOLLIN, .data.u64 = 42}, ready;
    uint64_t value = 1;
    if (ep < 0 || event < 0 || epoll_ctl(ep, EPOLL_CTL_ADD, event, &watch)) return 36;
    if (epoll_wait(ep, &ready, 1, 0) != 0 || write(event, &value, 8) != 8 ||
        epoll_wait(ep, &ready, 1, 0) != 1 || ready.data.u64 != 42 ||
        read(event, &value, 8) != 8 || value != 1 || epoll_wait(ep, &ready, 1, 0) != 0)
        return 37;
    watch.events = EPOLLIN | EPOLLET;
    if (epoll_ctl(ep, EPOLL_CTL_MOD, event, &watch)) return 56;
    for (int i = 0; i < 2; ++i) {
        if (epoll_wait(ep, &ready, 1, 0) != 0 || write(event, &value, 8) != 8 ||
            epoll_wait(ep, &ready, 1, 0) != 1 || ready.events != EPOLLIN ||
            ready.data.u64 != 42 || epoll_wait(ep, &ready, 1, 0) != 0 ||
            read(event, &value, 8) != 8 || value != 1)
            return 57;
    }
    watch.events = EPOLLIN | EPOLLONESHOT;
    if (epoll_ctl(ep, EPOLL_CTL_MOD, event, &watch) || write(event, &value, 8) != 8 ||
        epoll_wait(ep, &ready, 1, 0) != 1 || epoll_wait(ep, &ready, 1, 0) != 0 ||
        epoll_ctl(ep, EPOLL_CTL_MOD, event, &watch) || epoll_wait(ep, &ready, 1, 0) != 1 ||
        ready.events != EPOLLIN || ready.data.u64 != 42) return 58;
    close(event);
    close(ep);
    return 0;
}

static int check_namespace_thread(void) {
    pthread_t worker;
    long tid = 0;
    void *answer = NULL;
    if (pthread_create(&worker, NULL, record_tid, &tid)) return 34;
    if (pthread_join(worker, &answer) || answer != &tid || tid <= 1 ||
        syscall(SYS_gettid) != 1) return 35;
    return 0;
}

/* The last byte of an unaligned length protects the whole final page. */
static _Alignas(4096) volatile unsigned char protected_section[8192];

static int check_fork_protection(void) {
    protected_section[4096] = 7;
    pid_t child = fork();
    if (!child) {
        volatile char *sparse = mmap(NULL, 64UL << 20, PROT_NONE,
            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (sparse == MAP_FAILED || (unsigned long)sparse < (8UL << 30) ||
            mprotect((void *)sparse, 65536, PROT_READ | PROT_WRITE)) _exit(49);
        sparse[0] = 5;
        if (mprotect((void *)sparse, 65536, PROT_READ) ||
            syscall(SYS_prlimit64, 0, RLIMIT_NPROC, NULL, sparse + 4096) != -1 ||
            errno != EFAULT || sparse[8192] || sparse[0] != 5) _exit(50);
        if (mprotect((void *)sparse, 65536, PROT_READ | PROT_WRITE)) _exit(51);
        sparse[8192] = 7;
        if (mprotect((void *)protected_section, 4097, PROT_READ)) _exit(40);
        if (protected_section[4096] != 7) _exit(41);
        if (syscall(SYS_prlimit64, 0, RLIMIT_NPROC, NULL, protected_section + 4096) != -1 ||
            errno != EFAULT || protected_section[4096] != 7) _exit(46);
        if (mprotect((void *)protected_section, 8192, PROT_READ | PROT_WRITE)) _exit(47);
        protected_section[8191] = 3;
        if (mprotect((void *)protected_section, 8192, PROT_READ)) _exit(48);
        protected_section[8191] = 9;
        _exit(42);
    }
    int status;
    if (child < 0 || waitpid(child, &status, 0) != child) return 43;
    if (!(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV)) {
        fprintf(stderr, "protected write wait status %#x\n", status);
        return 44;
    }
    protected_section[8191] = 13;
    return protected_section[4096] == 7 ? 0 : 45;
}

static void read_pattern(int fd, unsigned char *area, size_t length) {
    CHECK(pread(fd, area + 1, length, 37) == (ssize_t)length);
    CHECK(area[0] == 0xa5 && area[length + 1] == 0xa5);
    for (size_t i = 0; i < length; ++i) CHECK(area[i + 1] == (i + 37) % 251);
}

/* A fork can share a clean archive page. A private byte changed before
 * fork must reach the child even when the rest of that page still matches. */
static void check_file_backed_fork(int fd) {
    const size_t length = 3 * 4096;
    unsigned char *area = mmap(NULL, length, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(area != MAP_FAILED && pread(fd, area, length, 0) == (ssize_t)length);
    area[4096 + 1234] ^= 255;
    int gate[2], status;
    CHECK(pipe(gate) == 0);
    pid_t child = fork();
    CHECK(child >= 0);
    if (!child) {
        char ready;
        close(gate[1]);
        CHECK(read(gate[0], &ready, 1) == 1);
        for (size_t i = 0; i < length; ++i)
            CHECK(area[i] == ((i % 251) ^ (i == 4096 + 1234 ? 255 : 0)));
        area[4096 + 1234] = 17;
        area[8192] = 31;
        CHECK(area[8192] == 31 && area[4096 + 1234] == 17);
        _exit(0);
    }
    close(gate[0]);
    area[0] = 29;
    CHECK(write(gate[1], "x", 1) == 1);
    close(gate[1]);
    CHECK(waitpid(child, &status, 0) == child && status == 0);
    CHECK(area[0] == 29 && area[4096 + 1234] == (((4096 + 1234) % 251) ^ 255));
    CHECK(area[8192] == 8192 % 251 && munmap(area, length) == 0);
}

static void check_disk_copyout(void) {
    const size_t length = 300 * 1024 + 9;
    int fd = open("/pattern", O_RDONLY);
    CHECK(fd >= 0);
    check_file_backed_fork(fd);
    unsigned char *area = mmap(NULL, length + 2, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(area != MAP_FAILED);
    memset(area, 0xa5, length + 2);
    read_pattern(fd, area, length);
    memset(area, 0xa5, length + 2);
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        read_pattern(fd, area, length);
        _exit(0);
    }
    int status;
    CHECK(waitpid(child, &status, 0) == child && status == 0);
    for (size_t i = 0; i < length + 2; ++i) CHECK(area[i] == 0xa5);
    CHECK(munmap(area, length + 2) == 0 && close(fd) == 0);
}

static int check_reaper(void) {
    check_disk_copyout();
    int sync[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sync)) return 11;
    volatile char *private_page = mmap(NULL, 8192, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (private_page == MAP_FAILED) return 16;
    private_page[0] = 42;
    pid_t worker = fork();
    if (worker < 0) return 12;
    if (!worker) {
        close(sync[1]);
        if (read(sync[0], (void *)(private_page + 1), 1) != 1 ||
            private_page[1] != 'C' || getppid() != 1 ||
            private_page[0] != 42 || private_page[4096] != 0) _exit(1);
        private_page[4096] = 7;
        _exit(private_page[4096] == 7 ? 37 : 1);
    }
    /* Both children initially see the same nonzero page. A store by the
       sibling and a kernel copyout in the worker each need a private frame. */
    pid_t sibling = fork();
    if (sibling < 0) return 18;
    if (!sibling) {
        private_page[0] = 31;
        _exit(private_page[0] == 31 ? 0 : 1);
    }
    int status;
    if (waitpid(sibling, &status, 0) != sibling || status != 0 || private_page[0] != 42)
        return 19;
    siginfo_t info;
    memset(&info, 0xa5, sizeof(info));
    if (waitid(P_ALL, 0, &info, WEXITED | WNOHANG) || info.si_pid || info.si_signo)
        return 65;
    private_page[0] = 17;
    private_page[4096] = 19;
    close(sync[0]);
    if (send(sync[1], "C", 1, MSG_NOSIGNAL) != 1) return 13;
    close(sync[1]);
    if (waitid(P_ALL, 0, &info, WEXITED) || info.si_pid != worker ||
        info.si_code != CLD_EXITED || info.si_status != 37) return 14;
    if (waitid(P_ALL, 0, &info, WEXITED | WNOHANG) != -1 || errno != ECHILD)
        return 66;
    if (private_page[1] != 0 || private_page[4096] != 19) return 17;
    munmap((void *)private_page, 8192);
    int rc = check_fork_protection();
    if (!rc) rc = check_data_limit();
    if (!rc) rc = check_namespace_thread();
    if (!rc) rc = check_namespace_events();
    if (!rc) rc = check_ppoll_mask();
    return rc ? rc : check_snapshot_reclamation();
}

static int exec_reaper(void *unused) {
    (void)unused;
    char *args[] = {"/usr/bin/probe", "--check-reaper", NULL};
    char *env[] = {NULL};
    execve(args[0], args, env);
    return 15;
}

struct clone_input {
    int gate;
    int *value;
};

static int read_clone_input(void *arg) {
    struct clone_input *input = arg;
    char ready;
    if (read(input->gate, &ready, 1) != 1) return 1;
    return *input->value != 42;
}

static void check_pid_namespace(void) {
    char stack[65536], byte;
    int sv[2], on = 1, status;
    CHECK(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, sv) == 0);
    CHECK(setsockopt(sv[0], SOL_SOCKET, SO_PASSCRED, &on, sizeof(on)) == 0);
    pid_t outer = clone(pid_namespace_init, stack + sizeof(stack),
                        CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, &sv[1]);
    CHECK(outer > 1);
    close(sv[1]);
    CHECK(waitpid(outer, &status, 0) == outer);
    if (status) fprintf(stderr, "PID namespace child status %#x\n", status);
    CHECK(status == 0);
    union { struct cmsghdr align; char bytes[CMSG_SPACE(sizeof(struct ucred))]; } control;
    struct iovec iov = {.iov_base = &byte, .iov_len = 1};
    struct msghdr msg = {.msg_iov = &iov, .msg_iovlen = 1, .msg_control = control.bytes,
                         .msg_controllen = sizeof(control)};
    CHECK(recvmsg(sv[0], &msg, 0) == 1);
    struct cmsghdr *h = CMSG_FIRSTHDR(&msg);
    CHECK(h && h->cmsg_level == SOL_SOCKET && h->cmsg_type == SCM_CREDENTIALS);
    struct ucred cred;
    memcpy(&cred, CMSG_DATA(h), sizeof(cred));
    CHECK(cred.pid == outer);
    close(sv[0]);
    outer = clone(exec_reaper, stack + sizeof(stack), CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, NULL);
    CHECK(outer > 1 && waitpid(outer, &status, 0) == outer && status == 0);
    int gate[2];
    CHECK(pipe(gate) == 0);
    int *value = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(value != MAP_FAILED);
    *value = 42;
    struct clone_input input = {gate[0], value};
    outer = clone(read_clone_input, stack + sizeof(stack), CLONE_NEWUSER | CLONE_NEWPID | SIGCHLD, &input);
    CHECK(outer > 1);
    *value = 43;
    CHECK(write(gate[1], "x", 1) == 1);
    CHECK(waitpid(outer, &status, 0) == outer && status == 0);
    CHECK(munmap(value, 4096) == 0);
    close(gate[0]);
    close(gate[1]);
    puts("Namespace init sees PID 1 and its parent receives the outer sender PID");
}

static void check_packet_credentials(void) {
    int sv[2], on = 1, status;
    CHECK(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, sv) == 0);
    CHECK(setsockopt(sv[0], SOL_SOCKET, SO_PASSCRED, &on, sizeof(on)) == 0);
    pid_t sender = fork();
    CHECK(sender >= 0);
    if (sender == 0) {
        close(sv[0]);
        CHECK(send(sv[1], "boot", 4, 0) == 4);
        CHECK(write(sv[1], "hello", 5) == 5);
        _exit(0);
    }
    close(sv[1]);
    CHECK(waitpid(sender, &status, 0) == sender && status == 0);
    char payload[4];
    union { struct cmsghdr align; char bytes[CMSG_SPACE(sizeof(struct ucred))]; } ctrl;
    struct iovec iov = {.iov_base = payload, .iov_len = sizeof(payload)};
    struct msghdr msg = {.msg_iov = &iov, .msg_iovlen = 1, .msg_control = ctrl.bytes,
                         .msg_controllen = sizeof(ctrl)};
    CHECK(recvmsg(sv[0], &msg, MSG_PEEK) == 4 && !memcmp(payload, "boot", 4));
    struct cmsghdr *h = CMSG_FIRSTHDR(&msg);
    CHECK(h && h->cmsg_level == SOL_SOCKET && h->cmsg_type == SCM_CREDENTIALS);
    CHECK(h->cmsg_len == CMSG_LEN(sizeof(struct ucred)));
    struct ucred cred;
    memcpy(&cred, CMSG_DATA(h), sizeof(cred));
    CHECK(cred.pid == sender && cred.uid == getuid() && cred.gid == getgid());
    msg.msg_controllen = 0;
    CHECK(recvmsg(sv[0], &msg, 0) == 4 && (msg.msg_flags & MSG_CTRUNC));
    CHECK(recvmsg(sv[0], &msg, MSG_TRUNC) == 5 && (msg.msg_flags & MSG_TRUNC));
    msg.msg_controllen = sizeof(ctrl);
    CHECK(recvmsg(sv[0], &msg, 0) == 0 && msg.msg_controllen == 0);
    close(sv[0]);
    puts("Sequenced packets retain sender credentials after fork and exit");
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--check-reaper") == 0) return check_reaper();
    if (argc == 2 && strcmp(argv[1], "--check-namespace-exec") == 0) {
        struct __user_cap_header_struct hdr = {.version = _LINUX_CAPABILITY_VERSION_3};
        struct __user_cap_data_struct caps[2] = {0};
        int fd = open("/usr/bin/probe", O_RDONLY);
        if (fd < 0) return 17;
        if (mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0) != MAP_FAILED ||
            errno != EACCES) return 57;
        const char *header = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, 0);
        if (header == MAP_FAILED || memcmp(header, "\177ELF", 4)) return 18;
        close(fd);
        return (getuid() == 7 && prctl(PR_GET_NO_NEW_PRIVS, 0L, 0L, 0L, 0L) == 1 &&
                syscall(SYS_capget, &hdr, caps) == 0 && !caps[0].effective && !caps[0].permitted) ? 0 : 16;
    }
    if (argc == 2 && strcmp(argv[1], "--check-self-exe") == 0) return 42;
    pid_t self_child = fork();
    CHECK(self_child >= 0);
    if (self_child == 0) {
        execl("/proc/self/exe", "probe", "--check-self-exe", (char *)NULL);
        _exit(1);
    }
    int self_status;
    CHECK(waitpid(self_child, &self_status, 0) == self_child &&
          WIFEXITED(self_status) && WEXITSTATUS(self_status) == 42);
    CHECK((getauxval(AT_HWCAP) & HWCAP_CPUID) == 0);
    unsigned long before, after, frequency;
    __asm__ volatile ("mrs %0, cntfrq_el0" : "=r"(frequency));
    __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r"(before));
    __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r"(after));
    CHECK(frequency && after >= before);
    unsigned long cache_type;
    __asm__ volatile ("mrs %0, ctr_el0" : "=r"(cache_type));
    CHECK((4UL << (cache_type & 15)) >= 4);
    __builtin___clear_cache((char *)main, (char *)main + 64);
    check_runnable_timer(CLOCK_MONOTONIC);
    check_runnable_timer(CLOCK_MONOTONIC_COARSE);
    check_guest_clock(CLOCK_MONOTONIC);
    check_guest_clock(CLOCK_MONOTONIC_COARSE);
    check_guest_mode();
    puts("Guest signal frame records AArch64 EL0");
    char *zero = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(zero != MAP_FAILED);
    memset(zero, 0x5a, 8192);
    CHECK(mmap(zero, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED,
               -1, 0) == zero);
    CHECK(zero[0] == 0 && zero[8191] == 0 && munmap(zero, 8192) == 0);
    /* Rewrite dirty pages, including partial host pages at either end. */
    size_t guard = 4096, span = 17 * 4096, total = span + 2 * guard;
    unsigned char *dirty = mmap(NULL, total, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(dirty != MAP_FAILED);
    memset(dirty, 0x5a, total);
    CHECK(mmap(dirty + guard, span, PROT_READ | PROT_WRITE,
               MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == dirty + guard);
    for (size_t i = 0; i < total; i++)
        CHECK(dirty[i] == ((i < guard || i >= guard + span) ? 0x5a : 0));
    CHECK(munmap(dirty, total) == 0);
    check_allocated_file_range();
    check_fd_directory();
    check_shared_file_views();
    check_private_pages();
    check_packet_credentials();
    check_pid_namespace();
    check_endpoint_replacement();
    check_packet_vectors(SOCK_SEQPACKET);
    check_packet_vectors(SOCK_STREAM);
    check_descriptor_packet(SOCK_SEQPACKET);
    check_descriptor_packet(SOCK_STREAM);
    check_frame_reuse();
    char stack[65536];
    int ns_status;
    int sharedfd = memfd_create("inherited", 0);
    CHECK(sharedfd >= 0 && ftruncate(sharedfd, 4096) == 0);
    volatile char *shared = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, sharedfd, 0);
    CHECK(shared != MAP_FAILED);
    shared[0] = 6;
    pid_t ns_child = clone(namespace_child, stack + sizeof(stack), CLONE_NEWUSER | SIGCHLD, &sharedfd);
    CHECK(ns_child > 0 && waitpid(ns_child, &ns_status, 0) == ns_child);
    if (!WIFEXITED(ns_status) || WEXITSTATUS(ns_status)) {
        fprintf(stderr, "namespace child wait status %#x\n", ns_status);
        return 1;
    }
    CHECK(shared[1] == 7 && munmap((void *)shared, 4096) == 0 && close(sharedfd) == 0);
    CHECK(getuid() == 1000 && getgid() == 1000);
    CHECK(clone(namespace_child, stack + sizeof(stack), CLONE_NEWPID | SIGCHLD, NULL) == -1 && errno == EINVAL);
    puts("User namespace mappings, capability drop, nested unshare and ELF re-exec passed");

    errno = 0;
    CHECK(memfd_create("", ~0U) == -1 && errno == EINVAL);
    int memory = memfd_create("browser", MFD_CLOEXEC);
    CHECK(memory >= 0);
    close(memory);

    errno = 0;
    CHECK(eventfd(0, ~0U) == -1 && errno == EINVAL);
    int event = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    CHECK(event >= 0);
    close(event);

    struct sockaddr_un addr = {.sun_family = AF_UNIX, .sun_path = "/tmp/browser.sock"};
    int server = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    CHECK(server >= 0);
    CHECK(bind(server, (void *)&addr, sizeof(addr)) == 0);
    CHECK(listen(server, 2) == 0);
    int listening = 0;
    socklen_t size = sizeof(listening);
    CHECK(getsockopt(server, SOL_SOCKET, SO_ACCEPTCONN, &listening, &size) == 0 && listening == 1);
    struct stat meta;
    CHECK(stat(addr.sun_path, &meta) == 0 && S_ISSOCK(meta.st_mode));
    CHECK(open(addr.sun_path, O_RDWR) == -1 && errno == ENXIO);
    CHECK(open(addr.sun_path, O_CREAT | O_EXCL | O_RDWR, 0600) == -1 && errno == EEXIST);
    CHECK(open(addr.sun_path, O_RDONLY | O_DIRECTORY) == -1 && errno == ENOTDIR);
    const char *alias = "/tmp/socket-alias";
    CHECK(symlink(addr.sun_path, alias) == 0);
    CHECK(open(alias, O_RDONLY) == -1 && errno == ENXIO);
    CHECK(open(alias, O_RDONLY | O_NOFOLLOW) == -1 && errno == ELOOP);
    CHECK(unlink(alias) == 0);

    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        unsigned long before, after, frequency;
    __asm__ volatile ("mrs %0, cntfrq_el0" : "=r"(frequency));
    __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r"(before));
    __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r"(after));
    CHECK(frequency && after >= before);
    unsigned long cache_type;
    __asm__ volatile ("mrs %0, ctr_el0" : "=r"(cache_type));
    CHECK((4UL << (cache_type & 15)) >= 4);
    __builtin___clear_cache((char *)main, (char *)main + 64);
    check_runnable_timer(CLOCK_MONOTONIC);
    check_runnable_timer(CLOCK_MONOTONIC_COARSE);
    check_guest_clock(CLOCK_MONOTONIC);
    check_guest_clock(CLOCK_MONOTONIC_COARSE);
    check_guest_mode();
        close(server);
        int client = socket(AF_UNIX, SOCK_STREAM, 0);
        CHECK(client >= 0);
        CHECK(connect(client, (void *)&addr, sizeof(addr)) == 0);
        CHECK(write(client, "Q", 1) == 1);
        char reply;
        CHECK(read(client, &reply, 1) == 1 && reply == 'A');
        close(client);
        _exit(0);
    }

    int peer = accept4(server, NULL, NULL, SOCK_CLOEXEC);
    CHECK(peer >= 0);
    char request;
    CHECK(read(peer, &request, 1) == 1 && request == 'Q');
    CHECK(write(peer, "A", 1) == 1);
    int status;
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(read(peer, &request, 1) == 0);
    close(peer);
    close(server);
    int next = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
    CHECK(next >= 0);
    CHECK(connect(next, (void *)&addr, sizeof(addr)) == -1 && errno == ECONNREFUSED);
    CHECK(bind(next, (void *)&addr, sizeof(addr)) == -1 && errno == EADDRINUSE);
    CHECK(unlink(addr.sun_path) == 0);
    CHECK(bind(next, (void *)&addr, sizeof(addr)) == 0);
    CHECK(listen(next, 1) == 0);
    CHECK(accept(next, NULL, NULL) == -1 && errno == EAGAIN);
    int writer = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
    struct sockaddr_un source = {.sun_family = AF_UNIX, .sun_path = "/tmp/browser-writer.sock"};
    CHECK(writer >= 0 && bind(writer, (void *)&source, sizeof(source)) == 0);
    CHECK(connect(writer, (void *)&addr, sizeof(addr)) == 0);
    struct sockaddr_un accepted = {0};
    socklen_t accepted_len = sizeof(accepted);
    CHECK(accept4(next, (void *)&accepted, &accepted_len, O_APPEND) == -1 && errno == EINVAL);
    CHECK(accept(next, (void *)&accepted, NULL) == -1 && errno == EFAULT);
    int reader = accept4(next, (void *)&accepted, &accepted_len, SOCK_CLOEXEC | SOCK_NONBLOCK);
    CHECK(reader >= 0 && accepted.sun_family == AF_UNIX);
    CHECK(accepted_len == sizeof(sa_family_t) + strlen(source.sun_path) + 1);
    CHECK(strcmp(accepted.sun_path, source.sun_path) == 0);
    CHECK((fcntl(reader, F_GETFD) & FD_CLOEXEC) && (fcntl(reader, F_GETFL) & O_NONBLOCK));
    CHECK(unlink(source.sun_path) == 0);
    static char payload[2 * 1024 * 1024 + 32768], received[sizeof(payload)];
    for (size_t i = 0; i < sizeof(payload); ++i) payload[i] = (char)(i % 251);
    struct iovec vec[] = {{"X", 1}, {payload, sizeof(payload)}};
    ssize_t sent = writev(writer, vec, 2);
    CHECK(sent > 1 && (size_t)sent < 1 + sizeof(payload));
    CHECK(writev(writer, vec, 2) == -1 && errno == EAGAIN);
    CHECK(read(reader, received, 1) == 1);
    CHECK(writev(writer, vec, 2) == -1 && errno == EAGAIN);
    CHECK(recv(reader, received + 1, sizeof(received) - 1, 0) == sent - 1);
    CHECK(received[0] == 'X' && memcmp(received + 1, payload, sent - 1) == 0);
    struct iovec tail = {payload + sent - 1, sizeof(payload) + 1 - sent};
    CHECK(writev(writer, &tail, 1) == (ssize_t)tail.iov_len);
    CHECK(read(reader, received, sizeof(received)) == (ssize_t)tail.iov_len);
    CHECK(memcmp(received, tail.iov_base, tail.iov_len) == 0);
    close(reader);
    close(writer);
    close(next);
    CHECK(unlink(addr.sun_path) == 0);
    puts("Pathname socket bind, listen, accept, bidirectional I/O and EOF passed");
}
