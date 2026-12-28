.section .text.arch, "ax"
.align 4
.global arch_install_vectors
.type arch_install_vectors, %function
arch_install_vectors:
    mrs     x1, CurrentEL
    adrp    x0, exception_vectors
    add     x0, x0, :lo12:exception_vectors

    cmp     x1, #0xc
    b.eq    1f
    cmp     x1, #0x8
    b.eq    2f
    cmp     x1, #0x4
    b.eq    3f
    b       arch_halt

1:
    msr     VBAR_EL3, x0
    mrs     x1, SCR_EL3
    orr     x1, x1, #0xf
    msr     SCR_EL3, x1
    b       4f
2:
    msr     VBAR_EL2, x0
    b       4f
3:
    msr     VBAR_EL1, x0
    mov     x1, #0x300000
    msr     CPACR_EL1, x1
4:
    mrs     x1, SCTLR_EL1
    orr     x1, x1, #0x1000
    msr     SCTLR_EL1, x1
    isb
    ret
.size arch_install_vectors, . - arch_install_vectors

.global arch_exception_unhandled
.type arch_exception_unhandled, %function
arch_exception_unhandled:
    b       arch_halt
.size arch_exception_unhandled, . - arch_exception_unhandled

.global arch_halt
.type arch_halt, %function
arch_halt:
1:
    dsb     sy
    wfi
    b       1b
.size arch_halt, . - arch_halt

.global arch_wait_for_interrupt
.type arch_wait_for_interrupt, %function
arch_wait_for_interrupt:
    wfi
    ret
.size arch_wait_for_interrupt, . - arch_wait_for_interrupt
