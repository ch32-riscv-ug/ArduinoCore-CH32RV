/* The loader: its start in flash at whatever address it is put (position independent), its body copied to RAM.
 * LDRAM: the start of RAM; LDSPAN bytes of it are used, the stack at their top (start.S, LD_SP): what the
 * kind's erase unit needs, so that the smallest part of the kind has it. */
ENTRY(_start)
MEMORY { FLASH (rx) : ORIGIN = 0, LENGTH = LDSIZE  RAM (rwx) : ORIGIN = LDRAM, LENGTH = LDSPAN }
SECTIONS {
  .start : { KEEP(*(.start)) . = ALIGN(4); } >FLASH
  .text : { _ld_vma = .; *(.text*) *(.rodata*) *(.data*) *(.sdata*) . = ALIGN(4); _ld_vma_end = .; } >RAM AT>FLASH
  _ld_lma = LOADADDR(.text);
  .bss (NOLOAD) : { *(.bss*) *(.sbss*) *(.noinit*) } >RAM
  ASSERT(. <= ORIGIN(RAM) + LDSPAN - 0x800, "the loader's data leaves under 2 KiB of stack")
  /DISCARD/ : { *(.comment) *(.riscv.attributes) *(.eh_frame*) }
}
