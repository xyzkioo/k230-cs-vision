/* RT-Smart passes the argument block in a0 and the userspace stack in a3. */
.section .start.rect_boot,"ax",@progbits
.globl rt_entry
.type rt_entry,@function
rt_entry:
    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    andi sp, a3, -16
    ld a1, 0(a0)
    addi a2, a0, 8
    la a0, main
    la a3, _init
    la a4, _fini
    li a5, 0
    tail __libc_start_main
.size rt_entry, .-rt_entry
.section .note.GNU-stack,"",@progbits
