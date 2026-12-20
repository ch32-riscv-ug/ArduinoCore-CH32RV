/* analogRead().
 *
 * The variant's generated pin map already says which pad is which channel, so
 * this file only has to drive the peripheral.
 *
 * Almost everywhere that means ADC1 and nothing else: a part with several ADCs
 * normally repeats the same channel numbers on the same pads, so the extra
 * instances reach nothing new and A<n> stays unambiguous. CH32X305 and
 * CH32X315 are the exception - their four ADCs sit on disjoint pads, and 36 of
 * X315's 48 analog pads have no A<n> at all. There the variant defines
 * CH32RV_ADC_INSTANCE_COUNT > 1 and this file follows CH32RV_PIN_TO_ADC_INSTANCE.
 *
 * The instance is a compile-time constant 0 on every other series, so that
 * code folds away and those binaries do not pay for this.
 */
#include "Arduino.h"
#ifndef CH32RV_ADC_MAX_HZ
#error "CH32RV_ADC_MAX_HZ is required (see build.core_defines in boards.txt)"
#endif
#include "internal/ch32rv_gpio.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_adc_run.h"

#ifndef CH32RV_ADC_BITS
#error "CH32RV_ADC_BITS is required (see build.core_defines in boards.txt)"
#endif

/* Arduino sketches assume 0..1023 unless told otherwise. */
static uint8_t ch32rv_adc_read_bits = 10;
static uint8_t ch32rv_adc_started;
#ifdef CH32RV_ADC_CAL_CHANNEL
/* Added to every conversion (see ch32rv_adc_begin). */
static int16_t ch32rv_adc_offset;
#endif

#if defined(CH32RV_ADC_INSTANCE_COUNT) && CH32RV_ADC_INSTANCE_COUNT > 1
/* base, and the RCC register and bit that turns the instance on. */
static const struct {
    uint32_t base;
    uint32_t clken_addr;
    uint32_t clken_mask;
} ch32rv_adc_instances[CH32RV_ADC_INSTANCE_COUNT] = CH32RV_ADC_INSTANCES;

#define CH32RV_ADC_INDEX(pin)  ((uint8_t)(CH32RV_PIN_TO_ADC_INSTANCE(pin) - 1u))
#define CH32RV_ADC_BASE(i)     (ch32rv_adc_instances[i].base)
#define CH32RV_ADC_IS_STARTED(i)   ((ch32rv_adc_started >> (i)) & 1u)
#define CH32RV_ADC_MARK_STARTED(i) (ch32rv_adc_started |= (uint8_t)(1u << (i)))
#define CH32RV_ADC_ENABLE_CLOCK(i) \
    (CH32RV_REG32(ch32rv_adc_instances[i].clken_addr) |= \
     ch32rv_adc_instances[i].clken_mask)
#else
/* One instance: every one of these folds to the ADC1 constant. */
#define CH32RV_ADC_INDEX(pin)      ((void)(pin), 0u)
#define CH32RV_ADC_BASE(i)         ((void)(i), CH32RV_ADC1_BASE)
#define CH32RV_ADC_IS_STARTED(i)   ((void)(i), ch32rv_adc_started)
#define CH32RV_ADC_MARK_STARTED(i) ((void)(i), ch32rv_adc_started = 1)
#define CH32RV_ADC_ENABLE_CLOCK(i) ((void)(i), ch32rv_clock_enable(ADC1))
#endif

void analogReadResolution(int bits)
{
    if (bits > 0 && bits <= 32) {
        ch32rv_adc_read_bits = (uint8_t)bits;
    }
}

void analogReference(uint8_t mode)
{
    /* CH32 has no selectable reference: the ADC always measures against the
     * analog supply. Accepting the call keeps portable sketches compiling. */
    (void)mode;
}

static uint32_t ch32rv_adc_convert_raw(uint32_t base, uint32_t channel);

#if !CH32RV_ADC_CLOCK_OK
/* The public calls carry an error attribute at this clock (Arduino.h): kept
 * out of line, and their call sites alive under LTO, so it is checked. */
#define CH32RV_ADC_ENTRY __attribute__((noinline))
#define CH32RV_ADC_KEEP() __asm__ volatile("")
#else
#define CH32RV_ADC_ENTRY
#define CH32RV_ADC_KEEP() ((void)0)
#endif

/* RCC's ADC divider (2, 4, 6 or 8): the smallest that keeps ADCCLK under the
 * family's ceiling, 8 where none does. */
#define CH32RV_ADC_RCC_DIVIDER                                                                        \
    ((CH32RV_PCLK2_HZ / 2u) <= CH32RV_ADC_MAX_HZ   ? 2u                                               \
     : (CH32RV_PCLK2_HZ / 4u) <= CH32RV_ADC_MAX_HZ ? 4u                                               \
     : (CH32RV_PCLK2_HZ / 6u) <= CH32RV_ADC_MAX_HZ ? 6u                                               \
                                                   : 8u)

#if !CH32RV_ADC_CLOCK_OK
/* Below the ADC's floor even at its smallest divider (CH32X035 at 8 MHz: 2
 * MHz against 3): a conversion never ends. The sketch's calls are a build
 * error (Arduino.h); what the core reaches on its own reads 0. */
static void ch32rv_adc_begin(uint8_t index)
{
    (void)index;
}
#else
#ifdef CH32RV_ADC_FLASH_OFFSET_CAL
/* CH32L103 / M103: the EVT's ADC_FIFO_Cmd() sets bit 9 of an undocumented
 * FLASH word ("offset calibration") before the calibration, behind the flash
 * keys and its own lock (bit 29 of FLASH + 0x34). Without it the calibration
 * leaves every conversion about 530 counts high (0 V read 536). The bit stays
 * until reset; FLASH_CTLR.LOCK, which the keys clear, is put back. */
static void ch32rv_adc_flash_offset_cal(void)
{
    volatile uint32_t *const word = &CH32RV_REG32(CH32RV_FLASH_BASE + 0x2Cu);
    volatile uint32_t *const lock = &CH32RV_REG32(CH32RV_FLASH_BASE + 0x34u);
    volatile uint32_t *const ctlr = &CH32RV_REG32(CH32RV_FLASH_BASE + 0x10u);
    if (*word & (1u << 9)) {
        return;
    }
    const uint32_t ctlr_lock = *ctlr & 0x80u;
    CH32RV_REG32(CH32RV_FLASH_BASE + 0x04u) = 0x45670123u;   /* KEYR */
    CH32RV_REG32(CH32RV_FLASH_BASE + 0x04u) = 0xCDEF89ABu;
    CH32RV_REG32(CH32RV_FLASH_BASE + 0x24u) = 0x45670123u;   /* MODEKEYR */
    CH32RV_REG32(CH32RV_FLASH_BASE + 0x08u) = 0xCDEF89ABu;   /* OBKEYR */
    for (uint32_t n = 0; n < 10000u && (*lock & (1u << 29)); n++) {
    }
    if ((*lock & (1u << 29)) == 0u) {
        *word |= 1u << 9;
        *lock |= 1u << 29;
        while ((*lock & (1u << 29)) == 0u) {
        }
    }
    *ctlr |= ctlr_lock;
}
#endif

/* The instance at `base` (clocked already) set up for analogRead() and
 * calibrated: the divider, the longest sample times, software start. */
static void ch32rv_adc_power_up(uint32_t base)
{
    /* ADCCLK has to stay inside the family's own ceiling, which is not the
     * same number everywhere: 14 MHz on CH32V103/V20x/V30x, 48 on CH32L103,
     * 64 on CH32V205, 80 on CH32X315, and as low as 6 on CH32X035 and CH32V003
     * at their lower supply voltages. boards.txt carries it, read out of
     * operating_conditions.csv. Pick the smallest divider that stays under. */
#if defined(CH32RV_ADC_CLK_CTLR3) && CH32RV_ADC_CLK_CTLR3
    /* CH32X035: the divider is in the ADC itself, /4 to /16 in steps of one,
     * and RCC_CFGR0 has no ADCPRE bits to write (ch32rv_registers.h). */
    uint32_t divider = 4;
    while (divider < 16 && (CH32RV_PCLK2_HZ / divider) > CH32RV_ADC_MAX_HZ) {
        divider += 1;
    }
    CH32RV_ADC_CTLR3_AT(base) = (CH32RV_ADC_CTLR3_AT(base) & ~CH32RV_ADC_CTLR3_CLK_DIV_MASK) |
                              CH32RV_ADC_CTLR3_CLK_DIV(divider);
#else
    CH32RV_RCC_CFGR0 = (CH32RV_RCC_CFGR0 & ~CH32RV_RCC_CFGR0_ADCPRE_MASK) |
                     CH32RV_RCC_CFGR0_ADCPRE((CH32RV_ADC_RCC_DIVIDER / 2u) - 1u);
#endif

    /* Longest sample time on every channel. analogRead() is not a fast path,
     * and high source impedance is the norm on a breadboard. */
    CH32RV_ADC_SAMPTR1_AT(base) = 0x00FFFFFFu;
    CH32RV_ADC_SAMPTR2_AT(base) = 0x3FFFFFFFu;
    CH32RV_ADC_CTLR1_AT(base) = CH32RV_ADC_CTLR1_RESET;
    /* Software trigger: EXTSEL = SWSTART, with the external trigger enabled. */
    CH32RV_ADC_CTLR2_AT(base) = CH32RV_ADC_CTLR2_EXTSEL_SWSTART |
                              CH32RV_ADC_CTLR2_EXTTRIG | CH32RV_ADC_CTLR2_RESET;

    CH32RV_ADC_CTLR2_AT(base) |= CH32RV_ADC_CTLR2_ADON;
    for (volatile int settle = 0; settle < 1000; settle++) {
    }
#ifdef CH32RV_ADC_FLASH_OFFSET_CAL
    ch32rv_adc_flash_offset_cal();
#endif
    CH32RV_ADC_CTLR2_AT(base) |= CH32RV_ADC_CTLR2_RSTCAL;
    while (CH32RV_ADC_CTLR2_AT(base) & CH32RV_ADC_CTLR2_RSTCAL) {
    }
    CH32RV_ADC_CTLR2_AT(base) |= CH32RV_ADC_CTLR2_CAL;
    while (CH32RV_ADC_CTLR2_AT(base) & CH32RV_ADC_CTLR2_CAL) {
    }
}

static void ch32rv_adc_begin(uint8_t index)
{
    if (CH32RV_ADC_IS_STARTED(index)) {
        return;
    }
    const uint32_t base = CH32RV_ADC_BASE(index);
    CH32RV_ADC_ENABLE_CLOCK(index);
    ch32rv_adc_power_up(base);
#ifdef CH32RV_ADC_CAL_CHANNEL
    /* The EVT's Get_CalibrationValue(): VDDA / 2 should read mid-scale; the
     * difference, from the middle six of ten sorted readings, is added to
     * every conversion from now on. */
    {
        uint16_t buf[10];
        for (uint8_t i = 0; i < 10; i++) {
            buf[i] = (uint16_t)ch32rv_adc_convert_raw(base, CH32RV_ADC_CAL_CHANNEL);
        }
        for (uint8_t i = 0; i < 10; i++) {
            for (uint8_t j = 0; j + 1 < 10 - i; j++) {
                if (buf[j] > buf[j + 1]) {
                    const uint16_t t = buf[j];
                    buf[j] = buf[j + 1];
                    buf[j + 1] = t;
                }
            }
        }
        uint32_t sum = 0;
        for (uint8_t i = 2; i < 8; i++) {
            sum += buf[i];
        }
        ch32rv_adc_offset = (int16_t)((int32_t)(1u << (CH32RV_ADC_BITS - 1u)) -
                                      (int32_t)((sum + 3u) / 6u));
    }
#endif
    CH32RV_ADC_MARK_STARTED(index);
}
#endif

#ifdef CH32RV_ADC_DUALMOD_SHIFT
/* ADC2 for a dual-mode run (CH32RVAdcStream): clocked, set up and calibrated
 * as analogRead() does ADC1. On X305 / X315 it is analogRead()'s own instance 2. */
void ch32rv_adc2_begin(void)
{
#if !CH32RV_ADC_CLOCK_OK
#elif defined(CH32RV_ADC_INSTANCE_COUNT) && CH32RV_ADC_INSTANCE_COUNT > 1
    ch32rv_adc_begin(1);
#else
    static bool started;
    if (started) {
        return;
    }
    CH32RV_REG32(CH32RV_CLKEN_ADC2_ADDR) |= CH32RV_CLKEN_ADC2_MASK;
    ch32rv_adc_power_up(CH32RV_ADC2_BASE);
    started = true;
#endif
}
#endif

#if defined(CH32RV_ADC1_BASE)
uint32_t ch32rv_adc_ctlr1_with(uint32_t bits)
{
    const uint32_t ctlr1 = CH32RV_ADC_CTLR1;
    if (ctlr1 & CH32RV_ADC_CTLR1_JEOCIE) {
        bits |= ctlr1 & (CH32RV_ADC_CTLR1_JEOCIE | CH32RV_ADC_CTLR1_JAUTO | CH32RV_ADC_CTLR1_SCAN |
                         CH32RV_ADC_CTLR1_DUALMOD);
    }
    return bits | CH32RV_ADC_CTLR1_RESET;
}
#endif

/* One conversion of `channel` at the hardware's native width, uncorrected. */
static uint32_t ch32rv_adc_convert_raw(uint32_t base, uint32_t channel)
{
#if !CH32RV_ADC_CLOCK_OK
    (void)base;
    (void)channel;
    return 0;
#endif
    CH32RV_ADC_RSQR1_AT(base) = 0;        /* one conversion in the sequence */
    CH32RV_ADC_RSQR3_AT(base) = channel;
    CH32RV_ADC_CTLR2_AT(base) |= CH32RV_ADC_CTLR2_SWSTART;
    while ((CH32RV_ADC_STATR_AT(base) & CH32RV_ADC_STATR_EOC) == 0u) {
    }
    return CH32RV_ADC_RDATAR_AT(base) & ((1u << CH32RV_ADC_BITS) - 1u);
}

/* The same, with the family's offset correction where it has one: what
 * analogReadCalibrated() and the internal-channel measurements use.
 * analogRead() returns the converter's own value, as arduino-esp32's does. */
static uint32_t ch32rv_adc_convert(uint32_t base, uint32_t channel)
{
    const uint32_t raw = ch32rv_adc_convert_raw(base, channel);
#ifdef CH32RV_ADC_CAL_CHANNEL
    const int32_t value = (int32_t)raw + ch32rv_adc_offset;
    const int32_t full = (int32_t)((1u << CH32RV_ADC_BITS) - 1u);
    return (uint32_t)(value < 0 ? 0 : value > full ? full : value);
#else
    return raw;
#endif
}

#ifdef NUM_ANALOG_INPUTS
/* The pad as an analog input on its instance, started; its channel, or
 * NOT_AN_ANALOG_PIN. */
static uint32_t ch32rv_adc_prepare(pin_size_t pin, uint8_t *index)
{
    pin = CH32RV_PIN_RESOLVE(pin);
    const uint32_t channel = CH32RV_PIN_TO_ADC_CHANNEL(pin);
    if (channel == NOT_AN_ANALOG_PIN) {
        log_e("analogRead(%s): not an ADC input on this part; reads 0", digitalPinToName(pin));
        return channel;
    }
    const uint8_t port = (uint8_t)CH32RV_PIN_PORT(pin);
    ch32rv_gpio_clock_enable(port);
    ch32rv_gpio_set_config(port, (uint8_t)CH32RV_PIN_BIT(pin),
                         CH32RV_GPIO_CFG_IN_ANALOG);
    *index = CH32RV_ADC_INDEX(pin);
    ch32rv_adc_begin(*index);
    return channel;
}
#endif

/* Scale a native-width reading to analogReadResolution()'s width. */
static uint32_t ch32rv_adc_scale(uint32_t value)
{
    if (ch32rv_adc_read_bits > CH32RV_ADC_BITS) {
        value <<= (ch32rv_adc_read_bits - CH32RV_ADC_BITS);
    } else if (ch32rv_adc_read_bits < CH32RV_ADC_BITS) {
        value >>= (CH32RV_ADC_BITS - ch32rv_adc_read_bits);
    }
    return value;
}

#ifdef CH32RV_ADC_VREFINT_CHANNEL
/* One conversion of an internal channel on ADC1, at the native width. The
 * variant names the channels (device-data adc_internal.csv); where they have
 * a switch (CTLR2.TSVREFE, X315's VREFE) it is turned on once and left on -
 * the sensor needs about 10 us to start. The first conversion after a channel
 * change is thrown away: the sample capacitor still holds the last pad. */
static uint32_t ch32rv_adc_read_internal(uint32_t channel, int calibrated)
{
    ch32rv_adc_begin(0);
    const uint32_t base = CH32RV_ADC_BASE(0);
#ifdef CH32RV_ADC_INTERNAL_ENABLE
    if ((CH32RV_ADC_CTLR2_AT(base) & CH32RV_ADC_INTERNAL_ENABLE) == 0u) {
        CH32RV_ADC_CTLR2_AT(base) |= CH32RV_ADC_INTERNAL_ENABLE;
        delayMicroseconds(20);
    }
#endif
#ifdef CH32RV_ADC_BUFFER_ENABLE
    /* The input buffer, on for the internal channel only: the EVT calibrates
     * and reads pads without it. */
    CH32RV_ADC_CTLR1_AT(base) |= CH32RV_ADC_BUFFER_ENABLE;
#endif
    (void)ch32rv_adc_convert_raw(base, channel);
    const uint32_t value = calibrated ? ch32rv_adc_convert(base, channel) : ch32rv_adc_convert_raw(base, channel);
#ifdef CH32RV_ADC_BUFFER_ENABLE
    CH32RV_ADC_CTLR1_AT(base) &= ~CH32RV_ADC_BUFFER_ENABLE;
#endif
#if defined(CH32RV_ADC_INTERNAL_ENABLE) && defined(CH32RV_SERIES_CH32V103)
    /* CH32V103: with TSVREFE on, the pads convert wrong - a pad driven to
     * VDD read 1468-1786 of 4095, and 4095 again once the bit was cleared
     * (bench, 2026-11-17, V103R8T6). Off again after every internal reading,
     * so the next one waits the 20 us start above. */
    CH32RV_ADC_CTLR2_AT(base) &= ~CH32RV_ADC_INTERNAL_ENABLE;
#endif
    return value;
}
#endif

CH32RV_ADC_ENTRY int analogReadVref(void)
{
    CH32RV_ADC_KEEP();
#ifdef CH32RV_ADC_VREFINT_CHANNEL
    return (int)ch32rv_adc_scale(ch32rv_adc_read_internal(CH32RV_ADC_VREFINT_CHANNEL, 0));
#else
    return 0;
#endif
}

CH32RV_ADC_ENTRY uint32_t ch32rv_adc_vdd_millivolts(void)
{
    CH32RV_ADC_KEEP();
#if defined(CH32RV_ADC_VREFINT_CHANNEL) && defined(CH32RV_ADC_VREFINT_MV)
    const uint32_t raw = ch32rv_adc_read_internal(CH32RV_ADC_VREFINT_CHANNEL, 1);
    if (raw == 0u) {
        return 0;
    }
    const uint32_t full = (1u << CH32RV_ADC_BITS) - 1u;
    const uint32_t mv = (CH32RV_ADC_VREFINT_MV * full + raw / 2u) / raw;
    /* No CH32 runs above 5.5 V: a reference that reads lower than that allows
     * is not one, and the answer is "unknown" rather than 245 V. An X035 whose
     * lot number has 0 as its 5th-from-last digit has no ADC channels 3, 7,
     * 11 and 15 and no I2C (datasheet; device-data errata
     * x035-adc-ch-i2c-unavailable): its IN15 reads garbage. An X035F8U6 of
     * another lot gave 3.2-3.4 V in October. */
    return mv > 6000u ? 0u : mv;
#else
    return 0;
#endif
}

/* arduino-esp32's analogReadMilliVolts(): the pad's voltage from the reading
 * (with the family's offset correction, as analogReadCalibrated()) and the
 * supply measured against Vrefint just before it - mV = Vrefint's typical mV
 * x pad / Vrefint, so VDD itself never has to be assumed. Where the variant
 * has no Vrefint in the data (CH32M030) or it reads as no reference
 * (ch32rv_adc_vdd_millivolts()'s rule), VDD is taken as 3300 mV. Its error
 * is the Vrefint's spread around its typical (the datasheet's min / max) plus
 * the converter's own; not measured here (README). */
#ifndef CH32RV_ADC_NOMINAL_VDD_MV
#define CH32RV_ADC_NOMINAL_VDD_MV 3300u
#endif
/* The same for a channel of instance `index` as it is (the pad not set up):
 * analogReadMilliVolts() below, and the self-check that drives a pad as an
 * output while converting it (tests/sketch_support/selfcheck). Internal. */
uint32_t ch32rv_adc_millivolts(uint8_t index, uint32_t channel)
{
    const uint32_t full = (1u << CH32RV_ADC_BITS) - 1u;
    ch32rv_adc_begin(index);
#if defined(CH32RV_ADC_VREFINT_CHANNEL) && defined(CH32RV_ADC_VREFINT_MV)
    const uint32_t ref = ch32rv_adc_read_internal(CH32RV_ADC_VREFINT_CHANNEL, 1);
    /* The channel again after the reference: the first conversion after a
     * switch still holds the last channel's charge. */
    (void)ch32rv_adc_convert_raw(CH32RV_ADC_BASE(index), channel);
    const uint32_t value = ch32rv_adc_convert(CH32RV_ADC_BASE(index), channel);
    if (ref != 0u && (CH32RV_ADC_VREFINT_MV * full + ref / 2u) / ref <= 6000u) {
        return (CH32RV_ADC_VREFINT_MV * value + ref / 2u) / ref;
    }
#else
    const uint32_t value = ch32rv_adc_convert(CH32RV_ADC_BASE(index), channel);
#endif
    return (CH32RV_ADC_NOMINAL_VDD_MV * value + full / 2u) / full;
}

CH32RV_ADC_ENTRY uint32_t analogReadMilliVolts(pin_size_t pin)
{
    CH32RV_ADC_KEEP();
#ifdef NUM_ANALOG_INPUTS
    uint8_t index = 0;
    const uint32_t channel = ch32rv_adc_prepare(pin, &index);
    if (channel == NOT_AN_ANALOG_PIN) {
        return 0;
    }
    return ch32rv_adc_millivolts(index, channel);
#else
    (void)pin;
    return 0;
#endif
}

CH32RV_ADC_ENTRY float analogReadTemp(void)
{
    CH32RV_ADC_KEEP();
#if defined(CH32RV_ADC_TEMP_CHANNEL) && defined(CH32RV_ADC_VREFINT_MV)
    /* The sensor voltage against Vrefint rather than an assumed 3.3 V supply:
     * T = (V25 - Vsense) / slope + 25, the datasheet's typicals (+/- several
     * degrees uncalibrated), from the factory's point where there is one. */
    const uint32_t vref = ch32rv_adc_read_internal(CH32RV_ADC_VREFINT_CHANNEL, 1);
    const uint32_t sense = ch32rv_adc_read_internal(CH32RV_ADC_TEMP_CHANNEL, 1);
    if (vref == 0u) {
        return __builtin_nanf("");
    }
    const float mv = (float)sense * (float)CH32RV_ADC_VREFINT_MV / (float)vref;
    float ref_mv = (float)CH32RV_ADC_TEMP_V25_MV;
    float ref_c = 25.0f;
#ifdef CH32RV_ADC_TEMP_CAL_ADDR
    /* The part's own point where the factory wrote one (EVT
     * TempSensor_Volt_To_Temper): the sensor's mV at a temperature. A word
     * outside the datasheet's V25 spread is not one (an erased 0xFFFF). */
    const uint32_t cal = *(const volatile uint32_t *)CH32RV_ADC_TEMP_CAL_ADDR;
    const uint32_t cal_mv = cal & 0xFFFFu, cal_c = cal >> 16;
    if (cal_mv >= 800u && cal_mv <= 2000u && cal_c <= 100u) {
        ref_mv = (float)cal_mv;
        ref_c = (float)cal_c;
    }
#endif
#if defined(CH32RV_ADC_TEMP_RISES) && CH32RV_ADC_TEMP_RISES
    return (mv - ref_mv) * 1000.0f / (float)CH32RV_ADC_TEMP_SLOPE_UV + ref_c;
#else
    return (ref_mv - mv) * 1000.0f / (float)CH32RV_ADC_TEMP_SLOPE_UV + ref_c;
#endif
#else
    return __builtin_nanf("");
#endif
}

/* TouchKey on ADC1 (the EVTs' TOUCHKEY examples): CTLR1 bit 24 turns the
 * channel's conversion into a charge (IDATAR1, 0x3C: the charging time, in
 * ADC clocks) and a discharge (RDATAR written: the discharging time; read:
 * the count; touchRead() returns full scale less it). V20x / V30x add bit 26, the buffer. Measured on the bench
 * 2026-10-28 (X035, V006, V203, V307): only with the shortest sample time
 * and EXTTRIG off for the conversion - analogRead()'s longest sample time
 * read 4095 or 0 - and the count grows with the charging time, so the
 * default puts an unconnected pad near mid-scale, leaving room both ways.
 * L103 / M103 count the charging time in ADC clocks, and ADCCLK follows the
 * CPU Clock menu (48 MHz at 96, 4 MHz at 8), so their charge is set in time
 * and turned into ADC clocks: 200 ns puts an unconnected pad of a
 * CH32L103C8T6 near mid-scale at 48 to 96 MHz. At 8 MHz the shortest charge
 * (one clock, 250 ns) already fills an unconnected pad (4095); a pad with a
 * trace or a wire on it still reads below full scale. H41x has the same
 * registers with the charging time in HCLK cycles from a 35 uA source: 500 ns
 * puts an unconnected pad of a CH32H417QEU6 near mid-scale (the count grows
 * in step with the time). V205 has a TKEY block of its own and V103 counts
 * instead (both below).
 * CH32V005 has no TouchKey (CH32V00x reference manual, figure 1-3's note),
 * nor have V002, V003 and V004: those measure the pad's slope instead
 * (below). */
#if defined(CH32RV_SERIES_CH32V006) || defined(CH32RV_SERIES_CH32V007) || defined(CH32RV_SERIES_CH32M007)
#define CH32RV_TKEY_CTLR1 (1u << 24)
#define CH32RV_TKEY_CHARGE 0x0Cu                   /* V006K8U6: ~2000 */
#elif defined(CH32RV_SERIES_CH32X033) || defined(CH32RV_SERIES_CH32X035)
#define CH32RV_TKEY_CTLR1 (1u << 24)
#define CH32RV_TKEY_CHARGE 0x30u                   /* X035C8T6: ~1900 */
#elif defined(CH32RV_SERIES_CH32V203) || defined(CH32RV_SERIES_CH32V208) || defined(CH32RV_SERIES_CH32V303) || \
    defined(CH32RV_SERIES_CH32V305) || defined(CH32RV_SERIES_CH32V307) || defined(CH32RV_SERIES_CH32V317)
#define CH32RV_TKEY_CTLR1 ((1u << 26) | (1u << 24))
#define CH32RV_TKEY_CHARGE 0x04u                   /* V203C8T6 / V307VCT6: 2000-2800 */
#elif defined(CH32RV_SERIES_CH32L103) || defined(CH32RV_SERIES_CH32M103)
#define CH32RV_TKEY_CTLR1 ((1u << 26) | (1u << 24))
#define CH32RV_TKEY_CHARGE_NS 200u
#define CH32RV_TKEY_CHARGE                                                                            \
    ((CH32RV_PCLK2_HZ / CH32RV_ADC_RCC_DIVIDER / 1000u * CH32RV_TKEY_CHARGE_NS + 500000u) / 1000000u \
         ? (CH32RV_PCLK2_HZ / CH32RV_ADC_RCC_DIVIDER / 1000u * CH32RV_TKEY_CHARGE_NS + 500000u) / 1000000u \
         : 1u)
#elif defined(CH32RV_SERIES_CH32H415) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32H417)
#define CH32RV_TKEY_CTLR1 (1u << 24)                /* the buffer comes on with it */
#define CH32RV_TKEY_CHARGE CH32RV_TKEY_HCLK_CYCLES(500u)
#endif
#define CH32RV_TKEY_DISCHARGE 0x8u
/* `ns` in HCLK cycles, at least one. */
#define CH32RV_TKEY_HCLK_CYCLES(ns)                                                                   \
    ((CH32RV_HCLK_HZ / 1000000u * (ns) + 500u) / 1000u ? (CH32RV_HCLK_HZ / 1000000u * (ns) + 500u) / 1000u : 1u)

/* CH32V205's TKEY block (reference manual 13.1.4, current source charging):
 * the pad (SELCS in CAP_CFG) is discharged for TKCD and charged from a 35 uA
 * source for TKCC system clocks (CDCC), then converted by the ADC, started by
 * TKACT through the TKEY trigger (EXTSEL 110, REGUSEL). The value grows in
 * step with the charging time and falls with the pad's capacitance: 500 ns
 * puts an unconnected pad of a CH32V205RCT6 near mid-scale; touchRead()
 * turns it over (full scale less it) so that a finger raises it. */
#if defined(CH32RV_SERIES_CH32V205)
#define CH32RV_TKEY_CS 1
#define CH32RV_TKEY_BASE 0x40012400u
#define CH32RV_TKEY_CHARGE CH32RV_TKEY_HCLK_CYCLES(500u)
#endif

/* CH32V103's TouchKey (TKEY_V, reference manual chapter 13.4): with
 * TKENABLE in CTLR1, writing RSQR3 starts a count of the pad's oscillation
 * for one period; TKIF (CTLR1 bit 27, write 1 to clear) ends it, and
 * RDATAR's low 14 bits hold the count, bit 15 set while it is not valid. The
 * period comes from HCLK through CCSEL (8, 12, 24, 36, 48 or 56 MHz), 500 us
 * at TKCPS 0 and 1 ms at 1: 72 MHz takes 36 with the 1 ms setting, which is
 * 500 us at the real clock. A finger adds capacitance and lowers the count;
 * touchRead() turns it over (16383 less it) so that it rises, as on the
 * other series. */
#if defined(CH32RV_SERIES_CH32V103)
#define CH32RV_TKEY_V 1
#if CH32RV_HCLK_HZ == 72000000
#define CH32RV_TKEY_V_CTLR ((3u << 28) | (1u << 26))
#elif CH32RV_HCLK_HZ >= 56000000
#define CH32RV_TKEY_V_CTLR (5u << 28)
#elif CH32RV_HCLK_HZ >= 48000000
#define CH32RV_TKEY_V_CTLR (4u << 28)
#elif CH32RV_HCLK_HZ >= 36000000
#define CH32RV_TKEY_V_CTLR (3u << 28)
#elif CH32RV_HCLK_HZ >= 24000000
#define CH32RV_TKEY_V_CTLR (2u << 28)
#elif CH32RV_HCLK_HZ >= 12000000
#define CH32RV_TKEY_V_CTLR (1u << 28)
#else
#define CH32RV_TKEY_V_CTLR 0u
#endif
#endif

/* Touch without TouchKey (V002-V005): the pad's RC slope through its own
 * input pull, sampled by the ADC. Each sample: the pad driven to one level,
 * held there by the input pull the same way, then the pull flipped by one
 * BSHR store, the conversion started just before it; with a short sample
 * time (CH32RV_TOUCH_SMP) the ADC takes the pad partway along the slope, lower (rising)
 * or higher (falling) the more capacitance a finger adds. The start is put
 * on the same phase of ADCCLK every time (ADCCLK is HCLK/2 to /8, SysTick
 * counts HCLK): unaligned, the spread was 10-20 times larger (CH32V003,
 * 2026-12-04). Four release delays are cycled to spread the samples over the
 * slope. A rising and a falling sample are taken in turn: a finger moves
 * them apart, a shift of the whole pad's voltage (a hand on GND, the USB's
 * noise) moves them together, so the result, the falling sum less the
 * rising one, keeps the touch and drops the shift.
 *
 * The result: 0 to 16 x the ADC's full scale (16368 on V003's 10 bits,
 * 65520 on V002-V005's 12), larger with a finger. On a UIAPduino (V003 at
 * 48 MHz, 16 samples each way, nothing on the pad) a finger moved each sum
 * by 3000-4000 of 16368, the untouched ones by 10-45; a read takes 0.2-0.5 ms
 * (2026-12-04). The pad's CFGLR field is written under the IRQ lock
 * (ch32rv_gpio_write_config): another user of the port (SerialSoftUSB on
 * PD3 / PD4) rewrites the same register from its interrupt. */
#if !defined(CH32RV_TKEY_CTLR1) && (defined(CH32RV_SERIES_CH32V002) || defined(CH32RV_SERIES_CH32V003) || \
                                    defined(CH32RV_SERIES_CH32V004) || defined(CH32RV_SERIES_CH32V005))
#define CH32RV_TOUCH_SLOPE 1
#define CH32RV_TOUCH_SAMPLES 16u
/* The sample time (SAMPTR's code) that ends the sample partway along the
 * slope: V003's ADCCLK is 6 MHz at most, where the shortest (code 0, 0.5 us)
 * does. V002-V005's runs at 24 MHz: codes 0-2 read the pad all but at the
 * rail, 3 about 60 % of full scale, 4 about 44 % (a V005 build on a
 * CH32V006K8U6, pads wired to a probe, 2026-12-04). */
#ifndef CH32RV_TOUCH_SMP
#if defined(CH32RV_SERIES_CH32V003)
#define CH32RV_TOUCH_SMP 0u
#else
#define CH32RV_TOUCH_SMP 3u
#endif
#endif
static uint16_t ch32rv_touch_samples = CH32RV_TOUCH_SAMPLES;

static inline __attribute__((always_inline)) void ch32rv_touch_spin(uint32_t n)
{
    __asm__ volatile("beqz %0, 2f\n1: addi %0, %0, -1\n bnez %0, 1b\n2:\n" : "+r"(n));
}

/* Wait until SysTick's count is a multiple of 8, to the cycle: read it, then
 * jump into eight 1-cycle nops at the point that makes up the difference. */
static inline __attribute__((always_inline)) void ch32rv_touch_align(void)
{
    __asm__ volatile("lw t0, 0(%0)\n andi t0, t0, 7\n slli t0, t0, 1\n la t1, 1f\n add t1, t1, t0\n jr t1\n"
                     ".balign 4\n1: c.nop\n c.nop\n c.nop\n c.nop\n c.nop\n c.nop\n c.nop\n c.nop\n"
                     :: "r"(&CH32RV_SYSTICK_CNT) : "t0", "t1", "memory");
}

/* The sums of n rising and n falling samples of the pad (port, bit) on the
 * ADC at `base`, its channel already selected. Ends with the pad's OUTDR bit
 * low. */
static void ch32rv_touch_sums(uint32_t base, uint8_t port, uint8_t bit, uint32_t n, uint32_t *rise,
                              uint32_t *fall)
{
    volatile uint32_t *const bshr = &CH32RV_GPIO_BSHR(port);
    const uint32_t m = 1u << bit, start = CH32RV_ADC_CTLR2_AT(base) | CH32RV_ADC_CTLR2_SWSTART;
    const uint32_t mask = (1u << CH32RV_ADC_BITS) - 1u;
    uint32_t sum[2] = {0, 0};
    for (uint32_t i = 0; i < 2u * n; i++) {
        const uint32_t falling = i & 1u;
        *bshr = falling ? m : m << 16;                 /* the start level */
        ch32rv_gpio_write_config(port, bit, CH32RV_GPIO_CFG_OUT_PP_10M);
        ch32rv_touch_spin(8);
        ch32rv_gpio_write_config(port, bit, CH32RV_GPIO_CFG_IN_PULL);   /* held there by the pull */
        const uint32_t irq = ch32rv_irq_save();
        ch32rv_touch_align();
        CH32RV_ADC_CTLR2_AT(base) = start;
        ch32rv_touch_spin((i >> 1) & 3u);
        *bshr = falling ? m << 16 : m;                 /* the release: the pull flipped */
        ch32rv_irq_restore(irq);
        while ((CH32RV_ADC_STATR_AT(base) & CH32RV_ADC_STATR_EOC) == 0u) {
        }
        sum[falling] += CH32RV_ADC_RDATAR_AT(base) & mask;
    }
    *rise = sum[0];
    *fall = sum[1];
}
#endif

#if defined(CH32RV_TKEY_CTLR1) || defined(CH32RV_TKEY_CS)
static uint16_t ch32rv_tkey_charge = CH32RV_TKEY_CHARGE;
#endif

void touchSetCycles(uint16_t measure, uint16_t sleep)
{
    (void)sleep;
#if defined(CH32RV_TKEY_CTLR1) || defined(CH32RV_TKEY_CS)
    ch32rv_tkey_charge = measure ? measure : CH32RV_TKEY_CHARGE;
#elif defined(CH32RV_TOUCH_SLOPE)
    /* The samples each way: more is steadier and slower (about 4.5 us a
     * sample pair at 48 MHz). */
    ch32rv_touch_samples = measure ? (measure > 1024u ? 1024u : measure) : CH32RV_TOUCH_SAMPLES;
#else
    (void)measure;
#endif
}

CH32RV_ADC_ENTRY uint16_t touchRead(uint8_t pin)
{
    CH32RV_ADC_KEEP();
#if defined(CH32RV_TKEY_CTLR1) && defined(NUM_ANALOG_INPUTS)
    uint8_t index = 0;
    const uint32_t channel = ch32rv_adc_prepare((pin_size_t)pin, &index);
    if (channel == NOT_AN_ANALOG_PIN || index != 0u || channel > 15u) {
        return 0;
    }
    const uint32_t base = CH32RV_ADC_BASE(0);
    volatile uint32_t *samptr = channel < 10u ? &CH32RV_ADC_SAMPTR2_AT(base) : &CH32RV_ADC_SAMPTR1_AT(base);
    const uint32_t shift = (channel < 10u ? channel : channel - 10u) * 3u;
    const uint32_t saved_smp = *samptr, saved_ctlr2 = CH32RV_ADC_CTLR2_AT(base);
    *samptr = saved_smp & ~(7u << shift);
    CH32RV_ADC_CTLR2_AT(base) = saved_ctlr2 & ~CH32RV_ADC_CTLR2_EXTTRIG;
    CH32RV_ADC_CTLR1_AT(base) |= CH32RV_TKEY_CTLR1;
    CH32RV_ADC_RSQR1_AT(base) = 0;
    CH32RV_ADC_RSQR3_AT(base) = channel;
    CH32RV_REG32(base + 0x3Cu) = ch32rv_tkey_charge;
    CH32RV_ADC_RDATAR_AT(base) = CH32RV_TKEY_DISCHARGE;   /* starts it */
    while ((CH32RV_ADC_STATR_AT(base) & CH32RV_ADC_STATR_EOC) == 0u) {
    }
    const uint32_t full = (1u << CH32RV_ADC_BITS) - 1u;
    const uint32_t count = CH32RV_ADC_RDATAR_AT(base) & full;
    CH32RV_ADC_CTLR1_AT(base) &= ~CH32RV_TKEY_CTLR1;      /* analogRead() again */
    CH32RV_ADC_CTLR2_AT(base) = saved_ctlr2;
    *samptr = saved_smp;
    /* Turned over, so that a finger raises it as on V002-V005: a firm touch
     * lowers the count itself by about 30 % of full scale (CH32X035F8U6,
     * 2026-12-04; a finger coming close or leaving raised it by up to 10 %). */
    return (uint16_t)(full - count);
#elif defined(CH32RV_TKEY_CS) && defined(NUM_ANALOG_INPUTS)
    uint8_t index = 0;
    const uint32_t channel = ch32rv_adc_prepare((pin_size_t)pin, &index);
    if (channel == NOT_AN_ANALOG_PIN || index != 0u || channel > 15u) {
        return 0;
    }
    const uint32_t base = CH32RV_ADC_BASE(0);
    volatile uint32_t *samptr = channel < 10u ? &CH32RV_ADC_SAMPTR2_AT(base) : &CH32RV_ADC_SAMPTR1_AT(base);
    const uint32_t shift = (channel < 10u ? channel : channel - 10u) * 3u;
    const uint32_t saved_smp = *samptr, saved_ctlr2 = CH32RV_ADC_CTLR2_AT(base);
    *samptr = saved_smp & ~(7u << shift);
    CH32RV_ADC_RSQR1_AT(base) = 0;
    CH32RV_ADC_RSQR3_AT(base) = channel;
    /* EXTSEL 110 (the TKEY trigger), EXTTRIG, REGUSEL */
    CH32RV_ADC_CTLR2_AT(base) = (saved_ctlr2 & ~(7u << 17)) | (6u << 17) | (1u << 20) | (1u << 25);
    const uint32_t charge = ch32rv_tkey_charge > 0x7FFu ? 0x7FFu : ch32rv_tkey_charge;
    CH32RV_REG32(CH32RV_TKEY_BASE + 0x60u) = 1u << (4u + channel);   /* CAP_CFG: SELCS */
    CH32RV_REG32(CH32RV_TKEY_BASE + 0x5Cu) = 3u << 13;               /* TRANS_CFG: switching 8 clocks */
    CH32RV_REG32(CH32RV_TKEY_BASE + 0x68u) = charge << 16 | 0x1FFu;  /* CDCC: charge, discharge */
    CH32RV_REG32(CH32RV_TKEY_BASE + 0x58u) = (1u << 3) | (1u << 2) | 1u;   /* CHSEL, MODE (current source), TKEN */
    (void)CH32RV_ADC_RDATAR_AT(base);                                /* EOC cleared */
    CH32RV_REG32(CH32RV_TKEY_BASE + 0x58u) |= 1u << 8;               /* TKACT */
    uint32_t value = 0;
    bool done = false;
    const uint32_t start = micros();
    while (micros() - start < 1000u) {
        if (CH32RV_ADC_STATR_AT(base) & CH32RV_ADC_STATR_EOC) {
            value = CH32RV_ADC_RDATAR_AT(base) & ((1u << CH32RV_ADC_BITS) - 1u);
            done = true;
            break;
        }
    }
    CH32RV_REG32(CH32RV_TKEY_BASE + 0x58u) = 0;                       /* off: the ADC selects again */
    CH32RV_ADC_CTLR2_AT(base) = saved_ctlr2;
    *samptr = saved_smp;
    return done ? (uint16_t)(((1u << CH32RV_ADC_BITS) - 1u) - value) : 0;
#elif defined(CH32RV_TKEY_V) && defined(NUM_ANALOG_INPUTS)
    uint8_t index = 0;
    const uint32_t channel = ch32rv_adc_prepare((pin_size_t)pin, &index);
    if (channel == NOT_AN_ANALOG_PIN || index != 0u || channel > 15u) {
        return 0;
    }
    const uint32_t base = CH32RV_ADC_BASE(0);
    const uint32_t saved_ctlr1 = CH32RV_ADC_CTLR1_AT(base), saved_rsqr3 = CH32RV_ADC_RSQR3_AT(base);
    const uint32_t ctlr1 = (saved_ctlr1 & 0x00FFFFFFu) | CH32RV_TKEY_V_CTLR | (1u << 24);
    CH32RV_ADC_CTLR1_AT(base) = ctlr1 | (1u << 27);       /* on, TKIF cleared */
    CH32RV_ADC_RSQR3_AT(base) = channel;                  /* starts a period */
    uint32_t count = 0x8000u;
    const uint32_t start = micros();
    while (micros() - start < 3000u) {                    /* one period is 500 us */
        if (CH32RV_ADC_CTLR1_AT(base) & (1u << 27)) {
            count = CH32RV_ADC_RDATAR_AT(base) & 0xFFFFu;
            break;
        }
    }
    CH32RV_ADC_CTLR1_AT(base) = saved_ctlr1 | (1u << 27); /* off: analogRead() again */
    CH32RV_ADC_CTLR1_AT(base) = saved_ctlr1;
    CH32RV_ADC_RSQR3_AT(base) = saved_rsqr3;
    if (count & 0x8000u) {
        return 0;                                         /* no valid count */
    }
    return (uint16_t)(0x3FFFu - (count & 0x3FFFu));
#elif defined(CH32RV_TOUCH_SLOPE) && defined(NUM_ANALOG_INPUTS)
    uint8_t index = 0;
    const uint32_t channel = ch32rv_adc_prepare((pin_size_t)pin, &index);   /* the pad: an analog input */
    if (channel == NOT_AN_ANALOG_PIN || channel > 9u) {
        return 0;
    }
    const pin_size_t p = CH32RV_PIN_RESOLVE((pin_size_t)pin);
    const uint8_t port = (uint8_t)CH32RV_PIN_PORT(p), bit = (uint8_t)CH32RV_PIN_BIT(p);
    const uint32_t base = CH32RV_ADC_BASE(index), shift = channel * 3u;
    const uint32_t saved_smp = CH32RV_ADC_SAMPTR2_AT(base), was_high = CH32RV_GPIO_OUTDR(port) & (1u << bit);
    CH32RV_ADC_SAMPTR2_AT(base) = (saved_smp & ~(7u << shift)) | ((uint32_t)CH32RV_TOUCH_SMP << shift);
    CH32RV_ADC_RSQR1_AT(base) = 0;
    CH32RV_ADC_RSQR3_AT(base) = channel;
    const uint32_t n = ch32rv_touch_samples;
    uint32_t rise, fall;
    ch32rv_touch_sums(base, port, bit, n, &rise, &fall);
    CH32RV_ADC_SAMPTR2_AT(base) = saved_smp;
    ch32rv_gpio_write_config(port, bit, CH32RV_GPIO_CFG_IN_ANALOG);
    CH32RV_GPIO_BSHR(port) = was_high ? 1u << bit : 1u << (bit + 16u);
    /* Rising sum turned over (full scale less it) plus the falling one, in
     * units of 16 samples' sum: 0 to 16 x full scale, larger with a finger. */
    const uint32_t full = (1u << CH32RV_ADC_BITS) - 1u;
    return (uint16_t)(((n * full - rise + fall) * 8u) / n);   /* n <= 1024: fits 32 bits */
#else
    (void)pin;
    return 0;
#endif
}

CH32RV_ADC_ENTRY int analogRead(pin_size_t pin)
{
    CH32RV_ADC_KEEP();
#ifdef NUM_ANALOG_INPUTS
    uint8_t index = 0;
    const uint32_t channel = ch32rv_adc_prepare(pin, &index);
    if (channel == NOT_AN_ANALOG_PIN) {
        return 0;
    }
    return (int)ch32rv_adc_scale(ch32rv_adc_convert_raw(CH32RV_ADC_BASE(index), channel));
#else
    (void)pin;
    return 0;
#endif
}

CH32RV_ADC_ENTRY int analogReadCalibrated(pin_size_t pin)
{
    CH32RV_ADC_KEEP();
#ifdef NUM_ANALOG_INPUTS
    uint8_t index = 0;
    const uint32_t channel = ch32rv_adc_prepare(pin, &index);
    if (channel == NOT_AN_ANALOG_PIN) {
        return 0;
    }
    return (int)ch32rv_adc_scale(ch32rv_adc_convert(CH32RV_ADC_BASE(index), channel));
#else
    (void)pin;
    return 0;
#endif
}
