// en: An SH1106 128x64 OLED on the WeAct CH32X035 Core Board's PC18 / PC19, drawn with the TinyGFX library.
// ja: WeAct CH32X035 Core BoardのPC18 / PC19につないだSH1106（128x64のOLED）に、TinyGFXのライブラリで描く。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: CH32X035:part=CH32X035F8U6 */
/* libraries: TinyGFX (0.4.0) */

#include <CH32RV.h>
#include <CH32RVUsbDevice.h>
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

// en: On this board I2C is only on the debug pads PC18 / PC19 (or the USB pads PC16 / PC17).
// ja: この基板ではI2Cがデバッグの端子PC18 / PC19（かUSBの端子PC16 / PC17）にしか出ていない。
static const int SDA_PIN = PC18;
static const int SCL_PIN = PC19;

static const TinyGFXFontRef font = {&fontSilkscreen8, &tinygfxFontCellOps};

// en: The module's address: 0x3C; 0x3D with the module's jumper moved.
// ja: モジュールのアドレス。0x3C。モジュールのジャンパーを変えると0x3D。
TinyGFXBusI2C bus(Wire, 0x3C);
// en: The whole screen in RAM (1 KB; this chip has 20 KB): draw, then display() sends only the pages that changed.
// en: On a 2 KB part a one-page band does it instead (Wire's example I2COledSH1106TinyGFX).
// ja: 画面全体をRAMに持つ（1 KB。この石のRAMは20 KB）。描いてからdisplay()が変わったページだけを送る。
// ja: RAM 2 KBの石では1ページの帯で描く（Wireの例 I2COledSH1106TinyGFX）。
static uint8_t framebuffer[TinyGFXPanelSH1106_128x64::kBufferBytes];
TinyGFXPanelSH1106_128x64 panel(bus, framebuffer);
TinyGFXPrint lcd(panel);

void setup()
{
    // en: The USB device first: with the debug pads given away, the board's USB (its ch32rv-app:// port or
    // en: serial port) is how the next sketch gets uploaded.
    // ja: 先にUSBのデバイス。デバッグの端子を手放すので、次のスケッチは基板のUSB（ch32rv-app://の口か
    // ja: シリアルポート）から書き込む。
    SerialUSB.begin();
    // en: PC18 / PC19 become ordinary pads until the next reset; no WCH-Link or OEP probe can attach meanwhile.
    // ja: 次のリセットまでPC18 / PC19が普通の端子になる。その間はWCH-LinkやOEPのprobeから接続できない。
    CH32RV.releaseDebugPins();
    // en: The bus is the sketch's: TinyGFX never begins it.
    // ja: バスはスケッチのもの。TinyGFXはbegin()しない。
    Wire.setPins(SDA_PIN, SCL_PIN);
    Wire.begin();
    lcd.begin();
    lcd.setFont(&font);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);   // en: text clears its own background / ja: 文字は背景も塗る
    lcd.setCursor(0, 0);
    lcd.print("Hello, SH1106!");
    lcd.setCursor(0, 12);
    lcd.print("WeAct CH32X035");
    lcd.drawRect(0, 48, 128, 12, TFT_WHITE);
    panel.display();
}

void loop()
{
    const unsigned long seconds = millis() / 1000;
    // en: Only what changes is drawn again; display() then sends only the pages it touched.
    // ja: 変わる所だけを描き直す。display()は触れたページだけを送る。
    lcd.fillRect(0, 24, 128, 10, TFT_BLACK);
    lcd.setCursor(0, 24);
    lcd.print("uptime ");
    lcd.print(seconds);
    lcd.print(" s");
    // en: A bar that fills in 10 seconds, then starts again.
    // ja: 10秒で満ちて、また始まる棒。
    lcd.fillRect(2, 50, 124, 8, TFT_BLACK);
    lcd.fillRect(2, 50, (int16_t)((seconds % 10 + 1) * 124 / 10), 8, TFT_WHITE);
    panel.display();
    delay(500);
}
