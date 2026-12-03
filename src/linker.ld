ENTRY(_start)

SECTIONS
{
    . = 0x100000;
    kernel_start = .;

    .multiboot_header : { KEEP(*(.multiboot_header)) }
    .text : { *(.text) }
    .rodata : { *(.rodata) }
    .data : { *(.data) }
    .bss : { *(.bss) *(COMMON) }

    kernel_end = .;
}
