#pragma once

#include <stddef.h>
#include <stdint.h>

namespace arduino {
class CH32RVSPIClass;
class SoftSPI;
}  // namespace arduino

/* Peripheral mode's code (SPI_HAS_PERIPHERAL_MODE, <SPI.h>), behind a pointer
 * the buses call through: SPIPeripheral.cpp sets it from
 * ch32rv_spi_peripheral_linked(), which only an SPISettings built with a bus
 * mode other than SPI_CONTROLLER calls (the ArduinoCore-API patch in
 * HardwareSPI.h). So a sketch that never asks for a peripheral links none of
 * it; nullptr until one does. */
struct CH32RVSPIPeripheralOps {
    void (*hw_mode)(arduino::CH32RVSPIClass &bus, bool on);
    uint8_t (*hw_transfer)(arduino::CH32RVSPIClass &bus, uint8_t data);
    void (*soft_mode)(arduino::SoftSPI &bus, bool on);
    void (*soft_block)(arduino::SoftSPI &bus, const uint8_t *tx, uint8_t *rx, size_t count);
};
extern const CH32RVSPIPeripheralOps *ch32rv_spi_peripheral;
