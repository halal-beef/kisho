.text
.align  4
.global arch_sync_code_range
.type arch_sync_code_range, %function
arch_sync_code_range:
    cbz     x1, 2f
    mrs     x2, ctr_el0
    ubfx    x2, x2, #16, #4
    mov     x3, #4
    lsl     x3, x3, x2
    add     x1, x0, x1
    sub     x4, x3, #1
    bic     x0, x0, x4
1:
    dc      cvau, x0
    add     x0, x0, x3
    cmp     x0, x1
    b.lo    1b
    dsb     sy
    isb
2:
    ret
.size arch_sync_code_range, . - arch_sync_code_range
