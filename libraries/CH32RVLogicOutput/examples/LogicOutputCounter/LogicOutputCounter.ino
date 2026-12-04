// en: A 4-bit counter on PC0-PC3, sent by DMA at a timer's pace: PC0 is a square at half the sample rate, PC1 at a
//     quarter, and so on. The buffer goes round and round; loop() refills each half as it goes out.
// ja: PC0〜PC3に4ビットのカウンターを、タイマーの周期でDMAで出す。PC0はサンプルの速さの半分、PC1は4分の1…の矩形波。
//     バッファーをぐるぐる回し、出ていった半分をloop()が詰め直す。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: PC0, PC1, PC2, PC3 */

#include <CH32RVLogicOutput.h>

// en: The port and the pins it drives (bit n = PCn); nothing else on the port moves.
// ja: ポートと、動かす端子（bit n = PCn）。ポートのほかの端子は動かさない。
static const CH32RVLogicPort PORT = CH32RVLogicPort::C;
static const uint16_t PINS = 0x000F;
static const uint32_t RATE = 1000;          // en: samples a second / ja: 1秒あたりのサンプル数

CH32RVLogicOutput out;
static uint32_t buffer[64];                 // en: two halves of 32 / ja: 32ずつの半分2つ
static uint8_t next;

void setup()
{
    Serial.begin(115200);
    if (!out.begin(PORT, RATE, PINS)) {
        Serial.println("begin() failed: the timer or the DMA channel is in use");
        return;
    }
    // en: Each sample is a word for the port's set / reset register: sample() makes it from a value.
    // ja: サンプルはポートのセット / リセットのレジスターに書く語。sample()が値から作る。
    for (uint32_t i = 0; i < 64; i++) {
        buffer[i] = out.sample(next++);
    }
    out.startContinuous(buffer, 64);
    Serial.print("rate ");
    Serial.println(out.sampleRate());
}

void loop()
{
    // en: The half that has just gone out: fill it before the DMA comes back to it.
    // ja: 出ていったばかりの半分。DMAが戻ってくる前に詰める。
    if (uint32_t *half = out.writeBuffer()) {
        for (uint32_t i = 0; i < 32; i++) {
            half[i] = out.sample(next++);
        }
    }
    static uint32_t said;
    if (millis() - said >= 1000) {
        said = millis();
        Serial.print("halves ");
        Serial.print(out.halvesSent());
        Serial.print(", late ");
        Serial.println(out.underruns());    // en: halves sent again before they were refilled / ja: 詰める前にまた出た半分
    }
}
