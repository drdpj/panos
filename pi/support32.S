/* What C code for the first Pi's processor needs, beside boot32.S. */
        .syntax unified
        .arm
/* The ARM1176 can't divide, so the compiler calls these. r0 divided by r1 goes in r0, and what is
   left goes in r1. */
        .text
        .globl __aeabi_uidiv
        .globl __aeabi_uidivmod
__aeabi_uidiv:
__aeabi_uidivmod:
        cmp r1, #0
        beq 8f
        clz r3, r1
        clz r2, r0
        subs r2, r3, r2                 /* how far the divisor can be shifted */
        movmi r1, r0
        movmi r0, #0
        bxmi lr
        push {r4, lr}
        mov r4, r1
        mov r3, #0
6:      cmp r0, r4, lsl r2
        subhs r0, r0, r4, lsl r2
        adc r3, r3, r3                  /* the carry is a digit of the answer */
        subs r2, r2, #1
        bpl 6b
        mov r1, r0
        mov r0, r3
        pop {r4, pc}
8:      udf #0                          /* nothing should divide by 0 */

        .globl __aeabi_memclr
        .globl __aeabi_memclr4
        .globl __aeabi_memclr8
        .globl __aeabi_memset
        .globl __aeabi_memcpy
        .globl __aeabi_memcpy4
        .globl __aeabi_memcpy8
        .globl __aeabi_memmove
        .globl __aeabi_memmove4
        .globl __aeabi_memmove8
__aeabi_memclr:
__aeabi_memclr4:
__aeabi_memclr8:
        mov r2, r1
        mov r1, #0
        b memset
__aeabi_memset:                         /* this has the last two the other way round */
        mov r3, r1
        mov r1, r2
        mov r2, r3
        b memset
__aeabi_memcpy:
__aeabi_memcpy4:
__aeabi_memcpy8:
        b memcpy
__aeabi_memmove:
__aeabi_memmove4:
__aeabi_memmove8:
        b memmove
