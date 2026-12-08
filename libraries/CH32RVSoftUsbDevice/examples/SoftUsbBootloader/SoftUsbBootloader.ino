// en: Swap a software-USB board's HID bootloader (its BOOT area) from the board alone: the UIAPduino's and rv003usb's.
// ja: ソフトウェアのUSBの板のHIDブートローダー（BOOT領域）を、基板だけで入れ替える。UIAPduinoのものとrv003usbのもの。
// en: Boards, images and operation: README.md.
// ja: 板・像・操作: README.ja.md。
/* board: UIAPDUINO_V003_V14 */

// en: Upload it the usual way (through the bootloader in place). At start it keeps the bootloader it replaces in the
// en: last flash pages (the first time only), writes the one chosen below and reads it back. Upload it again with
// en: IMAGE_BACKUP to put the kept one back. The LED: a few short blinks, then off - the chosen one is in place; fast
// en: blinking - it was not written (the reason on SerialSoftUSB). With a broken BOOT area, write a bootloader with a
// en: debug probe (Tools > Burn Bootloader).
// ja: いつもどおり（今のブートローダーで）書き込む。起動すると、置き換えるブートローダーをフラッシュの最後のページに
// ja: 控え（最初の1回だけ）、下で選んだものを書いて読み戻す。IMAGE_BACKUPで書き込み直すと、控えたものに戻す。LED: 短く
// ja: 数回点滅して消える - 選んだものになった。速い点滅 - 書かなかった（理由はSerialSoftUSBに出す）。BOOT領域が壊れたら、
// ja: デバッグプローブで書く（ツール > ブートローダを書き込む）。
#include <SerialSoftUSB.h>
#include <ch32rv_flash.h>

#include "images.h"

// en: The image to write. By default the board's own (what Tools > Burn Bootloader writes); to pick another, define
// en: IMAGE here. The chip's images (images.h):
// en:   CH32V003: image_uiapduino_softreboot (this core's: UIAP's V1.41, also stays when the application asks),
// en:             image_uiapduino_factory (UIAP's V1.41 as shipped: only after a RESET-pin reset),
// en:             image_uiapduino_anyreset (UIAP's modified V1.41: a while after any reset) - these three for the
// en:             UIAPduino's wiring (D-'s pull-up fixed) -, image_rv003usb_v003 (rv003usb's own: D-'s pull-up from
// en:             PD5, about 5 s after any reset).
// en:   CH32V006: image_rv003usb_v006 (rv003usb's own: PD7 held low at a reset, or the application's request; its LED
// en:             on PC0), image_rv003usb_v006_led_pc4 (the same, LED on PC4).
// en: IMAGE_BACKUP: the kept one.
// ja: 書く像。既定は板のもの（ツール > ブートローダを書き込むが書くもの）。ほかを選ぶならここでIMAGEを定義する。石ごとの像
// ja: （images.h）:
// ja:   CH32V003: image_uiapduino_softreboot（このコアのもの: UIAPのV1.41に、アプリが頼んだときも留まる判定を足した）、
// ja:             image_uiapduino_factory（UIAPの出荷時のV1.41: RESETの端子でのリセットの後だけ）、
// ja:             image_uiapduino_anyreset（UIAPの変更版V1.41: どのリセットの後もしばらく）- この3つはUIAPduinoの配線
// ja:             （D-のプルアップが固定）のもの -、image_rv003usb_v003（rv003usbそのまま: D-のプルアップをPD5から、どの
// ja:             リセットの後も約5秒）。
// ja:   CH32V006: image_rv003usb_v006（rv003usbそのまま: PD7をLowにしたままのリセットか、アプリの頼み。LEDはPC0）、
// ja:             image_rv003usb_v006_led_pc4（同じもので、LEDがPC4）。
// ja: IMAGE_BACKUP: 控えたもの。
// #define IMAGE image_rv003usb_v003

#ifndef IMAGE
#if defined(ARDUINO_UIAPDUINO_V003_V14)
#define IMAGE image_uiapduino_softreboot
#elif defined(ARDUINO_WEACT_V003F4U6)
#define IMAGE image_rv003usb_v003
#elif defined(ARDUINO_WEACT_V006F8U6)
#define IMAGE image_rv003usb_v006_led_pc4
#else
// en: Another board: its USB wiring is not known here, and a bootloader for other wiring leaves it with no USB
// en: bootloader. Define IMAGE above for its wiring (and its USB pins, setPins() in setup()).
// ja: ほかの板: USBの配線がここでは分からず、違う配線のブートローダーを書くとUSBのブートローダーが無くなる。上でその
// ja: 配線のIMAGEを定義する（USBの端子も、setup()のsetPins()で）。
#error "SoftUsbBootloader: pick the UIAPduino or a WeAct CH32V00x CoreBoard, or define IMAGE for this board's wiring"
#endif
#endif

#if !defined(BOOTLOADER_BYTES)
#error "SoftUsbBootloader holds CH32V003 and CH32V006 bootloaders only"
#endif

#if defined(CH32RV_SERIES_CH32V003)
static const uint32_t BOOT = 0x1FFFF000u;
#else
static const uint32_t BOOT = 0x1FFF0000u;
#endif
static const unsigned WORDS = BOOTLOADER_BYTES / 4u;
// en: The BOOT area is written a flash page at a time: 64 bytes on V003, 256 on V006.
// ja: BOOT領域はフラッシュのページ単位で書く: V003は64バイト、V006は256バイト。
static const unsigned PAGE = CH32RV_FLASH_WRITE_SIZE;
static_assert(CH32RV_FLASH_ERASE_SIZE == CH32RV_FLASH_WRITE_SIZE && BOOTLOADER_BYTES % CH32RV_FLASH_WRITE_SIZE == 0,
              "the BOOT area in whole pages");

// en: The replaced bootloader, kept against the end of flash (outside the uploaded image), and after it a page with a
// en: mark and the copy's CRC: an earlier sketch's leftovers there are not taken for a kept copy.
// ja: 置き換えたブートローダーの控え。フラッシュの最後（書き込むイメージの外）に置き、後ろの1ページに印と控えのCRCを
// ja: 置く: 前のスケッチがそこに残したものを控えと取り違えない。
CH32RV_FLASH_STORE(kept, BOOTLOADER_BYTES + CH32RV_FLASH_WRITE_SIZE);
static const uint32_t KEPT_MARK = 0x4B425355u;   // "USBK"

#define IMAGE_BACKUP ((const uint32_t *)kept)

// en: The flash controller (the reference manual's FLASH): the keys, the fast page erase and program.
// ja: フラッシュの制御（リファレンスマニュアルのFLASH）: 鍵、高速のページ消去と書き込み。
#define REG(a) (*(volatile uint32_t *)(a))
static const uint32_t KEYR = 0x40022004u, STATR = 0x4002200Cu, CTLR = 0x40022010u, ADDR = 0x40022014u,
                      MODEKEYR = 0x40022024u, BOOT_MODEKEYR = 0x40022028u;
static const uint32_t KEY1 = 0x45670123u, KEY2 = 0xCDEF89ABu;
// en: The option bytes' USER byte: START_MODE (bit 5: 1 starts in the BOOT area), RST_MODE (bits 4:3: 11, PD7 a GPIO).
// ja: option bytesのUSER: START_MODE（ビット5: 1でBOOT領域から起動）、RST_MODE（ビット4:3: 11でPD7がGPIO）。
static const uint32_t OB_RDPR_USER = 0x1FFFF800u;   // RDPR, nRDPR, USER, nUSER: a word (USER is byte 2)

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

// en: One page of the BOOT area: erase, load its words, program.
// ja: BOOT領域の1ページ: 消して、語を入れて、書く。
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
    for (unsigned i = 0; i < PAGE / 4u; i++) {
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
    const volatile uint32_t *tail = (const volatile uint32_t *)(kept + BOOTLOADER_BYTES);
    return tail[0] == KEPT_MARK && tail[1] == crc32(kept, BOOTLOADER_BYTES);
}

// en: What the option bytes leave out for the chosen image: a bootloader the chip never starts, or a button the
// en: bootloader cannot read. The sketch does not change them (a debug probe's Burn Bootloader sets them).
// ja: 選んだ像に足りないoption bytesの設定: 石が起動しないブートローダー、読めないボタン。スケッチは変えない（デバッグ
// ja: プローブのブートローダを書き込むが設定する）。
static const char *options_missing(const uint32_t *image)
{
    const uint32_t user = (REG(OB_RDPR_USER) >> 16) & 0xFFu;
    if (!(user & (1u << 5))) {
        return "the option bytes start the chip in the user flash (start-mode=user): set start-mode=boot with a debug "
               "probe (Tools > Burn Bootloader)";
    }
#if defined(CH32RV_SERIES_CH32V006)
    if (image != IMAGE_BACKUP && ((user >> 3) & 3u) != 3u) {
        return "PD7 is NRST in the option bytes: the bootloader cannot read it; set reset-pin=off with a debug probe "
               "(Tools > Burn Bootloader)";
    }
#else
    (void)image;
#endif
    return nullptr;
}

static const char *swap()
{
    const uint32_t *image = IMAGE;
    if (image == IMAGE_BACKUP && !kept_present()) {
        return "nothing kept to put back";
    }
    if (const char *why = options_missing(image)) {
        return why;
    }
    if (!differing(image)) {
        return nullptr;                                      // already there
    }
    if (image != IMAGE_BACKUP && !kept_present()) {          // keep the one in place, once
        for (unsigned p = 0; p < BOOTLOADER_BYTES / PAGE; p++) {
            if (!ch32rv_flash_rewrite_page(CH32RV_FLASH_OFFSET(kept) + PAGE * p,
                                           (const uint32_t *)(BOOT + PAGE * p))) {
                return "keeping the current bootloader failed";
            }
        }
        if (memcmp((const void *)kept, (const void *)BOOT, BOOTLOADER_BYTES) != 0) {
            return "the kept copy does not read back equal";
        }
        uint32_t tail[CH32RV_FLASH_WRITE_SIZE / 4u];
        for (auto &w : tail) {
            w = CH32RV_FLASH_ERASED_WORD;
        }
        tail[0] = KEPT_MARK;
        tail[1] = crc32(kept, BOOTLOADER_BYTES);
        if (!ch32rv_flash_rewrite_page(CH32RV_FLASH_OFFSET(kept) + BOOTLOADER_BYTES, tail) || !kept_present()) {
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
    for (unsigned p = 0; p < BOOTLOADER_BYTES / PAGE; p++) {
        failed += !boot_page(BOOT + PAGE * p, image + (PAGE / 4u) * p);
    }
    REG(CTLR) |= 0x8080u;                                    // lock again (FLOCK, LOCK)
    interrupts();
    if (failed || differing(image)) {
        return "the BOOT area does not read back equal: write it with a debug probe (Tools > Burn Bootloader)";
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
#if defined(CH32RV_SERIES_CH32V003)
        {image_uiapduino_softreboot_crc32, "uiapduino softreboot"}, {image_uiapduino_factory_crc32, "uiapduino factory"},
        {image_uiapduino_anyreset_crc32, "uiapduino anyreset"}, {image_rv003usb_v003_crc32, "rv003usb v003"},
#else
        {image_rv003usb_v006_crc32, "rv003usb v006"}, {image_rv003usb_v006_led_pc4_crc32, "rv003usb v006 led pc4"},
#endif
    };
    for (const auto &k : known) {
        if (crc == k.crc) {
            return k.name;
        }
    }
    return kept_present() && crc == crc32(kept, BOOTLOADER_BYTES) ? "the kept copy" : "unknown";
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
#ifdef LED_BUILTIN
    pinMode(LED_BUILTIN, OUTPUT);
#endif
    // en: A board without its own USB lines (IMAGE defined above): its D+, D- and, for rv003usb's wiring, the pin
    // en: D-'s pull-up hangs on.
    // ja: USBの端子を持たない板（上でIMAGEを定義したとき）: D+、D-と、rv003usbの配線ならD-のプルアップの端子。
#ifndef PIN_USB_DP
    SerialSoftUSB.setPins(PD3, PD4, PD5);
#endif
    SerialSoftUSB.begin();
    crc_image = crc32((const uint8_t *)IMAGE, BOOTLOADER_BYTES);
    crc_before = crc32((const uint8_t *)BOOT, BOOTLOADER_BYTES);
    name_before = boot_name(crc_before);
    result = swap();
    crc_after = crc32((const uint8_t *)BOOT, BOOTLOADER_BYTES);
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
#ifdef LED_BUILTIN
    if (result) {
        digitalWrite(LED_BUILTIN, (millis() / 100) & 1);
    } else {
        digitalWrite(LED_BUILTIN, millis() < 1200 && ((millis() / 200) & 1));
    }
#endif
}
