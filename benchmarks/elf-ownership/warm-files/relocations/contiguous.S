.text
.global _start
.type _start,%function
_start:
    sub sp,sp,#16
    mov x0,#1
    mov x1,sp
    mov x8,#113
    svc #0
    cbnz x0,fail
    mov x0,#1
    mov x1,sp
    mov x2,#16
    mov x8,#64
    svc #0
    add sp,sp,#16
    cmp x0,#16
    b.ne fail
    bl getpid
    cmp x0,#1
    b.lt fail
    adrp x1, pointers
    add x1,x1,:lo12:pointers
    adrp x2, endptr
    add x2,x2,:lo12:endptr
    adrp x3, target
    add x3,x3,:lo12:target
next:
    ldr x4,[x1],#8
    cmp x4,x3
    b.ne fail
    cmp x1,x2
    b.lo next
    mov x0,#0
    b quit
fail:
    mov x0,#1
quit:
    mov x8,#93
    svc #0
.section .rodata
target: .byte 1
.section .data.rel.ro,"aw"
.balign 8
pointers:
.rept 1075222
    .xword target
.endr
endptr:
.section .note.GNU-stack,"",%progbits
