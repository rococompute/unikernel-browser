#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef WORD_PACK
#include "snapshot-word-pack.h"
enum { page_size = 4096, capacity = 4096 };
static int encode(const uint64_t *input, uint8_t *output, int mode) {
    (void)mode;
    return (int)pack(input, output);
}
static int decode(const uint8_t *input, uint64_t *output, int size) {
    unpack(output, input, size);
    return page_size;
}
static const int modes[] = {0, 1};
#else
#define LZ4_STATIC_LINKING_ONLY
#include "lz4.h"
enum { page_size = 4096, capacity = LZ4_COMPRESSBOUND(page_size) };
static LZ4_stream_t state;
static int encode(const uint64_t *input, uint8_t *output, int mode) {
    return LZ4_compress_fast_extState_fastReset(&state, (const char *)input,
                                                (char *)output, page_size, capacity, mode);
}
static int decode(const uint8_t *input, uint64_t *output, int size) {
    return LZ4_decompress_safe((const char *)input, (char *)output, size, page_size);
}
static const int modes[] = {0, 1, 4, 16};
#endif

enum { max_pages = 512 };
static uint64_t original[max_pages][512], restored[max_pages][512];
static uint8_t encoded[max_pages][capacity];
static int lengths[max_pages];

static uint64_t stamp(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) exit(2);
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static int measure(int count, int acceleration, int trial) {
    size_t bytes = 0;
    uint64_t start = stamp();
    for (int i = 0; i < count; i++) {
        int n = page_size;
        if (acceleration) {
            n = encode(original[i], encoded[i], acceleration);
            if (n <= 0) return 3;
        } else {
            memcpy(encoded[i], original[i], page_size);
        }
        lengths[i] = n;
        bytes += n;
    }
    uint64_t written = stamp();
    for (int i = 0; i < count; i++) {
        if (acceleration) {
            if (decode(encoded[i], restored[i], lengths[i]) != page_size)
                return 4;
        } else {
            memcpy(restored[i], encoded[i], page_size);
        }
    }
    uint64_t read = stamp();
    if (memcmp(restored, original, (size_t)count * page_size)) return 5;
    if (trial >= 0)
        printf("CODEC %d %d %d %zu %llu %llu\n", trial, acceleration, count, bytes,
               (unsigned long long)(written-start), (unsigned long long)(read-written));
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 1;
    size_t size = fread(original, 1, sizeof(original), f);
    if (!size || size % page_size || fgetc(f) != EOF || ferror(f)) return 1;
    fclose(f);
#ifndef WORD_PACK
    if (!LZ4_initStream(&state, sizeof(state))) return 1;
#endif
    const int mode_count = sizeof(modes)/sizeof(modes[0]);
    for (int trial = -1; trial < 4; trial++)
        for (int j = 0; j < mode_count; j++) {
            int mode = modes[(j+trial+1)%mode_count];
            int rc = measure((int)(size/page_size), mode, trial);
            if (rc) return rc;
        }
    return 0;
}
