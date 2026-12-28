ENTRY(sg_start)
SECTIONS
{
    . = 0x02036000;
    __sg_start = .;
    .text : { KEEP(*(.text.boot)) *(.text .text.*) }
    .rodata : ALIGN(16) { *(.rodata .rodata.*) *(.data .data.*) }
    .bss : ALIGN(16) { *(.bss .bss.* COMMON) }
    ASSERT(. <= __sg_start + 0x1000, "SleepGo code overlaps vector slot")
    .vectors 0x02037000 : { KEEP(*(.vectors)) }
    ASSERT(. <= __sg_start + 0x2000, "SleepGo exceeds 8 KiB")
    .padding 0x02037fff : { BYTE(0) }
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
