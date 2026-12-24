/* Multiboot 1 entry, for QEMU's -kernel or GRUB, and the interrupt entries. */
        .section .boot, "ax"
        .code32
header: .long 0x1BADB002, 0x00010003, -(0x1BADB002 + 0x00010003)
        .long header, image_start, data_end, bss_end, start
        .globl start
start:  cli
        movl $stack_top, %esp
        cld
        movl $data_end, %edi
        movl $bss_end, %ecx
        subl %edi, %ecx
        xorl %eax, %eax
        rep stosb
        lgdt gdt_pointer
        ljmp $8, $1f
1:      movw $16, %ax
        movw %ax, %ds
        movw %ax, %es
        movw %ax, %fs
        movw %ax, %gs
        movw %ax, %ss
        pushl %ebx                      /* the boot information */
        call kernel_main
2:      hlt
        jmp 2b

/* Entries 0 to 47: the processor's exceptions, then the 16 hardware interrupts */
        .altmacro
        .macro entry n
entry\n:
        .if !((\n == 8) || ((\n >= 10) && (\n <= 14)) || (\n == 17) || (\n == 21) || (\n == 29) || (\n == 30))
        pushl $0
        .endif
        pushl $\n
        jmp common
        .endm
        .macro address n
        .long entry\n
        .endm
        .set i, 0
        .rept 48
        entry %i
        .set i, i+1
        .endr
common: pushal
        cld
        pushl %esp
        call interrupt
        addl $4, %esp
        popal
        addl $8, %esp
        iret
        .balign 8
        .globl interrupt_entries
interrupt_entries:
        .set i, 0
        .rept 48
        address %i
        .set i, i+1
        .endr
gdt:    .quad 0, 0x00CF9A000000FFFF, 0x00CF92000000FFFF
gdt_pointer:
        .word 23
        .long gdt
        .bss
        .balign 16
        .space 262144
stack_top:
