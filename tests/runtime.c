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

int main(void) {
    CHECK((getauxval(AT_HWCAP) & HWCAP_CPUID) == 0);
    check_guest_mode();
    puts("Guest signal frame records AArch64 EL0");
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
