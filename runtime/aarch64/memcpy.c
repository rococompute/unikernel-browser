#include <stddef.h>

/* The linker forwards short copies and the tail to the guest libc. */
void *__real_memcpy(void *, const void *, size_t);

void *__wrap_memcpy(void *dest, const void *src, size_t bytes)
{
    if (bytes < 64)
        return __real_memcpy(dest, src, bytes);
    unsigned char *out = dest;
    const unsigned char *in = src;
    while (bytes >= 64) {
        __asm__ volatile (
            "ldp q0, q1, [%[in]]\n"
            "ldp q2, q3, [%[in], #32]\n"
            "stp q0, q1, [%[out]]\n"
            "stp q2, q3, [%[out], #32]"
            : : [in]"r"(in), [out]"r"(out) : "v0","v1","v2","v3","memory");
        in += 64;
        out += 64;
        bytes -= 64;
    }
    if (bytes)
        __real_memcpy(out, in, bytes);
    return dest;
}
