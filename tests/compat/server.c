/* Loopback-only HTTP fixture. Hold one image until the async checks finish
   so Chromium's headless screenshot includes the completed page. */
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static const char *assets[][2] = {
    {"index.html", "text/html"}, {"frame.html", "text/html"},
    {"worker.js", "text/javascript"}, {"font.js", "text/javascript"},
    {"font.ttf", "font/ttf"}, {"upstream.js", "text/javascript"}, {"botd.js", "text/javascript"},
    {"resources/testharness.js", "text/javascript"}, {"resources/testharnessreport.js", "text/javascript"},
    {"css/css-font-loading/fontface-invalid-arraybuffer.html", "text/html"},
    {"css/css-font-loading/fontfacesetloadevent-constructor.html", "text/html"}
};

static int send_all(int fd, const char *data, size_t n) {
    while (n) {
        ssize_t sent = write(fd, data, n);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return -1;
        data += sent;
        n -= sent;
    }
    return 0;
}

static void header(int fd, const char *status, const char *type, long size) {
    char buf[256];
    int n = snprintf(buf, sizeof buf, "HTTP/1.1 %s\r\nConnection: close\r\nContent-Type: %s\r\nContent-Length: %ld\r\n\r\n",
                     status, type, size);
    send_all(fd, buf, n);
}

static void serve(int fd, const char *path) {
    for (size_t i = 0; i < sizeof assets / sizeof *assets; ++i) {
        if (strcmp(path, assets[i][0])) continue;
        FILE *f = fopen(path, "rb");
        if (!f) break;
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        rewind(f);
        header(fd, "200 OK", assets[i][1], size);
        char buf[8192];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) && !send_all(fd, buf, n)) {}
        fclose(f);
        return;
    }
    header(fd, "404 Not Found", "text/plain", 0);
}

static int record(const char *json) {
    FILE *f = fopen("/tmp/report.tmp", "w");
    if (!f || fputs(json, f) < 0 || fclose(f)) return -1;
    return rename("/tmp/report.tmp", "/tmp/report.json");
}

int main(void) {
    enum { clients = 24, limit = 8192 };
    static char requests[clients][limit];
    size_t used[clients] = {0};
    struct pollfd fds[clients];
    signal(SIGPIPE, SIG_IGN);
    for (int i = 0; i < clients; ++i) fds[i] = (struct pollfd){.fd=-1,.events=POLLIN};
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = {.sin_family=AF_INET,.sin_port=htons(8123),
                               .sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    if (listener < 0 || bind(listener,(void *)&addr,sizeof addr) || listen(listener,16) ||
        chdir("/compat/www")) { perror("fixture server"); return 1; }
    fds[0].fd = listener;
    int held = -1, done = 0;
    while (1) {
        if (poll(fds, clients, -1) < 0) { if (errno == EINTR) continue; return 1; }
        if (fds[0].revents & POLLIN) {
            int fd = accept(listener, NULL, NULL);
            int i = 1;
            while (i < clients && fds[i].fd >= 0) ++i;
            if (i == clients) close(fd);
            else { fds[i].fd = fd; used[i] = 0; }
        }
        for (int i = 1; i < clients; ++i) {
            int fd = fds[i].fd;
            if (fd < 0 || !fds[i].revents) continue;
            char *buf = requests[i];
            ssize_t n = read(fd, buf + used[i], limit - 1 - used[i]);
            if (n > 0) {
                used[i] += n;
                buf[used[i]] = 0;
                char *body = strstr(buf, "\r\n\r\n");
                if (!body && used[i] < limit-1) continue;
                if (body && !strncmp(buf, "POST /report ", 13)) {
                    /* The fixture terminates its one-line JSON payload with a newline. */
                    body += 4;
                    char *end = strchr(body, '\n');
                    if (!end && used[i] < limit-1) continue;
                    if (!end) return 1;
                    *end = 0;
                    if (record(body)) return 1;
                    done = 1;
                    header(fd, "200 OK", "text/plain", 0);
                    if (held >= 0) { header(held,"204 No Content","text/plain",0); close(held); held=-1; }
                } else if (body && !strncmp(buf,"GET /",5)) {
                    char *end = strchr(buf+5,' ');
                    if (end) *end = 0;
                    char *query = strchr(buf+5, '?');
                    if (query) *query = 0;
                    if (!strcmp(buf+5,"hold") && !done && held < 0) {
                        held=fd; fds[i].fd=-1; continue;
                    }
                    serve(fd,buf+5);
                }
            }
            close(fd); fds[i].fd=-1;
        }
    }
}
