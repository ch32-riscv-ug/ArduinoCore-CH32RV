/* Memory-to-memory transfers by a DMA channel: a copy or a fill, waiting for it or running in the background while
 * the CPU does other work, with a callback when it ends.
 *
 *     CH32RVDma dma;
 *     dma.begin();                        // a free channel of its own
 *     dma.copy(dst, src, n);              // waits
 *     dma.onDone(done);                   // done() in the channel's interrupt after each background job
 *     dma.copyAsync(dst, src, n);         // returns at once; busy() / wait()
 *     dma.fill(dst, 0, n);                // n bytes of one value
 *
 * begin() takes a channel nothing holds (ch32rv_dma_claim()) whose interrupt nothing links a handler for
 * (ch32rv_irq_attach()), from the last channel down: the first channels are the ones the peripherals' fixed requests
 * (Serial's DMA buffers, CH32RVAdcStream, SD_MMC) are on. Each transfer moves words when both addresses and the
 * length are multiples of 4, halfwords for multiples of 2, else bytes; a long one goes in parts of 65535 units, the
 * next started from the interrupt. The CPU's own memcpy() is faster on the fast cores (a 4 KiB copy: X035 218 us by
 * memcpy against 140 us by DMA, V203 24 against 44, H417 28 against 53): a DMA copy pays when the CPU
 * has other work meanwhile.
 *
 * A peripheral's request instead (beginRequest(): the variant's CH32RV_<PERIPHERAL>_DMA_<REQUEST> lines -
 * CH32RV_TIM2_DMA_UP, CH32RV_SPI1_DMA_RX, CH32RV_SERIAL1_DMA_TX ...): the channel that request reaches, and one unit
 * moved each time the peripheral asks - which it does once its own DMA enable is set (a timer's UDE, a USART's
 * DMAR), the sketch's to set. startCircular() goes round a buffer in memory, onHalf() / onDone() and halvesFilled()
 * telling each half as it fills (or empties); startOnce() goes through it once. The direction follows the addresses:
 * the one in the peripherals' space (0x40000000 ..) is the peripheral's end.
 *
 *     static uint32_t ring[64];
 *     dma.beginRequest(CH32RV_TIM2_DMA_UP);
 *     dma.startCircular(ring, &SOME_REGISTER, 64, 4);   // a word each update, round and round
 *     if (dma.halvesFilled() != seen) { ... }           // or onHalf() / onDone() */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <Arduino.h>
#include <CH32RVCallback.h>

#include "internal/ch32rv_dma.h"

class CH32RVDma {
public:
    /* A function, or a lambda capturing at most two pointers (CH32RVCallback.h). */
    typedef CH32RVCallback<void()> Callback;

    bool begin();
    /* The channel `line` reaches (a CH32RV_..._DMA_... line of the variant), for that peripheral's requests: false
     * while another user holds the channel or links its interrupt. */
    bool beginRequest(const ch32rv_dma_line_t &line);
    void end();
    bool isAttached() const { return _index >= 0; }
    /* DMA block and channel begin() took (0 before). */
    uint8_t dma() const;
    uint8_t channel() const;

    /* false (nothing moved) before begin(), while a job runs, for 0 bytes, or on a beginRequest() channel. */
    bool copy(void *dst, const void *src, size_t bytes);
    bool copyAsync(void *dst, const void *src, size_t bytes);
    bool fill(void *dst, uint8_t value, size_t bytes);
    bool fillAsync(void *dst, uint8_t value, size_t bytes);

    /* After beginRequest(): `count` units of `width` bytes (1, 2 or 4) between the peripheral's register and a
     * buffer in RAM, one each request - round and round (startCircular(), until abort()) or once (startOnce()).
     * False before beginRequest(), while a job runs, for a count of 0 or over 65535, a width not 1 / 2 / 4, or
     * when neither address or both are a peripheral's. */
    bool startCircular(volatile void *dst, const volatile void *src, uint16_t count, uint8_t width);
    bool startOnce(volatile void *dst, const volatile void *src, uint16_t count, uint8_t width);

    /* Called in the channel's interrupt when a background job (copyAsync() / fillAsync()) ends, or each time a
     * request transfer reaches the buffer's end; nullptr for none. */
    void onDone(Callback cb);
    /* Called in the channel's interrupt each time a request transfer reaches the buffer's middle. */
    void onHalf(Callback cb);
    /* Halves of the buffer a request transfer has filled (or emptied) since its start. */
    uint32_t halvesFilled() const { return _halves; }
    bool busy() const { return _left != 0u || _running; }
    /* Until the job ends (it is driven from here too when interrupts are masked); at once for startCircular(). */
    void wait();
    /* Stops a job; what it moved stays. */
    void abort();

private:
    friend struct CH32RVDmaIrq;   /* the channel's interrupt, CH32RVDma.cpp */
    void service();
    bool start(void *dst, const void *src, size_t bytes, bool fill, uint8_t value);
    bool run(void *dst, const void *src, size_t bytes, bool fill, uint8_t value);
    void next();
    bool request(volatile void *dst, const volatile void *src, uint16_t count, uint8_t width, bool circular);
    const ch32rv_dma_line_t *line() const;

    int8_t _index = -1;             /* into the variant's CH32RV_DMA_CHANNELS */
    volatile bool _running = false; /* a part is on the channel */
    volatile size_t _left = 0;      /* units after the running part */
    uint32_t _dst = 0, _src = 0;    /* the next part's addresses */
    uint8_t _unit = 1;              /* bytes a unit */
    bool _fill = false;
    uint32_t _pattern = 0;          /* the fill's value, in every byte */
    Callback _cb;
    Callback _half;
    bool _requested = false;        /* the channel is beginRequest()'s */
    bool _circular = false;
    volatile uint32_t _halves = 0;
};
