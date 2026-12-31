/* Core-owned section layout, shared by every variant (ADR-0003).
 * The MEMORY block (FLASH/RAM origin and length) is variant-owned and lives in
 * variants/<VARIANT>/<device>.ld, which INCLUDEs this file.
 */
/* Included from the per-SKU memory scripts (ch32v006_62k_8k.ld etc.). */

/* __stack_size: platform.txt's --defsym, from the Stack Size menu (boards.txt). */
PROVIDE( _stack_size = __stack_size );

/* For CH32RV.getSketchSize() / getFreeSketchSpace(): the flash this build is
 * linked into (the part the menu picked; the smallest of the series for ANY). */
PROVIDE( _ch32rv_flash_origin = ORIGIN(FLASH) );
PROVIDE( _ch32rv_flash_length = LENGTH(FLASH) );
PROVIDE( _ch32rv_flash_far_origin = ORIGIN(FLASH_FAR) );
PROVIDE( _ch32rv_flash_far_length = LENGTH(FLASH_FAR) );
/* The RAM linked for (internal/ch32rv_ram.h). */
PROVIDE( _ch32rv_ram_end = ORIGIN(RAM) + LENGTH(RAM) );
PROVIDE( _ch32rv_ram_length = LENGTH(RAM) );
/* What the build reports as the sketch's size (platform.txt): the bytes it takes in flash and the room it has
 * there; the RAM its code and variables take, and all of it. */
_ch32rv_size_program = _ch32rv_image_end - ORIGIN(FLASH);
_ch32rv_size_program_max = LENGTH(FLASH) - SIZEOF(.ch32rv_store);
_ch32rv_size_data = _ebss - ORIGIN(RAM);
_ch32rv_size_data_max = LENGTH(RAM);

SECTIONS
{
    /* Must be first: entry 0 is the reset jump, and mtvec's base has to be 0
     * because QingKe V2 drops the low bits of the address (see crt0_ch32.S). */
    .vector :
    {
        KEEP(*(.vector))
        /* Up to where .text loads from (16-byte boundaries), for the reason given at .fini_array. */
        . = ALIGN(16);
    } >FLASH

    .init :
    {
        . = ALIGN(4);
        KEEP(*(SORT_NONE(.init)))
        . = ALIGN(4);
    } >FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        *(.gnu.linkonce.t.*)
        . = ALIGN(4);
    } >FLASH

    .preinit_array :
    {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } >FLASH

    .init_array :
    {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
        KEEP(*(.init_array .ctors))
        PROVIDE_HIDDEN(__init_array_end = .);
    } >FLASH

    .fini_array :
    {
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(.fini_array* .dtors*))
        PROVIDE_HIDDEN(__fini_array_end = .);
        /* Up to where .highcode / .data load from (8-byte boundaries): no bytes
         * between that belong to no section. A probe leaves such bytes as they
         * were and a .bin has them as 0, so the flash and the file differed. */
        . = ALIGN(8);
    } >FLASH

    /* The PIOC's program SRAM where it is the bottom 4 KiB of RAM (V205):
     * CH32RVPioc's reservation (CH32RV_PIOC_SRAM_SECTION ".pioc_sram_low"),
     * so .data and the rest start above it. Only what something references
     * survives --gc-sections: 0 B unless a sketch uses the PIOC. */
    .pioc_sram_low ORIGIN(RAM) (NOLOAD) :
    {
        *(.pioc_sram_low)
    } >RAM

    /* Code the sketch asks to run from RAM (CH32RV_RAMFUNC, Arduino.h).
     * crt0_ch32.S copies it together with .data, so it must stay right before
     * .data in both RAM and flash (asserted below). Empty unless used.
     * Both start on 8 bytes in RAM and in flash: lld aligns an output
     * section's load address as well as its address, so a .data holding an
     * 8-byte object (a double, a uint64_t) moved 4 bytes in flash past the
     * address the copy started from, and every initialised variable came out
     * shifted (CH32V307, 2026-11-12: a delivery's function pointer read 0). */
    .highcode : ALIGN(8)
    {
        PROVIDE(_highcode_vma_start = .);
        *(.highcode)
        *(.highcode.*)
        . = ALIGN(8);
        PROVIDE(_highcode_vma_end = .);
    } >RAM AT>FLASH
    PROVIDE(_highcode_lma = LOADADDR(.highcode));

    .data : ALIGN(8)
    {
        *(.gnu.linkonce.r.*)
        *(.data*)
        *(.gnu.linkonce.d.*)
        . = ALIGN(8);
        PROVIDE( __global_pointer$ = . + 0x800 );
        *(.sdata*)
        *(.srodata*)
        . = ALIGN(4);
        PROVIDE( _edata = . );
    } >RAM AT>FLASH
    PROVIDE(_data_vma = ADDR(.data));
    PROVIDE(_data_lma = LOADADDR(.data));

    /* Kept through a reset that leaves RAM powered - a software or watchdog
     * reset, the restart deepSleep() ends with: startup neither copies nor
     * clears it. After a power-on it holds whatever the RAM held. */
    .noinit (NOLOAD) :
    {
        . = ALIGN(4);
        *(.noinit*)
        . = ALIGN(4);
    } >RAM

    .bss :
    {
        . = ALIGN(4);
        PROVIDE( _sbss = . );
        *(.sbss*)
        *(.bss*)
        *(.gnu.linkonce.b.*)
        *(COMMON)
        . = ALIGN(4);
        PROVIDE( _ebss = . );
    } >RAM

    /* Where the image ends in flash: ch32rv_flash.c refuses to erase or program below it. */
    PROVIDE( _ch32rv_image_end = LOADADDR(.data) + SIZEOF(.data) );

    PROVIDE( _end = _ebss );
    PROVIDE( end = . );

    /* NOLOAD: GNU ld makes a section of only symbols and a moved `.` NOBITS on
     * its own, lld makes it PROGBITS - a RAM-sized gap in the .bin. */
    .stack ORIGIN(RAM) + LENGTH(RAM) - SIZEOF(.pioc_sram_high) - __stack_size (NOLOAD) :
    {
        PROVIDE( _heap_end = . );
        . = ALIGN(4);
        PROVIDE( _susrstack = . );
        . = . + __stack_size;
        PROVIDE( _eusrstack = . );
    } >RAM

    /* The PIOC's program SRAM where it is the top 4 KiB of RAM (X035 / X033):
     * CH32RVPioc's reservation (".pioc_sram_high"), the stack below it. 0 B
     * unless used, as .pioc_sram_low. */
    .pioc_sram_high ORIGIN(RAM) + LENGTH(RAM) - SIZEOF(.pioc_sram_high) (NOLOAD) :
    {
        *(.pioc_sram_high)
    } >RAM

    /* Storage kept across resets (CH32RV_FLASH_STORE, ch32rv_flash.h), packed
     * against the end of FLASH. Only what something references survives
     * --gc-sections, so it is 0 B unless used; NOLOAD keeps it out of the
     * image. Overlapping code fails the link. */
    .ch32rv_store ORIGIN(FLASH) + LENGTH(FLASH) - SIZEOF(.ch32rv_store) (NOLOAD) :
    {
        PROVIDE( _ch32rv_store_start = . );
        *(SORT_BY_NAME(.ch32rv_store*))
        PROVIDE( _ch32rv_store_end = . );
    } >FLASH

    /* Storage in the code flash past the zero-wait part (CH32RV_FLASH_FAR_STORE,
     * ch32rv_flash.h): FLASH_FAR, LENGTH 0 where the part has none or it is
     * not described yet, so a sketch that uses it there fails the link. Read
     * slower than FLASH (about 6x on V203), never part of the image. */
    /* Constant data placed past the zero-wait part (CH32RV_FLASH_FAR_CONST):
     * part of the image, written by an upload that reaches FLASH_FAR (ch32rv
     * from 0.51); first in FLASH_FAR, the far store after it. */
    .ch32rv_far_const :
    {
        PROVIDE( _ch32rv_far_const_start = . );
        KEEP(*(.ch32rv_far_const*))
        PROVIDE( _ch32rv_far_const_end = . );
    } >FLASH_FAR

    .ch32rv_far_store (NOLOAD) :
    {
        PROVIDE( _ch32rv_far_store_start = . );
        *(SORT_BY_NAME(.ch32rv_far_store*))
        PROVIDE( _ch32rv_far_store_end = . );
    } >FLASH_FAR
}

ASSERT(_data_lma - _highcode_lma == _data_vma - _highcode_vma_start,
       "crt0 copies .highcode and .data in one loop: they must sit alike in flash and RAM")
ASSERT(_ch32rv_image_end <= _ch32rv_store_start,
       "the sketch and its CH32RV_FLASH_STORE do not fit in this part's flash: choose a part with more flash, or keep less")
ASSERT(_vector_base == ORIGIN(FLASH),
       "the interrupt vector table must start at the reset address")
