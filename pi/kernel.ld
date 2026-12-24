SECTIONS {
    /* build_pi.sh says where this begins, as the two kinds of Pi differ. */
    . = kernel_start;
    .text : { *(.boot) *(.text*) *(.rodata*) }
    .data : { . = ALIGN(16); *(.data*) }
    .bss : { . = ALIGN(16); bss_start = .; *(.bss*) *(COMMON) . = ALIGN(16); bss_end = .; }
    /* pi.h has Panos's memory here. */
    ASSERT(bss_end < 0x4000000, "the kernel is too large")
    /DISCARD/ : { *(.ARM.*) *(.eh_frame*) *(.comment*) *(.note*) }
}
