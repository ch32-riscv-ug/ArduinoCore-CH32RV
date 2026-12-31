/* Core-owned section layout for the families that run from RAM
 * (CH32RV_LOADCODE: CH32H417). The variant's MEMORY block names FLASH, where
 * the image is stored, and RAM, where all of it runs.
 *
 * Only the reset jump and the copy loop (crt0_ch32.S, section .reset) run
 * from flash. Everything else - the vector table, code, read-only data, the
 * constructor tables and the initialised data - is one image linked at the
 * start of RAM and stored right after .reset in flash; crt0 copies it in one
 * loop, then clears .bss. The vector table is the first thing in RAM, so
 * mtvec's base is ORIGIN(RAM) (QingKe V3F keeps the full address; the
 * base-0 rule in sections.ld is for QingKe V2).
 */

/* __stack_size: platform.txt's --defsym, from the Stack Size menu (boards.txt). */
PROVIDE( _stack_size = __stack_size );

PROVIDE( _ch32rv_flash_origin = ORIGIN(FLASH) );
PROVIDE( _ch32rv_flash_length = LENGTH(FLASH) );
PROVIDE( _ch32rv_flash_far_origin = ORIGIN(FLASH_FAR) );
PROVIDE( _ch32rv_flash_far_length = LENGTH(FLASH_FAR) );
/* The RAM linked for (internal/ch32rv_ram.h). */
PROVIDE( _ch32rv_ram_end = ORIGIN(RAM) + LENGTH(RAM) );
PROVIDE( _ch32rv_ram_length = LENGTH(RAM) );
/* What the build reports as the sketch's size (platform.txt): the bytes it takes in flash and the room it has
 * there, which is the RAM it runs from when that is the smaller; the RAM its code and variables take, and all of it. */
_ch32rv_size_program = _ch32rv_image_end - ORIGIN(FLASH);
_ch32rv_size_program_max = MIN(LENGTH(FLASH) - SIZEOF(.ch32rv_store), LENGTH(RAM));
_ch32rv_size_data = _ebss - ORIGIN(RAM);
_ch32rv_size_data_max = LENGTH(RAM);

SECTIONS
{
    /* The reset address: _start (j handle_reset) and the copy. */
    .reset :
    {
        KEEP(*(.reset))
        /* Up to where the next section loads from (16-byte boundaries): no bytes between that belong to no
         * section, as in sections.ld. */
        . = ALIGN(16);
    } >FLASH

    .image :
    {
        PROVIDE(_image_vma = .);
        KEEP(*(.vector))
        . = ALIGN(4);
        KEEP(*(SORT_NONE(.init)))
        *(.text*)
        *(.rodata*)
        *(.gnu.linkonce.t.*)
        *(.highcode)
        *(.highcode.*)
        . = ALIGN(4);
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
        KEEP(*(.init_array .ctors))
        PROVIDE_HIDDEN(__init_array_end = .);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(.fini_array* .dtors*))
        PROVIDE_HIDDEN(__fini_array_end = .);
        . = ALIGN(4);
        PROVIDE(_data_vma = .);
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
    PROVIDE(_image_lma = LOADADDR(.image));
    /* No ITCM in this layout: crt0's ITCM copy (CH32RV_RUN_V5F) finds it empty. */
    PROVIDE(_itcm_lma = 0);
    PROVIDE(_itcm_vma = 0);
    PROVIDE(_itcm_end = 0);
    PROVIDE( _ch32rv_image_end = LOADADDR(.image) + SIZEOF(.image) );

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

    PROVIDE( _end = _ebss );
    PROVIDE( end = . );

    /* NOLOAD: GNU ld makes a section of only symbols and a moved `.` NOBITS on
     * its own, lld makes it PROGBITS - a RAM-sized gap in the .bin. */
    .stack ORIGIN(RAM) + LENGTH(RAM) - __stack_size (NOLOAD) :
    {
        PROVIDE( _heap_end = . );
        . = ALIGN(4);
        PROVIDE( _susrstack = . );
        . = . + __stack_size;
        PROVIDE( _eusrstack = . );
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

ASSERT(_ch32rv_image_end <= _ch32rv_store_start,
       "the sketch and its CH32RV_FLASH_STORE do not fit in this part's flash: choose a part with more flash, or keep less")
ASSERT(_start == ORIGIN(FLASH), "_start must be at the reset address")
ASSERT(_image_vma == ORIGIN(RAM), "the vector table must start the RAM image")
