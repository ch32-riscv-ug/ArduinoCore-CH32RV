/* SerialSoftUSB's build-time settings, read by SerialSoftUSB.cpp and SerialSoftUSB_v003.S alike (the two must agree).
 * Change them in the sketch's build_opt.h (one -D a line): README's "RAM and speed" lists what each costs. The
 * defaults are the least RAM (with 8-byte queues, about 1.7 KB/s). Assembler-safe: plain #defines only. */
#pragma once

/* OUT DATA packets the interrupt can hold for the task: 1, 2 or 4 (the slot is the count's low bits). */
#ifndef CH32RV_SOFTUSB_OUT_SLOTS
#define CH32RV_SOFTUSB_OUT_SLOTS 1
#endif
/* EP0's IN chunks made ahead: 1 to 3. */
#ifndef CH32RV_SOFTUSB_IN_SLOTS
#define CH32RV_SOFTUSB_IN_SLOTS 1
#endif
/* 1: the wait for an IN's ACK runs from flash (48 B less RAM code; the ACK is seen later). */
#ifndef CH32RV_SOFTUSB_INWAIT_FLASH
#define CH32RV_SOFTUSB_INWAIT_FLASH 1
#endif
/* 1: the host's GET recognised by its bits (26 B of RAM; little gain with 2 IN slots). */
#ifndef CH32RV_SOFTUSB_GET_BITS
#define CH32RV_SOFTUSB_GET_BITS 0
#endif
