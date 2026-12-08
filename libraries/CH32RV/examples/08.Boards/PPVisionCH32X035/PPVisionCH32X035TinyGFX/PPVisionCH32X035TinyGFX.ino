// en: ppvision's CH32X035 board (CH32X035G8U6, a 0.96" 160x80 ST7735 LCD, two buttons, four LEDs): the LCD drawn
// en: with the TinyGFX library, the buttons and the LEDs.
// ja: ppvisionのCH32X035の基板（CH32X035G8U6、0.96インチ160x80のST7735の液晶、ボタン2つ、LED 4つ）。液晶を
// ja: TinyGFXのライブラリで描き、ボタンとLEDを使う。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: CH32X035:part=CH32X035G8U6 */
/* libraries: TinyGFX (0.4.0) */

#include <CH32RVUsbDevice.h>
#include <SPI.h>
#include <TinyGFX.h>
#include <TinyGFX/BusSPI.h>
#include <TinyGFX/panels/ST7735_80x160.h>
#include <TinyGFX/Print.h>
#include <TinyGFX/FontCell.h>
// en: TinyGFX has no fonts of its own: this one was made from Google Fonts' Silkscreen (OFL) with the LGFX Font Tool
// en: (the command is in the file). Silkscreen draws every letter as a capital.
// ja: TinyGFX自体はフォントを持たない。これはGoogle FontsのSilkscreen（OFL）からLGFX Font Toolで作ったもの（作り方の
// ja: コマンドはファイルの中）。Silkscreenはどの文字も大文字の形で描く。
#include "font_silkscreen8.h"

// en: The board has no schematic; these come from its sample sources (github.com/ppvision/CH32X035).
// ja: 回路図は公開されていない。以下は基板のサンプルのソース（github.com/ppvision/CH32X035）から。
// en: LCD on SPI1 (SCK PA5, MOSI PA7, the core's default pins), no backlight control.
// ja: 液晶はSPI1（SCK PA5、MOSI PA7。コアの既定の端子）。バックライトの制御は無い。
static const int LCD_CS = PB4;
static const int LCD_DC = PB1;
static const int LCD_RST = PB0;
// en: Buttons to GND, read with the pull-ups on: pressed = LOW.
// ja: ボタンはGNDへ。プルアップで読む。押すとLOW。
static const int BUTTON_UP = PB8;
static const int BUTTON_DOWN = PB6;
static const int LEDS[] = {PA0, PA1, PC0, PC3};
static const int LED_COUNT = sizeof LEDS / sizeof LEDS[0];

static const TinyGFXFontRef font = {&fontSilkscreen8, &tinygfxFontCellOps};

// en: The 160x80 "plugin" panel: offsets 26 / 1, BGR and inverted (INVON), the same as Adafruit's
// en: INITR_MINI160x80_PLUGIN. A panel whose picture is shifted by a few pixels: TinyGFX/panels/ST7735_80x160_Offset24.h.
// ja: 160x80の「plugin」のパネル。オフセット26 / 1、BGR、反転（INVON）で、AdafruitのINITR_MINI160x80_PLUGINと同じ。
// ja: 絵が数ドットずれるパネルなら TinyGFX/panels/ST7735_80x160_Offset24.h。
TinyGFXBusSPI bus(SPI, LCD_DC, LCD_CS);
TinyGFXPanelST7735_80x160 panel(bus, LCD_RST);
TinyGFXPrint lcd(panel);

static int count = 0;

static void drawCount()
{
    // en: Text with a background colour overwrites the old digits; the font's letters differ in width, so what is
    // en: left of the old number to the right is painted black. No clearing first, so no flicker.
    // ja: 背景色付きの文字で前の数字を上書きする。文字ごとに幅が違うので、右に残った前の数字は黒で塗る。先に消さないので
    // ja: ちらつかない。
    lcd.setTextSize(3);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(8, 26);
    lcd.print(count);
    lcd.fillRect(lcd.getCursorX(), 26, 104 - lcd.getCursorX(), lcd.fontHeight(), TFT_BLACK);
}

static void drawButtons(bool up, bool down)
{
    lcd.fillRect(110, 26, 44, 16, up ? TFT_GREEN : TFT_BLACK);
    lcd.drawRect(110, 26, 44, 16, TFT_GREEN);
    lcd.fillRect(110, 46, 44, 16, down ? TFT_RED : TFT_BLACK);
    lcd.drawRect(110, 46, 44, 16, TFT_RED);
}

void setup()
{
    // en: Messages on the board's USB serial port (and an upload over USB next time).
    // ja: 基板のUSBのシリアルポートにメッセージを出す（次回はUSBからも書き込める）。
    SerialUSB.begin();
    for (int i = 0; i < LED_COUNT; i++) {
        pinMode(LEDS[i], OUTPUT);
    }
    pinMode(BUTTON_UP, INPUT_PULLUP);
    pinMode(BUTTON_DOWN, INPUT_PULLUP);

    // en: The bus is the sketch's: TinyGFX never begins it.
    // ja: バスはスケッチのもの。TinyGFXはbegin()しない。
    SPI.begin();
    lcd.begin();
    // en: Landscape, the right way up on this board (Adafruit's rotation 3); 3 is upside down, 0 / 2 portrait.
    // ja: 横向き。この基板で正しい向き（Adafruitの回転3にあたる）。3だと上下が逆、0 / 2は縦。
    lcd.setRotation(1);
    lcd.fillScreen(TFT_BLACK);
    lcd.setFont(&font);
    lcd.setTextColor(TFT_CYAN);
    lcd.setCursor(4, 4);
    lcd.print("CH32X035 + TinyGFX");
    lcd.setTextColor(TFT_WHITE);
    lcd.setCursor(4, 68);
    lcd.print("UP +1  DOWN -1");
    drawCount();
    drawButtons(false, false);
}

void loop()
{
    static bool lastUp = false;
    static bool lastDown = false;
    static unsigned long ledAt = 0;
    static int led = 0;

    const bool up = digitalRead(BUTTON_UP) == LOW;
    const bool down = digitalRead(BUTTON_DOWN) == LOW;
    if (up != lastUp || down != lastDown) {
        // en: Count on the press, not the release.
        // ja: 離したときでなく、押したときに数える。
        if (up && !lastUp) {
            count++;
        }
        if (down && !lastDown) {
            count--;
        }
        lastUp = up;
        lastDown = down;
        drawCount();
        drawButtons(up, down);
        SerialUSB.print("up ");
        SerialUSB.print(up ? "pressed" : "released");
        SerialUSB.print(", down ");
        SerialUSB.print(down ? "pressed" : "released");
        SerialUSB.print(", count ");
        SerialUSB.println(count);
        // en: Crude debounce: ignore the contacts' bounce for 20 ms.
        // ja: 簡単なチャタリング除け。接点の跳ねを20 ms見ない。
        delay(20);
    }

    // en: The four LEDs light one after another, one step every 200 ms.
    // ja: 4つのLEDが200 msごとに順に光る。
    if (millis() - ledAt >= 200) {
        ledAt = millis();
        for (int i = 0; i < LED_COUNT; i++) {
            digitalWrite(LEDS[i], i == led ? HIGH : LOW);
        }
        led = (led + 1) % LED_COUNT;
    }
}
