// en: Text, a counter and a bar on an SH1106 128x64 OLED with the TinyGFX library (a font and shapes, small RAM).
// ja: SH1106（128x64のOLED）に、TinyGFXのライブラリで文字・カウンタ・棒を描く（フォントと図形。RAMが少なくて済む）。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: I2C1 */
/* libraries: TinyGFX (0.4.0) */

#include <Wire.h>
#include <TinyGFX.h>
#include <TinyGFX/BusI2C.h>
#include <TinyGFX/panels/SH1106_128x64.h>
#include <TinyGFX/Print.h>
#include <TinyGFX/FontCell.h>
// en: TinyGFX has no fonts of its own: this one was made from Google Fonts' Silkscreen (OFL) with the LGFX Font Tool
// en: (the command is in the file). Silkscreen draws every letter as a capital, which reads well 8 pixels high.
// ja: TinyGFX自体はフォントを持たない。これはGoogle FontsのSilkscreen（OFL）からLGFX Font Toolで作ったもの（作り方の
// ja: コマンドはファイルの中）。Silkscreenはどの文字も大文字の形で描くので、高さ8ドットでも読みやすい。
#include "font_silkscreen8.h"

// en: The pins: this chip's default I2C pads. The WeAct CH32X035 (F8U6) has I2C only on the debug pads
// en: PC18 / PC19 (or the USB pads PC16 / PC17): there use PC18 / PC19 and USE_DEBUG_PADS 1.
// ja: 端子。この石の既定のI2Cの端子。WeAct CH32X035（F8U6）ではI2Cがデバッグの端子PC18 / PC19（かUSBの端子
// ja: PC16 / PC17）にしか出ていないので、PC18 / PC19とUSE_DEBUG_PADS 1にする。
static const int SDA_PIN = SDA;
static const int SCL_PIN = SCL;
// static const int SDA_PIN = PC18;
// static const int SCL_PIN = PC19;

// en: 1 when the pins above are the debug interface's pads: the debugger lets go of them until the next reset
// en: (no WCH-Link or OEP probe can attach), and a USB device is kept up so the next sketch uploads over USB.
// ja: 上の端子がデバッグの端子のときは1。次のリセットまでデバッガーが端子を手放す（WCH-LinkやOEPのprobeから
// ja: 接続できない）。次のスケッチをUSBで書き込めるよう、USBのデバイスを動かしておく。
#define USE_DEBUG_PADS 0

#if USE_DEBUG_PADS
#include <CH32RV.h>
#include <CH32RVUsbDevice.h>
#endif

static const TinyGFXFontRef font = {&fontSilkscreen8, &tinygfxFontCellOps};

// en: The module's address: 0x3C on most, 0x3D with the jumper moved.
// ja: モジュールのアドレス。多くは0x3C、ジャンパーを変えると0x3D。
TinyGFXBusI2C bus(Wire, 0x3C);
// en: One page (128 x 8 pixels, 128 bytes) of buffer: the screen is drawn a page at a time, so it fits 2 KB parts
// en: such as V003. With RAM to spare, a 1 KB buffer (TinyGFXPanelSH1106_128x64::kBufferBytes) holds the whole
// en: screen and display() sends only the pages that changed. An SSD1306 module: TinyGFX/panels/SSD1306_128x64.h.
// ja: 1ページ（128 x 8ドット、128バイト）のバッファ。画面を1ページずつ描くので、V003のようなRAM 2 KBの石にも入る。
// ja: RAMに余裕があれば1 KBのバッファ（TinyGFXPanelSH1106_128x64::kBufferBytes）で画面全体を持ち、display()が
// ja: 変わったページだけを送る。SSD1306のモジュールなら TinyGFX/panels/SSD1306_128x64.h。
static uint8_t band[128];
TinyGFXPanelSH1106_128x64 panel(bus, band, 1);
TinyGFXPrint lcd(panel);

static unsigned long seconds;

// en: The whole picture, in screen coordinates. render() calls it once per page, so it draws the same each time.
// ja: 画面全体の絵を画面の座標で描く。render()がページごとに呼ぶので、毎回同じものを描く。
static void scene(TinyGFX &)
{
    lcd.setCursor(0, 0);
    lcd.print("Hello, SH1106!");
    lcd.setCursor(0, 12);
    lcd.print("CH32RV + TinyGFX");
    lcd.setCursor(0, 24);
    lcd.print("uptime ");
    lcd.print(seconds);
    lcd.print(" s");
    // en: A bar that fills in 10 seconds, then starts again.
    // ja: 10秒で満ちて、また始まる棒。
    lcd.drawRect(0, 48, 128, 12, TFT_WHITE);
    lcd.fillRect(2, 50, (int16_t)((seconds % 10 + 1) * 124 / 10), 8, TFT_WHITE);
}

void setup()
{
#if USE_DEBUG_PADS
    SerialUSB.begin();
    CH32RV.releaseDebugPins();
#endif
    // en: The bus is the sketch's: TinyGFX never begins it.
    // ja: バスはスケッチのもの。TinyGFXはbegin()しない。
    Wire.setPins(SDA_PIN, SCL_PIN);
    Wire.begin();
    lcd.begin();
    lcd.setFont(&font);
    lcd.setTextColor(TFT_WHITE);
}

void loop()
{
    seconds = millis() / 1000;
    panel.render(lcd, scene);
    delay(500);
}
