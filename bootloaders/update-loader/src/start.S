/* The reset address. The loader's body runs from RAM: CH32H41x cannot execute from the flash while it programs it. */
    .section .start, "ax", @progbits
    .globl _start
_start:
    .option push
    .option norvc
    j 1f
    .option pop
    .org 0x40          /* 0x18: the image's name, 0x20: the layout; both from the sketch's link */
1:  auipc a3, 0                 /* where this loader is: the reset address, or behind another bootloader */
    addi a3, a3, -0x40
    li sp, LD_SP
    lui a0, %hi(_ld_lma)
    addi a0, a0, %lo(_ld_lma)
    add a0, a0, a3
    lui a1, %hi(_ld_vma)
    addi a1, a1, %lo(_ld_vma)
    lui a2, %hi(_ld_vma_end)
    addi a2, a2, %lo(_ld_vma_end)
2:  lw t0, 0(a0)
    sw t0, 0(a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 2b
    li t0, 0x00FFFFFF           /* the table, read at the flash's own address */
    and a0, a3, t0
    li t0, 0x08000020
    add a0, a0, t0
    lui t0, %hi(loader)
    jr %lo(loader)(t0)
