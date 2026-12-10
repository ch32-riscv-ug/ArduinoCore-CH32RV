// en: An SH1106 128x64 OLED on the WeAct CH32X035 Core Board's PC18 / PC19, drawn with TinyGFX's text classes (no framebuffer).
// ja: WeAct CH32X035 Core BoardのPC18 / PC19につないだSH1106（128x64のOLED）に、TinyGFXの文字のクラスで描く（フレームバッファなし）。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: CH32X035:part=CH32X035F8U6 */
/* libraries: TinyGFX (0.4.0) */

#include <CH32RV.h>
#include <CH32RVUsbDevice.h>
#include <Wire.h>
// en: Text with TinyGFX's text classes (its examples OledText and OledText16): built-in fonts, each character sent
// en: straight to the panel. The big font is cut down to the digits the uptime draws. The bar is ordinary TinyGFX
// en: drawing through the panel's buffer. The two share the screen by page (8-pixel row): display() sends only the
// en: pages drawing touched, so text on other pages stays. Text and shapes must not share a page.
// ja: 文字はTinyGFXの文字のクラス（例 OledTextとOledText16）。フォントは内蔵で、1文字ずつパネルへ直接送る。
// ja: 大きな字はuptimeに使う数字だけにする。棒は普通のTinyGFXの描画で、パネルのバッファを通す。2つはページ
// ja: （8ドットの行）で画面を分ける。display()は描いたページだけを送るので、ほかのページの文字は残る。
// ja: 文字と図形を同じページに置かない。
#define TINYGFX_TEXT16_FIRST '0'
#define TINYGFX_TEXT16_LAST '9'
#include <TinyGFX.h>
#include <TinyGFX/BusI2C.h>
#include <TinyGFX/panels/SH1106_128x64.h>   // en: an SSD1306 module: panels/SSD1306_128x64.h / ja: SSD1306ならpanels/SSD1306_128x64.h
#include <TinyGFX/Text.h>
#include <TinyGFX/Text16.h>

// en: On this board I2C is only on the debug pads PC18 / PC19 (or the USB pads PC16 / PC17).
// ja: この基板ではI2Cがデバッグの端子PC18 / PC19（かUSBの端子PC16 / PC17）にしか出ていない。
static const int SDA_PIN = PC18;
static const int SCL_PIN = PC19;

// en: The module's address: 0x3C on most, 0x3D with the jumper moved.
// ja: モジュールのアドレス。多くは0x3C、ジャンパーを変えると0x3D。
TinyGFXBusI2C bus(Wire, 0x3C);
TinyGFXText<TINYGFX_PANEL> text(bus);    // en: 25 characters x 8 rows / ja: 25文字×8行
TinyGFXText16<TINYGFX_PANEL> big(bus);   // en: 18 characters x 4 lines, a line two rows high / ja: 18文字×4行。1行で2行分の高さ
// en: The whole screen in RAM (1 KB; this chip has 20 KB) for the drawing; display() sends only the pages that
// en: changed. On a 2 KB part a two-page band does it instead (Wire's example I2COledSH1106TinyGFX).
// ja: 描画用に画面全体をRAMに持つ（1 KB。この石のRAMは20 KB）。display()は変わったページだけを送る。
// ja: RAM 2 KBの石では2ページの帯で描く（Wireの例 I2COledSH1106TinyGFX）。
static uint8_t framebuffer[TinyGFXPanelSH1106_128x64::kBufferBytes];
TinyGFXPanelSH1106_128x64 panel(bus, framebuffer);
TinyGFX lcd(panel);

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
    // en: The bar's frame, and the first display(): the whole (blank) buffer goes out, which clears the screen.
    // en: From here display() sends only the pages the bar touches.
    // ja: 棒の枠と最初のdisplay()。（空の）バッファ全体を送るので画面が消える。以後のdisplay()は棒のページだけ。
    lcd.drawRect(0, 48, 128, 12, TFT_WHITE);
    panel.display();
    text.setCursor(0, 0);   // en: column, row - rows are 8 pixels / ja: 桁と行。行は8ドット
    text.print("Hello, SH1106!");
    text.setCursor(0, 1);
    text.print("WeAct CH32X035");
    text.setCursor(0, 3);
    text.print("uptime");
}

void loop()
{
    const unsigned long seconds = millis() / 1000;
    // en: The number in big digits on rows 4-5, "s" right after it on the lower half. Print, then clear the rest:
    // en: nothing is cleared first, so nothing flickers, and a shorter number leaves nothing behind.
    // ja: 数は大きな字で4〜5行目、"s"はそのすぐ右の下半分。書いてから残りを消す。先に消さないのでちらつかず、
    // ja: 数が短くなっても前の字が残らない。
    big.setCursor(0, 4);
    big.print(seconds);
    big.clearToEndOfLine();
    text.setCursorPixel((uint8_t)(big.getCursorX() + 2), 5);
    text.print("s");
    // en: A bar that fills in 10 seconds, then starts again. Only pages 6-7 are touched, so only they are sent.
    // ja: 10秒で満ちて、また始まる棒。6〜7ページだけに描くので、送るのもそこだけ。
    lcd.fillRect(2, 50, 124, 8, TFT_BLACK);
    lcd.fillRect(2, 50, (int16_t)((seconds % 10 + 1) * 124 / 10), 8, TFT_WHITE);
    panel.display();
    delay(500);
}
