// en: Append a line to a file on an SD card every second, and show the file's end at start.
// ja: SDカードのファイルに1秒ごとに1行書き足す。起動時にはファイルの終わりを表示する。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: SPI1, PA4, flash=48K */

#include <CH32RV.h>
#include <SD.h>

/* en: The card's chip select: any free pin. SCK, MISO and MOSI are the SPI bus's.
 * ja: カードのチップセレクト。空いているどの端子でもよい。SCK・MISO・MOSIはSPIのバスのもの。 */
static const pin_size_t CS_PIN = PA4;
static const char *const LOG_FILE = "/log.csv";
static const uint32_t PERIOD_MS = 1000;

static uint32_t line;

/* en: Prints what is in the last `bytes` of the file. ja: ファイルの終わりの`bytes`バイトを表示する。 */
static void showEnd(const char *path, size_t bytes)
{
    File f = SD.open(path);
    if (!f) {
        Serial.println("No log yet");
        return;
    }
    Serial.print("The log has ");
    Serial.print((uint32_t)f.size());
    Serial.println(" bytes. Its end:");
    if (f.size() > bytes) {
        f.seek(f.size() - bytes);
        f.readStringUntil('\n');             // en: skip the cut line / ja: 途中から始まる行を飛ばす
    }
    while (f.available()) {
        Serial.write(f.read());
    }
}

void setup()
{
    Serial.begin(115200);
    SPI.begin();
    while (!SD.begin(CS_PIN)) {
        Serial.println("No card, no FAT volume, or wiring");
        delay(1000);
    }
    showEnd(LOG_FILE, 100);
}

void loop()
{
    static uint32_t next;
    if ((int32_t)(millis() - next) < 0) {
        return;
    }
    next += PERIOD_MS;

    /* en: Closing the file puts everything on the card, so a power cut loses the line being written at most.
     * ja: ファイルを閉じると全部カードに書かれる。電源が切れても、失うのは書いている途中の行だけ。 */
    File f = SD.open(LOG_FILE, FILE_APPEND);
    if (!f || f.printf("%lu,%lu,%lu\n", (unsigned long)line, (unsigned long)millis(),
                       (unsigned long)CH32RV.getVddMillivolts()) <= 0) {
        Serial.println("Write failed: card removed or full?");
        SD.end();                            // en: mount it again / ja: マウントし直す
        SD.begin(CS_PIN);
        return;
    }
    f.close();
    line++;
    Serial.print("line ");
    Serial.println(line);
}
