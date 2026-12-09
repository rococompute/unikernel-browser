/* ARM64 guest memcpy; x0 retains the original destination. */
#ifdef __APPLE__
#define ENTRY ___wrap_memcpy
#else
#define ENTRY __wrap_memcpy
#endif
.text
.p2align 4
.globl ENTRY
ENTRY:
    mov x3, x0
    cmp x2, #64
    b.lo .Ltail
    lsr x4, x2, #6
    and x2, x2, #63
.Lbulk:
    ldp q0, q1, [x1], #32
    ldp q2, q3, [x1], #32
    stp q0, q1, [x3], #32
    stp q2, q3, [x3], #32
    subs x4, x4, #1
    b.ne .Lbulk
.Ltail:
    cbz x2, .Ldone
    add x4, x1, x2
    add x5, x3, x2
    cmp x2, #32
    b.lo .Lunder32
    ldp q0, q1, [x1]
    ldp q2, q3, [x4, #-32]
    stp q0, q1, [x3]
    stp q2, q3, [x5, #-32]
    ret
.Lunder32:
    cmp x2, #16
    b.lo .Lunder16
    ldr q0, [x1]
    ldur q1, [x4, #-16]
    str q0, [x3]
    stur q1, [x5, #-16]
    ret
.Lunder16:
    cmp x2, #8
    b.lo .Lunder8
    ldr x6, [x1]
    ldur x7, [x4, #-8]
    str x6, [x3]
    stur x7, [x5, #-8]
    ret
.Lunder8:
    cmp x2, #4
    b.lo .Lunder4
    ldr w6, [x1]
    ldur w7, [x4, #-4]
    str w6, [x3]
    stur w7, [x5, #-4]
    ret
.Lunder4:
    ldrb w6, [x1]
    ldrb w7, [x4, #-1]
    lsr x8, x2, #1
    ldrb w9, [x1, x8]
    strb w6, [x3]
    strb w9, [x3, x8]
    strb w7, [x5, #-1]
.Ldone:
    ret
