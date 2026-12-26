// en: Run the same function from flash and from RAM, and compare the time.
// ja: 同じ関数をフラッシュとRAMの両方で動かし、かかる時間を比べる。
// en: How to read the result: README.md.
// ja: 結果の見方: README.ja.md。

/* en: A CRC-32, one bit at a time: a loop of short instructions and branches.
 * ja: CRC-32を1ビットずつ計算する。短い命令と分岐の繰り返し。 */
static inline __attribute__((always_inline)) uint32_t crcOf(uint32_t bytes)
{
    uint32_t crc = 0xFFFFFFFF;
    for (uint32_t i = 0; i < bytes; i++) {
        crc ^= i & 0xFF;
        for (uint8_t bit = 0; bit < 8; bit++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : crc >> 1;
        }
    }
    return ~crc;
}

static __attribute__((noinline)) uint32_t crcFromFlash(uint32_t bytes)
{
    return crcOf(bytes);
}

/* en: This is all it takes: the start-up code copies the function to RAM.
 * ja: 付けるのはこれだけ。起動のときに、関数がRAMへ写される。 */
CH32RV_RAMFUNC static uint32_t crcFromRam(uint32_t bytes)
{
    return crcOf(bytes);
}

static void run(const char *name, uint32_t (*function)(uint32_t))
{
    const uint32_t started = micros();
    const uint32_t crc = function(4096);
    const uint32_t us = micros() - started;
    Serial.print(name);
    Serial.print(" at 0x");
    Serial.print((uint32_t)(uintptr_t)function, HEX);
    Serial.print(": ");
    Serial.print(us);
    Serial.print(" us, CRC ");
    Serial.println(crc, HEX);
}

void setup()
{
    Serial.begin(115200);
}

void loop()
{
    run("flash", crcFromFlash);
    run("RAM  ", crcFromRam);
    delay(2000);
}
