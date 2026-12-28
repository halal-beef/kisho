.section .text.boot, "ax"
.align  7
.global _start
.type _start, %function
_start:
    msr     daifset, #0xf
    adrp    x0, __stack_top
    add     x0, x0, :lo12:__stack_top
    mov     sp, x0

    adrp    x0, __bss_start
    add     x0, x0, :lo12:__bss_start
    adrp    x1, __bss_end
    add     x1, x1, :lo12:__bss_end
1:
    cmp     x0, x1
    b.hs    2f
    str     xzr, [x0], #8
    b       1b
2:
    bl      bl2_main
3:
    wfe
    b       3b
.size _start, . - _start
