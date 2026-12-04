.text
.globl _guest_begin, _guest_end
.balign 16
_guest_begin:
    // x0 base IPA, x1 number of 8-byte accesses, x2 stride, x3 seed,
    // x4 nonzero for writing. The expected value is seed XOR remaining count.
    cbz x1, 3f
1:  eor x5, x3, x1
    cbz x4, 2f
    str x5, [x0]
    b 4f
2:  ldr x6, [x0]
    cmp x5, x6
    b.ne 5f
4:  add x0, x0, x2
    subs x1, x1, #1
    b.ne 1b
3:  mov x0, #0
    b 6f
5:  mov x0, x1
6:  dsb sy
    hvc #0
// Copy x4 spans of x2 bytes, separated by x3 bytes, from x0 to x1.
.globl _guest_copy
_guest_copy:
    mov x5, x0
    mov x6, x1
    mov x7, x2
7:  ldp q0, q1, [x5], #32
    ldp q2, q3, [x5], #32
    stp q0, q1, [x6], #32
    stp q2, q3, [x6], #32
    subs x7, x7, #64
    b.ne 7b
    add x0, x0, x3
    add x1, x1, x3
    subs x4, x4, #1
    b.ne _guest_copy
    mov x0, #0
    dsb sy
    hvc #0
_guest_end:
