#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    pid_t server = fork();
    if (server < 0) { perror("fork Xvfb"); return 1; }
    if (server == 0) {
        execl("/usr/bin/Xvfb", "Xvfb", ":0", "-screen", "0", "640x480x24",
              "-nolisten", "tcp", "-nolisten", "local", "-terminate", (char *)NULL);
        perror("exec Xvfb");
        _exit(1);
    }

    Display *display = NULL;
    int status;
    for (int i = 0; i < 100 && !display; i++) {
        if (waitpid(server, &status, WNOHANG) == server) {
            fprintf(stderr, "Xvfb exited during startup (wait status %d)\n", status);
            return 1;
        }
        display = XOpenDisplay(":0");
        if (!display) usleep(50000);
    }
    int result = 1;
    if (display) {
        int screen = DefaultScreen(display);
        unsigned long white = WhitePixel(display, screen);
        Window win = XCreateSimpleWindow(display, RootWindow(display, screen),
            10, 10, 64, 64, 0, 0, BlackPixel(display, screen));
        XMapWindow(display, win);
        GC gc = XCreateGC(display, win, 0, NULL);
        XSetForeground(display, gc, white);
        XFillRectangle(display, win, gc, 4, 4, 8, 8);
        XImage *image = XGetImage(display, win, 0, 0, 16, 16, AllPlanes, ZPixmap);
        if (image && XGetPixel(image, 0, 0) == BlackPixel(display, screen) &&
            XGetPixel(image, 5, 5) == white && DisplayWidth(display, screen) == 640 &&
            DisplayHeight(display, screen) == 480 && DefaultDepth(display, screen) == 24) {
            puts("Xvfb 640x480x24: X11 window pixel readback passed");
            result = 0;
        }
        if (image) XDestroyImage(image);
        XFreeGC(display, gc);
        XDestroyWindow(display, win);
        XCloseDisplay(display);
    } else {
        fprintf(stderr, "Could not open X display :0\n");
        kill(server, SIGTERM);
    }
    if (waitpid(server, &status, 0) != server || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Xvfb did not shut down cleanly\n");
        return 1;
    }
    return result;
}
