// en: Swap the UIAPduino Pro Micro's USB bootloader (the BOOT area, 0x1FFFF000, 1920 bytes) from the board alone.
// ja: UIAPduino Pro MicroのUSBのブートローダー（BOOT領域、0x1FFFF000、1920バイト）を、基板だけで入れ替える。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: UIAPDUINO_V003_V14 */

// en: The default below is image_softreboot, which lets the IDE upload with no RESET (while the running sketch drives
// en: SerialSoftUSB, which asks the bootloader in); the factory bootloader stays only after a RESET-pin reset. To go
// en: back to the factory one, pick image_factory.
// ja: 下の既定はimage_softreboot。IDEがRESETなしで書き込める（動いているスケッチがSerialSoftUSBを動かしていると
// ja: き。それがブートローダーに入るよう頼む）。出荷時のブートローダーはRESETの端子でのリセットでしか留まらない。
// ja: 出荷時のものに戻すならimage_factoryを選ぶ。
//
// en: Upload it the usual way (through the bootloader in place). At start it keeps the bootloader it replaces in
// en: the last flash pages (the first time only), writes the one chosen below and reads it back. Upload it again
// en: with IMAGE_BACKUP to put the kept one back.
// ja: いつもどおり（今のブートローダーで）書き込む。起動すると、置き換えるブートローダーをフラッシュの最後のページに
// ja: 控え（最初の1回だけ）、下で選んだものを書いて読み戻す。IMAGE_BACKUPで書き込み直すと、控えたものに戻す。
//
// en: The LED (LED_BUILTIN, PC0 = printed 2): a few short blinks, then off - the chosen one is in place; fast blinking - it failed (the
// en: reason on SerialSoftUSB). With a broken BOOT area, write a bootloader with a debug probe (bootloaders/uiapduino).
// ja: LED（LED_BUILTIN、PC0 = 印刷の2）: 短く数回点滅して消える - 選んだものになった。速い点滅 - 失敗（理由はSerialSoftUSBに出す）。
// ja: BOOT領域が壊れたら、デバッグプローブで書く（bootloaders/uiapduino）。
#include <SerialSoftUSB.h>
#include <ch32rv_flash.h>

#include "images.h"

// en: One of: image_softreboot (this core's: also stays when the application asks), image_factory (UIAP's V1.41, as
// en: shipped), image_anyreset (UIAP's modified V1.41: stays a while after any reset), image_rv003usb (rv003usb's own,
// en: 1209:b003: about 5 s after any reset), IMAGE_BACKUP (the kept one).
// ja: どれか1つ: image_softreboot（このコアのもの。アプリが頼んだときも留まる）、image_factory（UIAPの出荷時のV1.41）、
// ja: image_anyreset（UIAPの変更版V1.41。どのリセットの後もしばらく留まる）、image_rv003usb（rv003usbそのまま、1209:b003。
// ja: どのリセットの後も約5秒留まる）、IMAGE_BACKUP（控えたもの）。
#define IMAGE image_softreboot

// en: These images are the UIAPduino Pro Micro CH32V003 V1.4's: CH32V003 code for its BOOT area and its USB pins. A
// en: UIAPduino with another chip (V006 and later) has a BOOT area of another size and needs its own; written there,
// en: these would leave it with no USB bootloader. So any other board stops the build here.
// ja: これらの像はUIAPduino Pro Micro CH32V003 V1.4のもの: そのBOOT領域とUSBの端子のためのCH32V003のコード。ほかの石の
// ja: UIAPduino（V006以降）はBOOT領域の大きさが違い、自分の像が要る。そこへ書くとUSBのブートローダーが無くなるので、
// ja: ほかの板ではここでビルドを止める。
#if !defined(ARDUINO_UIAPDUINO_V003_V14)
#error "UIAPduinoBootloader holds the UIAPduino Pro Micro CH32V003 V1.4's bootloaders: pick that board"
#endif

// en: The board's LED (LED_BUILTIN: PC0, printed 2, on this board; High lights it).
// ja: 基板のLED（LED_BUILTIN: この板ではPC0、印刷の2。Highで点灯）。
#ifndef LED_BUILTIN
#error "the board names no LED_BUILTIN"
#endif
static const int LED_PIN = LED_BUILTIN;

static const uint32_t BOOT = 0x1FFFF000u;
static const unsigned WORDS = 480;   // 1920 bytes
// en: The replaced bootloader, kept against the end of flash (outside the uploaded image), and after it a page
// en: with a mark and the copy's CRC: an earlier sketch's leftovers there are not taken for a kept copy.
// ja: 置き換えたブートローダーの控え。フラッシュの最後（書き込むイメージの外）に置き、後ろの1ページに印と控えの
// ja: CRCを置く: 前のスケッチがそこに残したものを控えと取り違えない。
CH32RV_FLASH_STORE(kept, 1920 + 64);
static const uint32_t KEPT_MARK = 0x4B425355u;   // "USBK"

#define IMAGE_BACKUP ((const uint32_t *)kept)

// en: The flash controller (CH32V003 reference manual, FLASH): the keys, the 64-byte fast page erase and program.
// ja: フラッシュの制御（CH32V003のリファレンスマニュアルのFLASH）: 鍵、64バイトの高速ページ消去と書き込み。
#define REG(a) (*(volatile uint32_t *)(a))
static const uint32_t KEYR = 0x40022004u, STATR = 0x4002200Cu, CTLR = 0x40022010u, ADDR = 0x40022014u,
                      MODEKEYR = 0x40022024u, BOOT_MODEKEYR = 0x40022028u;
static const uint32_t KEY1 = 0x45670123u, KEY2 = 0xCDEF89ABu;

static bool idle()
{
    for (uint32_t n = 0x400000u; n; n--) {
        const uint32_t s = REG(STATR);
        if (s & 0x10u) {          // WRPRTERR
            return false;
        }
        if (!(s & 1u)) {          // BSY clear
            return true;
        }
    }
    return false;
}

// en: One 64-byte page of the BOOT area: erase, load the 16 words, program.
// ja: BOOT領域の64バイトのページ1枚: 消して、16語を入れて、書く。
static bool boot_page(uint32_t address, const uint32_t *words)
{
    REG(CTLR) |= 1u << 17;        // PAGE_ER (fast page erase)
    REG(ADDR) = address;
    REG(CTLR) |= 1u << 6;         // STRT
    bool ok = idle();
    REG(CTLR) &= ~(1u << 17);
    REG(CTLR) |= 1u << 16;        // PAGE_PG (fast page program)
    REG(CTLR) |= 1u << 19;        // BUF_RST
    ok = idle() && ok;
    for (unsigned i = 0; i < 16; i++) {
        REG(address + 4u * i) = words[i];
        REG(CTLR) |= 1u << 18;    // BUF_LOAD
        ok = idle() && ok;
    }
    REG(ADDR) = address;
    REG(CTLR) |= 1u << 6;         // STRT
    ok = idle() && ok;
    REG(CTLR) &= ~(1u << 16);
    return ok;
}

static unsigned differing(const uint32_t *image)
{
    unsigned n = 0;
    for (unsigned i = 0; i < WORDS; i++) {
        n += REG(BOOT + 4u * i) != image[i];
    }
    return n;
}

static uint32_t crc32(const uint8_t *p, unsigned n)
{
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
    }
    return ~c;
}

static bool kept_present()
{
    const volatile uint32_t *tail = (const volatile uint32_t *)(kept + 1920);
    return tail[0] == KEPT_MARK && tail[1] == crc32(kept, 1920);
}

static const char *swap()
{
    const uint32_t *image = IMAGE;
    if (image == IMAGE_BACKUP && !kept_present()) {
        return "nothing kept to put back";
    }
    if (!differing(image)) {
        return nullptr;                                      // already there
    }
    if (image != IMAGE_BACKUP && !kept_present()) {          // keep the one in place, once
        for (unsigned p = 0; p < WORDS / 16; p++) {
            if (!ch32rv_flash_rewrite_page(CH32RV_FLASH_OFFSET(kept) + 64u * p,
                                           (const uint32_t *)(BOOT + 64u * p))) {
                return "keeping the current bootloader failed";
            }
        }
        if (memcmp((const void *)kept, (const void *)BOOT, 1920) != 0) {
            return "the kept copy does not read back equal";
        }
        uint32_t tail[16];
        for (unsigned i = 0; i < 16; i++) {
            tail[i] = CH32RV_FLASH_ERASED_WORD;
        }
        tail[0] = KEPT_MARK;
        tail[1] = crc32(kept, 1920);
        if (!ch32rv_flash_rewrite_page(CH32RV_FLASH_OFFSET(kept) + 1920u, tail) || !kept_present()) {
            return "marking the kept copy failed";
        }
    }
    noInterrupts();
    REG(KEYR) = KEY1;
    REG(KEYR) = KEY2;
    REG(MODEKEYR) = KEY1;
    REG(MODEKEYR) = KEY2;
    REG(BOOT_MODEKEYR) = KEY1;
    REG(BOOT_MODEKEYR) = KEY2;
    REG(STATR) = 0x30u;                                      // clear WRPRTERR, EOP
    unsigned failed = 0;
    for (unsigned p = 0; p < WORDS / 16; p++) {
        failed += !boot_page(BOOT + 64u * p, image + 16u * p);
    }
    REG(CTLR) |= 0x8080u;                                    // lock again (FLOCK, LOCK)
    interrupts();
    if (failed || differing(image)) {
        return "the BOOT area does not read back equal: write it with a debug probe";
    }
    return nullptr;
}

static const char *result;
// en: CRC-32 of the chosen image, and of the BOOT area before and after (read back), each named when it is a known one.
// ja: 選んだ像と、書く前・書いた後（読み戻し）のBOOT領域のCRC-32。既知の像なら名前も出す。
static uint32_t crc_image, crc_before, crc_after;
static const char *name_before, *name_after;

// en: Named by CRC (images.h carries each image's), so the images not chosen stay out of the build.
// ja: CRCで名前を引く（images.hが各像のCRCを持つ）。選ばなかった像はビルドに入らない。
static const char *boot_name(uint32_t crc)
{
    static const struct { uint32_t crc; const char *name; } known[] = {
        {image_softreboot_crc32, "softreboot"}, {image_factory_crc32, "factory"},
        {image_anyreset_crc32, "anyreset"}, {image_rv003usb_crc32, "rv003usb"}};
    for (const auto &k : known) {
        if (crc == k.crc) {
            return k.name;
        }
    }
    return kept_present() && crc == crc32(kept, 1920) ? "the kept copy" : "unknown";
}

static void say_crc(const char *what, uint32_t crc, const char *name)
{
    SerialSoftUSB.print(what);
    SerialSoftUSB.print(" crc32 ");
    for (int shift = 28; shift >= 0; shift -= 4) {          // all 8 digits
        SerialSoftUSB.print((crc >> shift) & 0xFu, HEX);
    }
    SerialSoftUSB.print(" (");
    SerialSoftUSB.print(name);
    SerialSoftUSB.println(")");
}

void setup()
{
    pinMode(LED_PIN, OUTPUT);
    SerialSoftUSB.begin();
    crc_image = crc32((const uint8_t *)IMAGE, 1920);
    crc_before = crc32((const uint8_t *)BOOT, 1920);
    name_before = boot_name(crc_before);
    result = swap();
    crc_after = crc32((const uint8_t *)BOOT, 1920);
    name_after = boot_name(crc_after);
}

void loop()
{
    static uint32_t said;
    if (millis() - said >= 2000) {                           // for a host that opens the port later
        said = millis();
        say_crc("chosen image     ", crc_image, crc_image == crc_after ? "the BOOT area matches" : "not in the BOOT area");
        say_crc("BOOT area before ", crc_before, name_before);
        say_crc("BOOT area after  ", crc_after, name_after);
        SerialSoftUSB.println(result ? result : "the BOOT area holds the chosen bootloader");
    }
    if (result) {
        digitalWrite(LED_PIN, (millis() / 100) & 1);
    } else {
        digitalWrite(LED_PIN, millis() < 1200 && ((millis() / 200) & 1));
    }
}
