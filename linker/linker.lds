ENTRY(_start)

SECTIONS
{
    . = 0x15600000;
    __image_start = .;
    __image_size_limit = 0x6c000;
    __image_footer_size = 0x200;
    __image_footer_start = __image_start + __image_size_limit - __image_footer_size;

    .text : ALIGN(16) {
        KEEP(*(.text.boot))
        KEEP(*(.vectors))
        *(.text .text.*)
    }

    .boot_retained : ALIGN(16) {
        __boot_retained_start = .;
        *(.data.boot_retained)
        __boot_retained_end = .;
    }

    .rodata : ALIGN(16) {
        *(.rodata .rodata.*)
    }

    .data : ALIGN(16) {
        *(.data .data.*)
    }

    .bss (NOLOAD) : ALIGN(16) {
        __bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(16);
        __bss_end = .;
    }

    .stack (NOLOAD) : ALIGN(16) {
        __stack_bottom = .;
        . += 0x8000;
        __stack_top = .;
    }

    .acpm_debug_core : ALIGN(16) {
        KEEP(build/blobs/acpm_debug_core.o(.acpm_debug_core))
    }

    __image_end = .;
    /DISCARD/ : {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
        *(.interp)
        *(.dynamic)
    }
}
