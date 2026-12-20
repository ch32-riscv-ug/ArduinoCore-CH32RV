/* requires: CH32RV_DVP_PADS */
/*
 * DvpFrameInfo
 *
 * en: Frames from a camera sensor on the DVP: 160 x 60 pixels of RGB565 on 8
 *     data lines (320 PCLK cycles a row). Once a second the sketch takes a
 *     frame and prints whether it came whole, its row count, a checksum and
 *     the first row's first 16 bytes. The sensor's clock and registers are
 *     set up elsewhere (your code, over SCCB / I2C).
 * ja: DVP につないだカメラのセンサーからのフレーム。8 本のデータ線で RGB565 の
 *     160 x 60 画素（1 行 320 PCLK）。1 秒ごとに 1 フレームを取り、そろって
 *     来たか・行数・チェックサム・最初の行の先頭 16 バイトを表示します。センサーの
 *     クロックとレジスタの設定は別に（SCCB / I2C で）します。
 */
#include <CH32RVDvp.h>

constexpr uint16_t WIDTH = 160 * 2;   // PCLK cycles a row: 2 bytes a pixel
constexpr uint16_t HEIGHT = 60;

CH32RVDvp dvp;
alignas(32) static uint8_t frame[WIDTH * HEIGHT];   // WIDTH is a multiple of 32: rowStride() == WIDTH

void setup()
{
    Serial.begin(115200);
    delay(500);
    if (!dvp.begin(WIDTH, HEIGHT) || dvp.frameBytes() > sizeof frame) {
        Serial.println("begin() failed");
        while (true) {
            delay(1000);
        }
    }
    Serial.printf("%u x %u, %lu bytes a row\r\n", WIDTH, HEIGHT, (unsigned long)dvp.rowStride());
}

void loop()
{
    const bool ok = dvp.captureFrame(frame, 1000);
    uint32_t sum = 0;
    for (uint32_t i = 0; i < dvp.frameBytes(); i++) {
        sum += frame[i];
    }
    Serial.printf("%s rows %u sum %08lx:", ok ? "ok" : "--", dvp.rowsReceived(), (unsigned long)sum);
    for (int i = 0; i < 16; i++) {
        Serial.printf(" %02x", frame[i]);
    }
    Serial.println();
    delay(1000);
}
