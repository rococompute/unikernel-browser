#define _GNU_SOURCE
#include <link.h>
#include <stdint.h>
#include <time.h>
#include <sys/syscall.h>

static uint64_t version_ns, add_ns, first_open_ns, last_open_ns, consistent_ns;
static unsigned objects;

static long call3(long nr, long a, long b, long c)
{
    register long x8 __asm__("x8") = nr;
    register long x0 __asm__("x0") = a;
    register long x1 __asm__("x1") = b;
    register long x2 __asm__("x2") = c;
    __asm__ volatile ("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2) : "memory","cc");
    return x0;
}

static uint64_t now(void)
{
    struct timespec t;
    if (call3(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&t, 0)) return 0;
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

unsigned int la_version(unsigned int version)
{
    version_ns = now();
    return version < LAV_CURRENT ? version : LAV_CURRENT;
}

unsigned int la_objopen(struct link_map *map, Lmid_t ns, uintptr_t *cookie)
{
    (void)map; (void)ns; (void)cookie;
    uint64_t stamp = now();
    if (!objects++) first_open_ns = stamp;
    last_open_ns = stamp;
    return 0;
}

void la_activity(uintptr_t *cookie, unsigned int flag)
{
    (void)cookie;
    if (flag == LA_ACT_ADD && !add_ns) add_ns = now();
    if (flag == LA_ACT_CONSISTENT && !consistent_ns) consistent_ns = now();
}

static char *number(char *dst, uint64_t value)
{
    char buf[20]; unsigned n = 0;
    do { buf[n++] = '0' + value % 10; } while ((value /= 10));
    *dst++ = ' ';
    while (n) *dst++ = buf[--n];
    return dst;
}

void la_preinit(uintptr_t *cookie)
{
    (void)cookie;
    uint64_t stamp = now();
    char line[200] = "LD_AUDIT_MARK";
    char *p = line + sizeof("LD_AUDIT_MARK") - 1;
    uint64_t values[] = {call3(SYS_getpid,0,0,0), objects, version_ns, add_ns,
                        first_open_ns, last_open_ns, consistent_ns, stamp};
    for (unsigned i=0; i<sizeof(values)/sizeof(values[0]); ++i)
        p = number(p, values[i]);
    *p++ = '\n';
    call3(SYS_write, 2, (long)line, p-line);
}
