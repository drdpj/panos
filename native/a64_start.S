/* Entering and leaving native programs on AArch64. */
        .text

/* int32_t start_enter(entry, stack, count, list): calls entry(count, list) with another stack. */
        .globl start_enter
start_enter:
        stp x29, x30, [sp, #-96]!
        stp x19, x20, [sp, #16]
        stp x21, x22, [sp, #32]
        stp x23, x24, [sp, #48]
        stp x25, x26, [sp, #64]
        stp x27, x28, [sp, #80]
        ldr x28, =Machine_Base
        ldr x28, [x28]
        mov x9, sp
        sub x1, x1, #32
        str w2, [x1]
        str w3, [x1, #4]
        str x9, [x1, #16]
        mov sp, x1
        mov x29, #0
        blr x0
        ldr x9, [sp, #16]
        mov sp, x9
        ldp x19, x20, [sp, #16]
        ldp x21, x22, [sp, #32]
        ldp x23, x24, [sp, #48]
        ldp x25, x26, [sp, #64]
        ldp x27, x28, [sp, #80]
        ldp x29, x30, [sp], #96
        ret

/* setjmp(place) and longjmp(place, result), as C programs call them. x86_start.S says why three words
   are enough. A place is an address in Panos, and the kernel's addresses fit in 32 bits. */
        .globl start_set_jump
start_set_jump:
        ldr w1, [sp]
        add x1, x28, w1, uxtw
        mov x2, sp
        str w2, [x1]
        str w29, [x1, #4]
        str w30, [x1, #8]
        mov w0, #0
        ret

        .globl start_take_jump
start_take_jump:
        ldr w1, [sp]
        ldr w0, [sp, #4]
        add x1, x28, w1, uxtw
        cmp w0, #0
        csinc w0, w0, wzr, ne
        ldr w2, [x1]
        ldr w29, [x1, #4]
        ldr w30, [x1, #8]
        mov sp, x2
        ret
