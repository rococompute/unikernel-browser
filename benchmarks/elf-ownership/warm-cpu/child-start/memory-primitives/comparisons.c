#include <stddef.h>
#include <stdint.h>
int baseline(const uint64_t *a, const uint64_t *b)
{
    for (size_t i = 0; i < 512; i += 8) {
        uint64_t different = 0;
        for (size_t j = 0; j < 8; ++j)
            different |= a[i + j] ^ b[i + j];
        if (different) return 0;
    }
    return 1;
}

int candidate(const uint64_t *a, const uint64_t *b)
{
    for (size_t i = 0; i < 512; i += 32) {
        uint64_t different = 0;
        for (size_t j = 0; j < 32; ++j)
            different |= a[i + j] ^ b[i + j];
        if (different) return 0;
    }
    return 1;
}

