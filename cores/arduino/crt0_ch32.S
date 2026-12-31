/*
 * crt0_ch32.S - unified startup for CH32
 * Parameters via -D:
 *   CH32RV_VECTORS        include file (unquoted) with CH32RV_IRQ/CH32RV_RSV/CH32RV_ID/CH32RV_JMP lines
 *   CH32RV_MSTATUS_INIT   e.g. 0x1880 (V2), 0x88 (V3/V4), 0x6088 (+FPU), 0x688 (+RVV)
 *   CH32RV_INTSYSCR_INIT  optional, value for csr 0x804 (absent on V103)
 *   CH32RV_MTVEC_MODE     optional, mtvec mode bits (default 3 = address table,
 *                       1 = jump-instruction table as used by CH32V103)
 *   CH32RV_CORECFGR       optional, value for csr 0xbc0
 *   CH32RV_CSR_BC1        optional, value for csr 0xbc1
 *   CH32RV_CSR805_CLR     optional, bitmask cleared in csr 0x805 (csrc)
 *   CH32RV_LOADCODE       optional, run everything from RAM: the reset jump
 *                       and the copy stay in flash (.reset), the vector
 *                       table and the rest are one image copied at reset
 *                       (sections_loadcode.ld; CH32H417)
 *   CH32RV_NO_INIT_ARRAY  optional, skip calling C++ global constructors
 *   CH32RV_RUN_V5F        optional (CH32H41x with CH32RV_LOADCODE): the sketch
 *                       runs on the V5F core. The V3F, which starts at reset,
 *                       only wakes the V5F at handle_reset and sleeps; the V5F
 *                       does everything below with its own CSR values.
 *   CH32RV_V5F_CORECFGR   optional, the V5F's csr 0xbc0 in place of its own
 */

#ifndef CH32RV_VECTORS
#error "CH32RV_VECTORS is required"
#endif
#define CH32RV_STR(s) #s
#define CH32RV_VECTORS_FILE(s) CH32RV_STR(internal/s)
#ifndef CH32RV_MSTATUS_INIT
#error "CH32RV_MSTATUS_INIT is required"
#endif
/* CH32RV_INTSYSCR_INIT is optional: CH32V103's startup does not touch csr 0x804.
 * CH32RV_MTVEC_MODE picks how the core reads the table - 3 = the entries are
 * addresses (most families), 1 = the entries are jump instructions (V103). */
#ifndef CH32RV_MTVEC_MODE
#define CH32RV_MTVEC_MODE 3
#endif
#ifdef CH32RV_RUN_V5F
/* The V5F's own values (EVT startup_ch32h417_v5f.S): prefetch, nesting
 * depth, nesting and the hardware stack. */
#undef CH32RV_CORECFGR
#ifdef CH32RV_V5F_CORECFGR
/* The V5F Branch Erratum menu's entry that turns next-line prediction off. */
#define CH32RV_CORECFGR CH32RV_V5F_CORECFGR
#else
#define CH32RV_CORECFGR 0x1237B3E0
#endif
#undef CH32RV_CSR_BC1
#define CH32RV_CSR_BC1 0x07
#undef CH32RV_INTSYSCR_INIT
#define CH32RV_INTSYSCR_INIT 0x0F
#endif
/* Where the flash holding the LOADCODE image sits besides its 0x0 alias. */
#ifndef CH32RV_LOADCODE_FLASH
#define CH32RV_LOADCODE_FLASH 0x08000000
#endif

/* ---- vector table (pass 1: table words) ---- */
    .macro CH32RV_IRQ name
    .word   \name
    .endm
/* The second reserved vector (4, at 0x10) holds the image's length: Update refuses an image that is shorter
 * than it says. */
    .set    ch32rv_rsv_i, 0
    .macro CH32RV_RSV
    .set    ch32rv_rsv_i, ch32rv_rsv_i + 1
#ifndef CH32RV_LOADCODE
    .if     ch32rv_rsv_i == 2
    .word   _ch32rv_size_program
    .else
    .word   0
    .endif
#else
    .word   0
#endif
    .endm
/* The image's name: the part number without its "CH32", eight characters at
 * offset 0x18 of the image ("V307VCT6"; "V307" and four zero bytes where no
 * part is chosen). It is in the .bin and .hex, so that an uploader handed one
 * of those can tell an image for another chip before it writes, as it does
 * from the ELF's .ch32rv.info. It costs nothing where the two reserved vectors
 * 6 and 7 are at 0x18 (every series but CH32H41x, whose image starts with code:
 * see _start below). Nothing on the chip reads it. */
    .macro ch32rv_chars text, from, to
    .set    ch32rv_chars_i, 0
    .irpc   c, \text
    .if     ch32rv_chars_i >= \from && ch32rv_chars_i < \to
    .ascii  "\c"
    .endif
    .set    ch32rv_chars_i, ch32rv_chars_i + 1
    .endr
    .endm
    .macro ch32rv_image_name half
    .if     \half == 0
    ch32rv_chars CH32RV_SERIES_ID, 4, 8
    .else
#ifdef CH32RV_PART_ANY
    .word   0
#else
    ch32rv_chars CH32RV_PART_ID, 8, 12
#endif
    .endif
    .endm
    .macro CH32RV_ID half
#ifdef CH32RV_LOADCODE
    .word   0                           /* the table is in RAM: the name is at _start */
#else
    ch32rv_image_name \half
#endif
    .endm
    .macro CH32RV_JMP name
    j       \name
    .endm
    .macro CH32RV_EXTI name
    .word   \name
    .endm
    .macro CH32RV_EXTI_JMP name
    j       \name
    .endm

/* The reset jump IS entry 0 of the vector table, so the table starts at the
 * reset address and mtvec's base is 0.
 *
 * This matters: on QingKe V2 (CH32V003/V00x) the mtvec BASEADDR field drops the
 * low address bits, so a table placed anywhere else silently vectors to 0 and
 * the part resets on its first interrupt. Measured on CH32V003: writing
 * _vector_base|3 with the table at 0x40 reads mtvec back as 0x00000003.
 * Base 0 is aligned for every core generation, so all families use one layout.
 * tests/startup/compare.py checks the base stays 0. */
#ifdef CH32RV_LOADCODE
/* The table lives in RAM (sections_loadcode.ld); the reset address holds a
 * jump of its own, and entry 0 of the table is never taken. */
    .section  .reset, "ax", @progbits
    .globl    _start
_start:
/* The image's name at offset 0x18, where the other series have it: a jump
 * over it first, the bytes between left zero. */
    .option push
    .option norvc
    j       8f
    .option pop
    .space  12
    .word   _ch32rv_size_program        /* the image's length, at 0x10 as on the other series */
    .space  4
    ch32rv_image_name 0
    ch32rv_image_name 1
8:
#ifdef CH32RV_RUN_V5F
.option push
.option norelax                         /* no gp-relative addresses: gp is not set here */
/* The V3F starts here at reset. It wakes the V5F at handle_reset (WAKEIP1
 * takes a 1 KB aligned address, PFIC_SCTLR.SETEVENT starts it, as the EVT's
 * NVIC_WakeUp_V5F) and sleeps with interrupts off. Base instructions only:
 * the rest of the image may use the V5F's. */
    csrci   mstatus, 8
    lui     t3, %hi(ch32rv_v3f_mailbox)
    addi    t3, t3, %lo(ch32rv_v3f_mailbox)
    sw      zero, 0(t3)
    lui     t0, %hi(handle_reset + CH32RV_LOADCODE_FLASH)
    addi    t0, t0, %lo(handle_reset + CH32RV_LOADCODE_FLASH)
    li      t1, 0xE000E724
    sw      t0, 0(t1)
    li      t1, 0xE000ED10
    lw      t2, 0(t1)
    ori     t2, t2, 0x20
    sw      t2, 0(t1)
/* Then wait for work: ch32rv_v3f_mailbox = {function, argument, stack top,
 * running} (ch32rv_v3f.c).
 * The V5F writes the stack and the argument, then the function, then sets
 * an event. The V3F takes it, clears the word and calls the function with
 * its own CSR values; when the function returns it waits again. */
/* wfi as wait-for-event (PFIC_SCTLR.WFITOWFE): the V5F's SETEVENT wakes it.
 * A plain wfi never woke (its interrupts are off), and polling the mailbox
 * without a pause stalls the V5F on the shared SRAM. SLEEPDEEP too: the
 * chip stops only when both cores are in stop, so a V5F's lightSleep()
 * (ch32rv_power.c) stops it while the V3F waits here, as the EVT's V3F
 * waits in PWR_EnterSTOPMode(WFE). While the V5F runs, the V3F's stop is
 * only a wait like before. PFIC_SCTLR is the two cores' one register (the
 * V5F reads these bits set too), so the V5F's own wfi stops the chip unless
 * it clears SLEEPDEEP first, and puts it back after (ch32rv_power.c,
 * CH32RV.idle()). */
    li      t1, 0xE000ED10
    lw      t2, 0(t1)
    ori     t2, t2, 0x0C
    sw      t2, 0(t1)
1:
    wfi
    lw      t0, 0(t3)
    beqz    t0, 1b
    lw      a0, 4(t3)
    lw      sp, 8(t3)
    li      t1, 1
    sw      t1, 12(t3)                 /* running: ch32rv_v3f_running() */
    sw      zero, 0(t3)
.option push
.option norelax
    lui     gp, %hi(__global_pointer$)
    addi    gp, gp, %lo(__global_pointer$)
.option pop
    li      t1, 0x123703E1
    csrw    0xbc0, t1
    li      t1, 0x01
    csrw    0xbc1, t1
    li      t1, 0x07
    csrw    0x804, t1
    lui     t1, %hi(_vector_base)
    addi    t1, t1, %lo(_vector_base)
    ori     t1, t1, CH32RV_MTVEC_MODE
    csrw    mtvec, t1
/* FPU on, interrupts on (MIE, and MPIE for the handlers' mret): what the
 * function enables in the PFIC - private interrupts in the V3F's own, shared
 * ones moved to the V3F by enabling them there (PFIC_IALLOCR, RM 4.7.5.45) -
 * is taken here. Nothing is enabled for the V3F before it does. */
    li      t1, 0x6088
    csrw    mstatus, t1
    jalr    t0
    csrci   mstatus, 8
    lui     t3, %hi(ch32rv_v3f_mailbox)
    addi    t3, t3, %lo(ch32rv_v3f_mailbox)
    sw      zero, 12(t3)               /* returned: waiting again */
    j       1b
.option pop

    .section  .bss.ch32rv_v3f_mailbox, "aw", @nobits
    .globl    ch32rv_v3f_mailbox
    .align    2
ch32rv_v3f_mailbox:
    .space    16                       /* function, argument, stack top, running */
    .section  .reset, "ax", @progbits
#else
/* CPU Core = V3F: the sketch is the V3F's alone and the V5F stays asleep. A
 * V5F that is woken anyway (a debugger's resume of both harts does) starts
 * here too, and would run the sketch beside the V3F on the same stack: it
 * reads PFIC_SCTLR bit 16 as 1 (the V3F 0) and waits here, interrupts off. */
    li      t0, 0xE000ED10
    lw      t0, 0(t0)
    srli    t0, t0, 16
    andi    t0, t0, 1
    beqz    t0, handle_reset
    csrci   mstatus, 8
1:
    wfi
    j       1b
#endif

    .section  .vector, "ax", @progbits
    .globl    _vector_base
    .align    2
_vector_base:
    .option push
    .option norvc
    .word   0
#else
    .section  .vector, "ax", @progbits
    .globl    _start
    .globl    _vector_base
    .align    2
_start:
_vector_base:
    .option push
    .option norvc
    j       handle_reset
#endif
#include CH32RV_VECTORS_FILE(CH32RV_VECTORS)
    .option pop                          /* back to -march: no compressed code where it has no C */

    .purgem CH32RV_IRQ
    .purgem CH32RV_RSV
    .purgem CH32RV_ID
    .purgem CH32RV_JMP
    .purgem CH32RV_EXTI
    .purgem CH32RV_EXTI_JMP

/* What the image is built for, in the ELF only: a section that is not loaded,
   so it takes no flash and is not in the .bin. Lines of "name=value", each
   ending in a newline, in no promised order; a name is lower case letters,
   digits, '_' and '.', comes once, and a reader skips the names it does not
   know. Numbers are decimal. A line is left out where the board has no such
   setting. An uploader reads it before it writes.
     chip         <series>/<part>, the part "ANY" where none is chosen
     core         this core's version
     board        the board's id in boards.txt
     fqbn         the board and the menu entries the build named
     f_cpu        F_CPU
     flash, ram   the sizes the image is linked for; flash_far: the code flash
                  past the zero-wait part
     run          v5f where the sketch runs on CH32H41x's V5F
     hse          the crystal's frequency, where the clock source is the crystal
     vio18        CH32H41x's VIO18 in mV, where the build sets it
     user.*       <value>/<mask> the image writes to the USER option byte at
                  boot when the chip's differs: ramsplit, resetpin, iwdg */
#define CH32RV_INFO(name, ...) .ascii name "=" CH32RV_STRV(__VA_ARGS__) "\n"
#define CH32RV_STRV(...) CH32RV_STRV1(__VA_ARGS__)
#define CH32RV_STRV1(...) #__VA_ARGS__
    .altmacro       /* %(x) below: the value in decimal, without C's u and L */
    .macro ch32rv_info_n name, v
    .ascii "\name=\v\n"
    .endm
    .macro ch32rv_info_nn name, v, m
    .ascii "\name=\v/\m\n"
    .endm
    .pushsection .ch32rv.info, "", @progbits
    CH32RV_INFO("chip", CH32RV_SERIES_ID/CH32RV_PART_ID)
    CH32RV_INFO("core", CH32RV_VERSION_MAJOR.CH32RV_VERSION_MINOR.CH32RV_VERSION_PATCH)
    CH32RV_INFO("board", CH32RV_BOARD_ID)
    CH32RV_INFO("fqbn", CH32RV_FQBN)
    ch32rv_info_n f_cpu, %(F_CPU)
    ch32rv_info_n flash, %(CH32RV_FLASH_SIZE)
    ch32rv_info_n flash_far, %(CH32RV_FLASH_FAR_SIZE)
    ch32rv_info_n ram, %(CH32RV_RAM_SIZE)
#ifdef CH32RV_RUN_V5F
    CH32RV_INFO("run", v5f)
#endif
#ifdef CH32RV_CLOCK_HSE_HZ
    ch32rv_info_n hse, %(CH32RV_CLOCK_HSE_HZ)
#endif
#ifdef CH32RV_VIO18_MV
    ch32rv_info_n vio18, %(CH32RV_VIO18_MV)
#endif
#ifdef CH32RV_RAMSPLIT_USER
    ch32rv_info_nn user.ramsplit, %(CH32RV_RAMSPLIT_USER), %(CH32RV_RAMSPLIT_MASK)
#endif
#ifdef CH32RV_RSTPIN_USER
    ch32rv_info_nn user.resetpin, %(CH32RV_RSTPIN_USER), %(CH32RV_RSTPIN_MASK)
#endif
#ifdef CH32RV_IWDG_USER
    ch32rv_info_nn user.iwdg, %(CH32RV_IWDG_USER), %(CH32RV_IWDG_MASK)
#endif
    .popsection
    .noaltmacro

/* ---- default handler and weak aliases (pass 2) ---- */
    .section  .text.vector_handler, "ax", @progbits
    .weak   Default_Handler
/* Every vector no handler is linked for. It goes on to ch32rv_irq_unhandled: the loop below, or - when a sketch or
   library attaches a handler at run time (ch32rv_irq_attach(), ch32rv_irq_attach.c) - the dispatch that reads
   mcause and calls it. A jump, not an alias, so the strong definition replaces the weak one at link time. */
Default_Handler:
    j ch32rv_irq_unhandled
    .weak   ch32rv_irq_unhandled
ch32rv_irq_unhandled:
1:
    j 1b

    .macro CH32RV_IRQ name
    .weak   \name
    .set    \name, Default_Handler
    .endm
    .macro CH32RV_RSV
    .endm
    .macro CH32RV_ID half
    .endm
    .macro CH32RV_JMP name
    .weak   \name
    .set    \name, Default_Handler
    .endm
/* An EXTI vector attachInterrupt() serves: a weak jump to <name>_dispatch, which wiring_interrupts.c defines
   strongly when it is linked (else Default_Handler). Two weak definitions of the vector itself - an alias here
   and the dispatch there - left the choice to the link order: selfapi's EXTI7_0 on CH32X035 stayed
   Default_Handler and its first edge hung in ch32rv_irq_unhandled. A library's strong handler (SerialSoftUSB's
   EXTI7_0_IRQHandler) still replaces the jump, with no extra step. */
    .macro CH32RV_EXTI name
    .weak   \name\()_dispatch
    .set    \name\()_dispatch, Default_Handler
    .weak   \name
    .type   \name, %function
\name:
    j       \name\()_dispatch
    .endm
    .macro CH32RV_EXTI_JMP name
    CH32RV_EXTI \name
    .endm
#include CH32RV_VECTORS_FILE(CH32RV_VECTORS)

/* ---- reset ---- */
#ifdef CH32RV_LOADCODE
    .section  .reset, "ax", @progbits
#else
    .section  .text.handle_reset, "ax", @progbits
#endif
    .weak     handle_reset
#ifdef CH32RV_RUN_V5F
    .balign   1024                      /* WAKEIP1 keeps address bits 31:10 */
#else
    .align    1
#endif
handle_reset:
#ifdef CH32RV_LOADCODE
/* Absolute addresses only, from here to the jump into RAM: this runs from
 * flash at 0x0 after a reset, but at the flash's own address (0x08000000)
 * when the BOOT-area bootloader starts the application, and a PC-relative
 * `la` would then be off by that much (measured on CH32H417: mtvec read
 * 0x28100003). The image is read through 0x08000000 too, because with the BOOT
 * area mapped 0x0 shows the system flash. */
.option push
.option norelax
    lui gp, %hi(__global_pointer$)
    addi gp, gp, %lo(__global_pointer$)
.option pop
    lui sp, %hi(_eusrstack)
    addi sp, sp, %lo(_eusrstack)

/* Copy the image (vectors, code, constants, data) from flash to RAM. Runs
 * from flash, at the reset clock; everything after it is in RAM. */
    lui a0, %hi(_image_lma + CH32RV_LOADCODE_FLASH)
    addi a0, a0, %lo(_image_lma + CH32RV_LOADCODE_FLASH)
    lui a1, %hi(_image_vma)
    addi a1, a1, %lo(_image_vma)
    lui a2, %hi(_edata)
    addi a2, a2, %lo(_edata)
    bgeu a1, a2, 2f
1:
    lw t0, (a0)
    sw t0, (a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 1b
2:
#ifdef CH32RV_RUN_V5F
/* Code linked into the V5F's ITCM (.itcm; empty unless the layout has one). */
    lui a0, %hi(_itcm_lma + CH32RV_LOADCODE_FLASH)
    addi a0, a0, %lo(_itcm_lma + CH32RV_LOADCODE_FLASH)
    lui a1, %hi(_itcm_vma)
    addi a1, a1, %lo(_itcm_vma)
    lui a2, %hi(_itcm_end)
    addi a2, a2, %lo(_itcm_end)
    bgeu a1, a2, 2f
1:
    lw t0, (a0)
    sw t0, (a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 1b
2:
/* The initialised data, linked into the V5F's DTCM (.dtcm_data). */
    lui a0, %hi(_dtcm_data_lma + CH32RV_LOADCODE_FLASH)
    addi a0, a0, %lo(_dtcm_data_lma + CH32RV_LOADCODE_FLASH)
    lui a1, %hi(_dtcm_data_vma)
    addi a1, a1, %lo(_dtcm_data_vma)
    lui a2, %hi(_dtcm_data_end)
    addi a2, a2, %lo(_dtcm_data_end)
    bgeu a1, a2, 2f
1:
    lw t0, (a0)
    sw t0, (a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 1b
2:
#endif
/* Continue in RAM, where PC-relative addressing holds again. */
    lui t0, %hi(ch32rv_loadcode_ram)
    addi t0, t0, %lo(ch32rv_loadcode_ram)
    jr t0

    .section  .text.ch32rv_loadcode_ram, "ax", @progbits
    .align    1
ch32rv_loadcode_ram:
#ifdef CH32RV_IWDG_USER
/* The Watchdog Auto Start menu (ch32rv_option_user.c), from RAM: the stack is set. */
    call ch32rv_iwdg_check
#endif
#else
.option push
.option norelax
    la gp, __global_pointer$
.option pop
#ifdef CH32RV_RAMSPLIT_USER
/* The Flash / RAM split menu (ch32rv_option_user.c): set the chip to the split
 * this image is linked for before the stack goes to the top of RAM, which
 * another split may not have. A stack in the first 2 KB, there in every split. */
    li sp, 0x20000800
    call ch32rv_ramsplit_check
#endif
    la sp, _eusrstack
#ifdef CH32RV_RSTPIN_USER
/* The Reset Pin menu (ch32rv_option_user.c): the reset input or a GPIO. */
    call ch32rv_rstpin_check
#endif
#ifdef CH32RV_IWDG_USER
/* The Watchdog Auto Start menu (ch32rv_option_user.c): started by software or at power-on. */
    call ch32rv_iwdg_check
#endif

/* Load .highcode (CH32RV_RAMFUNC) and .data from flash to RAM in one loop:
 * they follow each other alike in both (sections.ld asserts it). */
    la a0, _highcode_lma
    la a1, _highcode_vma_start
    la a2, _edata
    bgeu a1, a2, 2f
1:
    lw t0, (a0)
    sw t0, (a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 1b
2:
#endif
/* Clear bss section */
    la a0, _sbss
    la a1, _ebss
    bgeu a0, a1, 2f
1:
    sw zero, (a0)
    addi a0, a0, 4
    bltu a0, a1, 1b
2:
#ifdef CH32RV_RUN_V5F
/* And the CH32RV_DMA_MEM buffers, in the shared SRAM (v5f/sections_loadcode.ld). */
    la a0, _dma_sbss
    la a1, _dma_ebss
    bgeu a0, a1, 2f
1:
    sw zero, (a0)
    addi a0, a0, 4
    bltu a0, a1, 1b
2:
#endif

#ifdef CH32RV_CSR805_CLR
    li t0, CH32RV_CSR805_CLR
    csrc 0x805, t0
#endif
#ifdef CH32RV_CORECFGR
    li t0, CH32RV_CORECFGR
    csrw 0xbc0, t0
#endif
#ifdef CH32RV_CSR_BC1
    li t0, CH32RV_CSR_BC1
    csrw 0xbc1, t0
#endif
#ifdef CH32RV_INTSYSCR_INIT
    li t0, CH32RV_INTSYSCR_INIT
    csrw 0x804, t0
#endif
#ifdef CH32RV_RUN_V5F
/* The V5F's instruction cache: off at reset (CACHE_STRTG_CTLR bit 1), and
 * the image runs from the shared SRAM, which its default policy caches.
 * Flush it (OPCACHE_CTLR), then turn it on. */
    li t0, 0x4
    csrw 0xbd0, t0
    li t0, 0x2
    csrc 0xbc2, t0
#endif
/* Vector table base plus the mode bits; the base has to be 0, see above.
   Before mstatus: several families' value sets MIE (V103 0x1888, X035 0x88,
   V307 0x6088, as their EVTs do), and an interrupt still pending from the
   image before - a reset that left the PFIC and the peripherals as they were
   (a debugger's ndmreset) - would otherwise be taken through whatever mtvec
   held. */
    la t0, _vector_base
    ori t0, t0, CH32RV_MTVEC_MODE
    csrw mtvec, t0

    li t0, CH32RV_MSTATUS_INIT
    csrw mstatus, t0

/* CH32RV_BOOT_HOLD_MS (build.extra_flags, off unless set): stay on the reset
   clock, debug pins untouched, for that long before anything else runs, so a
   debugger's connect-under-reset can halt an image that would otherwise take
   the clock or the pins away first (wiring_time.c). */
#if defined(CH32RV_BOOT_HOLD_MS) && CH32RV_BOOT_HOLD_MS > 0
#ifdef CH32RV_LOADCODE
    la t0, ch32rv_boot_hold
    jalr t0
#else
    jal ch32rv_boot_hold
#endif
#endif

#ifdef CH32RV_LOADCODE
    la t0, SystemInit                /* in RAM, out of jal's reach */
    jalr t0
#else
    jal SystemInit
#endif

#ifndef CH32RV_NO_INIT_ARRAY
/* Call C++ global constructors (.init_array). Not done by the EVT startups;
   this is an own-crt feature (linker script must provide the symbols). */
    la s0, __init_array_start
    la s1, __init_array_end
1:
    bgeu s0, s1, 2f
    lw t0, 0(s0)
    jalr t0
    addi s0, s0, 4
    j 1b
2:
#endif

#if CH32RV_STACK_CHECK
/* The Stack Check menu's PMP guard, while still in machine mode (ch32rv_stack.c). */
#ifdef CH32RV_LOADCODE
    la t0, ch32rv_stack_guard
    jalr t0
#else
    jal ch32rv_stack_guard
#endif
#endif

    la t0, main
    csrw mepc, t0
    mret
