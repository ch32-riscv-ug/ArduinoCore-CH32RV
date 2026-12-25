/* CH32X305 / X315's four ADCs, each with its DMA channel and its interrupts
 * (internal/ch32rv_adc_run.h; the variant's CH32RV_ADC_UNITS). Empty on every
 * other series. */
#include "Arduino.h"
#include "internal/ch32rv_adc_run.h"

#if defined(CH32RV_ADC_MULTI)
const ch32rv_adc_unit_t ch32rv_adc_units[CH32RV_ADC_COUNT] = CH32RV_ADC_UNITS;
#endif
