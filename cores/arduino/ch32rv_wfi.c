/* ch32rv_wfi_allowed() where WFI stops the bus masters (internal/ch32rv_wfi.h).
 * Linked only when CH32RV.idle() or CH32RV.waitForPin() is. */
#include "internal/ch32rv_wfi.h"

#include <stdint.h>

#include "pins_arduino.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_service.h"

#if defined(CH32RV_SERIES_CH32V003) || defined(CH32RV_SERIES_CH32V203) || defined(CH32RV_SERIES_CH32V208) || \
    defined(CH32RV_SERIES_CH32X033) || defined(CH32RV_SERIES_CH32X035) || defined(CH32RV_SERIES_CH32V303) || \
    defined(CH32RV_SERIES_CH32V305) || defined(CH32RV_SERIES_CH32V307) || defined(CH32RV_SERIES_CH32V317) || \
    defined(CH32RV_SERIES_CH32X305) || defined(CH32RV_SERIES_CH32X315)

#define CHANNEL_OFFSET(dma, channel, irqn, ch, flags, shift) (uint16_t)((ch) - CH32RV_AHB_BASE),

bool ch32rv_wfi_allowed(void)
{
    /* USB, USB PD and the network attach a service while they are begun, and
     * each has a DMA of its own. */
    if (ch32rv_services_any && ch32rv_services_any()) {
        return false;
    }
#ifdef CH32RV_DVP_BASE
    if (CH32RV_REG8(CH32RV_DVP_BASE) & 1u) {       /* CR0.ENABLE: its own DMA too */
        return false;
    }
#endif
    static const uint16_t channels[] = { CH32RV_DMA_CHANNELS(CHANNEL_OFFSET) };
    for (unsigned i = 0; i < sizeof channels / sizeof channels[0]; i++) {
        const uint32_t ch = CH32RV_AHB_BASE + channels[i];
        if ((CH32RV_REG32(ch) & 1u) && CH32RV_REG32(ch + 4u)) {    /* on, with something left to move */
            return false;
        }
    }
    return true;
}

#endif
