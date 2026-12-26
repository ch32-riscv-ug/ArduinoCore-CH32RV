// en: Replace this sketch with the image in a file on an SD card.
// ja: SDカードのファイルに入っているイメージで、このスケッチを置き換える。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: SPI1, PA4, flash=60K */

#include <CH32RV.h>
#include <SD.h>
#include <Update.h>

/* en: The card's chip select: any free pin. SCK, MISO and MOSI are the SPI bus's.
 * ja: カードのチップセレクト。空いているどの端子でもよい。SCK・MISO・MOSIはSPIのバスのもの。 */
static const pin_size_t CS_PIN = PA4;
static const char *const IMAGE = "/firmware.bin";
static const char *const DONE = "/firmware.old";

/* en: True: the image is staged and the next restart installs it.
 * ja: trueなら、イメージを受け取り終えていて、次の再起動で入れ替わる。 */
static bool takeImage()
{
    File f = SD.open(IMAGE);
    if (!f) {
        Serial.println("No /firmware.bin on the card");
        return false;
    }
    Serial.print("Reading ");
    Serial.print((uint32_t)f.size());
    Serial.println(" bytes");
    if (!Update.begin(f.size())) {
        Update.printError(Serial);
        return false;
    }
    Update.writeStream(f);
    f.close();
    if (!Update.end()) {
        Update.printError(Serial);
        return false;
    }
    return true;
}

void setup()
{
    Serial.begin(115200);
    Serial.print("Room for an image: ");
    Serial.println(Update.capacity());
    SPI.begin();
    if (!SD.begin(CS_PIN)) {
        Serial.println("No card, no FAT volume, or wiring");
        return;
    }
    if (takeImage()) {
        /* en: The file gets another name, or the new sketch would find it again if it looks for one too.
         * ja: ファイルの名前を変えておく。新しいスケッチも同じように探す作りのとき、また見つけてしまうため。 */
        SD.remove(DONE);
        SD.rename(IMAGE, DONE);
        SD.end();
        Serial.println("Restarting into it");
        Serial.flush();
        CH32RV.restart();
    }
}

void loop()
{
}
