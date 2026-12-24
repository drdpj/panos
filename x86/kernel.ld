SECTIONS {
    /* A 32016 can reach the first 16 MB, so programs have that. */
    . = 0x1000000;
    image_start = .;
    .text : { *(.boot) *(.text*) *(.rdata*) *(.rodata*) *(.data*) . = ALIGN(4096); data_end = .; }
    .bss : { *(.bss*) *(COMMON) . = ALIGN(16); bss_end = .; }
    /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) *(.idata*) *(.reloc*) }
}
