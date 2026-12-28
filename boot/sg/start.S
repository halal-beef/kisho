.section .text.boot, "ax"
.global sg_start
.type sg_start, %function
sg_start:
    b       sg_entry
sg_entry:
    adr     x0, exception_vectors
    mrs     x1, CurrentEL
    cmp     x1, #8
    b.eq    1f
    cmp     x1, #4
    b.eq    2f
    msr     vbar_el3, x0
    mrs     x0, scr_el3
    orr     x0, x0, #0xf
    msr     scr_el3, x0
    b       3f
1:
    msr     vbar_el2, x0
    b       3f
2:
    msr     vbar_el1, x0
    mov     x0, #0x300000
    msr     cpacr_el1, x0
3:
    mrs     x0, sctlr_el1
    orr     w0, w0, #0x1000
    msr     sctlr_el1, x0
    ldr     x0, =0x15860404
    ldr     w1, [x0]
    tbz     w1, #28, 4f
    ldr     x2, =0x15860804
    str     wzr, [x2]
4:
    ldr     w1, [x0]
    tbz     w1, #24, 5f
    ldr     x2, =0x15860804
    str     wzr, [x2]
5:
    ldr     w1, [x0]
    tbz     w1, #20, 6f
    ldr     x2, =0x15860804
    str     wzr, [x2]
6:
    ldr     x0, =0x15860804
    ldr     w1, [x0]
    mov     w2, #0xbad
    cmp     w1, w2
    ldr     x0, =0x02039000
    ldr     x1, =0x15700000
    csel    x0, x0, x1, eq
    and     sp, x0, #-16
    ldr     x0, =0x10040240
    ldr     w1, [x0]
    orr     w1, w1, #0x100
    str     w1, [x0]
    bl      sg_main
    mov     x0, #-232
    mov     x1, #0
    mov     x2, #0
    ldr     x3, =0xbffff000
    smc     #0
    ret
.size sg_start, . - sg_start

.section .text.sg_exception, "ax"
.global arch_exception_unhandled
arch_exception_unhandled:
    wfi
    b arch_exception_unhandled
