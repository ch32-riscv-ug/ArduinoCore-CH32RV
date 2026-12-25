/* CH32RVLogicCapture's deeper ring (startRing() / readBlock()): its own file and its own state, so a sketch that
 * does not use it pays nothing - not even in the object (CH32V003 has 2 KB of RAM: CH32RVLogicCapture.h). One
 * capture runs at a time (one timer and DMA channel), so one ring is enough. */
#include "CH32RVLogicCapture.h"

#if CH32RV_LOGIC_CAPTURE

static uint16_t *ringBuffer;
static uint32_t ringBlock;       /* samples in a block */
static uint8_t ringBlocks;
static uint8_t ringNext;         /* the block readBlock() hands over next */
static uint32_t ringTaken;       /* samplesWritten() at the start of that block; wraps with it */
static uint32_t ringSkipped;

bool CH32RVLogicCapture::startRing(uint16_t *buffer, uint32_t samples, uint8_t blocks)
{
    if (blocks < 2u || blocks > 16u || samples == 0u || samples % (2u * blocks) != 0u) {
        log_e("CH32RVLogicCapture: startRing() needs 2 to 16 blocks of an even size");
        return false;
    }
    if (_backend) {
        stop();
        if (!_backend->start(*this, buffer, samples, blocks)) {
            return false;
        }
    } else if (!startContinuous(buffer, samples)) {
        return false;
    }
    ringBuffer = buffer;
    ringBlocks = blocks;
    ringBlock = samples / blocks;
    ringNext = 0;
    ringTaken = 0;
    ringSkipped = 0;
    return true;
}

const uint16_t *CH32RVLogicCapture::readBlock()
{
    if (!ringBuffer || !_running) {
        return nullptr;
    }
    /* Blocks written whole and not handed over yet. The difference, not the total: samplesWritten() wraps. */
    const uint32_t full = (samplesWritten() - ringTaken) / ringBlock;
    /* The block being written is gone for the reader, and so is everything a whole ring behind it. */
    if (full >= ringBlocks) {
        const uint32_t skip = full - (uint32_t)(ringBlocks - 1u);
        ringSkipped += skip;
        ringNext = (uint8_t)((ringNext + skip) % ringBlocks);
        ringTaken += skip * ringBlock;
    }
    if (full == 0u) {
        if (_backend) {
            if (const uint32_t lost = _backend->recover(*this)) {   /* it starts again at the first block */
                ringSkipped += lost;
                ringTaken += lost * ringBlock;
                ringNext = 0;
            }
        }
        return nullptr;
    }
    const uint16_t *block = ringBuffer + ringNext * ringBlock;
    ringNext = (uint8_t)((ringNext + 1u) % ringBlocks);
    ringTaken += ringBlock;
    __asm__ volatile("fence rw, rw" ::: "memory");      /* the DMA wrote it: no stale copy */
    return block;
}

uint32_t CH32RVLogicCapture::blockSamples() const
{
    return ringBlock;
}

uint32_t CH32RVLogicCapture::blockOverruns() const
{
    return ringSkipped;
}

#endif
