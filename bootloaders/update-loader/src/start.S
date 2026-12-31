#define CH32RV_LD_MAGIC 0x324A4843   /* internal/ch32rv_update_layout.h, which is C */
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
    li t0, 0x00FFFFFF           /* the table, read at the flash's own address */
    and a0, a3, t0
    li t2, 0x08000000
    add a0, a0, t2
    addi a0, a0, 0x20
    /* No work asked for and no sketch on trial: on to the sketch without a write to the RAM, where the sketch's
     * CH32RV_NOINIT variables are (they survive a restart). loader() looks at the records in full. */
    li t1, CH32RV_LD_MAGIC
    lw a4, 12(a0)               /* CH32RV_LD_JOURNAL */
    add a4, a4, t2
    lw a4, 0(a4)
    beq a4, t1, 3f
    lw a4, 4(a0)                /* CH32RV_LD_APPREC */
    add a4, a4, t2
    lw a5, 0(a4)
    bne a5, t1, 4f
    lw a5, 8(a4)                /* its phase: 0 is CH32RV_LD_CONFIRMED */
    bnez a5, 3f
4:  lw a4, 0(a0)                /* CH32RV_LD_APP */
    jr a4
3:  li sp, LD_SP
    lui a4, %hi(_ld_lma)
    addi a4, a4, %lo(_ld_lma)
    add a4, a4, a3
    lui a1, %hi(_ld_vma)
    addi a1, a1, %lo(_ld_vma)
    lui a2, %hi(_ld_vma_end)
    addi a2, a2, %lo(_ld_vma_end)
2:  lw t0, 0(a4)
    sw t0, 0(a1)
    addi a4, a4, 4
    addi a1, a1, 4
    bltu a1, a2, 2b
    lui t0, %hi(loader)
    jr %lo(loader)(t0)
