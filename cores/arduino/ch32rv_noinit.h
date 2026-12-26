/* CH32RV_NOINIT: a variable the startup neither clears nor sets.
 *
 *   static uint32_t marker CH32RV_NOINIT;
 *
 * It keeps its value through every reset that leaves the RAM powered -
 * CH32RV.restart(), a watchdog, the NRST pin - and through deepSleep() where
 * the RAM stays on (CH32RV.keepRamInDeepSleep()). After a power-on it holds
 * anything: keep a marker beside it and check that first. No initial value,
 * and plain data only (a class's constructor would run at every start).
 */
#pragma once

#define CH32RV_NOINIT __attribute__((section(".noinit")))
