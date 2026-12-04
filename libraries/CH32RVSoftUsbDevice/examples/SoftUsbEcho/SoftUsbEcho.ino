// en: Echo over USB done in software: what the host sends through SerialSoftUSB comes back.
// ja: ソフトウェアの USB で echo する。host が SerialSoftUSB に送ったものがそのまま返る。
// en: Board and operation: README.md.
// ja: 板と操作: README.ja.md。
/* board: UIAPDUINO_V003_V14 */

#include <SerialSoftUSB.h>

void setup()
{
#ifndef PIN_USB_DP
    // en: A board without its own USB lines: D+ and D- (two pins 0..7 of one port; D- pulled up by 1.5 kohm).
    // ja: USB の端子を持たない板: D+ と D-（同じポートの 0..7 の 2 本。D- は 1.5 kΩ でプルアップ）。
    SerialSoftUSB.setPins(PD3, PD4);
#endif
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
