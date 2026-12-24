/* Starts a Pi in AArch64 code, and has the entries for interrupts. The Pi's own program loads the
   kernel at 80000 and jumps there. */
        .section .boot, "ax"
        .globl start
start:  mrs x0, mpidr_el1               /* which of the four processors? */
        tst x0, #3
        b.eq 2f
1:      wfe
        b 1b
2:      mrs x0, CurrentEL
        cmp x0, #8                      /* the level for looking after other systems? */
        b.ne 3f
        mov x0, #(1 << 31)              /* the next level is AArch64 too */
        msr hcr_el2, x0
        mov x0, #3                      /* and may use the timers */
        msr cnthctl_el2, x0
        mov x0, #0x33FF                 /* it doesn't look after real numbers */
        msr cptr_el2, x0
        ldr x0, =0x30D00800             /* no caches yet */
        msr sctlr_el1, x0
        mov x0, #0x3C5                  /* go to it, without interrupts */
        msr spsr_el2, x0
        adr x0, 3f
        msr elr_el2, x0
        eret
3:      msr spsel, #1
        ldr x0, =stack_top
        mov sp, x0
        ldr x0, =bss_start
        ldr x1, =bss_end
4:      cmp x0, x1
        b.hs 5f
        str xzr, [x0], #8
        b 4b
5:      mov x0, #(3 << 20)              /* native programs can use real numbers */
        msr cpacr_el1, x0
        ldr x0, =vectors
        msr vbar_el1, x0
        isb
        mov x29, #0
        mov x30, #0
        ldr x0, =0x3F000000             /* where these Pis have their registers */
        bl pi_main
6:      b 6b

/* Puts the registers, the place and the flags on the stack, and calls the C. */
        .macro entry number
        .balign 128
        sub sp, sp, #272
        stp x0, x1, [sp]
        mov x1, #\number
        b common
        .endm
        .balign 2048
vectors:
        .rept 4                         /* from a level that isn't used */
        entry 6
        .endr
        entry 0                         /* common finds out more */
        entry 5
        entry 6
        entry 6
        .rept 8
        entry 6
        .endr
common: stp x2, x3, [sp, #16]
        stp x4, x5, [sp, #32]
        stp x6, x7, [sp, #48]
        stp x8, x9, [sp, #64]
        stp x10, x11, [sp, #80]
        stp x12, x13, [sp, #96]
        stp x14, x15, [sp, #112]
        stp x16, x17, [sp, #128]
        stp x18, x19, [sp, #144]
        stp x20, x21, [sp, #160]
        stp x22, x23, [sp, #176]
        stp x24, x25, [sp, #192]
        stp x26, x27, [sp, #208]
        stp x28, x29, [sp, #224]
        mrs x2, elr_el1
        mrs x3, spsr_el1
        stp x30, x2, [sp, #240]
        str x3, [sp, #256]
        cbnz x1, 7f
        mrs x2, esr_el1                 /* why it stopped */
        lsr x2, x2, #26
        mov x1, #1
        cmp x2, #0x15
        b.eq 8f
        cmp x2, #0x20
        b.eq 9f
        cmp x2, #0x21
        b.eq 9f
        cmp x2, #0x24
        b.eq 10f
        cmp x2, #0x25
        b.eq 10f
7:      mov x0, sp
        bl exception
        ldp x30, x2, [sp, #240]
        ldr x3, [sp, #256]
        msr elr_el1, x2
        msr spsr_el1, x3
        ldp x0, x1, [sp]
        ldp x2, x3, [sp, #16]
        ldp x4, x5, [sp, #32]
        ldp x6, x7, [sp, #48]
        ldp x8, x9, [sp, #64]
        ldp x10, x11, [sp, #80]
        ldp x12, x13, [sp, #96]
        ldp x14, x15, [sp, #112]
        ldp x16, x17, [sp, #128]
        ldp x18, x19, [sp, #144]
        ldp x20, x21, [sp, #160]
        ldp x22, x23, [sp, #176]
        ldp x24, x25, [sp, #192]
        ldp x26, x27, [sp, #208]
        ldp x28, x29, [sp, #224]
        add sp, sp, #272
        eret
8:      mov x1, #2
        b 7b
9:      mov x1, #3
        b 7b
10:     mov x1, #4
        b 7b

/* panos/way_out.h describes these two. A place has the registers that a C procedure must keep, and
   the stack. */
        .text
        .globl way_out_set
way_out_set:
        mov x2, sp
        stp x19, x20, [x0]
        stp x21, x22, [x0, #16]
        stp x23, x24, [x0, #32]
        stp x25, x26, [x0, #48]
        stp x27, x28, [x0, #64]
        stp x29, x30, [x0, #80]
        str x2, [x0, #96]
        mov w0, #0
        ret
        .globl way_out_take
way_out_take:
        ldp x19, x20, [x0]
        ldp x21, x22, [x0, #16]
        ldp x23, x24, [x0, #32]
        ldp x25, x26, [x0, #48]
        ldp x27, x28, [x0, #64]
        ldp x29, x30, [x0, #80]
        ldr x2, [x0, #96]
        mov sp, x2
        mov w0, #1
        ret

        .bss
        .balign 16
        .space 262144
stack_top:
