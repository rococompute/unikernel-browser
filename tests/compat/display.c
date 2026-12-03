#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* Read the guest framebuffer after the fixture's green completion border is painted. */
int main(void) {
    Display *display = XOpenDisplay(":0");
    if (!display) return 1;
    Window root = DefaultRootWindow(display);
    int width = DisplayWidth(display, 0), height = DisplayHeight(display, 0);
    for (int trial = 0; trial < 200; ++trial) {
        XImage *column = XGetImage(display, root, 12, 0, 1, height, AllPlanes, ZPixmap);
        if (!column) return 1;
        int run = 0;
        for (int y = 0; y < height && run < 6; ++y)
            run = XGetPixel(column, 0, y) == 0x008000 ? run + 1 : 0;
        XDestroyImage(column);
        if (run < 6) { usleep(50000); continue; }
        uint8_t *rgb = malloc((size_t)width * height * 3);
        if (!rgb) return 1;
        for (int y = 0; y < height; ++y) {
            XImage *line = XGetImage(display, root, 0, y, width, 1, AllPlanes, ZPixmap);
            if (!line) return 1;
            for (int x = 0; x < width; ++x) {
                unsigned long pixel = XGetPixel(line, x, 0);
                uint8_t *p = rgb + ((size_t)y * width + x) * 3;
                p[0] = pixel >> 16; p[1] = pixel >> 8; p[2] = pixel;
            }
            XDestroyImage(line);
        }
        png_image png = {.version=PNG_IMAGE_VERSION, .width=width, .height=height,
                         .format=PNG_FORMAT_RGB};
        int ok = png_image_write_to_file(&png, "/tmp/compat.png", 0, rgb, 0, NULL);
        free(rgb);
        XCloseDisplay(display);
        printf("XSCREEN %d %d\n", width, height);
        return ok ? 0 : 1;
    }
    fputs("Fixture completion border was not painted\n", stderr);
    return 1;
}
