/* CH32RV.waitForPin(): on its own, since it brings EXTI's routing in
 * (wiring_interrupts.c) and ch32rv_pin_wait.c. */
#include "CH32RVSystem.h"

#include "Arduino.h"
#include "internal/ch32rv_power.h"

namespace arduino {

bool CH32RVSystem::waitForPin(int pin, PinStatus mode, uint32_t timeout_ms)
{
    return ch32rv_pin_wait(pin, (int)mode, timeout_ms) != 0;
}

}  // namespace arduino
