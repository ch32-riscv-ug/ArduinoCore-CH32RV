// en: Echo over USB done in software: what the host sends through SerialSoftUSB comes back.
// ja: ソフトウェアの USB で echo する。host が SerialSoftUSB に送ったものがそのまま返る。
// en: Board and operation: README.md.
// ja: 板と操作: README.ja.md。
/* board: UIAPDUINO_V003_V14 */

#include <SerialSoftUSB.h>

void setup()
{
    // en: The pins: the board's own (PIN_USB_DP / DM), else the library's default - rv003usb's wiring, D+ PD3, D- PD4,
    // en: D-'s 1.5 kohm pull-up from PD5. Other wiring: SerialSoftUSB.setPins(dp, dm[, dpu]) before begin().
    // ja: 端子: 板のもの（PIN_USB_DP / DM）、無ければライブラリの既定 - rv003usb の配線、D+ PD3、D- PD4、D- の 1.5 kΩ の
    // ja: プルアップを PD5 から。違う配線なら begin() の前に SerialSoftUSB.setPins(dp, dm[, dpu])。
    // en: pid.codes' test ids by default; a product names its own: begin(vid, pid).
    // ja: 既定は pid.codes の試験用の ID。製品では自分の ID を begin(vid, pid) で渡す。
    SerialSoftUSB.begin();
}

void loop()
{
    // en: Bytes from the host are taken in whole frames: read them and write them back at once (faster than a byte
    //     at a time); write() waits only while a host reads.
    // ja: host からのバイトはフレームごとに届く。まとめて読んでまとめて返す（1 バイトずつより速い）。write() は host が
    //     読んでいる間だけ待つ。
    uint8_t buf[64];
    const size_t n = SerialSoftUSB.read(buf, sizeof buf);
    if (n) {
        SerialSoftUSB.write(buf, n);
    }
}
