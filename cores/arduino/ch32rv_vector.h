/* The vector unit of the QingKe V3V (CH32V407 / V467): RVV 1.0 as Zve64x
 * with Zvbb, VLEN 64 (vlenb 8), on from reset (mstatus.VS).
 *
 * The build's -march stays scalar. A function marked CH32RV_VECTOR is
 * compiled with the vector extension: the intrinsics of <riscv_vector.h>
 * (included here) work in it, and the compiler vectorises its loops itself
 * at -O2 / -O3. Everything else - the core, the libraries, interrupt
 * handlers - stays scalar, so an interrupt never touches the vector
 * registers and their state needs no saving.
 *
 *     #include <ch32rv_vector.h>
 *     CH32RV_VECTOR void add(int32_t *a, const int32_t *b, size_t n)
 *     {
 *         while (n) {
 *             size_t vl = __riscv_vsetvl_e32m8(n);
 *             vint32m8_t x = __riscv_vle32_v_i32m8(a, vl), y = __riscv_vle32_v_i32m8(b, vl);
 *             __riscv_vse32_v_i32m8(a, __riscv_vadd_vv_i32m8(x, y, vl), vl);
 *             a += vl; b += vl; n -= vl;
 *         }
 *     }
 *
 * The rule that goes with it: no CH32RV_VECTOR function runs in an
 * interrupt (an attachInterrupt() handler, an onDone() callback ...) - the
 * interrupted code's vector registers would be overwritten.
 *
 * CH32RV_HAS_VECTOR is 1 where the series has the unit; elsewhere
 * CH32RV_VECTOR is empty and <riscv_vector.h> is not included. Vector
 * instructions run from the zero-wait flash, where the sketch's code is;
 * from the flash beyond it (CH32RV_FLASH_FAR_CONST and the like) only on
 * parts whose lot number's fifth digit from the end is above 0 (the
 * datasheet's condition). */
#pragma once

#include "pins_arduino.h"

#if defined(CH32RV_CORE_QINGKE_V3V)
#define CH32RV_HAS_VECTOR 1
#define CH32RV_VECTOR __attribute__((target("arch=+zve64x,+zvl64b,+zvbb")))
#include <riscv_vector.h>
#else
#define CH32RV_HAS_VECTOR 0
#define CH32RV_VECTOR
#endif
