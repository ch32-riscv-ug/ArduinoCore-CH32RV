// en: Print build, memory and chip information: what the chip really has, what the build links, what is in use.
// ja: ビルド対象・メモリ・チップの情報を表示する。石が実際に持つ量、ビルドがリンクした量、使っている量。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

#include <CH32RV.h>

static void row(const char *name, uint32_t bytes)
{
    Serial.print(name);
    Serial.print(bytes);
    Serial.println(" B");
}

static void printHeap()
{
    // en: Free heap can be split into pieces; the largest block is what one malloc() can still get.
    // ja: 空きヒープは分かれていることがある。一度の malloc() で取れるのは最大の塊まで。
    row("Free heap:            ", CH32RV.getFreeHeap());
    row("Least free heap yet:  ", CH32RV.getMinFreeHeap());
    row("Largest heap block:   ", CH32RV.getMaxAllocHeap());
    row("Free stack (now):     ", CH32RV.getFreeStack());
}

void setup()
{
    Serial.begin(115200, SERIAL_8N1, RX, TX);
    while (!Serial) {
    }
    Serial.print("Series: ");
    Serial.println(CH32RV.getChipModel());
    Serial.print("CPU MHz: ");
    Serial.println(CH32RV.getCpuFreqMHz());
    // en: HSE only when Tools > Clock Source chose the crystal and it started.
    // ja: ツール → Clock Source で水晶を選び、それが立ったときだけ HSE。
    Serial.print("Clock source: ");
    Serial.println(CH32RV.getClockSource() == CH32RVClockSource::Hse ? "HSE (crystal)" : "HSI (internal)");
    Serial.print("Reset: ");
    Serial.println(CH32RV.getResetReasonName());

    // en: Flash: the chip's own size is measured on the chip; the sketch can use the part the build links.
    // ja: Flash: 石の大きさは実機で測る。スケッチが使えるのはビルドがリンクした部分。
    row("Flash on the chip:    ", CH32RV.getFlashChipSize());
    row("Sketch:               ", CH32RV.getSketchSize());
    row("Unused linked flash:  ", CH32RV.getFreeSketchSpace());

    // en: RAM: measured on the chip, and what the build links (the Part Number or the RAM Split menu).
    // ja: RAM: 実機で測った大きさと、ビルドがリンクした大きさ（Part Number や RAM Split のメニュー）。
    row("RAM on the chip:      ", CH32RV.getRamChipSize());
    row("RAM linked:           ", CH32RV.getRamSize());
    row("Heap:                 ", CH32RV.getHeapSize());
    row("Stack reserved:       ", CH32RV.getStackSize());
    printHeap();

#ifdef CH32RV_HAS_UNIQUE_ID
    const uint64_t uid = CH32RV.getUniqueId();
    Serial.print("UID high/low (hex): ");
    Serial.print((uint32_t)(uid >> 32), HEX);
    Serial.print('/');
    Serial.println((uint32_t)uid, HEX);
#endif
    Serial.println("Send i to print the heap and stack again");
}

void loop()
{
    if (Serial.available() && Serial.read() == 'i') {
        printHeap();
    }
}
