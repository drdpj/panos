/* Starts a Pi in 32-bit code, and has the entries for interrupts. This is for any of the processors,
   from the ARM1176 of the first Pi. The Pi's own program loads the kernel at 8000 and jumps there. */
        .syntax unified
        .arch_extension sec
        .fpu vfpv2
        .section .boot, "ax"
        .arm
        .globl start
start:  mrs r0, cpsr
        and r1, r0, #0x1F
        cmp r1, #0x1A                   /* the mode for looking after other systems? */
        bne 1f
        bic r0, r0, #0x1F
        orr r0, r0, #0xD3               /* go to the usual one, without interrupts */
        msr spsr_cxsf, r0
        adr r0, 1f
        .word 0xE12EF300                /* msr elr_hyp, r0. The assembler has neither */
        .word 0xE160006E                /* eret */
1:      cpsid if, #0x13
        mrc p15, 0, r0, c0, c0, 0       /* which processor is this? */
        lsl r0, r0, #16
        lsr r0, r0, #20
        ldr r1, =0xB76                  /* the ARM1176 */
        ldr r7, =0x20000000             /* where the first Pi has its registers */
        cmp r0, r1
        beq 3f
        ldr r7, =0x3F000000
        mrc p15, 0, r0, c0, c0, 5       /* which of the four processors? */
        tst r0, #3
2:      wfine
        bne 2b
3:      ldr sp, =stack_top
        ldr r0, =bss_start
        ldr r1, =bss_end
        mov r2, #0
4:      cmp r0, r1
        strlo r2, [r0], #4
        blo 4b
        ldr r0, =vectors
        mcr p15, 0, r0, c12, c0, 0
        mrc p15, 0, r0, c1, c0, 2       /* native programs can use real numbers, */
        orr r0, r0, #0xF00000
        mcr p15, 0, r0, c1, c0, 2
        mov r0, #0
        mcr p15, 0, r0, c7, c5, 4
        mov r0, #0x40000000             /* and they are turned on */
        vmsr fpexc, r0
        mov fp, #0
        mov r0, r7
        bl pi_main
5:      b 5b

        .balign 32
vectors:
        b start
        b illegal
        b call
        b code
        b data
        b start
        b irq
        b start

/* Puts the place, the flags and the registers on the usual stack, and calls the C. \after is how far
   the processor has gone past the place. */
        .macro entry name, after, number
\name:  sub lr, lr, #\after
        srsdb sp!, #0x13
        cps #0x13
        push {r0-r12, lr}
        mov r1, #\number
        b common
        .endm
        entry illegal, 4, 1
        entry call, 0, 2
        entry code, 4, 3
        entry data, 8, 4
        entry irq, 4, 5
common: mov r0, sp
        and r4, sp, #4                  /* C wants the stack to be a multiple of 8 */
        sub sp, sp, r4
        bl exception
        add sp, sp, r4
        clrex
        pop {r0-r12, lr}
        rfeia sp!

        .bss
        .balign 16
        .space 262144
stack_top:
