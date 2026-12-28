.text
.align  4
.global smc_call
.type smc_call, %function
smc_call:
    stp     x29, x30, [sp, #-32]!
    mov     x29, sp
    str     x4, [sp, #16]
    smc     #0
    str     x0, [sp, #24]
    ldr     x4, [sp, #16]
    cbz     x4, 1f
    stp     x1, x2, [x4]
    stp     x3, xzr, [x4, #16]
1:
    ldr     x0, [sp, #24]
    ldp     x29, x30, [sp], #32
    ret
.size smc_call, . - smc_call
