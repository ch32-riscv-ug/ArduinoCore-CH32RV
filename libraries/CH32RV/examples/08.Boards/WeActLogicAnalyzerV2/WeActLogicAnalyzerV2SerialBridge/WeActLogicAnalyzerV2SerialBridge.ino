// en: A USB-serial adapter on the WeAct Logic Analyzer V2: D13 is TX, D14 RX, at the IO level KEY picks (3.3, 2.5,
// en: 1.8 or 1.2 V), so it talks to a 1.8 V or 1.2 V target with no level shifter. The baud rate, data bits, parity and
// en: stop bits follow what the terminal sets.
// ja: WeAct Logic Analyzer V2でUSBシリアル変換器。D13がTX、D14がRXで、KEYで選んだIO電圧(3.3、2.5、1.8、1.2 V)で
// ja: 動くので、1.8 Vや1.2 Vの相手にもレベル変換なしでつなげる。ボーレート・データビット・パリティ・ストップビットは
// ja: 端末の設定に従う。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: WEACT_LA_V2 */

#include <CH32RV.h>
#include <CH32RVUsbDevice.h>

#ifndef CH32RV_WEACT_CONFIG_ADDR
#error "Pick the board WeAct Logic Analyzer V2"
#endif

CH32RVUsbDevice device;
CH32RVUsbDeviceCdcSerial usb(device, "WeAct LA V2 Serial");

// en: A hardware serial port on D13 (TX, PA13) and D14 (RX, PA14): begin() with the pins picks the USART that reaches
// en: them (USART3).
// ja: D13(TX、PA13)とD14(RX、PA14)のハードウェアのシリアル。begin()に端子を渡すと、そこに届くUSART(USART3)を選ぶ。
auto &target = Serial1;
static void targetBegin(unsigned long baud, uint16_t config)
{
    target.begin(baud, config, D14, D13);
}

// en: The IO levels and their colours, as in WeActLogicAnalyzerV2Basic.
// ja: IO電圧とその色。WeActLogicAnalyzerV2Basicと同じ。
struct Level {
    uint16_t mv;
    uint8_t r, g, b;
};
static const Level kLevels[] = {{3300, 128, 128, 0}, {2500, 128, 64, 0}, {1800, 128, 0, 128}, {1200, 128, 0, 0}};
static uint8_t level;

// en: The RGB LED: the level's colour, dim, while idle; green for 30 ms after bytes go out on D13, blue after bytes
// en: come in on D14.
// ja: RGB LED: 休みは電圧の色で暗く。D13から送ると30 ms緑、D14に届くと30 ms青。
static uint32_t sentAt, receivedAt;
static void ledProcess()
{
    static uint32_t last;
    static uint8_t shown = 0xFF;
    if (millis() - last < 10) {
        return;
    }
    last = millis();
    const bool tx = millis() - sentAt < 30, rx = millis() - receivedAt < 30;
    const uint8_t state = (uint8_t)(tx | (rx << 1)) | (uint8_t)(level << 2);
    if (state == shown) {
        return;
    }
    shown = state;
    if (tx || rx) {
        rgbLedWrite(PIN_RGB_LED, 0, tx ? 40 : 0, rx ? 40 : 0);
    } else {
        const Level &l = kLevels[level];
        rgbLedWrite(PIN_RGB_LED, l.r / 16, l.g / 16, l.b / 16);
    }
}

// en: The terminal's line coding as a HardwareSerial config: 5-8 data bits, none / odd / even / mark parity, 1 or 2
// en: stop bits (1.5 is taken as 2; space parity as none).
// ja: 端末の設定をHardwareSerialの設定に直す: データ5〜8ビット、パリティなし・奇数・偶数・マーク、ストップ1か2ビット
// ja: (1.5は2、スペースのパリティはなしとして扱う)。
static uint16_t configOf(const CH32RVUsbDeviceCdcLineCoding &c)
{
    static const uint16_t data[] = {SERIAL_DATA_5, SERIAL_DATA_6, SERIAL_DATA_7, SERIAL_DATA_8};
    static const uint16_t parity[] = {SERIAL_PARITY_NONE, SERIAL_PARITY_ODD, SERIAL_PARITY_EVEN, SERIAL_PARITY_MARK,
                                      SERIAL_PARITY_NONE};
    const uint16_t d = (c.dataBits >= 5 && c.dataBits <= 8) ? data[c.dataBits - 5] : SERIAL_DATA_8;
    const uint16_t p = c.parity <= 4 ? parity[c.parity] : SERIAL_PARITY_NONE;
    const uint16_t s = c.stopBits == 0 ? SERIAL_STOP_BIT_1 : SERIAL_STOP_BIT_2;
    return d | p | s;
}

static void applyLineCoding(const CH32RVUsbDeviceCdcLineCoding &c)
{
    // en: 1200 bps is the IDE's request for the IAP (the board resets): nothing to set.
    // ja: 1200 bpsはIDEのIAPへの頼み(ボードがリセットする)。設定することはない。
    if (c.baud == 1200 || c.baud == 0) {
        return;
    }
    target.end();
    targetBegin(c.baud, configOf(c));
}

void setup()
{
    usb.onLineCoding(applyLineCoding);
    usb.begin(115200);
    device.begin();
    CH32RV.setVio18Millivolts(kLevels[level].mv);
    targetBegin(115200, SERIAL_8N1);
    pinMode(PIN_BUTTON, INPUT_PULLDOWN);
}

void loop()
{
    // en: Both ways, as much as the other side takes at once.
    // ja: 両方向に、相手がすぐ受け取れるだけ送る。
    uint8_t chunk[64];
    size_t n = (size_t)min(usb.available(), target.availableForWrite());
    if (n > sizeof chunk) {
        n = sizeof chunk;
    }
    if (n) {
        target.write(chunk, usb.readBytes(chunk, n));
        sentAt = millis();
    }
    n = (size_t)min(target.available(), usb.availableForWrite());
    if (n > sizeof chunk) {
        n = sizeof chunk;
    }
    if (n) {
        usb.write(chunk, target.readBytes(chunk, n));
        receivedAt = millis();
    }

    // en: KEY: the next IO level; the terminals change at once.
    // ja: KEY: 次のIO電圧。端子はすぐ変わる。
    static bool pressed;
    static uint32_t edgeAt;
    const bool now = digitalRead(PIN_BUTTON) == HIGH;
    if (now != pressed && millis() - edgeAt >= 50) {
        edgeAt = millis();
        pressed = now;
        if (pressed) {
            level = (level + 1) % (sizeof kLevels / sizeof kLevels[0]);
            CH32RV.setVio18Millivolts(kLevels[level].mv);
        }
    }
    ledProcess();
}
