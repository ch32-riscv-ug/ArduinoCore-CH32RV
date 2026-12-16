// en: The WeAct Logic Analyzer V2 as a board of its own, in its slot 2 beside WeAct's firmware: KEY picks the
// en: terminals' IO level (kept in the flash) and, held, starts the next slot; the RGB LED breathes in the level's
// en: colour, D0 toggles, and the USB-C port prints what the board is doing.
// ja: WeAct Logic Analyzer V2を1枚のボードとして使う。WeActのファームを残したままスロット2で動く。KEYで端子の
// ja: IO電圧を選び(flashに残す)、長押しで次のスロットを起動する。RGB LEDが電圧の色で明滅し、D0が反転し、USB-Cの口に
// ja: 状態を出す。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: WEACT_LA_V2 */

#include <CH32RV.h>
#include <CH32RVUsbDevice.h>
#include <ch32rv_flash.h>

#ifndef CH32RV_WEACT_CONFIG_ADDR
#error "Pick the board WeAct Logic Analyzer V2"
#endif

CH32RVUsbDevice device;
// en: The USB-C port. A 1200 bps open (the IDE's upload) sends the board to WeAct's IAP, which writes the next sketch.
// ja: USB-Cの口。1200 bpsで開くと(IDEの書き込み)WeActのIAPに入り、IAPが次のスケッチを書く。
CH32RVUsbDeviceCdcSerial usb(device, "WeAct LA V2");

// en: The four IO levels of WeAct's firmware and their colours (R, G, B).
// ja: WeActのファームと同じ4つのIO電圧と、その色(R, G, B)。
struct Level {
    uint16_t mv;
    uint8_t r, g, b;
};
static const Level kLevels[] = {
    {3300, 128, 128, 0},  // en: yellow / ja: 黄
    {2500, 128, 64, 0},   // en: orange / ja: 橙
    {1800, 128, 0, 128},  // en: magenta / ja: 赤紫
    {1200, 128, 0, 0},    // en: red / ja: 赤
};
static const uint8_t kLevelCount = sizeof kLevels / sizeof kLevels[0];
static uint8_t level;

// en: The level kept in the flash: one unit at the end of this sketch's slot, written 3 s after the last change.
// ja: flashに残す電圧。このスケッチのスロットの末尾の1単位に、最後の変更から3秒後に書く。
struct Saved {
    uint16_t version, mv;
};
static const uint16_t kVersion = 1;
CH32RV_FLASH_STORE(Saved, saved);
static uint32_t changedAt;
static bool dirty;

// en: WeAct's settings, read only: the newest record of a key (see CH32RV_WEACT_CONFIG_ADDR in the variant).
// ja: WeActの設定(読むだけ): あるキーのいちばん新しい記録(バリアントのCH32RV_WEACT_CONFIG_ADDRを参照)。
static uint16_t crc16(const uint8_t *p, size_t n)
{
    uint16_t c = 0xFFFF;
    while (n--) {
        c ^= (uint16_t)(*p++) << 8;
        for (int i = 0; i < 8; i++) {
            c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
        }
    }
    return c;
}

static bool weactSetting(uint32_t key, uint32_t &value)
{
    // en: The erase page is 8 KiB or 4 KiB (FLASH_CFGR0 bit 28); the records span two of them.
    // ja: 消去のページは8 KiBか4 KiB(FLASH_CFGR0のbit 28)。記録はその2ページにわたる。
    const uint32_t page = (*(volatile uint32_t *)0x4002202Cu & (1u << 28)) ? 8192u : 4096u;
    uint32_t best = 0;
    bool found = false;
    for (uint32_t a = CH32RV_WEACT_CONFIG_ADDR; a < CH32RV_WEACT_CONFIG_ADDR + 2 * page; a += 16) {
        const uint32_t *w = (const uint32_t *)a;
        if ((w[0] >> 16) != 0xE2A5 || w[1] != key) {
            continue;
        }
        const uint16_t c = crc16((const uint8_t *)w, 12);
        if (w[3] != (((uint32_t)(uint16_t)~c << 16) | c)) {
            continue;
        }
        const uint32_t seq = w[0] & 0xFFFF;
        if (!found || seq > best) {
            best = seq;
            value = w[2];
            found = true;
        }
    }
    return found;
}

static uint8_t nearestLevel(uint32_t mv)
{
    uint8_t best = 0;
    for (uint8_t i = 1; i < kLevelCount; i++) {
        if (abs((int)kLevels[i].mv - (int)mv) < abs((int)kLevels[best].mv - (int)mv)) {
            best = i;
        }
    }
    return best;
}

static void setLevel(uint8_t i, bool save)
{
    level = i;
    // en: On this board VIO18 - the supply of D0-D15 - comes from a regulator that DAC2 (PA5) sets; the core drives it.
    // ja: この板ではVIO18(D0〜D15の電源)はDAC2(PA5)が決めるレギュレーターから来る。コアがそれを動かす。
    CH32RV.setVio18Millivolts(kLevels[i].mv);
    if (save) {
        dirty = true;
        changedAt = millis();
    }
}

static void saveLevelWhenIdle()
{
    if (!dirty || millis() - changedAt < 3000) {
        return;
    }
    dirty = false;
    const Saved s = {kVersion, kLevels[level].mv};
    Saved old;
    CH32RV_FLASH_READ(saved, &old);
    if (memcmp(&old, &s, sizeof s) != 0) {
        CH32RV_FLASH_WRITE(saved, &s);
    }
}

// en: The WS2812 sits behind an inverting stage; the variant says so, and rgbLedWrite() sends it upside down. A call
// en: takes 30 us with interrupts off.
// ja: WS2812は反転する段の先にある。バリアントがそれを宣言し、rgbLedWrite()が上下を逆にして送る。1回30 usで、その間は
// ja: 割り込みを止める。
static void ledShow(uint8_t r, uint8_t g, uint8_t b)
{
    rgbLedWrite(PIN_RGB_LED, r, g, b);
}

// en: Breathing between 4 % and 20 % of the colour, once every 2 s; white while KEY is held long enough.
// ja: 色の4 %から20 %の間を2秒ごとに明滅。KEYを十分長く押しているあいだは白。
static void ledProcess(bool keyLong)
{
    static uint32_t last;
    if (millis() - last < 20) {
        return;
    }
    last = millis();
    if (keyLong) {
        ledShow(26, 26, 26);
        return;
    }
    const uint32_t t = millis() % 2000;
    const uint32_t pct = 4 + 16 * (t < 1000 ? t : 2000 - t) / 1000;
    const Level &l = kLevels[level];
    ledShow(l.r * pct / 100, l.g * pct / 100, l.b * pct / 100);
}

// en: Long press: the next slot. The IAP takes the request from the top of the RAM after the reset and keeps it as
// en: the boot slot, as WeAct's own firmware does.
// ja: 長押しで次のスロットへ。IAPはリセット後にRAMの最上部から頼みを受け取り、起動するスロットとして覚える。WeActの
// ja: ファームと同じ。
static void startNextSlot()
{
    uint32_t slot = 2;
    weactSetting(0xFF000001u, slot);
    slot = (slot + 1) % CH32RV_WEACT_SLOT_COUNT;
    usb.printf("starting slot %lu\r\n", (unsigned long)slot);
    usb.flush();
    delay(100);
    *(volatile uint32_t *)CH32RV_WEACT_IAP_FLAG_ADDR = CH32RV_WEACT_SLOT_FLAG | slot;
    CH32RV.restart();
}

static void printInfo()
{
    uint32_t slot = 0, shared = 0;
    const bool hasSlot = weactSetting(0xFF000001u, slot);
    const bool hasShared = weactSetting(0x01000001u, shared);
    usb.printf("\r\n==== WeAct Logic Analyzer V2, slot 2 ====\r\n");
    usb.printf("CPU      : %lu MHz, up %lu s\r\n", (unsigned long)(F_CPU / 1000000), (unsigned long)(millis() / 1000));
    usb.printf("IO level : %u mV (VIO18, PA5's DAC)\r\n", (unsigned)CH32RV.getVio18Millivolts());
    usb.printf("boot slot: %s%lu (WeAct's settings)\r\n", hasSlot ? "" : "none, ", (unsigned long)slot);
    if (hasShared) {
        usb.printf("USB-serial app's level: %lu.%lu V\r\n", (unsigned long)(shared / 10), (unsigned long)(shared % 10));
    }
    usb.printf("KEY      : short = next IO level, 2 s = next slot\r\n");
    usb.printf("D0       : toggles every 500 ms\r\n");
}

void setup()
{
    usb.begin(115200);
    device.begin();

    // en: The level saved by this sketch; else the one WeAct's USB-serial app keeps; else 3.3 V.
    // ja: このスケッチが残した電圧。無ければWeActのUSBシリアルのアプリの電圧。それも無ければ3.3 V。
    Saved s;
    CH32RV_FLASH_READ(saved, &s);
    uint32_t shared;
    if (s.version == kVersion) {
        setLevel(nearestLevel(s.mv), false);
    } else if (weactSetting(0x01000001u, shared)) {
        setLevel(nearestLevel(shared * 100), false);
    } else {
        setLevel(0, false);
    }

    pinMode(PIN_BUTTON, INPUT_PULLDOWN);
    pinMode(D0, OUTPUT);
}

void loop()
{
    // en: KEY: 50 ms debounce; released before 2 s = short.
    // ja: KEY: 50 msのチャタリング除け。2秒より前に離せば短押し。
    static bool pressed;
    static uint32_t edgeAt, pressAt;
    const bool now = digitalRead(PIN_BUTTON) == HIGH;
    if (now != pressed && millis() - edgeAt >= 50) {
        edgeAt = millis();
        pressed = now;
        if (pressed) {
            pressAt = millis();
        } else if (millis() - pressAt >= 2000) {
            startNextSlot();
        } else {
            setLevel((level + 1) % kLevelCount, true);
            usb.printf("IO level %u mV\r\n", kLevels[level].mv);
        }
    }
    ledProcess(pressed && millis() - pressAt >= 2000);
    saveLevelWhenIdle();

    static uint32_t toggledAt;
    static bool d0;
    if (millis() - toggledAt >= 500) {
        toggledAt = millis();
        d0 = !d0;
        digitalWrite(D0, d0);
    }

    // en: A page every 2 s, and at once for any byte from the host.
    // ja: 2秒ごとに1ページ。ホストから何か届いたらすぐにも。
    static uint32_t infoAt;
    if (usb.available()) {
        while (usb.available()) {
            usb.read();
        }
        infoAt = 0;
    }
    if (infoAt == 0 || millis() - infoAt >= 2000) {
        infoAt = millis() | 1;
        printInfo();
    }
}
