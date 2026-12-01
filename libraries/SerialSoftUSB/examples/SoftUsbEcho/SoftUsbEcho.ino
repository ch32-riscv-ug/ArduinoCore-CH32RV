// en: Echo over USB done in software: what the host sends through SerialSoftUSB comes back.
// ja: ソフトウェアの USB で echo する。host が SerialSoftUSB に送ったものがそのまま返る。
// en: Board and operation: README.md.
// ja: 板と操作: README.ja.md。
/* board: UIAPDUINO_V003_V14 */

#include <SerialSoftUSB.h>

void setup()
{
    // en: pid.codes' test ids by default; a product names its own: begin(vid, pid).
    // ja: 既定は pid.codes の試験用の ID。製品では自分の ID を begin(vid, pid) で渡す。
    SerialSoftUSB.begin();
}

void loop()
{
    // en: Bytes from the host are taken in whole frames; write() waits only while a host reads.
    // ja: host からのバイトはフレームごとに届く。write() は host が読んでいる間だけ待つ。
    while (SerialSoftUSB.available()) {
        SerialSoftUSB.write((uint8_t)SerialSoftUSB.read());
    }
}
