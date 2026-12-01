// Exercise the browser kernel's pathname IPC and namespace capability result.
#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <sys/auxv.h>
#include <asm/hwcap.h>
#include <ucontext.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/eventfd.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { perror(#expr); exit(1); } } while (0)

static int child(void *unused) { (void)unused; return 0; }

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

/* Both processes independently map the same high virtual page. The pipes
 * order their writes and reads so scheduling cannot hide a shared frame. */
static void check_private_pages(void) {
    int ready[2], resume[2], status;
    char byte = 'x';
    CHECK(pipe(ready) == 0 && pipe(resume) == 0);
    pid_t pid = fork();
    CHECK(pid >= 0);
    void *address = (void *)(16UL << 30);
    volatile unsigned char *page = mmap(address, 4096, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    CHECK(page == address && page[0] == 0);
    if (pid == 0) {
        close(ready[0]);
        close(resume[1]);
        page[0] = 17;
        CHECK(write(ready[1], &byte, 1) == 1);
        CHECK(read(resume[0], &byte, 1) == 1);
        CHECK(page[0] == 17);
        _exit(0);
    }
    close(ready[1]);
    close(resume[0]);
    CHECK(read(ready[0], &byte, 1) == 1);
    CHECK(page[0] == 0);
    page[0] = 29;
    CHECK(write(resume[1], &byte, 1) == 1);
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(page[0] == 29);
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
            CHECK(page == address && page[0] == 0);
            page[0] = 99;
            _exit(0);
        }
        int status;
        CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    puts("Private frames reclaimed across 512 child exits");
}

int main(void) {
    CHECK((getauxval(AT_HWCAP) & HWCAP_CPUID) == 0);
    check_guest_mode();
    puts("Guest signal frame records AArch64 EL0");
    check_private_pages();
    check_frame_reuse();
    char stack[65536];
    errno = 0;
    CHECK(clone(child, stack + sizeof(stack), CLONE_NEWUSER | SIGCHLD, NULL) == -1 && errno == EINVAL);
    puts("Unsupported CLONE_NEWUSER rejected");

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

    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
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
    close(next);
    CHECK(unlink(addr.sun_path) == 0);
    puts("Pathname socket bind, listen, accept, bidirectional I/O and EOF passed");
}
