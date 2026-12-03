// en: Text, a counter and colour bars on an ST7789 240x240 display with the TinyGFX library.
// ja: ST7789（240x240）の表示器に、TinyGFXのライブラリで文字・カウンタ・色の帯を描く。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: SPI1, PA2, PA3, PA4 */
/* libraries: TinyGFX (0.4.0) */

#include <SPI.h>
#include <TinyGFX.h>
#include <TinyGFX/BusSPI.h>
#include <TinyGFX/panels/ST7789_240x240.h>
#include <TinyGFX/Print.h>
#include <TinyGFX/FontCell.h>
// en: TinyGFX has no fonts of its own: this one was made from Google Fonts' Silkscreen (OFL) with the LGFX Font Tool
// en: (the command is in the file). Silkscreen draws every letter as a capital; setTextSize() makes it bigger.
// ja: TinyGFX自体はフォントを持たない。これはGoogle FontsのSilkscreen（OFL）からLGFX Font Toolで作ったもの（作り方の
// ja: コマンドはファイルの中）。Silkscreenはどの文字も大文字の形で描く。setTextSize()で大きくする。
#include "font_silkscreen8.h"

// en: Change these to the GPIOs your display's CS, DC and RST are wired to (SCK / MOSI: SPI1's default pins).
// ja: 表示器のCS・DC・RSTをつないだGPIOに合わせて変える（SCK / MOSIはSPI1の既定の端子）。
static const int CS_PIN = PA4;
static const int DC_PIN = PA3;
static const int RST_PIN = PA2;

static const TinyGFXFontRef font = {&fontSilkscreen8, &tinygfxFontCellOps};

// en: 24 MHz asked for; the SPI's divider may make it slower (SPI's README). No frame buffer: everything is drawn
// en: straight to the panel, so the sketch needs little RAM.
// ja: 24 MHzを頼む。SPIの分周で実際は遅くなることがある（SPIのREADME）。フレームバッファは持たず、表示器へ直接
// ja: 描くので、RAMはわずかで済む。
TinyGFXBusSPI bus(SPI, DC_PIN, CS_PIN, 24000000UL);
TinyGFXPanelST7789_240x240 panel(bus, RST_PIN);
TinyGFXPrint lcd(panel);

static const uint16_t COLORS[] = {TFT_RED, TFT_ORANGE, TFT_YELLOW, TFT_GREEN, TFT_CYAN, TFT_BLUE, TFT_PURPLE, TFT_MAGENTA};
static const int COLOR_COUNT = sizeof COLORS / sizeof COLORS[0];

void setup()
{
    Serial.begin(115200);
    // en: The bus is the sketch's: TinyGFX never begins it.
    // ja: バスはスケッチのもの。TinyGFXはbegin()しない。
    SPI.begin();
    // en: Common panel adjustments, if your module needs them (the colour order before begin(), which sends it):
    // ja: モジュールが必要とするなら、よくある調整（色の順はそれを送るbegin()の前に）:
    // panel.setRgbOrder(true);     // en: red and blue swapped / ja: 赤と青が入れ替わる
    lcd.begin();
    // panel.invertDisplay(false);  // en: colours inverted / ja: 色が反転する
    // lcd.setRotation(2);          // en: upside down / ja: 上下が逆
    lcd.fillScreen(TFT_BLACK);
    lcd.setFont(&font);
    lcd.setTextSize(2);
    lcd.setTextColor(TFT_CYAN);
    lcd.setCursor(8, 8);
    lcd.print("CH32RV + TINYGFX");
    lcd.setTextColor(TFT_WHITE);
    lcd.setCursor(8, 48);
    lcd.print("UPTIME");
    lcd.drawRect(0, 166, 240, 74, TFT_WHITE);
}

void loop()
{
    static unsigned long shown = (unsigned long)-1;
    const unsigned long seconds = millis() / 1000;
    if (seconds == shown) {
        return;
    }
    shown = seconds;
    const uint32_t start = micros();
    // en: Group the drawing in one transaction: CS stays low across it.
    // ja: 描く処理を1つのトランザクションにまとめる。その間CSはLOWのまま。
    lcd.startWrite();
    // en: Text with a background colour overwrites the old number; the letters differ in width, so what is left
    // en: of the old one to the right is painted black.
    // ja: 背景色付きの文字で前の数を上書きする。文字ごとに幅が違うので、右に残った前の数は黒で塗る。
    lcd.setTextSize(6);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(8, 80);
    lcd.print(seconds);
    lcd.fillRect(lcd.getCursorX(), 80, 240 - lcd.getCursorX(), lcd.fontHeight(), TFT_BLACK);
    // en: Eight colour bars that move one place each second.
    // ja: 1秒ごとに1つずつ動く、8本の色の帯。
    for (int i = 0; i < COLOR_COUNT; i++) {
        lcd.fillRect((int16_t)(2 + i * 236 / COLOR_COUNT), 168, (int16_t)(236 / COLOR_COUNT), 70,
                     COLORS[(i + seconds) % COLOR_COUNT]);
    }
    lcd.endWrite();
    Serial.print("draw us: ");
    Serial.println(micros() - start);
}
