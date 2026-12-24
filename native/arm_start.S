/* Entering and leaving native programs on 32-bit ARM. */
        .syntax unified
        .arch_extension sec
        .fpu vfpv2
        .text
        .arm

/* int32_t start_enter(entry, stack, count, list): calls entry(count, list) with another stack. */
        .globl start_enter
start_enter:
        push {r4-r11, lr}
        mov r12, #0
        vmsr fpscr, r12
        ldr r10, =Machine_Base
        ldr r10, [r10]
        mov r12, sp
        sub sp, r1, #16
        str r2, [sp]
        str r3, [sp, #4]
        str r12, [sp, #8]
        mov r11, #0
        blx r0
        ldr sp, [sp, #8]
        pop {r4-r11, pc}

/* setjmp(place) and longjmp(place, result), as C programs call them. x86_start.S says why three words
   are enough. A place is an address in Panos. */
        .globl start_set_jump
start_set_jump:
        ldr r1, [sp]
        add r1, r1, r10
        str sp, [r1]
        str r11, [r1, #4]
        str lr, [r1, #8]
        mov r0, #0
        bx lr

        .globl start_take_jump
start_take_jump:
        ldr r1, [sp]
        ldr r0, [sp, #4]
        add r1, r1, r10
        cmp r0, #0
        moveq r0, #1
        ldr sp, [r1]
        ldr r11, [r1, #4]
        ldr lr, [r1, #8]
        bx lr

/* Two numbers are on the stack: what to divide, and then what by. The quotient and what is left go
   there instead. Only R12 is changed. */
        .globl start_divide_unsigned
start_divide_unsigned:
        push {r0-r3, r4, lr}
        ldr r0, [sp, #24]
        ldr r1, [sp, #28]
        cmp r1, #0
        beq 9f
        bl __aeabi_uidivmod
        str r0, [sp, #24]
        str r1, [sp, #28]
        pop {r0-r3, r4, pc}
9:      udf #6                          /* exceptions.c knows this as a division by 0 */

        .globl start_divide
start_divide:
        push {r0-r3, r4, lr}
        ldr r0, [sp, #24]
        ldr r1, [sp, #28]
        cmp r1, #0
        beq 9b
        eor r4, r0, r1                  /* the sign of the quotient */
        mov r12, r0                     /* and of what is left */
        push {r4, r12}
        cmp r0, #0
        rsbmi r0, r0, #0
        cmp r1, #0
        rsbmi r1, r1, #0
        bl __aeabi_uidivmod
        pop {r4, r12}
        cmp r4, #0
        rsbmi r0, r0, #0
        cmp r12, #0
        rsbmi r1, r1, #0
        str r0, [sp, #24]
        str r1, [sp, #28]
        pop {r0-r3, r4, pc}
