/* Entering and leaving native programs on x86. */
        .text

/* int32_t start_enter(entry, stack, count, list): calls entry(count, list) with another stack. */
        .globl start_enter
start_enter:
        pushl %ebp
        movl %esp, %ebp
        fninit
        movl 8(%ebp), %eax
        movl 12(%ebp), %edx
        pushl %ebx
        movl 16(%ebp), %ecx
        movl 20(%ebp), %ebx
        movl %ebp, -4(%edx)
        movl %ebx, -8(%edx)
        movl %ecx, -12(%edx)
        leal -12(%edx), %esp
        call *%eax
        movl 8(%esp), %ebp
        movl -4(%ebp), %ebx
        leave
        ret

/* setjmp(place) and longjmp(place, result), as C programs call them. A place has room for 4 words.
   The compiler keeps no variables in registers in a procedure that calls setjmp, so three are
   enough. */
        .globl start_set_jump
start_set_jump:
        movl 4(%esp), %edx
        movl (%esp), %ecx
        movl %esp, (%edx)
        movl %ebp, 4(%edx)
        movl %ecx, 8(%edx)
        xorl %eax, %eax
        ret

        .globl start_take_jump
start_take_jump:
        movl 4(%esp), %edx
        movl 8(%esp), %eax
        testl %eax, %eax
        jnz 1f
        incl %eax
1:      movl (%edx), %esp
        movl 4(%edx), %ebp
        movl 8(%edx), %ecx
        movl %ecx, (%esp)
        ret
