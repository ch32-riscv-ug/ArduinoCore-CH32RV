/* The loader: its start in flash at whatever address it is put (position independent), its body copied to RAM.
 * LDRAM: the start of RAM; 16 KiB of it is used, the stack at its top (start.S, LD_SP). */
ENTRY(_start)
MEMORY { FLASH (rx) : ORIGIN = 0, LENGTH = LDSIZE  RAM (rwx) : ORIGIN = LDRAM, LENGTH = 0x4000 }
SECTIONS {
  .start : { KEEP(*(.start)) . = ALIGN(4); } >FLASH
  .text : { _ld_vma = .; *(.text*) *(.rodata*) *(.data*) *(.sdata*) . = ALIGN(4); _ld_vma_end = .; } >RAM AT>FLASH
  _ld_lma = LOADADDR(.text);
  .bss (NOLOAD) : { *(.bss*) *(.sbss*) *(.noinit*) } >RAM
  ASSERT(. <= ORIGIN(RAM) + 0x3000, "the loader's data leaves under 4 KiB of stack")
  /DISCARD/ : { *(.comment) *(.riscv.attributes) *(.eh_frame*) }
}
