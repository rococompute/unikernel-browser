/* AArch64's virtual counter uses the same epoch in EL0 and EL1. */
static inline unsigned long browser_ticks(void)
{
    unsigned long ticks;
    __asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(ticks));
    return ticks;
}

static inline unsigned long browser_frequency(void)
{
    unsigned long hz;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
    return hz;
}

static inline unsigned long browser_nanoseconds(unsigned long ticks, unsigned long hz)
{
    /* CNTFRQ is 32 bits. Scale the remainder to avoid overflowing on uptime. */
    return (ticks / hz) * 1000000000UL + (ticks % hz) * 1000000000UL / hz;
}
