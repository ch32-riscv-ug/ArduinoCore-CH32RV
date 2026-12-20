/* CH32RVSPIClass::readBytes(): a block read by DMA, in its own file so only a
 * sketch that calls it carries the DMA code (transferAsync()'s, SPI.cpp). The
 * DMA sends 0xFF while it reads, so the end is the last byte's: the SPI's
 * receive-only mode was left out because its clock runs on until SPE goes
 * off, and the CPU cannot turn it off at the right byte under DMA (an
 * interrupt there clocks the target on). */
#include "SPI.h"

namespace {
/* Below this the DMA's setting up costs more than the byte loop saves. */
constexpr uint32_t READ_DMA_MIN = 16u;
}  // namespace

void CH32RVSPIClass::readBytes(uint8_t *out, uint32_t size)
{
    if (size >= READ_DMA_MIN && transferAsync(nullptr, out, size)) {
        while (!finishedAsync()) {
        }
        return;
    }
    transfer_block(nullptr, out, size);
}
