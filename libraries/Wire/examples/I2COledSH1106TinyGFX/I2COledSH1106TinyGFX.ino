// en: Text, a counter in big digits and a bar on an SH1106 128x64 OLED with TinyGFX's text classes (no framebuffer).
// ja: SH1106（128x64のOLED）に、TinyGFXの文字のクラスで文字・大きな字のカウンタ・棒を描く（フレームバッファなし）。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: I2C1 */
/* libraries: TinyGFX (0.4.0) */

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

// en: The module's address: 0x3C on most, 0x3D with the jumper moved.
// ja: モジュールのアドレス。多くは0x3C、ジャンパーを変えると0x3D。
TinyGFXBusI2C bus(Wire, 0x3C);
TinyGFXText<TINYGFX_PANEL> text(bus);    // en: 25 characters x 8 rows / ja: 25文字×8行
TinyGFXText16<TINYGFX_PANEL> big(bus);   // en: 18 characters x 4 lines, a line two rows high / ja: 18文字×4行。1行で2行分の高さ
// en: One page (128 x 8 pixels, 128 bytes) of buffer for the bar, drawn a page at a time: small enough for 2 KB
// en: parts such as V003. With RAM to spare, a whole-screen buffer (TinyGFXPanelSH1106_128x64::kBufferBytes, 1 KB)
// en: is simpler: draw, then display() (CH32RV's example WeActCH32X035OledSH1106TinyGFX).
// ja: 棒のための1ページ（128 x 8ドット、128バイト）のバッファ。1ページずつ描くので、V003のようなRAM 2 KBの石にも
// ja: 入る。RAMに余裕があれば、画面全体のバッファ（TinyGFXPanelSH1106_128x64::kBufferBytes、1 KB）に描いて
// ja: display()するほうが簡単（CH32RVの例 WeActCH32X035OledSH1106TinyGFX）。
static uint8_t band[128];
TinyGFXPanelSH1106_128x64 panel(bus, band, 1);
TinyGFX lcd(panel);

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
    lcd.begin();     // en: initialises the panel / ja: パネルの初期化
    text.clear();    // en: clears the whole screen (the band cannot) / ja: 画面全体を消す（帯ではできない）
    text.setCursor(0, 0);   // en: column, row - rows are 8 pixels / ja: 桁と行。行は8ドット
    text.print("Hello, SH1106!");
    text.setCursor(0, 1);
    text.print("CH32RV + TinyGFX");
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
    // en: A bar that fills in 10 seconds, then starts again, on pages 6-7 (y 48-63): for each page, point the band at
    // en: it, clear it, draw the bar clipped to it, send it. Pages 0-5 and their text are never sent.
    // ja: 10秒で満ちて、また始まる棒。6〜7ページ（y 48〜63）に、ページごとに「帯を向ける → 消す → そのページに
    // ja: 切り抜いて棒を描く → 送る」。0〜5ページとその文字は送らない。
    for (int16_t page = 6; page < 8; page++) {
        panel.setBandPage(page);
        panel.clearBuffer();
        lcd.setClipRect(0, (int16_t)(page * 8), 128, 8);
        lcd.drawRect(0, 48, 128, 12, TFT_WHITE);
        lcd.fillRect(2, 50, (int16_t)((seconds % 10 + 1) * 124 / 10), 8, TFT_WHITE);
        panel.display();
    }
    lcd.resetClipRect();
    delay(500);
}
