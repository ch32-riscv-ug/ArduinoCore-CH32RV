/* Remote Update (the Tools menu): the update loader, carried by the sketch's own image in front of the sketch
 * (the linker script's LOADER). The image is bootloaders/update-loader's, as built there; this link fills in
 * 0x18, the image's name as crt0_ch32.S writes the sketch's, and 0x20, the layout the loader and every sketch
 * behind it go by (internal/ch32rv_update_layout.h). */
#ifdef CH32RV_UPDATE_LOADER
#define LD_STR_(x) #x
#define LD_STR(x) LD_STR_(x)
    .macro ld_chars text, from, to
    .set    ld_chars_i, 0
    .irpc   c, \text
    .if     ld_chars_i >= \from && ld_chars_i < \to
    .ascii  "\c"
    .endif
    .set    ld_chars_i, ld_chars_i + 1
    .endr
    .endm

    .section .loader, "ax", @progbits
    .globl  ch32rv_update_loader_image
ch32rv_update_loader_image:
    .incbin LD_STR(CH32RV_UPDATE_LOADER_IMAGE), 0, 0x18
    ld_chars CH32RV_SERIES_ID, 4, 8
#ifndef CH32RV_PART_ANY
    ld_chars CH32RV_PART_ID, 8, 12
#endif
    .org    ch32rv_update_loader_image + 0x20
    .word   _ch32rv_ld_app, _ch32rv_ld_apprec, _ch32rv_ld_bdesc, _ch32rv_ld_journal
    .word   _ch32rv_ld_stage, _ch32rv_ld_backup, _ch32rv_ld_area, _ch32rv_ld_base
    .incbin LD_STR(CH32RV_UPDATE_LOADER_IMAGE), 0x40
#endif
