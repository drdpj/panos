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
