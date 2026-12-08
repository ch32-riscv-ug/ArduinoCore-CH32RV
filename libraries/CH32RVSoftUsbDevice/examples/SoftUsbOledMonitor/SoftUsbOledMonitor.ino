// en: A small USB display on a UIAPduino (CH32V003 / V00x): lines from the PC on an SH1106 OLED, numbers on a bar graph.
// ja: UIAPduino（CH32V003・V00x）で小さなUSBの表示器: PCから来た行をSH1106のOLEDに出し、数は棒グラフにする。
// en: Wiring, the PC side and what to expect: README.md.
// ja: 配線、PC側、期待する結果: README.ja.md。
/* board: UIAPDUINO_V003_V14 */
/* libraries: TinyGFX (0.3.0) */

// en: Text goes straight to the panel (TinyGFXText: a 5x8 font, no frame buffer); only the graph's three bottom rows
// en: are drawn through a 128-byte band (TinyGFX's shapes). The two never share a row of the panel.
// ja: 文字はパネルへ直接送る（TinyGFXText: 5x8のフォント、画面のバッファなし）。グラフの下3行だけを128バイトの帯で
// ja: 描く（TinyGFXの図形）。2つがパネルの同じ行を使うことはない。
#include <SerialSoftUSB.h>
#include <Wire.h>
#include <TinyGFX.h>
#include <TinyGFX/BusI2C.h>
#include <TinyGFX/panels/SH1106_128x64.h>
#include <TinyGFX/Text.h>

// en: The OLED module's I2C address: 0x3C on most, 0x3D when its address jumper is moved.
// ja: OLEDモジュールのI2Cアドレス: 多くは0x3C、アドレスのジャンパーを変えたものは0x3D。
static const uint8_t OLED_ADDRESS = 0x3C;

TinyGFXBusI2C bus(Wire, OLED_ADDRESS);
TinyGFXText<TinyGFXPanelSH1106_128x64> text(bus);    // 25 characters x 8 rows
static uint8_t band[128];                            // one row of the panel: 128 x 8 pixels
TinyGFXPanelSH1106_128x64 panel(bus, band, 1);       // the graph, a row at a time
TinyGFX gfx(panel);

static const uint8_t COLS = 25, LINES = 3, POINTS = 63;
static const uint8_t GRAPH_ROW = 5, GRAPH_TOP = GRAPH_ROW * 8, GRAPH_H = 64 - GRAPH_TOP;
static char lines[LINES][COLS + 1];   // en: the last lines, oldest first / ja: 最後の行（古い順）
static char typing[COLS + 1];         // en: the line coming in / ja: 受けている途中の行
static uint8_t typed;
static uint8_t graph[POINTS];         // en: bar heights, newest last / ja: 棒の高さ（新しいものが最後）
static long last_value = -1;          // en: -1: no number yet / ja: -1: まだ数が来ていない
static uint32_t received, line_count;
static bool text_dirty = true, graph_dirty = true;

// en: A line that starts with a number (optionally '-') puts that number, clamped to 0..100, on the graph.
// ja: 数（'-' も可）で始まる行は、その数を0〜100に収めてグラフに足す。
static bool number_of(const char *s, long *out)
{
  const bool negative = *s == '-';
  s += negative;
  if (*s < '0' || *s > '9') return false;
  long v = 0;
  while (*s >= '0' && *s <= '9' && v < 100000) v = v * 10 + (*s++ - '0');
  *out = negative ? -v : v;
  return true;
}

static void line_done()
{
  long v;
  if (number_of(typing, &v)) {
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    for (uint8_t i = 0; i + 1 < POINTS; i++) graph[i] = graph[i + 1];
    graph[POINTS - 1] = (uint8_t)(v * (GRAPH_H - 2) / 100);
    last_value = v;
    graph_dirty = true;
  }
  for (uint8_t r = 0; r + 1 < LINES; r++) memcpy(lines[r], lines[r + 1], COLS + 1);
  memcpy(lines[LINES - 1], typing, COLS + 1);
  typing[0] = 0;
  typed = 0;
  line_count++;
  SerialSoftUSB.print("ok\n");        // en: dropped while no host polls / ja: hostがいなければ捨てられる
  text_dirty = true;
}

static void take(uint8_t c)
{
  if (c == '\r') return;
  if (c == '\n') {
    line_done();
    return;
  }
  if (typed < COLS) {                 // en: the rest of a long line is cut / ja: 長い行の残りは切る
    // en: Upper case on the screen: lower case is hard to read in 8-pixel-high letters.
    // ja: 画面には大文字で: 高さ8ドットの文字では小文字が読みにくい。
    if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 'a' + 'A');
    typing[typed++] = (char)c;
    typing[typed] = 0;
  }
}

static void show_text()
{
  text.setCursor(0, 0);
  text.print(SerialSoftUSB.connected() ? "USB " : "--- ");   // en: a host polling / ja: hostが問い合わせている
  text.print(line_count);
  text.print(" LINES ");
  text.print(received);
  text.print('B');
  text.clearToEndOfLine();
  for (uint8_t r = 0; r < LINES; r++) {
    text.setCursor(0, 1 + r);
    text.print(lines[r]);
    text.clearToEndOfLine();          // en: what a longer line left there / ja: 前の長い行の残り
  }
  text.setCursor(0, 4);
  if (last_value < 0) {
    text.print("SEND 0-100 TO GRAPH");
  } else {
    text.print("VALUE ");
    text.print(last_value);
  }
  text.clearToEndOfLine();
}

static void draw_graph(TinyGFX &g)
{
  g.drawRect(0, GRAPH_TOP, 128, GRAPH_H, TFT_WHITE);
  for (uint8_t i = 0; i < POINTS; i++) {
    const uint8_t h = graph[i];
    if (h) g.fillRect(1 + i * 2, 63 - h, 2, h, TFT_WHITE);
  }
}

static void show_graph()
{
  // en: Only the graph's rows: TinyGFXText owns the rows above. / ja: グラフの行だけ。上の行はTinyGFXTextのもの。
  for (int16_t row = GRAPH_ROW; row < 8; row++) {
    panel.setBandPage(row);
    panel.clearBuffer();
    draw_graph(gfx);
    panel.display();
  }
}

void setup()
{
  // en: The USB pins: the UIAPduino names its own; elsewhere the library's default (rv003usb's wiring: D+ PD3, D- PD4,
  // en: D-'s 1.5 kohm pull-up from PD5). Other wiring: SerialSoftUSB.setPins(dp, dm[, dpu]) here.
  // ja: USBの端子: UIAPduinoは板が持つ。ほかはライブラリの既定（rv003usbの配線: D+ PD3、D- PD4、D-の1.5 kΩの
  // ja: プルアップをPD5から）。違う配線ならここでSerialSoftUSB.setPins(dp, dm[, dpu])。
  SerialSoftUSB.begin();
  Wire.begin();                       // en: the board's I2C pins / ja: 板のI2Cの端子
  Wire.setClock(400000);
  gfx.begin();                        // en: the panel's set-up (once is enough) / ja: パネルの初期化
  text.begin();                       // en: clears the screen / ja: 画面を消す
}

void loop()
{
  uint8_t buf[32];
  const size_t n = SerialSoftUSB.read(buf, sizeof buf);
  for (size_t i = 0; i < n; i++) take(buf[i]);
  received += n;

  static uint32_t last;
  if (text_dirty || millis() - last >= 1000) {   // en: and once a second for the USB mark / ja: USBの印のため1秒ごとにも
    last = millis();
    text_dirty = false;
    show_text();
  }
  if (graph_dirty) {
    graph_dirty = false;
    show_graph();
  }
}
