#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) exit(2);
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

/* The child speaks DevTools' NUL-delimited JSON pipe protocol. Only one
   request is outstanding. Event messages can arrive ahead of its reply. */
static FILE *commands, *replies;
static int sequence;
static char *message;
static size_t capacity;

static char *request(const char *method, const char *params, const char *session) {
    int id = ++sequence;
    fprintf(commands, "{\"id\":%d,\"method\":\"%s\",\"params\":%s", id, method, params);
    if (session) fprintf(commands, ",\"sessionId\":\"%s\"", session);
    if (fputs("}", commands) == EOF || fputc(0, commands) == EOF || fflush(commands)) return NULL;
    char prefix[40];
    snprintf(prefix, sizeof(prefix), "{\"id\":%d,", id);
    while (getdelim(&message, &capacity, 0, replies) > 0) {
        if (strncmp(message, prefix, strlen(prefix))) continue;
        if (strstr(message, "\"error\":")) {
            fprintf(stderr, "%s: %.300s\n", method, message);
            return NULL;
        }
        return message;
    }
    return NULL;
}

static int token(const char *reply, const char *key, char out[65]) {
    if (!reply) return 0;
    const char *p = strstr(reply, key);
    if (!p) return 0;
    p += strlen(key);
    size_t n = strspn(p, "abcdefABCDEF0123456789");
    if (n == 0 || n > 64 || p[n] != '"') return 0;
    memcpy(out, p, n);
    out[n] = 0;
    return 1;
}

static int renderer(int count, uint64_t start) {
    if (!request("Browser.getVersion", "{}", NULL)) return 10;
    printf("READY %" PRIu64 "\n", now() - start);
    for (int i = 1; i <= count; ++i) {
        uint64_t begin = now();
        char target[65], session[65], params[160];
        if (!token(request("Target.createTarget", "{\"url\":\"about:blank\"}", NULL),
                   "\"targetId\":\"", target)) return 11;
        snprintf(params, sizeof(params), "{\"targetId\":\"%s\",\"flatten\":true}", target);
        if (!token(request("Target.attachToTarget", params, NULL), "\"sessionId\":\"", session)) return 12;
        if (!request("Page.navigate", "{\"url\":\"file:///fixtures/calc.html\"}", session)) return 13;
        int verified = 0;
        for (int attempt = 0; attempt < 100; ++attempt) {
            char *r = request("Runtime.evaluate",
                "{\"expression\":\"location.href === 'file:///fixtures/calc.html' && document.querySelector('output')?.textContent === '42'\",\"returnByValue\":true}", session);
            if (r && strstr(r, "\"type\":\"boolean\",\"value\":true")) { verified = 1; break; }
            usleep(2000);
        }
        if (!verified) return 14;
        uint64_t result = now();
        snprintf(params, sizeof(params), "{\"targetId\":\"%s\"}", target);
        char *closed = request("Target.closeTarget", params, NULL);
        if (!closed || !strstr(closed, "\"success\":true")) return 15;
        printf("TAB %d %" PRIu64 " %" PRIu64 " %" PRIu64 "\n", i, result-begin, now()-begin, result-start);
        fflush(stdout);
    }
    return request("Browser.close", "{}", NULL) ? 0 : 16;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    char *end;
    long count = strtol(argv[1], &end, 10);
    if (*end || count < 1 || count > 64) return 1;
    int cmd[2], reply[2];
    if (pipe(cmd) || pipe(reply)) return 3;
    uint64_t start = now();
    pid_t child = fork();
    if (child < 0) return 4;
    if (!child) {
        close(cmd[1]);
        close(reply[0]);
        int in = fcntl(cmd[0], F_DUPFD, 10), out = fcntl(reply[1], F_DUPFD, 10);
        close(cmd[0]); close(reply[1]);
        if (in < 0 || out < 0 || dup2(in, 3) < 0 || dup2(out, 4) < 0) _exit(5);
        close(in); close(out);
        execl("/opt/chromium/chrome", "chrome", "--headless", "--remote-debugging-pipe",
              "--disable-features=WebUIOmniboxPopup,WebUIOmniboxAimPopup",
              "--disable-gpu-shader-disk-cache", "--user-data-dir=/tmp/session-profile",
              "about:blank", (char *)NULL);
        _exit(6);
    }
    close(cmd[0]); close(reply[1]);
    commands = fdopen(cmd[1], "w"); replies = fdopen(reply[0], "r");
    signal(SIGPIPE, SIG_IGN);
    int status = commands && replies ? renderer(count, start) : 7;
    if (status) kill(child, SIGTERM);
    int code;
    if (waitpid(child, &code, 0) != child) return 8;
    if (status) return status;
    if (!WIFEXITED(code) || WEXITSTATUS(code)) return 9;
    printf("SESSION %" PRIu64 "\n", now() - start);
    return 0;
}
