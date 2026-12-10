// en: List what a USB PD charger offers on an SH1106 OLED, and pick a voltage with three touch pads.
// ja: USB PD充電器が出せる電圧の一覧をSH1106のOLEDに出し、3つのタッチの端子で電圧を選ぶ。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: CH32X035:part=CH32X035F8U6 */
/* libraries: TinyGFX (0.4.0) */

#include <CH32RV.h>
#include <CH32RVUsbDevice.h>
#include <CH32RVUsbPd.h>
#include <Wire.h>
// en: Text only, with no framebuffer (TinyGFX's examples OledText and OledText16): the big font is cut down to what
// en: the contract line draws (. 0-9 A V), and the symbols (arrows, check mark) are compiled in.
// ja: 文字だけで、フレームバッファを使わない（TinyGFXの例 OledTextとOledText16）。大きな字は契約の行で使う
// ja: 文字（. 0-9 A V）だけにし、記号（矢印・チェック）を入れる。
#define TINYGFX_TEXT16_FIRST '.'
#define TINYGFX_TEXT16_LAST 'V'
#define TINYGFX_TEXT_SYMBOLS 1
#include <TinyGFX.h>
#include <TinyGFX/BusI2C.h>
#include <TinyGFX/panels/SH1106_128x64.h>
#include <TinyGFX/Text.h>
#include <TinyGFX/Text16.h>

// en: The OLED on the debug pads (DIO / DCK on the board), as in CH32RV's example WeActCH32X035OledSH1106TinyGFX.
// ja: OLEDはデバッグの端子（基板のDIO / DCK）に。CH32RVの例 WeActCH32X035OledSH1106TinyGFXと同じ。
static const int SDA_PIN = PC18;
static const int SCL_PIN = PC19;
// en: The touch pads: a wire or a piece of copper on each, touched with a finger. Any analog pin works, but not
// en: two side by side on the header: a finger on one moves its neighbour too. A1 / A4 / A7 leave two pins between.
// ja: タッチの端子。それぞれに線か銅箔をつなぎ、指で触れる。アナログの端子ならどれでもよいが、ピンヘッダーで
// ja: 隣り合う2本は避ける（指を置くと隣の値も動く）。A1 / A4 / A7は間に2本ずつ空く。
static const uint8_t TOUCH_UP = A1;     // PA1
static const uint8_t TOUCH_DOWN = A4;   // PA4
static const uint8_t TOUCH_OK = A7;     // PA7
// en: A pad counts as touched when its value rises by more than 1/8 of the untouched value.
// ja: 触れていないときの値の1/8を超えて上がったら、触れたとみなす。
static const uint16_t THRESHOLD_DIVISOR = 8;
// en: One step of a PPS voltage, in millivolts (the charger's own step is 20 mV).
// ja: PPSの電圧の1歩（mV）。充電器の刻みは20 mV。
static const uint16_t PPS_STEP_MV = 100;

TinyGFXBusI2C bus(Wire, 0x3C);
TinyGFXText<TINYGFX_PANEL> text(bus);    // en: 25 characters x 8 rows / ja: 25文字×8行
TinyGFXText16<TINYGFX_PANEL> big(bus);   // en: 18 characters x 4 lines, a line takes two rows / ja: 18文字×4行。1行で2行分

// ---- en: touch pads / ja: タッチの端子 ----

struct Pad {
    uint8_t pin;
    uint16_t base = 0;        // en: the value untouched / ja: 触れていないときの値
    bool down = false;        // en: touched, after debouncing / ja: 揺れを除いた後の状態
    uint8_t agree = 0;        // en: readings in a row that disagree with `down` / ja: downと違う読みの連続回数
    uint32_t since = 0;       // en: when it was touched / ja: 触れた時刻
    uint32_t repeated = 0;    // en: the last auto-repeat / ja: 最後の自動の繰り返し
};

static Pad pads[3] = {{TOUCH_UP}, {TOUCH_DOWN}, {TOUCH_OK}};
enum { UP, DOWN, OK };

static void calibrate()
{
    // en: Keep the fingers off while this runs: it learns the untouched values.
    // ja: この間は触れない。触れていないときの値を覚える。
    for (Pad &p : pads) {
        uint32_t sum = 0;
        for (int i = 0; i < 16; i++) {
            sum += touchRead(p.pin);
        }
        p.base = (uint16_t)(sum / 16);
    }
}

// en: True once per touch; UP and DOWN also repeat while held (for the PPS voltage).
// ja: 触れるたびに1回true。UPとDOWNは押し続けると繰り返す（PPSの電圧用）。
static bool pressed(int which)
{
    Pad &p = pads[which];
    const uint16_t v = touchRead(p.pin);
    const bool now = p.down ? v > p.base + p.base / (THRESHOLD_DIVISOR * 2)   // en: release a bit lower / ja: 離すのは少し下で
                            : v > p.base + p.base / THRESHOLD_DIVISOR;
    if (now == p.down) {
        p.agree = 0;
    } else if (++p.agree >= 2) {   // en: two readings in a row / ja: 2回続けて同じなら
        p.agree = 0;
        p.down = now;
        if (now) {
            p.since = p.repeated = millis();
            return true;
        }
    }
    if (p.down && which != OK && millis() - p.since > 600 && millis() - p.repeated > 120) {
        p.repeated = millis();
        return true;
    }
    return false;
}

// ---- en: text / ja: 文字 ----

// en: "9.0V", "11.25V": volts with one or two decimals, without printf.
// ja: "9.0V"、"11.25V"。printfを使わずに電圧を書く。
static char *putVolts(char *s, uint16_t mv, bool twoDecimals)
{
    char digits[6];
    int n = 0;
    uint16_t v = mv / 1000;
    do {
        digits[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n) {
        *s++ = digits[--n];
    }
    *s++ = '.';
    *s++ = (char)('0' + mv / 100 % 10);
    if (twoDecimals) {
        *s++ = (char)('0' + mv / 10 % 10);
    }
    *s++ = 'V';
    *s = 0;
    return s;
}

static char *putAmps(char *s, uint16_t ma)
{
    s = putVolts(s, ma, false);
    s[-1] = 'A';
    return s;
}

// ---- en: the screen / ja: 画面 ----

enum class Mode { Waiting, List, EditPps };
static Mode mode = Mode::Waiting;
static uint8_t cursor;       // en: the profile the cursor is on / ja: カーソルのあるプロファイル
static uint8_t top;          // en: the first profile on the screen / ja: 画面の先頭のプロファイル
static uint16_t ppsMv;       // en: the voltage being set / ja: 設定中の電圧
static const char *message = "";

// en: Rows 0-1 the contract (big), rows 2-6 the profiles, row 7 the footer.
// ja: 0〜1行目に契約（大きな字）、2〜6行目にプロファイル、7行目に操作と結果。
static const uint8_t FIRST_ROW = 2;
static const uint8_t ROWS = 5;
static const uint8_t FOOTER_ROW = 7;

// en: A whole row, then the rest of it cleared: what was there before goes without clearing first (no flicker).
// en: Inverted, the row is lit to the right edge.
// ja: 1行を書き、残りを消す。先に消さないので、ちらつかずに前の字が消える。反転すると右端まで光る。
static void putRow(uint8_t row, const char *s, bool inverted = false)
{
    text.setInverted(inverted);
    text.setCursor(0, row);
    text.print(s);
    text.clearToEndOfLine();
    text.setInverted(false);
}

static void drawHeader()
{
    if (USBPD.ready()) {
        char line[16];
        char *s = putVolts(line, USBPD.voltage(), true);
        *s++ = ' ';
        putAmps(s, USBPD.current());
        big.setCursor(0, 0);
        big.print(line);
        big.clearToEndOfLine();
        // en: "PPS" on the lower half, right after the big text.
        // ja: "PPS"は大きな字のすぐ右、下半分に。
        if (USBPD.pps()) {
            text.setCursorPixel((uint8_t)(big.getCursorX() + 3), 1);
            text.print("PPS");
        }
    } else {
        putRow(0, USBPD.connected() ? "NO PD (TYPE-C ONLY)" : "CONNECT A PD CHARGER");
        putRow(1, "");
    }
}

static void drawRow(uint8_t index, uint8_t row)
{
    const CH32RVUsbPdProfile p = USBPD.profile(index);
    // en: "1 FIX 9.0V         3.0A " - the fields at fixed columns, the current right-aligned.
    // ja: "1 FIX 9.0V         3.0A " - 欄は決まった桁に。電流は右寄せ。
    char line[26];
    memset(line, ' ', 25);
    line[25] = 0;
    line[0] = (char)('0' + index % 10);
    const char *kind = p.kind == CH32RVUsbPdSupply::Fixed ? "FIX"
                       : p.kind == CH32RVUsbPdSupply::Pps ? "PPS"
                                                          : "---";   // en: not requestable here / ja: ここでは選べない
    memcpy(line + 2, kind, 3);
    char field[16];
    char *s = putVolts(field, p.min_mv, false);
    if (p.max_mv != p.min_mv) {
        s[-1] = '-';
        s = putVolts(s, p.max_mv, false);
    }
    memcpy(line + 6, field, (size_t)(s - field));
    s = putAmps(field, p.max_ma);
    memcpy(line + 23 - (s - field), field, (size_t)(s - field));
    if (USBPD.ready() && USBPD.contractProfile() == index) {
        line[24] = TGFX_SYM_CHECK[0];   // en: the contract is on this one / ja: 今の契約
    }
    putRow(row, line, index == cursor);
}

static void drawFooter()
{
    if (mode == Mode::EditPps) {
        char line[26] = "SET ";
        char *s = putVolts(line + 4, ppsMv, true);
        memcpy(s, "  " TGFX_SYM_UP TGFX_SYM_DOWN " OK=GO", 11);
        putRow(FOOTER_ROW, line, true);
    } else if (*message) {
        putRow(FOOTER_ROW, message);
    } else if (mode == Mode::List) {
        putRow(FOOTER_ROW, TGFX_SYM_UP TGFX_SYM_DOWN " MOVE   OK=SELECT");
    } else {
        putRow(FOOTER_ROW, "");
    }
}

static void draw()
{
    drawHeader();
    const uint8_t count = mode == Mode::Waiting ? 0 : USBPD.profileCount();
    for (uint8_t i = 0; i < ROWS; i++) {
        if (top + i < count) {
            drawRow(top + i, FIRST_ROW + i);
        } else {
            putRow(FIRST_ROW + i, "");
        }
    }
    drawFooter();
}

// ---- en: choosing / ja: 選ぶ ----

static void moveCursor(int step)
{
    const int count = USBPD.profileCount();
    cursor = (uint8_t)((cursor + step + count) % count);
    if (cursor < top) {
        top = cursor;
    } else if (cursor >= top + ROWS) {
        top = (uint8_t)(cursor - ROWS + 1);
    }
    message = "";
}

// en: request() waits for the charger (up to about 1.5 s); the screen says so first.
// ja: request()は充電器の答えを待つ（最大約1.5秒）。先に画面でそう伝える。
static void requestNow(uint16_t mv)
{
    message = "REQUESTING...";
    draw();
    const bool ok = USBPD.requestProfile(cursor, mv);
    // en: Refused or not offered: the previous contract stands.
    // ja: 断られた・無いとき。前の契約がそのまま続く。
    message = ok ? "ACCEPTED" : "REFUSED";
}

static void select()
{
    const CH32RVUsbPdProfile p = USBPD.profile(cursor);
    if (p.kind == CH32RVUsbPdSupply::Fixed) {
        requestNow(0);
    } else if (p.kind == CH32RVUsbPdSupply::Pps) {
        // en: Start from the voltage now if it is in the range, else from the bottom of it.
        // ja: 今の電圧が範囲の中ならそこから、外なら範囲の下端から。
        const uint16_t now = USBPD.voltage();
        ppsMv = now >= p.min_mv && now <= p.max_mv ? now : p.min_mv;
        mode = Mode::EditPps;
        message = "";
    } else {
        message = "CANNOT SELECT";
    }
}

static void editPps(int step)
{
    const CH32RVUsbPdProfile p = USBPD.profile(cursor);
    int32_t mv = (int32_t)ppsMv + step * PPS_STEP_MV;
    if (mv < p.min_mv) {
        mv = p.min_mv;
    }
    if (mv > p.max_mv) {
        mv = p.max_mv;
    }
    ppsMv = (uint16_t)mv;
}

void setup()
{
    // en: The USB device first, so the next sketch can be uploaded through the board's USB
    // en: (CH32RV's example WeActCH32X035OledSH1106TinyGFX).
    // ja: 先にUSBのデバイス。次のスケッチを基板のUSBから書けるように
    // ja: （CH32RVの例 WeActCH32X035OledSH1106TinyGFX）。
    SerialUSB.begin();
    CH32RV.releaseDebugPins();
    Wire.setPins(SDA_PIN, SCL_PIN);
    Wire.begin();
    text.begin();   // en: one of the two is enough / ja: 2つのうち片方だけでよい
    putRow(0, "DON'T TOUCH");
    calibrate();
    // en: begin() starts the PD driver in the background: no maintain() in loop().
    // ja: begin()でPDのドライバが裏で動き始める。loop()でmaintain()は要らない。
    if (!USBPD.begin()) {
        putRow(2, "NO USB PD ON THIS CHIP");
        for (;;) {
            delay(1000);
        }
    }
    draw();
}

void loop()
{
    static uint32_t lastDraw;
    bool changed = false;

    // en: Waiting <-> List follows the charger: plugged, unplugged, or another one.
    // ja: WaitingとListは充電器に合わせる。つないだ・抜いた・別の充電器。
    if (!USBPD.ready() && mode != Mode::Waiting && USBPD.profileCount() == 0) {
        mode = Mode::Waiting;
        changed = true;
    } else if (USBPD.ready() && mode == Mode::Waiting) {
        mode = Mode::List;
        cursor = USBPD.contractProfile() >= 0 ? (uint8_t)USBPD.contractProfile() : 0;
        top = cursor >= ROWS ? (uint8_t)(cursor - ROWS + 1) : 0;
        message = "";
        changed = true;
    }

    const bool up = pressed(UP);
    const bool down = pressed(DOWN);
    const bool ok = pressed(OK);
    if (mode == Mode::List) {
        if (up || down) {
            moveCursor(up ? -1 : 1);
            changed = true;
        }
        if (ok) {
            select();
            changed = true;
        }
    } else if (mode == Mode::EditPps) {
        if (up || down) {
            editPps(up ? 1 : -1);
            changed = true;
        }
        if (ok) {
            mode = Mode::List;
            requestNow(ppsMv);
            changed = true;
        }
    }

    // en: Redraw on a change, and once a second for the header (the contract can change on its own).
    // ja: 変わったときと、1秒ごとに描き直す（契約は充電器の側からも変わる）。
    if (changed || millis() - lastDraw > 1000) {
        lastDraw = millis();
        draw();
    }
    delay(10);   // en: also lets the PD driver run / ja: PDのドライバもここで動く
}
