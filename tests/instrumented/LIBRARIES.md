# Library tests

[日本語](LIBRARIES.ja.md)

The cases that check the bundled libraries on hardware. A library's README holds only usage and limits; what the tests do is here.
Run the cases through the entry points of the [tests README](../README.md).

## CH32RVComparator

selfapi::test_comparator: the first + / - pins, less the board's keep-off pins, are driven as GPIOs, and `read()` and the interrupt on the output pin (2 changes) are checked. On H41x, which has an internal reference, + is also compared against the reference (half the supply).

## CH32RVDac

`analog::test_dac_waves` (tests/instrumented/analog) reads back the triangle wave, noise and sample playback with the same chip's ADC and judges range, number of changes and timer speed. `analog::test_dac_both` reads `playBoth()`'s opposite square waves with simultaneous conversion on ADC1 and ADC2 and checks that their sum holds every time (they change together).

## CH32RVDfsdm

periph::test_dfsdm: CKOUT (2 MHz, judged by WireSkein) and DATIN, the data stream made by the probe's PWM. Held High gives exactly +64^3 and held Low exactly -64^3 (sinc3, oversampling 64); at 10 kHz with duty 1/4 and 3/4 the mean is -1/2 and +1/2 of that; samples arrive at sampleRate() without overrun. Also checked: filter 1 alone, one line through two filters (rising and falling), and the probe's 1 MHz as the CKIN clock. periph::test_dfsdm_detectors: held High gives the watchdog's high bit (± half of full scale; nothing when widened), maximum and minimum both +full, and a short at 200 bits; held Low gives the low bit, -full and a short; a 10 kHz square wave gives no short. No microphone is attached.

## CH32RVDvp

periph::test_dvp: PCLK, HSYNC, VSYNC and the data lines that have labelled pads, all on one DVP route (the one with the most labelled data lines), the probe clocking a frame of 2 rows x 8 bytes with GPIO writes; the other data lines on free pads of that route held by the DUT's pulls (even D up, odd D down). `onFrame` says ok, `rowsReceived()` is 2, and every byte is the probe's bits on the driven lines and the pulls on the rest (H417: D3 / D7 driven; V407: D0 / D1 / D2 / D6 / D7 on the remapped route).

## CH32RVEcdc

`selfapi::test_ecdc` (tests/instrumented/selfapi) checks encryption and decryption of FIPS-197 C.1-C.3 (AES-128 / 192 / 256) and GB/T 32907 A.1 (SM4), 3-block ECB, and NIST SP 800-38A F.5.1 (AES-128 CTR), on a 32-byte boundary, 1 byte off, 16 bytes off, 50 bytes, and in place.

## CH32RVGpha

`selfapi::test_gpha` (tests/instrumented/selfapi) compares fill and copy with conversion (both ways) exactly with the CPU's computation, and blending within -3 to +1, and checks that nothing outside the rectangle is damaged.

## CH32RVLogicOutput

`tests/instrumented/logicout`: a 10 kS/s counter on 4 lines of a port; the probe captures and WireSkein judges each line's frequency (10000 ÷ 2^(k+1) Hz) and duty, looping, refilling halves, and after stopping (Low). The top speed is counted here too.

## CH32RVLowPowerTimer

periph::test_lptim: the probe's PWM into the pin of LPTIM's CH1 among the labelled lines (the DUT finds it with lptfind); judged by what the DUT counted: periods in bus clocks, the LSI's speed, sampled and asynchronous counting (1 kHz, 10 kHz), and waking from lightSleep() at an LSI period.

## CH32RVLtdc

periph::test_ltdc: HSYNC, VSYNC, DE and one line each of R and G are captured; WireSkein judges sync periods and duty, the offset between DE and the colour lines, and whether the other colour stays Low (background only, a colour layer, a transparent layer over the background).

## CH32RVOpamp

selfapi::test_opamp: on the first + / - / output pins, less the board's keep-off pins, + and - are driven as GPIOs and the open-loop output is read with analogRead; series with a PGA do the same at the lowest gain. It does not run on boards where no + pin is left once keep-off pins are removed (V003's test board).

## CH32RVQspi

periph::test_qspi: on the 4 lines SCK, CS, IO0 and IO1 of the first flash, erase (20), write (02), two-line write (A2), fast read (0B, 8 dummies) and two-line read (BB, 4 dummies) are judged phase by phase with WireSkein's qspi (no device attached; IO reads ff through the probe's pull-ups).

## I2S

spi::test_i2s: the output captured on 3 labelled lines and judged with WireSkein's i2s (16- and 32-bit Philips, 24-bit left and right justified, 16-bit mono; 8 frames of random data in a row, within 1 % of 32 kHz, BCLKs per slot). spi::test_i2s_input: the probe's PWM into SD; the share of 1s and 0s and the rising edges in the slots the DUT read are compared with the PWM. Stands whose lines do not make up an I2S pin set skip. spi::test_sai: SAI block B's SCK and SD (FS is not on the bench lines); WireSkein judges SCK as a square wave of sampleRate() × frame bits (16-bit standard, TDM 4 × 16 and 8 × 32), and input reads the probe's PWM as test_i2s_input does. spi::test_sai_slave: `beginSlaveOf()` on the other block's SD (the master on block B's SCK and SD, 16-bit standard): sending left all ones / right all zeros, WireSkein judges SCK at sampleRate() × 32 and the slave's SD as a square wave of sampleRate() with duty 1/2, and the master's end() ends the slave; receiving, the slave reads the probe's PWM as test_i2s_input does, at the master's rate, without overrun. `I2S_MODE_PDM_RX` at 16 kHz; the data stream from the probe's PWM, with duty 1/4 and 3/4 the mean of both mono and stereo slots is -1/2 and +1/2 of 32767, no overrun, CKOUT judged by WireSkein.

## SoftPWM

signals::test_soft_pwm: 25 % and 75 % on 2 lines; WireSkein judges 60 Hz and the duty.
