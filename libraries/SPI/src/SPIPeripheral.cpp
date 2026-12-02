/* Peripheral mode (SPI_HAS_PERIPHERAL_MODE) linked on demand: an SPISettings
 * built with SPI_PERIPHERAL calls ch32rv_spi_peripheral_linked() (the
 * ArduinoCore-API patch in HardwareSPI.h), which hands the buses the code
 * below; a sketch that never builds one references neither, and links none of
 * it - the buses only test a pointer and a flag. */
#include "SPI.h"

namespace arduino {

struct CH32RVSPIPeripheralHooks {
    static const CH32RVSPIPeripheralOps ops;
};

const CH32RVSPIPeripheralOps CH32RVSPIPeripheralHooks::ops = {
    [](CH32RVSPIClass &bus, bool on) { bus.peripheral_mode(on); },
    [](CH32RVSPIClass &bus, uint8_t data) { return bus.peripheral_transfer(data); },
    [](SoftSPI &bus, bool on) { bus.peripheral_mode(on); },
    [](SoftSPI &bus, uint8_t data) { return bus.follow(data); },
    [](SoftSPI &bus, const uint8_t *tx, uint8_t *rx, size_t count) { bus.follow_block(tx, rx, count); },
};

}  // namespace arduino

namespace arduino {

void ch32rv_spi_peripheral_linked(void)
{
    ch32rv_spi_peripheral = &CH32RVSPIPeripheralHooks::ops;
}

}  // namespace arduino
